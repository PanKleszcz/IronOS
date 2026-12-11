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

// TIM2 runs at 1MHz with one update per 1/BUZZER_FREQ cycle. The new pulse width is used in the next cycle.
// The pulse width follows level: it ramps up at the start, and down at the end or after setBuzzer(false).
// After the last pulse, one cycle with no pulse runs before the timer stops, so the pin stays low.
void TIM2_IRQHandler(void) {
  static const uint16_t rampCycles = BUZZER_FREQ * BUZZER_RAMP_MS / 1000;
  static uint16_t       level      = 0; // 0 to rampCycles
  static bool           stopping   = false;

  TIM_ClrIntPendingBit(TIM2, TIM_INT_UPDATE);

  uint16_t cycles = buzzerCycles;
  if (buzzerFadeOut && cycles > level) {
    cycles = level; // Ramp down from the current level
  }
  if (cycles == 0) {
    TIM2->CCDAT1 = 0;
    if (stopping) {
      TIM_Enable(TIM2, DISABLE);
      stopping      = false;
      level         = 0;
      buzzerCycles  = 0;
      buzzerFadeOut = false;
    } else {
      stopping = true;
    }
    return;
  }
  stopping = false;
  cycles--;
  buzzerCycles = cycles;

  if (level < rampCycles) {
    level++;
  }
  if (level > cycles) {
    level = cycles;
  }
  uint16_t highUs = (uint32_t)BUZZER_HIGH_US * level / rampCycles;
  if (highUs < 2) {
    highUs = 2;
  }
  TIM2->CCDAT1 = highUs;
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

void TIM4_IRQHandler(void) {
  // Cycle start: turn the output on with the pulse from setTipPWM
  if (SET == TIM_GetIntStatus(TIM4, TIM_INT_UPDATE)) {
    TIM_ClrIntPendingBit(TIM4, TIM_INT_UPDATE);

    // setTipPWM reloads PWMSafetyTimer. If the PID task stops calling it, the output stays off.
    if (PWMSafetyTimer) {
      PWMSafetyTimer--;
    }
    if (PWMSafetyTimer == 0) {
      TIM1->CCDAT1 = 0;
    } else {
      TIM1->CCDAT1 = pendingPWM;
      return;
    }
  }

  // End of the power phase
  if (SET == TIM_GetIntStatus(TIM4, TIM_INT_CC2)) {
    TIM_ClrIntPendingBit(TIM4, TIM_INT_CC2);
    const uint16_t pulse = TIM1->CCDAT1;
    TIM1->CCDAT1         = 0; // Output off first, the ADC holdoff starts here
    tipResistanceSampleFromISR(pulse);
    return;
  }

  // Clear the flags of the unused channels. Flags are cleared by writing 0.
  TIM4->STS = ~(TIM_FLAG_CC1 | TIM_FLAG_CC3 | TIM_FLAG_CC4);
}
