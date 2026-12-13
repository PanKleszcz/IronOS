/*
 * Irqs.h
 *
 *  Created on: 30 May 2020
 *      Author: Ralim
 */

#pragma once

#include "BSP.h"
#include "Setup.h"
#include "main.hpp"

#ifdef __cplusplus
extern "C" {
#endif

void TIM2_IRQHandler(void);
void TIM4_IRQHandler(void);
void TIM7_IRQHandler(void);
void ADC_IRQHandler(void);
void I2C2_EV_IRQHandler(void);
void I2C2_ER_IRQHandler(void);
void DMA_Channel2_IRQHandler(void);
void DMA_Channel3_IRQHandler(void);
void SysTick_Handler(void);

#ifdef __cplusplus
}
#endif
