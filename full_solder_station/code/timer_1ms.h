// timer_1ms.h
#ifndef TIMER_1MS_H
#define TIMER_1MS_H

#include <xc.h>
#include <stdint.h>

extern volatile uint16_t system_ms;

void Timer0_1ms_Init(void);

#endif
