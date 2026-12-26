 #include "i2c1.h"

// Pin direction and PPS routing are configured in pins() in pin_deffiine.h:
// SCL1 -> RB4, SDA1 -> RC2 on the PIC16F15243-I/SS.


static void I2C1_WaitIdle(void)
{
    // Bus is busy while any of the auto-clearing sequence bits are set,
    // or while the module is actively shifting a byte out (R_nW=1
    // during master transmit).
    while ((SSP1CON2 & 0x1Fu) || SSP1STATbits.R_nW) {
        ;
    }
}

static void I2C1_Start(void)
{
    I2C1_WaitIdle();
    SSP1CON2bits.SEN = 1;   // generate Start condition (self-clears)
    while (SSP1CON2bits.SEN) { ; }
}

static void I2C1_Stop(void)
{
    I2C1_WaitIdle();
    SSP1CON2bits.PEN = 1;   // generate Stop condition (self-clears)
    while (SSP1CON2bits.PEN) { ; }
}

// Send one byte, return true if the slave ACKed it.
static bool I2C1_PutByte(uint8_t b)
{
    I2C1_WaitIdle();
    SSP1BUF = b;
    I2C1_WaitIdle();                 // wait for the 9 clocks (8 data + ACK) to finish
    return (SSP1CON2bits.ACKSTAT == 0);  // ACKSTAT: 0 = ACK, 1 = NACK
}

void I2C1_Init(void)
{
    // Pin setup and PPS routing are handled in pins(): SCL1 -> RB4,
    // SDA1 -> RC2. Fit external pull-ups (typically 2.2k-4.7k to VDD)
    // on both I2C lines.

    // --- MSSP1 module: I2C Master mode ---
    SSP1CON1 = 0x00;
    SSP1CON1bits.SSPM  = 0b1000;   // I2C Master mode, clock = Fosc/(4*(SSP1ADD+1))
    SSP1STATbits.SMP   = 1;        // slew rate control disabled (100 kHz Standard mode)
    SSP1STATbits.CKE   = 0;        // standard I2C input levels (not SMBus)

    // Baud rate generator: SSP1ADD = (Fosc / (4 * I2C1_CLOCK_HZ)) - 1
    SSP1ADD = (uint8_t)(((_XTAL_FREQ / 4UL) / I2C1_CLOCK_HZ) - 1UL);

    SSP1CON1bits.SSPEN = 1;        // enable MSSP1, pins now under module control
}

bool I2C1_WriteByte(uint8_t addr7, uint8_t data)
{
    I2C1_Start();
    bool ok = I2C1_PutByte((uint8_t)((addr7 << 1) | 0u));
    if (ok)
        ok = I2C1_PutByte(data);
    I2C1_Stop();
    return ok;
}
