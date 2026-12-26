#ifndef PID_H
#define PID_H

#include <xc.h>
#include <stdint.h>
#include "pwm.h"

extern int16_t i_PID;

#define S   20
#define KI  1
#define KP  5

void tempSit(uint16_t tempNa, uint16_t setpoint);

#endif
