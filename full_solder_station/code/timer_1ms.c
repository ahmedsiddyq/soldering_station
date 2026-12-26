// timer_1ms.c
#include "timer_1ms.h"

// Shared 1 ms scheduler flag: written by the ISR, cleared by main.
volatile uint8_t tick_1ms = 0u;

// Fosc/4 = 8MHz, /8 prescale = 1MHz (1us) tick. Need 1000 ticks for 1ms.
// Reload = 65536 - 1000 = 64536 = 0xFC18
#define TMR0_RELOAD_H 0xFC
#define TMR0_RELOAD_L 0x18

// 100 Hz software PWM for the 2-wire fan, timed directly from the 1 ms ISR.
extern volatile uint8_t fan_pwm_duty_steps; // 0..10 (10% increments)
extern volatile uint8_t fan_kick_100ms;      // full-speed startup kick

void Timer0_1ms_Init(void)
{
    T0CON1 = 0x43;          // T0CS=Fosc/4, synchronized, prescale 1:8
    TMR0H  = TMR0_RELOAD_H; // must write H before L (hardware buffering)
    TMR0L  = TMR0_RELOAD_L;

    PIR0bits.TMR0IF = 0;
    PIE0bits.TMR0IE = 1;
    T0CON0 = 0x90;          // 16-bit mode, TMR0 enabled

    INTCONbits.PEIE = 1;    // enable peripheral interrupts
    INTCONbits.GIE  = 1;    // enable global interrupts
}

void __interrupt() ISR(void)
{
    static uint8_t fan_phase = 0;
    static uint8_t fan_ms_divider = 0;

    if (PIR0bits.TMR0IF)
    {
        PIR0bits.TMR0IF = 0;
        TMR0H = TMR0_RELOAD_H;   // reload ? H before L, every time
        TMR0L = TMR0_RELOAD_L;
        tick_1ms = 1;

        // 10 ms period = 100 Hz. Hardware-timed here to avoid main-loop jitter.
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
            LATBbits.LATB6 = 1;
        else
            LATBbits.LATB6 = (fan_phase < fan_pwm_duty_steps) ? 1 : 0;

    }
    // if you enable more interrupt sources later (UART RX, ADC done, etc.),
    // add their flag checks here ? this device has only ONE ISR entry point,
    // so every interrupt source gets checked inside this same function.
}
