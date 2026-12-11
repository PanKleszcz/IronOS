/*
 * TipResistance.cpp
 *
 * Calculates the tip resistance from the input voltage and the shunt current.
 * The ADC is not synchronized to the PWM, so some current samples are taken when the output is off.
 */
#include "TipResistance.h"
#include "BSP.h"
#include "Settings.h"
#include "Setup.h"
#include "cmsis_os.h"
#include "configuration.h"
#include "n32l40x.h"

#define SHUNT_MV_PER_A  156 // Calibrated with a 2.7 ohm tip. Nominal is 110 (10mOhm shunt, gain of 11).
#define SAMPLE_COUNT    128
#define MIN_ON_SAMPLES  8
#define MIN_CURRENT     100  // ADC counts, about 0.5A
#define MIN_PWM         26   // About 20% of the TIM1 period
#define COLD_PWM        38   // About 30% of the TIM1 period
#define MIN_VOLTAGE_X10 50   // Do not measure below 5V
#define MIN_MILLIOHM    1000 // Accepted range
#define MAX_MILLIOHM    8000

static uint16_t          samples[SAMPLE_COUNT];
static uint32_t          voltageSum;
static volatile uint16_t sampleCount  = 0;
static volatile bool     coldActive   = false;
static volatile uint16_t resistance   = 0;
volatile uint16_t        coldMilliOhm = 0; // For debugging
volatile uint16_t        hotMilliOhm  = 0;

static void resetSamples() {
  voltageSum  = 0;
  sampleCount = 0;
}

static void addSamples() {
  uint16_t count = sampleCount;
  for (uint8_t i = 0; i < ADC_SAMPLES && count < SAMPLE_COUNT; i += ADC_CHANNELS) {
    samples[count++] = ADCReadings[i + ADC_CURR_INDEX];
    voltageSum += ADCReadings[i + ADC_VBUS_INDEX];
  }
  sampleCount = count;
}

// Uses the full sample buffer. Returns 0 if the result is not valid.
static uint16_t calculateMilliOhm() {
  uint16_t peak = 0;
  for (uint16_t s : samples) {
    peak = s > peak ? s : peak;
  }
  if (peak < MIN_CURRENT) {
    return 0;
  }

  // Keep the samples taken when the output was on, sorted
  const uint16_t limit = peak - peak / 4;
  uint8_t        count = 0;
  for (uint8_t i = 0; i < SAMPLE_COUNT; i++) {
    const uint16_t s = samples[i];
    if (s < limit) {
      continue;
    }
    uint8_t pos = count++;
    while (pos > 0 && samples[pos - 1] > s) {
      samples[pos] = samples[pos - 1];
      pos--;
    }
    samples[pos] = s;
  }
  if (count < MIN_ON_SAMPLES) {
    return 0;
  }

  const uint32_t currentMilliAmp = (uint32_t)samples[count / 2] * ADC_VDD_MV / 4096 * 1000 / SHUNT_MV_PER_A;
  // Same scale as in getInputVoltageX10
  const uint32_t voltageMilliVolt = (voltageSum / SAMPLE_COUNT) * 8 * 600 / getSettingValue(SettingsOptions::VoltageDiv);
  const uint32_t result           = voltageMilliVolt * 1000 / currentMilliAmp;
  return (result < MIN_MILLIOHM || result > MAX_MILLIOHM) ? 0 : result;
}

uint16_t getTipResistanceMilliOhm() { return resistance; }

bool tipResistanceMeasureCold() {
  if (isTipDisconnected() || getInputVoltageX10(getSettingValue(SettingsOptions::VoltageDiv), 0) < MIN_VOLTAGE_X10) {
    return false;
  }
  // Start early in the TIM4 cycle. The TIM4 interrupt turns the output off at the end of the cycle.
  uint8_t wait = 0;
  while (TIM4->CNT < 5 || TIM4->CNT > 100) {
    if (++wait > 60) {
      return false;
    }
    vTaskDelay(1);
  }

  coldActive = true;
  resetSamples();
  TIM1->CCDAT1 = COLD_PWM;
  vTaskDelay(2); // Let the ADC buffer fill
  while (sampleCount < SAMPLE_COUNT) {
    vTaskDelay(1); // One ADC buffer takes about 0.4ms
    addSamples();
  }
  TIM1->CCDAT1 = 0;

  coldMilliOhm = calculateMilliOhm();
  resistance   = coldMilliOhm;
  resetSamples();
  coldActive = false;
  return true;
}

void tipResistanceSampleFromISR(uint16_t pulse) {
  if (!coldActive && pulse >= MIN_PWM) {
    addSamples();
  }
}

void tipResistanceUpdate() {
  if (coldActive) {
    return;
  }
  if (isTipDisconnected()) {
    resistance = 0;
    taskENTER_CRITICAL();
    resetSamples();
    taskEXIT_CRITICAL();
    return;
  }
  if (sampleCount < SAMPLE_COUNT) {
    return;
  }
  // The interrupt does not write to a full buffer
  const uint16_t result = calculateMilliOhm();
  if (result) {
    hotMilliOhm = result;
    resistance  = resistance ? (3 * (uint32_t)resistance + result) / 4 : result;
  }
  taskENTER_CRITICAL();
  resetSamples();
  taskEXIT_CRITICAL();
}
