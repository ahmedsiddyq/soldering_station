// PIC16F15243-I/SS (20-pin) pin map from the current schematic.
//
// Pin 2  RA5 = heater_coil_en  (digital output)
// Pin 3  RA4 = coil_temp_set   (analog input, AN4)
// Pin 4  RA3 = MCLR/VPP        (ICSP/VPP; do not use as GPIO)
// Pin 5  RC5 = fan_set         (analog input, ANC5)
// Pin 6  RC4 = coil_temp       (analog input, ANC4)
// Pin 7  RC3 = hall_sensor     (digital input)
// Pin 8  RC6 = TEMP            (digital input; no ADC channel on RC6)
// Pin 9  RC7 = not connected
// Pin 10 RB7 = iron_temp       (analog input, AN15)
// Pin 11 RB6 = fan_gate        (digital output)
// Pin 12 RB5 = heater_gate     (PWM3 output)
// Pin 13 RB4 = I2C1 SCL
// Pin 14 RC2 = I2C1 SDA
// Pin 15 RC1 = temp_set        (digital input)
// Pin 16 RC0 = UART1 TX
// Pin 17 RA2 = UART1 RX
// Pin 18 RA1 = iron_temp_set (analog input, AN1; shared with ICSPCLK)
// Pin 19 RA0 = ICSPDAT
// Pin 1  VDD; Pin 20 VSS

#define I2C1_SCL_TRIS   TRISBbits.TRISB4
#define I2C1_SDA_TRIS   TRISCbits.TRISC2
#define I2C1_SCL_ANSEL  ANSELBbits.ANSB4
#define I2C1_SDA_ANSEL  ANSELCbits.ANSC2

#define TEMP_SET_INPUT  PORTCbits.RC1
#define TEMP_INPUT      PORTCbits.RC6
#define HALL_SENSOR_INPUT PORTCbits.RC3

void pins(void)
{
    // Start all power-control outputs in their safe OFF state.
    LATAbits.LATA5 = 0;     // heater_coil_en
    LATBbits.LATB5 = 0;     // heater_gate / PWM3
    LATBbits.LATB6 = 0;     // fan_gate

    // GPIO directions
    TRISAbits.TRISA5 = 0;   // heater_coil_en
    TRISAbits.TRISA4 = 1;   // coil_temp_set (analog input)
    TRISAbits.TRISA1 = 1;   // iron_temp_set (analog input, AN1; ICSPCLK shared)
    TRISCbits.TRISC5 = 1;   // fan_set (analog input)
    TRISCbits.TRISC4 = 1;   // coil_temp (analog input)
    TRISCbits.TRISC3 = 1;   // hall_sensor
    TRISCbits.TRISC6 = 1;   // TEMP digital input
    TRISCbits.TRISC7 = 1;   // unused
    TRISBbits.TRISB7 = 1;   // iron_temp (analog input, AN15)
    TRISBbits.TRISB6 = 0;   // fan_gate
    TRISBbits.TRISB5 = 0;   // heater_gate / PWM3
    I2C1_SCL_TRIS = 1;      // I2C peripheral controls the line
    I2C1_SDA_TRIS = 1;      // I2C peripheral controls the line
    TRISCbits.TRISC1 = 1;   // temp_set
    TRISCbits.TRISC0 = 0;   // UART TX
    TRISAbits.TRISA2 = 1;   // UART RX

    // Analog inputs: RA1, RA4, RB7, RC4 and RC5.
    ANSELAbits.ANSA1 = 1;   // iron_temp_set / AN1 (shared with ICSPCLK)
    ANSELAbits.ANSA4 = 1;   // coil_temp_set / AN4
    ANSELBbits.ANSB7 = 1;   // iron_temp / AN15
    ANSELCbits.ANSC4 = 1;   // coil_temp / ANC4
    ANSELCbits.ANSC5 = 1;   // fan_set / ANC5

    // All digital pins must have their analog buffers disabled.
    ANSELAbits.ANSA5 = 0;   // heater_coil_en
    ANSELAbits.ANSA2 = 0;   // UART RX
    ANSELBbits.ANSB4 = 0;   // I2C SCL
    ANSELBbits.ANSB5 = 0;   // heater PWM output
    ANSELBbits.ANSB6 = 0;   // fan_gate
    ANSELCbits.ANSC0 = 0;   // UART TX
    ANSELCbits.ANSC1 = 0;   // temp_set
    ANSELCbits.ANSC2 = 0;   // I2C SDA
    ANSELCbits.ANSC3 = 0;   // hall_sensor
    ANSELCbits.ANSC6 = 0;   // TEMP digital input
    ANSELCbits.ANSC7 = 0;   // unused

    // PPS is configured once. PPS1WAY is enabled in configuration bits.
    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 0;

    // UART1: TX1 -> RC0, RX1 <- RA2.
    RC0PPS = 0x05;          // TX1 output function
    RXPPS = 0x02;           // RA2 input selection

    // Heater PWM: PWM3 -> RB5.
    RB5PPS = 0x03;          // PWM3 output function

    // I2C1: SCL -> RB4, SDA -> RC2.
    // PPS input selection: (port index << 3) | pin index; A=0, B=1, C=2.
    SSP1CLKPPS = 0x0C;      // RB4 -> SCL1 input
    SSP1DATPPS = 0x12;      // RC2 -> SDA1 input

    // I2C peripheral output functions must be assigned to the same pins.
    RB4PPS = 0x07;          // SCL1 output -> RB4
    RC2PPS = 0x08;          // SDA1 output -> RC2

    PPSLOCK = 0x55;
    PPSLOCK = 0xAA;
    PPSLOCKbits.PPSLOCKED = 1;
}
