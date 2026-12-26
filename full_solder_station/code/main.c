#include <stdint.h>
#include "header.h"

#define _XTAL_FREQ 32000000UL

#define AVG_SAMPLES             50u
#define PID_PERIOD_MS          200u
#define SET_DISPLAY_MS        3000u
#define SETPOINT_SAMPLE_MS      10u

// Hot-air control settings.
#define HOT_AIR_UPDATE_MS      100u
#define HOT_AIR_HYSTERESIS_C     3u
#define HOT_AIR_COOLDOWN_C      60u
#define FAN_PWM_PERIOD_MS       10u   // 100 Hz software PWM
#define FAN_MIN_RUN_PERMILLE   300u   // 30% while heating/cooling
#define FAN_START_KICK_MS      500u
#define FAN_ENABLE_THRESHOLD    50u

/* ================= GLOBAL VARIABLES ================= */

// Incremented only by the Timer0 ISR. Read with interrupts briefly disabled.
volatile uint16_t system_ms = 0u;

static uint16_t avr_t[AVG_SAMPLES];
static uint16_t iron_temp_sum;
static uint8_t ADC_Read_i = 0u;
static uint8_t iron_sensor_valid = 0u;
static uint8_t iron_filter_initialized = 0u;

uint8_t SW_Dp = 0u;

// Shared with the 1 ms ISR.
volatile uint8_t fan_pwm_duty_steps = 0u; // 0..10
volatile uint8_t fan_kick_100ms = 0u;

// Hot-air state.
static uint16_t hot_air_temp_adc = 0u;
static uint16_t fan_duty_permille = 0u;
static uint8_t hot_air_heater_on = 0u;
static uint8_t hot_air_sensor_valid = 0u;

static uint16_t millis_now(void)
{
    uint8_t gie_state = INTCONbits.GIE;
    uint16_t value;

    INTCONbits.GIE = 0u;
    value = system_ms;
    INTCONbits.GIE = gie_state;

    return value;
}

static uint16_t adc_to_temperature_c(uint16_t adc)
{
    // Existing amplifier calibration: 33/52 degrees C per ADC count.
    return (uint16_t)(((uint32_t)adc * 33u) / 52u);
}

// Called every 100 ms. Both measured temperature and setpoint are converted
// from their ADC-equivalent values using the same calibration.
static void HotAir_Control_100ms(void)
{
    uint16_t set_adc;
    uint16_t fan_adc;
    uint16_t temp_c;
    uint16_t set_c;
    uint16_t requested_fan;
    uint8_t sensor_ok;

    hot_air_temp_adc = ADC_Read(ADC_CH_COIL_TEMP);
    set_adc = ADC_Read(ADC_CH_COIL_TEMP_SET);
    fan_adc = ADC_Read(ADC_CH_FAN_SET);

    temp_c = adc_to_temperature_c(hot_air_temp_adc);

    // Match the iron setpoint conversion: the pot reading is first mapped
    // into the ADC-equivalent setpoint domain, then converted to degrees C.
    set_adc = (uint16_t)(((set_adc * 7u) / 9u) + 200u);
    set_c = adc_to_temperature_c(set_adc);

    requested_fan = (uint16_t)(((uint32_t)fan_adc * 1000u) / 1023u);

    // Rail readings indicate an open/shorted sensor or failed amplifier.
    sensor_ok = (hot_air_temp_adc > 4u) && (hot_air_temp_adc < 1019u);
    hot_air_sensor_valid = sensor_ok;

    if (!sensor_ok || (fan_adc < FAN_ENABLE_THRESHOLD))
    {
        hot_air_heater_on = 0u;
    }
    else if (!hot_air_heater_on &&
             ((uint16_t)(temp_c + HOT_AIR_HYSTERESIS_C) <= set_c))
    {
        hot_air_heater_on = 1u;
    }
    else if (hot_air_heater_on &&
             (temp_c >= (uint16_t)(set_c + HOT_AIR_HYSTERESIS_C)))
    {
        hot_air_heater_on = 0u;
    }

    // Sensor fault: heater OFF and fan commanded to full speed as a
    // conservative fail-safe. Normal cooldown airflow is maintained to 60 C.
    LATAbits.LATA5 = (sensor_ok && hot_air_heater_on) ? 1u : 0u;

    if (!sensor_ok)
    {
        requested_fan = 1000u;
    }
    else if (hot_air_heater_on || (temp_c > HOT_AIR_COOLDOWN_C))
    {
        if (requested_fan < FAN_MIN_RUN_PERMILLE)
            requested_fan = FAN_MIN_RUN_PERMILLE;
    }

    if (requested_fan > 1000u)
        requested_fan = 1000u;

    if (requested_fan == 0u)
    {
        fan_kick_100ms = 0u;
    }
    else if (fan_duty_permille == 0u)
    {
        fan_kick_100ms = (uint8_t)(FAN_START_KICK_MS / HOT_AIR_UPDATE_MS);
    }

    fan_duty_permille = requested_fan;

    // The ISR provides ten PWM steps per 10 ms period.
    fan_pwm_duty_steps =
        (uint8_t)(((uint32_t)requested_fan * FAN_PWM_PERIOD_MS) / 1000u);
}

/* ================= MAIN ================= */

void main(void)
{
    uint16_t iron_setpoint;
    uint16_t srt_temp;
    uint16_t oldsrt_temp;
    uint16_t last_iron_sample_ms;
    uint16_t last_setpoint_ms;
    uint16_t last_hot_air_ms;
    uint16_t last_pid_ms;
    uint16_t setpoint_display_start_ms;

    pins();
    UART_Init();
    ADC_Init();
    Timer0_1ms_Init();
    PWM_Init();
    I2C1_Init();
    display_init();

    display_backlight(true);
    display_update(0u, 0u, 0u);

    // Start all power outputs safely OFF.
    LATAbits.LATA5 = 0u;
    LATBbits.LATB5 = 0u;
    LATBbits.LATB6 = 0u;
    PWM_SetDuty(0u);

    iron_setpoint = iron_set_temp;
    srt_temp = (uint16_t)(((uint32_t)iron_setpoint * 33u) / 52u);
    oldsrt_temp = srt_temp;

    // Run the first hot-air safety check immediately after initialization.
    HotAir_Control_100ms();

    last_iron_sample_ms = millis_now();
    last_setpoint_ms = last_iron_sample_ms;
    last_hot_air_ms = last_iron_sample_ms;
    last_pid_ms = last_iron_sample_ms;
    setpoint_display_start_ms = last_iron_sample_ms;

    while (1)
    {
        uint16_t now_ms = millis_now();

        // Sample the iron thermocouple once after each elapsed millisecond.
        // If foreground work was delayed, take one fresh sample rather than
        // rapidly replaying missed samples and corrupting the moving average.
        if ((uint16_t)(now_ms - last_iron_sample_ms) >= 1u)
        {
            uint16_t new_sample;

            last_iron_sample_ms = now_ms;
            new_sample = ADC_Read(ADC_CH_IRON_TEMP);
            iron_sensor_valid =
                (new_sample > 4u) && (new_sample < 1019u);

            if (!iron_sensor_valid)
            {
                // Discard the old filter history on a sensor fault. On the
                // first valid sample after recovery, prime the whole window
                // with that sample so the PID cannot see a false near-zero
                // average and command maximum heater power.
                iron_filter_initialized = 0u;
                iron_temp_sum = 0u;
                ADC_Read_i = 0u;
            }
            else if (!iron_filter_initialized)
            {
                uint8_t i;
                iron_temp_sum = (uint16_t)(new_sample * AVG_SAMPLES);
                for (i = 0u; i < AVG_SAMPLES; i++)
                    avr_t[i] = new_sample;
                ADC_Read_i = 0u;
                iron_filter_initialized = 1u;
            }
            else
            {
                iron_temp_sum -= avr_t[ADC_Read_i];
                avr_t[ADC_Read_i] = new_sample;
                iron_temp_sum += new_sample;

                ADC_Read_i++;
                if (ADC_Read_i >= AVG_SAMPLES)
                    ADC_Read_i = 0u;
            }
        }

        // Poll the iron setpoint potentiometer at 100 Hz.
        if ((uint16_t)(now_ms - last_setpoint_ms) >= SETPOINT_SAMPLE_MS)
        {
            last_setpoint_ms = now_ms;
            iron_setpoint = iron_set_temp;
            srt_temp = (uint16_t)(((uint32_t)iron_setpoint * 33u) / 52u);
        }

        // Independent hot-air thermostat update.
        if ((uint16_t)(now_ms - last_hot_air_ms) >= HOT_AIR_UPDATE_MS)
        {
            last_hot_air_ms = now_ms;
            HotAir_Control_100ms();
        }

        // Iron PID update. Invalid thermocouple input immediately disables
        // the MOSFET output and clears the integral term.
        if ((uint16_t)(now_ms - last_pid_ms) >= PID_PERIOD_MS)
        {
            uint16_t temp_avg;
            uint16_t temp_avg_c;
            uint8_t fan_percent;
            uint16_t air_display_temp;
            uint16_t iron_display_temp;

            last_pid_ms = now_ms;
            temp_avg = (uint16_t)(iron_temp_sum / AVG_SAMPLES);

            if (iron_sensor_valid &&
                (temp_avg > 4u) && (temp_avg < 1019u))
            {
                tempSit(temp_avg, iron_setpoint);
            }
            else
            {
                PWM_SetDuty(0u);
                i_PID = 0;
            }

            temp_avg_c = adc_to_temperature_c(temp_avg);
            fan_percent = (uint8_t)((fan_duty_permille + 5u) / 10u);
            air_display_temp = hot_air_sensor_valid
                             ? adc_to_temperature_c(hot_air_temp_adc)
                             : 0u;
            iron_display_temp = SW_Dp ? srt_temp : temp_avg_c;

            display_update(iron_display_temp,
                           air_display_temp,
                           fan_percent);
        }

        // Show the iron setpoint for three seconds after a meaningful change.
        if ((srt_temp > (uint16_t)(oldsrt_temp + 10u)) ||
            (oldsrt_temp > (uint16_t)(srt_temp + 10u)))
        {
            oldsrt_temp = srt_temp;
            SW_Dp = 1u;
            setpoint_display_start_ms = now_ms;
        }

        if (SW_Dp &&
            ((uint16_t)(now_ms - setpoint_display_start_ms) >= SET_DISPLAY_MS))
        {
            SW_Dp = 0u;
        }
    }
}
