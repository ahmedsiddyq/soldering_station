
#ifndef PID_H
#define PID_H
#include <xc.h>
#include <stdint.h>
#include "adc.h"
#include "pwm.h"
int32_t i_PID = 0;
#define S  20
#define KI 1
#define KP 5

void tempSit(uint16_t tempNa);
#endif