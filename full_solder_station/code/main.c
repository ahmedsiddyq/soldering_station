#include <stdint.h>
#include "header.h"

#define _XTAL_FREQ 32000000UL

#define AVG_SAMPLES       50
#define PID_PERIOD_MS     200
#define SET_DISPLAY_MS    3000

// Hot-air control settings.
#define HOT_AIR_UPDATE_MS       100u
#define HOT_AIR_HYSTERESIS_C      3u
#define HOT_AIR_COOLDOWN_C       60u
#define FAN_PWM_PERIOD_MS       10u   // 100 Hz software PWM on the 2-wire fan supply
#define FAN_MIN_RUN_PERMILLE   300u   // 30% minimum while heating/cooling
#define FAN_START_KICK_MS      500u   // full-power start pulse for reliable fan startup
#define FAN_ENABLE_THRESHOLD    50u   // pot must be above ~5% before heater can run


/* ================= GLOBAL VARIABLES ================= */

uint16_t avr_t[AVG_SAMPLES] = {0};

uint16_t tick_1s = 0;
uint16_t tick_pid = 0;

uint8_t pid_en = 0;
uint8_t SW_Dp = 0;

uint16_t temp_avg = 0;
uint8_t ADC_Read_i = 0;

// Hot-air state. Heater output RA5 is active-high; fan MOSFET gate is RB6.
static uint16_t hot_air_temp_adc = 0;
static uint16_t hot_air_set_adc = 0;
static uint16_t fan_request_adc = 0;
static uint16_t fan_duty_permille = 0;
static uint16_t fan_kick_ms = 0;
static uint8_t hot_air_timer_ms = 0;
static uint8_t fan_pwm_phase = 0;
static uint8_t hot_air_heater_on = 0;
static uint8_t hot_air_sensor_valid = 0;

static uint16_t adc_to_temperature_c(uint16_t adc)
{
    return (uint16_t)(((uint32_t)adc * 33u) / 52u);
}

// Call every 1 ms. This is a 100 Hz low-frequency PWM for a 2-wire fan.
// RB6 must drive an external MOSFET stage, never the fan directly.
static void Fan_PWM_1ms(void)
{
    uint8_t duty_steps;

    fan_pwm_phase++;
    if (fan_pwm_phase >= FAN_PWM_PERIOD_MS)
        fan_pwm_phase = 0;

    if (fan_kick_ms != 0u)
    {
        fan_kick_ms--;
        LATBbits.LATB6 = 1;
        return;
    }

    duty_steps = (uint8_t)((fan_duty_permille * FAN_PWM_PERIOD_MS) / 1000u);
    LATBbits.LATB6 = (fan_pwm_phase < duty_steps) ? 1 : 0;
}

// Call every 100 ms. The hot-air heater uses thermostat hysteresis,
// independently of the soldering-iron PID.
static void HotAir_Control_100ms(void)
{
    uint16_t temp_c;
    uint16_t set_c;
    uint16_t requested_fan;
    uint8_t sensor_ok;

    hot_air_temp_adc = ADC_Read(ADC_CH_COIL_TEMP);
    hot_air_set_adc = ADC_Read(ADC_CH_COIL_TEMP_SET);
    fan_request_adc = ADC_Read(ADC_CH_FAN_SET);

    temp_c = adc_to_temperature_c(hot_air_temp_adc);
    set_c = (uint16_t)(((hot_air_set_adc * 7u) / 9u) + 200u);
    requested_fan = (uint16_t)(((uint32_t)fan_request_adc * 1000u) / 1023u);

    // Rail readings indicate an open/shorted sensor or failed amplifier.
    sensor_ok = (hot_air_temp_adc > 4u && hot_air_temp_adc < 1019u);
    hot_air_sensor_valid = sensor_ok;

    // A valid fan request is required before the heater can turn on.
    if (!sensor_ok || fan_request_adc < FAN_ENABLE_THRESHOLD)
    {
        hot_air_heater_on = 0;
    }
    else if (!hot_air_heater_on &&
             (temp_c + HOT_AIR_HYSTERESIS_C <= set_c))
    {
        hot_air_heater_on = 1;
    }
    else if (hot_air_heater_on &&
             (temp_c >= set_c + HOT_AIR_HYSTERESIS_C))
    {
        hot_air_heater_on = 0;
    }

    // Never energize the triac when the sensor is invalid.
    LATAbits.LATA5 = (sensor_ok && hot_air_heater_on) ? 1 : 0;

    // Keep airflow during heating and until the coil has cooled below 60 C.
    if (hot_air_heater_on || (sensor_ok && temp_c > HOT_AIR_COOLDOWN_C))
    {
        if (requested_fan < FAN_MIN_RUN_PERMILLE)
            requested_fan = FAN_MIN_RUN_PERMILLE;
    }

    if (requested_fan > 1000u)
        requested_fan = 1000u;

    if (requested_fan != 0u && fan_duty_permille == 0u)
        fan_kick_ms = FAN_START_KICK_MS;

    fan_duty_permille = requested_fan;
}


/* ================= MAIN ================= */

void main(void)
{
    /* ---------- Initialization ---------- */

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
    LATAbits.LATA5 = 0;
    LATBbits.LATB6 = 0;

    /* ---------- Variables ---------- */

    uint16_t srt_temp =
        (uint16_t)(((uint16_t)iron_set_temp * 33u) / 52u);

    uint16_t oldsrt_temp = srt_temp;

    int16_t dtt = 0;


    /* ================= MAIN LOOP ================= */

    while (1)
    {

        /* ==========================================
           Calculate set temperature
           ========================================== */

        srt_temp =
            (uint16_t)((iron_set_temp * 33u) / 52u);


        /* ==========================================
           PID / Temperature processing
           ========================================== */

        if (pid_en)
        {
            uint16_t sum = 0;


            /* ---------- Calculate 50-sample sum ---------- */

            for (uint8_t p = 0; p < AVG_SAMPLES; p++)
            {
                sum += avr_t[p];
            }


            /* ---------- Calculate average ---------- */

            temp_avg =
                (uint16_t)(sum / AVG_SAMPLES);


            /* ---------- Temperature control ---------- */

            tempSit(temp_avg);


            /* PID request handled */

            pid_en = 0;


            /* ---------- Convert ADC average to temperature ---------- */

            uint16_t temp_avg_c =
                (uint16_t)((temp_avg * 33u) / 52u);


            /* ---------- Display fan request and measured hot-air temperature ---------- */

            uint8_t fan_percent =
                (uint8_t)((fan_duty_permille + 5u) / 10u);
            uint16_t air_display_temp =
                hot_air_sensor_valid ? adc_to_temperature_c(hot_air_temp_adc) : 0u;

            /* ---------- Display ---------- */

            uint16_t iron_display_temp = SW_Dp ? srt_temp : temp_avg_c;

            // Air temperature is not connected in this schematic revision.
            // FAN displays the requested setting from the fan_set potentiometer.
            display_update(iron_display_temp, air_display_temp, fan_percent);
            display_iron_temp(iron_display_temp, (SW_Dp != 0u));
        }


        /* ==========================================
           1 ms timer event
           ========================================== */

        if (tick_1ms)
        {
            tick_1ms = 0;

            // 100 Hz fan supply PWM and 100 ms hot-air thermostat update.
            Fan_PWM_1ms();
            hot_air_timer_ms++;
            if (hot_air_timer_ms >= HOT_AIR_UPDATE_MS)
            {
                hot_air_timer_ms = 0;
                HotAir_Control_100ms();
            }

            /* ======================================
               Read ADC and store sample
               ====================================== */

            avr_t[ADC_Read_i] =
                ADC_Read(ADC_CH_IRON_TEMP);


            ADC_Read_i++;


            /* Circular buffer */

            if (ADC_Read_i >= AVG_SAMPLES)
            {
                ADC_Read_i = 0;
            }


            /* ======================================
               PID timing
               ====================================== */

            tick_pid++;


            if (tick_pid >= PID_PERIOD_MS)
            {
                tick_pid = 0;

                pid_en = 1;
            }


            /* ======================================
               Set-temperature display timer
               ====================================== */

            if (SW_Dp)
            {
                tick_1s++;


                if (tick_1s >= SET_DISPLAY_MS)
                {
                    tick_1s = 0;

                    SW_Dp = 0;
                }
            }


            /* ======================================
               Detect set-temperature change
               ====================================== */

            dtt =
                (int16_t)srt_temp -
                (int16_t)oldsrt_temp;


            /* Absolute value */

            if (dtt < 0)
            {
                dtt = -dtt;
            }


            /* ======================================
               Set temperature changed significantly
               ====================================== */

            if (dtt > 10)
            {
                oldsrt_temp = srt_temp;

                SW_Dp = 1;

                tick_1s = 0;
            }
        }
    }
}