#pragma once
#include "configuration.h"
#ifdef __cplusplus
extern "C" {
#endif

#define ADC_CHANNELS 3
#define ADC_FILTER_LEN 8
#define TIP_FILTER_LEN 2 // Short, the PID uses this reading. The UI has its own filter.
// Order of the regular ADC channels in ADCReadings
#define ADC_CURR_INDEX        0
#define ADC_HANDLE_TEMP_INDEX 1
#define ADC_VBUS_INDEX        2
#define ADC_OVERSAMPLING 8
#define ADC_SAMPLES    (ADC_CHANNELS*ADC_OVERSAMPLING)
extern uint16_t ADCReadings[ADC_SAMPLES]; // Regular ADC channels, filled by DMA

void hwInit(void);
void i2cInit(void);
void adcPauseRegular(void);
void adcResumeRegular(void);
void dmaLock(void);
void dmaUnlock(void);
uint16_t getADCVin(uint8_t sample);
uint16_t getADCHandleTemp(uint8_t sample);

#ifdef __cplusplus
}
#endif
