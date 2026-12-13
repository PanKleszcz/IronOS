#include "BSP.h"
#include "BSP_Power.h"
#include "Pins.h"
#include "n32l40x_gpio.h"

void power_check() {}

void setCH224KPins(bool cfg2, bool cfg3) {
  const uint32_t pins = (cfg2 ? CH224_CFG2_Pin : 0) | (cfg3 ? CH224_CFG3_Pin : 0);
  // Set both pins in one write, so no other level is requested in between
  CH224_CFG_Port->PBSC = pins | ((~pins & (CH224_CFG2_Pin | CH224_CFG3_Pin)) << 16);
}

bool getIsPoweredByDCIN() { return true; }
