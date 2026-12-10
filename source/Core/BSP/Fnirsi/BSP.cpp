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

// TIM4 cycle: 259 ticks of 193us, 20Hz. The ADC conversions fit in one tick.
// powerPWM must fit in uint8_t, see X10WattsToPWM.
const uint16_t        powerPWM         = 255;                                        // Ticks with the TIM1 output enabled
static const uint16_t holdoffTicks     = TIP_HOLDOFF_TICKS;                          // Ticks after the power pulse
static const uint16_t tempMeasureTicks = 1;                                          // Ticks for the measurement
uint16_t              totalPWM         = powerPWM + tempMeasureTicks + holdoffTicks; // TIM4 period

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
  TIM4->AR     = totalPWM - 1;
  TIM4->CCDAT1 = powerPWM + holdoffTicks - 1;
  TIM4->PSC    = 6177; // 5.18kHz, 193us per tick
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
  if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
    vTaskDelay(count + 1); // 1ms ticks. vTaskDelay(n) can return after n - 1 ms.
    return;
  }
  // Before the scheduler, SysTick runs at 1kHz (systickInit) and its interrupt does nothing.
  // COUNTFLAG is set at each wrap and cleared when CTRL is read.
  (void)SysTick->CTRL;
  for (uint32_t ms = 0; ms <= count;) {
    if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) {
      ms++;
    }
  }
}

bool isTipDisconnected() {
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
  // TIM2 channel 1 drives the pin. The TIM2 interrupt sets the pulse width,
  // ramps the sound down and stops TIM2 when no cycles are left.
  NVIC_DisableIRQ(TIM2_IRQn);
  const bool running = TIM2->CTRL1 & TIM_CTRL1_CNTEN;
  if (on) {
    buzzerCycles  = BUZZER_FREQ * BUZZER_MAX_MS / 1000;
    buzzerFadeOut = false;
  } else if (running) {
    buzzerFadeOut = true;
  }
  if (on && !running) {
    // The pulse width is 0 here. The first interrupt sets the first pulse.
    TIM2->CNT = 0;
    TIM_Enable(TIM2, ENABLE);
  }
  NVIC_EnableIRQ(TIM2_IRQn);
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

uint8_t preStartChecksDone() { return 1; }

// The measured value is 0 until the first measurement and when no tip is connected
uint8_t getTipResistanceX10() {
  const uint16_t milliOhm = getTipResistanceMilliOhm();
  return milliOhm ? (milliOhm + 50) / 100 : TIP_RESISTANCE;
}

bool     isTipShorted() { return false; }
uint16_t getTipThermalMass() { return TIP_THERMAL_MASS; }
uint16_t getTipInertia() { return TIP_THERMAL_INERTIA; }

void showBootLogo(void) {
  // TODO: IMPLEMENT
}

bool getFUS302IRQLow() { return false; }
