/*
 * IRQ.c
 *
 *  Created on: 30 May 2020
 *      Author: Ralim
 */

#include "IRQ.h"

#include "cmsis_os.h"
#include "n32l40x_adc.h"
#include "n32l40x_gpio.h"
#include "n32l40x_tim.h"

#include "Pins.h"
#include "TipResistance.h"
#include "configuration.h"
#include <stdbool.h>

// Systick is used by FreeRTOS tick
void SysTick_Handler(void) { osSystickHandler(); }

void ADC_IRQHandler(void) {
  if (SET == ADC_GetIntStatus(ADC, ADC_INT_JENDC)) {
    ADC_ClearIntPendingBit(ADC, ADC_INT_JENDC);

    // Notify PID task that the injected ADC readout is completed
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    if (pidTaskNotification) {
      vTaskNotifyGiveFromISR(pidTaskNotification, &xHigherPriorityTaskWoken);
      portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
    }
  }
}

extern volatile uint16_t PWMSafetyTimer;
extern volatile uint8_t  pendingPWM;

extern volatile uint16_t buzzerCycles;
extern volatile bool     buzzerFadeOut;

// Each 1/BUZZER_FREQ cycle is a high pulse and a low phase. TIM6 runs at 1MHz.
// The pulse width follows level: it ramps up at the start, and down at the end or after setBuzzer(false).
// CNT is reset at each phase start, so a new AR value is never below CNT.
void TIM6_IRQHandler(void) {
  static const uint16_t periodUs   = 1000000 / BUZZER_FREQ;
  static const uint16_t rampCycles = BUZZER_FREQ * BUZZER_RAMP_MS / 1000;
  static bool           pinHigh    = false;
  static uint16_t       highUs     = 0;
  static uint16_t       level      = 0; // 0 to rampCycles

  TIM_ClrIntPendingBit(TIM6, TIM_INT_UPDATE);

  if (pinHigh) {
    GPIO_ResetBits(BUZZ_Port, BUZZ_Pin);
    pinHigh   = false;
    TIM6->CNT = 0;
    TIM6->AR  = periodUs - highUs - 1;
    return;
  }

  uint16_t cycles = buzzerCycles;
  if (buzzerFadeOut && cycles > level) {
    cycles = level; // Ramp down from the current level
  }
  if (cycles == 0) {
    TIM_Enable(TIM6, DISABLE);
    GPIO_ResetBits(BUZZ_Port, BUZZ_Pin);
    level         = 0;
    buzzerCycles  = 0;
    buzzerFadeOut = false;
    return;
  }
  cycles--;
  buzzerCycles = cycles;

  if (level < rampCycles) {
    level++;
  }
  if (level > cycles) {
    level = cycles;
  }
  highUs = (uint32_t)BUZZER_HIGH_US * level / rampCycles;
  if (highUs < 2) {
    highUs = 2;
  }
  GPIO_SetBits(BUZZ_Port, BUZZ_Pin);
  pinHigh   = true;
  TIM6->CNT = 0;
  TIM6->AR  = highUs - 1;
}

extern volatile uint16_t buttonLedPins;
extern volatile uint16_t buttonLedPulseUs;
extern volatile bool     buttonLedBreathe;
extern volatile uint16_t buttonLedCycle;
extern volatile bool     buttonLedPinsHigh;

// Each LED_PWM_PERIOD_US period is a high pulse and a low phase. TIM7 runs at 1MHz.
// In breathing mode the pulse width follows a squared triangle with a period of LED_BREATH_MS.
void TIM7_IRQHandler(void) {
  static const uint32_t halfCycles = (uint32_t)LED_BREATH_MS * 1000 / LED_PWM_PERIOD_US / 2;
  static uint16_t       lowUs      = 0;

  TIM_ClrIntPendingBit(TIM7, TIM_INT_UPDATE);
  TIM7->CNT = 0;

  if (buttonLedPinsHigh) {
    GPIO_ResetBits(LED_Port, buttonLedPins);
    buttonLedPinsHigh = false;
    TIM7->AR          = lowUs - 1;
    return;
  }

  uint32_t highUs = buttonLedPulseUs;
  if (buttonLedBreathe) {
    const uint32_t cycle = buttonLedCycle;
    buttonLedCycle       = (cycle + 1) % (2 * halfCycles);
    const uint32_t ramp  = cycle < halfCycles ? cycle : 2 * halfCycles - cycle;
    highUs               = (ramp * ramp / halfCycles) * highUs / halfCycles;
  }

  TIM7->AR = LED_PWM_PERIOD_US - 1;
  if (highUs < 2) {
    GPIO_ResetBits(LED_Port, buttonLedPins);
    return;
  }
  GPIO_SetBits(LED_Port, buttonLedPins);
  if (highUs > LED_PWM_PERIOD_US - 2) {
    return;
  }
  buttonLedPinsHigh = true;
  lowUs             = LED_PWM_PERIOD_US - highUs;
  TIM7->AR          = highUs - 1;
}

void TIM2_IRQHandler(void) {
  // Corresponds to ST PeriodElapsed
  if (SET == TIM_GetIntStatus(TIM2, TIM_INT_UPDATE)) {
    TIM_ClrIntPendingBit(TIM2, TIM_INT_UPDATE);

    // we want to turn on the output again
    if (PWMSafetyTimer) {
      PWMSafetyTimer--;
    }
    // We decrement this safety value so that lockups in the
    // scheduler will not cause the PWM to become locked in an
    // active driving state.
    // While we could assume this could never happen, its a small price for
    // increased safety
    if (PWMSafetyTimer == 0) {
      TIM1->CCDAT1 = 0;
    } else {
      TIM1->CCDAT1 = pendingPWM;
      return;
    }
  }

  // Corresponds to ST PulseFinished
  if (SET == TIM_GetIntStatus(TIM2, TIM_INT_CC2)) {
    TIM_ClrIntPendingBit(TIM2, TIM_INT_CC2);
    const uint16_t pulse = TIM1->CCDAT1;
    TIM1->CCDAT1         = 0; // Output off first, the ADC holdoff starts here
    tipResistanceSampleFromISR(pulse);
    return;
  }

  // Clear the flags of the unused channels. Flags are cleared by writing 0.
  TIM2->STS = ~(TIM_FLAG_CC1 | TIM_FLAG_CC3 | TIM_FLAG_CC4);
}
