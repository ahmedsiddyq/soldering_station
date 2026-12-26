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
#define FAN_MIN_RUN_PERMILLE   300u   // 30% minimum while heating/cooling
#define FAN_START_KICK_MS      500u
#define FAN_ENABLE_THRESHOLD    50u

/* ================= GLOBAL VARIABLES ================= */

static uint16_t avr_t[AVG_SAMPLES];
static uint16_t iron_temp_sum;

uint16_t tick_1s = 0;
uint16_t tick_pid = 0;

uint8_t pid_en = 0;
uint8_t SW_Dp = 0;

uint16_t temp_avg = 0;
uint8_t ADC_Read_i = 0;

// Shared with the 1 ms ISR.
volatile uint8_t fan_pwm_duty_steps = 0; // 0..10
volatile uint8_t fan_kick_100ms = 0;

// Hot-air state.
static uint16_t hot_air_temp_adc = 0;
static uint16_t fan_duty_permille = 0;
static uint8_t hot_air_timer_ms = 0;
static uint8_t hot_air_heater_on = 0;
static uint8_t hot_air_sensor_valid = 0;

static uint16_t adc_to_temperature_c(uint16_t adc)
{
    // Maximum product is 1023 * 33 = 33759, so 16-bit arithmetic is enough.
    return (uint16_t)((adc * 33u) / 52u);
}

// Called every 100 ms. Hot-air control is independent of the iron PID.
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
    set_c = (uint16_t)(((set_adc * 7u) / 9u) + 200u);
    requested_fan = (uint16_t)(((uint32_t)fan_adc * 1000u) / 1023u);

    // Rail readings indicate an open/shorted sensor or failed amplifier.
    sensor_ok = (hot_air_temp_adc > 4u) && (hot_air_temp_adc < 1019u);
    hot_air_sensor_valid = sensor_ok;

    if (!sensor_ok || fan_adc < FAN_ENABLE_THRESHOLD)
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

    // Never energize the triac when the temperature sensor is invalid.
    LATAbits.LATA5 = (sensor_ok && hot_air_heater_on) ? 1u : 0u;

    // Maintain airflow while heating and during cooldown below 60 C.
    if (hot_air_heater_on || (sensor_ok && temp_c > HOT_AIR_COOLDOWN_C))
    {
        if (requested_fan < FAN_MIN_RUN_PERMILLE)
            requested_fan = FAN_MIN_RUN_PERMILLE;
    }

    if (requested_fan > 1000u)
        requested_fan = 1000u;

    // Cancel a pending start kick if the fan is commanded off.
    if (requested_fan == 0u)
    {
        fan_kick_100ms = 0u;
    }
    else if (fan_duty_permille == 0u)
    {
        fan_kick_100ms = (uint8_t)(FAN_START_KICK_MS / HOT_AIR_UPDATE_MS);
    }

    fan_duty_permille = requested_fan;

    // Convert permille to the 10 available PWM steps (0..10).
    fan_pwm_duty_steps =
        (uint8_t)((requested_fan * FAN_PWM_PERIOD_MS) / 1000u);
}

/* ================= MAIN ================= */

void main(void)
{
    uint16_t iron_setpoint;
    uint16_t srt_temp;
    uint16_t oldsrt_temp;
    int16_t dtt = 0;
    uint8_t setpoint_timer_ms = 0u;

    pins();
    UART_Init();
    ADC_Init();
    Timer0_1ms_Init();
    PWM_Init();
    I2C1_Init();
    display_init();

    display_backlight(true);
    display_update(0u, 0u, 0u);

    // Start with both hot-air power outputs disabled.
    LATAbits.LATA5 = 0u;
    LATBbits.LATB6 = 0u;

    // Sample the iron setpoint once at startup, then every 10 ms.
    iron_setpoint = iron_set_temp;
    srt_temp = (uint16_t)((iron_setpoint * 33u) / 52u);
    oldsrt_temp = srt_temp;

    while (1)
    {
        /* ---------- Iron PID and display update ---------- */

        if (pid_en)
        {
            temp_avg = (uint16_t)(iron_temp_sum / AVG_SAMPLES);

            // Use the cached setpoint instead of performing another ADC read.
            tempSit(temp_avg, iron_setpoint);
            pid_en = 0u;

            {
                uint16_t temp_avg_c =
                    (uint16_t)((temp_avg * 33u) / 52u);
                uint8_t fan_percent =
                    (uint8_t)((fan_duty_permille + 5u) / 10u);
                uint16_t air_display_temp =
                    hot_air_sensor_valid
                    ? adc_to_temperature_c(hot_air_temp_adc)
                    : 0u;
                uint16_t iron_display_temp =
                    SW_Dp ? srt_temp : temp_avg_c;

                display_update(iron_display_temp,
                               air_display_temp,
                               fan_percent);
                display_iron_temp(iron_display_temp, (SW_Dp != 0u));
            }
        }

        /* ---------- 1 ms scheduled tasks ---------- */

        if (tick_1ms)
        {
            tick_1ms = 0u;

            // Hot-air thermostat update; PWM edges remain in the ISR.
            hot_air_timer_ms++;
            if (hot_air_timer_ms >= HOT_AIR_UPDATE_MS)
            {
                hot_air_timer_ms = 0u;
                HotAir_Control_100ms();
            }

            // Update the setpoint at 100 Hz; a potentiometer needs no faster polling.
            setpoint_timer_ms++;
            if (setpoint_timer_ms >= SETPOINT_SAMPLE_MS)
            {
                setpoint_timer_ms = 0u;
                iron_setpoint = iron_set_temp;
                srt_temp = (uint16_t)((iron_setpoint * 33u) / 52u);
            }

            // Running-sum moving average: O(1) per sample instead of summing 50
            // samples on every PID cycle. Initial zero-filled history is preserved.
            {
                uint16_t new_sample = ADC_Read(ADC_CH_IRON_TEMP);

                iron_temp_sum -= avr_t[ADC_Read_i];
                avr_t[ADC_Read_i] = new_sample;
                iron_temp_sum += new_sample;
            }

            ADC_Read_i++;
            if (ADC_Read_i >= AVG_SAMPLES)
                ADC_Read_i = 0u;

            tick_pid++;
            if (tick_pid >= PID_PERIOD_MS)
            {
                tick_pid = 0u;
                pid_en = 1u;
            }

            if (SW_Dp)
            {
                tick_1s++;
                if (tick_1s >= SET_DISPLAY_MS)
                {
                    tick_1s = 0u;
                    SW_Dp = 0u;
                }
            }

            dtt = (int16_t)srt_temp - (int16_t)oldsrt_temp;
            if (dtt < 0)
                dtt = (int16_t)-dtt;

            if (dtt > 10)
            {
                oldsrt_temp = srt_temp;
                SW_Dp = 1u;
                tick_1s = 0u;
            }
        }
    }
}
