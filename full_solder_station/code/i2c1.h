
#ifndef I2C1_H
#define I2C1_H

#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

// I2C1 bus speed for the PCF8574-based 1602 LCD backpack.
// Standard-mode 100 kHz is used for broad compatibility.
#define I2C1_CLOCK_HZ   100000UL

// Must match the clock actually driving the MSSP1 baud rate generator
// (i.e. Fosc, not Fosc/4). Set this to your project's real Fosc, or
// better, make sure _XTAL_FREQ is already defined by your build (MCC /
// main.c) before this header is included.
#ifndef _XTAL_FREQ
#define _XTAL_FREQ 32000000UL   // default: 32 MHz HFINTOSC (typical for this family)
#endif

void  I2C1_Init(void);

// Write one byte to a 7-bit I2C slave address.
bool  I2C1_WriteByte(uint8_t addr7, uint8_t data);


#endif // I2C1_H
