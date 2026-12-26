#include "i2c1.h"

// PIC16F15243 MSSP1 completion flag is PIR1.SSP1IF.
// Every MSSP operation is bounded so a disconnected/stuck bus cannot
// lock the whole station in an infinite wait.
#define I2C1_TIMEOUT_LOOPS 20000u

static bool I2C1_WaitIdle(void)
{
    uint16_t timeout = I2C1_TIMEOUT_LOOPS;

    while ((((SSP1CON2 & 0x1Fu) != 0u) || SSP1STATbits.R_nW) &&
           (timeout != 0u))
    {
        timeout--;
    }

    return (((SSP1CON2 & 0x1Fu) == 0u) && !SSP1STATbits.R_nW);
}

static bool I2C1_WaitComplete(void)
{
    uint16_t timeout = I2C1_TIMEOUT_LOOPS;

    while (!PIR1bits.SSP1IF && (timeout != 0u))
        timeout--;

    if (!PIR1bits.SSP1IF)
        return false;

    PIR1bits.SSP1IF = 0u;
    return true;
}

static bool I2C1_Start(void)
{
    if (!I2C1_WaitIdle())
        return false;

    PIR1bits.SSP1IF = 0u;
    SSP1CON2bits.SEN = 1u;

    if (!I2C1_WaitComplete())
        return false;

    return !SSP1CON2bits.SEN;
}

static bool I2C1_Stop(void)
{
    if (!I2C1_WaitIdle())
        return false;

    PIR1bits.SSP1IF = 0u;
    SSP1CON2bits.PEN = 1u;

    if (!I2C1_WaitComplete())
        return false;

    return !SSP1CON2bits.PEN;
}

static bool I2C1_PutByte(uint8_t data)
{
    if (!I2C1_WaitIdle())
        return false;

    PIR1bits.SSP1IF = 0u;
    SSP1BUF = data;

    // SSP1IF is set by hardware after all eight data bits and the ACK/NACK
    // clock have completed. ACKSTAT is only valid after this event.
    if (!I2C1_WaitComplete())
        return false;

    return (SSP1CON2bits.ACKSTAT == 0u);
}

void I2C1_Init(void)
{
    // SCL1 -> RB4, SDA1 -> RC2; PPS is configured in pins().
    // External pull-ups (typically 2.2k-4.7k to VDD) are required.
    SSP1CON1 = 0u;
    SSP1CON2 = 0u;
    SSP1CON3 = 0u;

    SSP1STATbits.SMP = 1u;       // Standard-mode 100 kHz slew-rate setting
    SSP1STATbits.CKE = 0u;       // I2C levels, not SMBus

    SSP1ADD = (uint8_t)(((_XTAL_FREQ / 4UL) / I2C1_CLOCK_HZ) - 1UL);

    PIR1bits.SSP1IF = 0u;
    PIR1bits.BCL1IF = 0u;

    SSP1CON1bits.SSPM = 0b1000;  // I2C Master mode, clock = Fosc/(4*(ADD+1))
    SSP1CON1bits.SSPEN = 1u;
}

bool I2C1_WriteByte(uint8_t addr7, uint8_t data)
{
    bool ok;
    bool stop_ok;

    if (!I2C1_Start())
        return false;

    ok = I2C1_PutByte((uint8_t)((addr7 << 1) | 0u));

    if (ok)
        ok = I2C1_PutByte(data);

    // Always attempt STOP after a successful START, including NACK cases.
    stop_ok = I2C1_Stop();

    return (ok && stop_ok);
}
