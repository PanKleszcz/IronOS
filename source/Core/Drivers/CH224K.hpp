#pragma once
#include "configuration.h"
#ifdef POW_CH224
#include <stdint.h>

// CH224K USB-PD sink in level configuration mode, with CFG1 tied low.
// CFG2 and CFG3 select 9, 12, 15 or 20 V. The chip gives no status, so the
// result is checked with the input voltage.
class CH224K {
public:
  static const uint8_t LEVELS     = 4;
  static const uint8_t LEVEL_AUTO = LEVELS; // Setting value for automatic selection

  // Voltage in volts for a fixed level
  static uint8_t levelVoltage(uint8_t level);
  // Voltage in volts requested now
  static uint8_t requestedVoltage();
  // Applies the QCIdealVoltage setting. Call it periodically from the power task.
  static void update();
  // True once the requested voltage is stable
  static bool isSettled();
};

#endif /* POW_CH224 */
