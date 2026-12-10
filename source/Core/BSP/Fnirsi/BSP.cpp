// BSP mapping functions

#include "BSP.h"
#include "CH224K.hpp"
#include "FreeRTOS.h"
#include "Pins.h"
#include "Settings.h"
#include "Setup.h"
#include "TipResistance.h"
#include "TipThermoModel.h"
#include "history.hpp"
#include "n32l40x_gpio.h"
#include "n32l40x_wwdg.h"
#include "task.h"

volatile uint16_t PWMSafetyTimer = 0;
volatile uint8_t  pendingPWM     = 0;
volatile uint16_t buzzerCycles   = 0;
volatile bool     buzzerFadeOut  = false;

// Button backlight software PWM state, used by the TIM7 interrupt
volatile uint16_t buttonLedPins     = 0;
volatile uint16_t buttonLedPulseUs  = 0;
volatile bool     buttonLedBreathe  = false;
volatile uint16_t buttonLedCycle    = 0;
volatile bool     buttonLedPinsHigh = false;

// TIM2 cycle: 259 ticks of 193us, 20Hz. The ADC conversions fit in one tick.
// powerPWM must fit in uint8_t, see X10WattsToPWM.
const uint16_t        powerPWM         = 255;                                        // Ticks with the TIM1 output enabled
static const uint16_t holdoffTicks     = TIP_HOLDOFF_TICKS;                          // Ticks after the power pulse
static const uint16_t tempMeasureTicks = 1;                                          // Ticks for the measurement
uint16_t              totalPWM         = powerPWM + tempMeasureTicks + holdoffTicks; // TIM2 period

uint16_t ADCReadings[ADC_SAMPLES]; // Regular ADC channels, filled by DMA

static uint16_t sumChannel(uint8_t index) {
  uint32_t sum = 0;
  for (uint8_t i = index; i < ADC_SAMPLES; i += ADC_CHANNELS) {
    sum += ADCReadings[i];
  }
  return sum;
}

uint16_t getADCHandleTemp(uint8_t sample) {
  static history<uint16_t, ADC_FILTER_LEN> filter = {{0}, 0, 0};
  if (sample) {
    filter.update(sumChannel(ADC_HANDLE_TEMP_INDEX));
  }
  return filter.average();
}

int16_t getHandleTemperature(uint8_t sample) {
  // Sensor: 1.32V (13107 counts) at 25C, -4mV (-39.7 counts) per C.
  // In 0.1C: (13107 - ADC) * 10 / 39.7 + 250, about 3551 - ADC / 4.
  const int32_t result = 3551 - getADCHandleTemp(sample) / 4;
  return result > 0 ? result : 0;
}

uint16_t getADCVin(uint8_t sample) {
  static history<uint16_t, ADC_FILTER_LEN> filter = {{0}, 0, 0};
  if (sample) {
    // The PID and power tasks both sample
    const uint16_t value = sumChannel(ADC_VBUS_INDEX);
    taskENTER_CRITICAL();
    filter.update(value);
    taskEXIT_CRITICAL();
  }
  return filter.average();
}

uint16_t getInputVoltageX10(uint16_t divisor, uint8_t sample) {
  // 32768 counts is 3.3V at the ADC, 36.3V at the input (1:11 divider).
  // The x6 scale puts the calibration value at about 540.
  uint32_t res = getADCVin(sample);
  res *= 6;
  res /= divisor;
  return res;
}

// When sample is set, adds the injected ADC readings to the filter first
uint16_t getTipRawTemp(uint8_t sample) {
  static history<uint16_t, TIP_FILTER_LEN> filter = {{0}, 0, 0};
  if (sample) {
    uint16_t latestADC = 0;

    latestADC += ADC->JDAT1;
    latestADC += ADC->JDAT2;
    latestADC += ADC->JDAT3;
    latestADC += ADC->JDAT4;
    latestADC *= 2; // Scale 4 samples to the x8 oversampled range
    filter.update(latestADC);
  }
  return filter.average();
}

static void switchToFastPWM(void) {
  // 20Hz only, there is no slow PWM
  totalPWM     = powerPWM + tempMeasureTicks + holdoffTicks;
  TIM2->AR     = totalPWM - 1;
  TIM2->CCDAT1 = powerPWM + holdoffTicks - 1;
  TIM2->PSC    = 6177; // 5.18kHz, 193us per tick
}

void setTipPWM(const uint8_t pulse, const bool shouldUseFastModePWM) {
  PWMSafetyTimer = 20; // This is decremented in the handler for PWM so that the tip pwm is
                       // disabled if the PID task is not scheduled often enough.

  // Scale the pulse from 0..powerPWM to the TIM1 period. The remainder is carried to the next cycle.
  static uint32_t remainder = 0;
  const uint32_t  scaled    = pulse ? pulse * (TIM1->AR + 1) + remainder : 0;
  remainder                 = scaled % powerPWM;
  pendingPWM                = scaled / powerPWM;
  tipResistanceUpdate();
}

uint8_t getButtonA() { return GPIO_ReadInputDataBit(BUTTON_Port, BUTTON_DOWN_Pin) == Bit_RESET ? 1 : 0; }
uint8_t getButtonB() { return GPIO_ReadInputDataBit(BUTTON_Port, BUTTON_UP_Pin) == Bit_RESET ? 1 : 0; }
uint8_t getButtonOK() { return GPIO_ReadInputDataBit(BUTTON_Port, BUTTON_OK_Pin) == Bit_RESET ? 1 : 0; }

void BSPInit(void) { switchToFastPWM(); }

void resetWatchdog() { IWDG_ReloadKey(); }

void reboot() { NVIC_SystemReset(); }

void delay_ms(uint16_t count) {
  // TODO: provide better delay
  for (volatile uint32_t i = 0; i < count * 6000; i++) {
  }
}

uint8_t       lastTipResistance        = 0; // default to unknown
const uint8_t numTipResistanceReadings = 3;
uint32_t      tipResistanceReadings[3] = {0, 0, 0};
uint8_t       tipResistanceReadingSlot = 0;
bool          isTipDisconnected() {
  uint16_t tipDisconnectedThres = TipThermoModel::getTipMaxInC() - 50;
  uint32_t tipTemp              = TipThermoModel::getTipInC();
  return tipTemp > tipDisconnectedThres;
}

void setStatusLED(const enum StatusLED state) {
  // TODO: show the status on the LCD
}
void setBuzzer(bool on) {
  if (on && !getSettingValue(SettingsOptions::BuzzerEnabled)) {
    on = false;
  }
  // PA15 is on TIM2, which is in use. The TIM6 interrupt toggles the pin.
  // The interrupt ramps the sound down and stops TIM6 when no cycles are left.
  NVIC_DisableIRQ(TIM6_IRQn);
  const bool running = TIM6->CTRL1 & TIM_CTRL1_CNTEN;
  if (on) {
    buzzerCycles  = BUZZER_FREQ * BUZZER_MAX_MS / 1000;
    buzzerFadeOut = false;
  } else if (running) {
    buzzerFadeOut = true;
  }
  if (on && !running) {
    // Short low phase, then the interrupt starts the first pulse
    TIM6->CNT = 0;
    TIM6->AR  = 9;
    TIM_Enable(TIM6, ENABLE);
  }
  NVIC_EnableIRQ(TIM6_IRQn);
}

// Map the DisplayBrightness setting to a PWM pulse. 0 is off.
static uint32_t brightnessToPulse(uint8_t brightness, uint32_t period, uint32_t minPulse) {
  if (brightness == 0) {
    return 0;
  }
  // Square curve, the eye is more sensitive to changes at low brightness
  const uint32_t range = MAX_BRIGHTNESS - MIN_BRIGHTNESS;
  const uint32_t level = brightness <= MIN_BRIGHTNESS ? 0 : brightness >= MAX_BRIGHTNESS ? range : brightness - MIN_BRIGHTNESS;
  return minPulse + (period - minPulse) * level * level / (range * range);
}

void setBacklight(uint8_t brightness) { TIM1->CCDAT3 = brightnessToPulse(brightness, TIM1->AR + 1, MIN_BACKLIGHT_PWM); }

void setButtonBacklight(uint8_t brightness, bool standby) {
#ifndef SWD_ENABLE
  // No timer channel is available on PA13 and PA14, so the pins are toggled in the TIM7 interrupt
  NVIC_DisableIRQ(TIM7_IRQn);
  TIM_Enable(TIM7, DISABLE);
  TIM_ClrIntPendingBit(TIM7, TIM_INT_UPDATE);
  GPIO_ResetBits(LED_Port, LED1_Pin | LED2_Pin);

  const uint16_t pulse = brightnessToPulse(brightness, LED_PWM_PERIOD_US, LED_MIN_PULSE_US);
  buttonLedPins        = standby ? LED2_Pin : (LED1_Pin | LED2_Pin);
  buttonLedPulseUs     = pulse;
  buttonLedBreathe     = standby;
  buttonLedCycle       = 0;
  buttonLedPinsHigh    = false;

  if (pulse == 0) {
    // Stays off
  } else if (!standby && pulse >= LED_PWM_PERIOD_US) {
    GPIO_SetBits(LED_Port, buttonLedPins);
  } else {
    TIM7->CNT = 0;
    TIM7->AR  = 9;
    TIM_Enable(TIM7, ENABLE);
  }
  NVIC_EnableIRQ(TIM7_IRQn);
#else
  (void)brightness;
  (void)standby;
#endif
}

#ifdef TIP_RESISTANCE_SENSE_Pin
// We want to calculate lastTipResistance
// If tip is connected, and the tip is cold and the tip is not being heated
// We can use the GPIO to inject a small current into the tip and measure this
// The gpio is 100k -> diode -> tip -> gnd
// Source is 3.3V-0.5V
// Which is around 0.028mA this will induce:
// 6 ohm tip -> 3.24mV (Real world ~= 3320)
// 8 ohm tip -> 4.32mV (Real world ~= 4500)
// Which is definitely measureable
// Taking shortcuts here as we know we only really have to pick apart 6 and 8 ohm tips
// These are reported as 60 and 75 respectively
void performTipResistanceSampleReading() {
  // 0 = read then turn on pullup, 1 = read then turn off pullup, 2 = read again
  tipResistanceReadings[tipResistanceReadingSlot] = TipThermoModel::convertTipRawADCTouV(getTipRawTemp(1));

  HAL_GPIO_WritePin(TIP_RESISTANCE_SENSE_GPIO_Port, TIP_RESISTANCE_SENSE_Pin, (tipResistanceReadingSlot == 0) ? GPIO_PIN_SET : GPIO_PIN_RESET);

  tipResistanceReadingSlot++;
}
bool tipShorted = false;
void FinishMeasureTipResistance() {

  // Otherwise we now have the 4 samples;
  //  _^_ order, 2 delta's, combine these

  int32_t calculatedSkew = tipResistanceReadings[0] - tipResistanceReadings[2]; // If positive tip is cooling
  calculatedSkew /= 2;                                                          // divide by two to get offset per time constant

  int32_t reading = (((tipResistanceReadings[1] - tipResistanceReadings[0]) + calculatedSkew) // jump 1 - skew
                     +                                                                        // +
                     ((tipResistanceReadings[1] - tipResistanceReadings[2]) + calculatedSkew) // jump 2 - skew
                     )                                                                        //
                    / 2;                                                                      // Take average
  // // As we are only detecting two resistances; we can split the difference for now
  uint8_t newRes = 0;
  if (reading > 1200) {
    // return; // Change nothing as probably disconnected tip
    tipResistanceReadingSlot = lastTipResistance = 0;
    return;
  } else if (reading < 200) {
    tipShorted = true;
  } else if (reading < 520) {
    newRes = 40;
  } else if (reading < 800) {
    newRes = 62;
  } else {
    newRes = 80;
  }
  lastTipResistance = newRes;
}
volatile bool       tipMeasurementOccuring = true;
volatile TickType_t nextTipMeasurement     = 100;

void performTipMeasurementStep() {

  // Wait 200ms for settle time
  if (xTaskGetTickCount() < (nextTipMeasurement)) {
    return;
  }
  nextTipMeasurement = xTaskGetTickCount() + (TICKS_100MS * 5);
  if (tipResistanceReadingSlot < numTipResistanceReadings) {
    performTipResistanceSampleReading();
    return;
  }

  // We are sensing the resistance
  FinishMeasureTipResistance();

  tipMeasurementOccuring = false;
}
#endif
uint8_t preStartChecks() {
  // TODO: check 3V3 supply

  // Keep the heater off until the CH224K voltage is stable
  if (!CH224K::isSettled()) {
    return 0;
  }

#ifdef TIP_RESISTANCE_MEASURE_COLD
  // Only the PID thread measures, others can call this function too
  extern TaskHandle_t pidTaskNotification;
  static bool         measured = false;
  if (!measured && xTaskGetCurrentTaskHandle() == pidTaskNotification) {
    measured = tipResistanceMeasureCold();
  }
#endif

#ifdef TIP_RESISTANCE_SENSE_Pin
  performTipMeasurementStep();
  if (preStartChecksDone() != 1) {
    return 0;
  }
#endif

  return 1;
}

// First 64 bits of the 96 bit unique ID
uint64_t getDeviceID() {
  union {
    uint8_t  bytes[UID_LENGTH];
    uint64_t deviceID;
  } uid;
  GetUID(uid.bytes);
  return (uid.deviceID);
}

uint8_t preStartChecksDone() {
  // TODO: IMPLEMENT
  return 1;
}

uint8_t getTipResistanceX10() {
  // TODO: IMPLEMENT
  return TIP_RESISTANCE; // Auto mode
}

bool isTipShorted() {
  // TODO: IMPLEMENT
  return false;
}
uint16_t getTipThermalMass() {
  // TODO: IMPLEMENT
  return TIP_THERMAL_MASS;
}
uint16_t getTipInertia() {
  // TODO: IMPLEMENT
  return TIP_THERMAL_INERTIA;
}

void showBootLogo(void) {
  // TODO: IMPLEMENT
}

bool getFUS302IRQLow() { return false; }
