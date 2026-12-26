// adc.h
#ifndef ADC_H
#define ADC_H

#include <xc.h>
#include <stdint.h>

// PIC16F15243 ADC channel selection values (ADCON0.CHS).
#define ADC_CH_IRON_TEMP       15u  // RB7 = AN15
#define ADC_CH_IRON_TEMP_SET    1u  // RA1 = AN1 (shared with ICSPCLK)
#define ADC_CH_COIL_TEMP       20u  // RC4 = ANC4
#define ADC_CH_TEMP            ADC_CH_COIL_TEMP
#define ADC_CH_COIL_TEMP_SET    4u  // RA4 = ANA4
#define ADC_CH_TEMP_SET        ADC_CH_COIL_TEMP_SET
#define ADC_CH_FAN_SET         21u  // RC5 = ANC5

#define temp       ADC_Read(ADC_CH_TEMP)
#define fan_set    ADC_Read(ADC_CH_FAN_SET)
#define coil_temp  ADC_Read(ADC_CH_COIL_TEMP)
#define set_temp       (((ADC_Read(ADC_CH_TEMP_SET) * 7u) / 9u) + 200u) // Hot-air setpoint
#define iron_set_temp  (((ADC_Read(ADC_CH_IRON_TEMP_SET) * 7u) / 9u) + 200u) // Iron setpoint

void ADC_Init(void);
uint16_t ADC_Read(uint8_t channel);

#endif
