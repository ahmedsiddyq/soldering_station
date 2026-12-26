// timer_1ms.c
#include "timer_1ms.h"

// Fosc/4 = 8MHz, /8 prescale = 1MHz (1us) tick.
// 1000 ticks per nominal 1ms interrupt: 65536 - 1000 = 0xFC18.
#define TMR0_RELOAD_H 0xFC
#define TMR0_RELOAD_L 0x18

// Shared with main.c. The 16-bit millisecond counter is read atomically.
extern volatile uint16_t system_ms;

// 100 Hz software PWM for the 2-wire fan.
extern volatile uint8_t fan_pwm_duty_steps; // 0..10
extern volatile uint8_t fan_kick_100ms;     // full-speed startup kick

void Timer0_1ms_Init(void)
{
    T0CON1 = 0x43;          // Fosc/4, synchronized, prescaler 1:8
    TMR0H = TMR0_RELOAD_H;  // Write high byte before low byte
    TMR0L = TMR0_RELOAD_L;

    PIR0bits.TMR0IF = 0u;
    PIE0bits.TMR0IE = 1u;
    T0CON0 = 0x90;          // 16-bit mode, Timer0 enabled

    INTCONbits.PEIE = 1u;
    INTCONbits.GIE = 1u;
}

void __interrupt() ISR(void)
{
    static uint8_t fan_phase = 0u;
    static uint8_t fan_ms_divider = 0u;

    if (PIR0bits.TMR0IF)
    {
        PIR0bits.TMR0IF = 0u;
        TMR0H = TMR0_RELOAD_H;
        TMR0L = TMR0_RELOAD_L;

        system_ms++;

        // 10 ms period = 100 Hz. PWM edges are generated in the ISR
        // to keep fan timing independent of foreground LCD/ADC work.
        fan_phase++;
        if (fan_phase >= 10u)
            fan_phase = 0u;

        fan_ms_divider++;
        if (fan_ms_divider >= 100u)
        {
            fan_ms_divider = 0u;
            if (fan_kick_100ms != 0u)
                fan_kick_100ms--;
        }

        if (fan_kick_100ms != 0u)
            LATBbits.LATB6 = 1u;
        else
            LATBbits.LATB6 = (fan_phase < fan_pwm_duty_steps) ? 1u : 0u;
    }
}
