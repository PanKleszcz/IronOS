/*
 * preRTOS.c
 *
 *  Created on: 29 May 2020
 *      Author: Ralim
 */

#include "BSP.h"
#include "I2C_Wrapper.hpp"
#include "SPI_Wrapper.hpp"
#include "Setup.h"
#include "n32l40x.h"

void preRToSInit() {
  __enable_irq(); // The Fnirsi bootloader jumps here with interrupts disabled

  hwInit();
  BSPInit();

  FRToSI2C::FRToSInit();
  FRToSSPI::reset();
}
