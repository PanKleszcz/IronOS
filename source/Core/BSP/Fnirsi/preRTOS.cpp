/*
 * preRTOS.c
 *
 *  Created on: 29 May 2020
 *      Author: Ralim
 */

#include "BSP.h"
#include "Display.hpp"
#include "I2C_Wrapper.hpp"
#include "SPI_Wrapper.hpp"
#include "Setup.h"
#include "main.hpp"
#include "n32l40x_rcc.h"
#include "n32l40x_wwdg.h"

void preRToSInit() {
  __enable_irq(); // The Fnirsi bootloader jumps here with interrupts disabled

  hwInit();
  BSPInit();

  FRToSI2C::FRToSInit();
  FRToSSPI::reset();
}
