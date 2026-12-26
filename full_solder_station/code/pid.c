#include "pid.h"

int16_t i_PID = 0;

void tempSit(uint16_t tempNa, uint16_t setpoint)
{
    int16_t err = (int16_t)setpoint - (int16_t)tempNa;
    int16_t p = (int16_t)(err * KP);
    int16_t iterm_now = (int16_t)((i_PID * KI) / S);
    int16_t duty_check = (int16_t)(iterm_now + p);

    // Conditional integration prevents windup at either output limit.
    if (!((duty_check >= 1000 && err > 0) ||
          (duty_check <= 0 && err < 0)))
    {
        i_PID = (int16_t)(i_PID + err);

        if (i_PID > (1000 * S / KI))
            i_PID = (1000 * S / KI);
        if (i_PID < 0)
            i_PID = 0;
    }

    {
        int16_t iterm = (int16_t)((i_PID * KI) / S);
        int16_t duty = (int16_t)(iterm + p);

        if (duty > 1000)
            duty = 1000;
        if (duty < 0)
            duty = 0;

        PWM_SetDuty((uint16_t)duty);
    }
}
