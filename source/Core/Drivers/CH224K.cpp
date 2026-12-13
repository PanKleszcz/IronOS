#include "CH224K.hpp"
#ifdef POW_CH224
#include "BSP.h"
#include "FreeRTOS.h"
#include "Settings.h"
#include "task.h"

namespace {
struct Level {
  uint8_t voltage;
  bool    cfg2;
  bool    cfg3;
};
// CFG2/CFG3: 0/0 9 V, 0/1 12 V, 1/1 15 V, 1/0 20 V
const Level levels[CH224K::LEVELS] = {
    { 9, false, false},
    {12, false,  true},
    {15,  true,  true},
    {20,  true, false},
};
const TickType_t SETTLE_TICKS   = TICKS_SECOND; // Time for VBUS to follow a new request
const TickType_t DEBOUNCE_TICKS = TICKS_SECOND; // Time without setting changes before a new request

const uint16_t NO_SETTING  = 0xFFFF;
uint16_t       setting     = NO_SETTING; // Setting value in use
uint16_t       lastSeen    = NO_SETTING; // Last setting value read
uint8_t        level       = 0;          // Level requested now
bool           settled     = false;
TickType_t     requestTick = 0;
TickType_t     changeTick  = 0;

void request(uint8_t newLevel, TickType_t now) {
  level       = newLevel;
  settled     = false;
  requestTick = now;
  setCH224KPins(levels[level].cfg2, levels[level].cfg3);
}
} // namespace

uint8_t CH224K::levelVoltage(uint8_t value) { return levels[value < LEVELS ? value : LEVELS - 1].voltage; }

uint8_t CH224K::requestedVoltage() { return levels[level].voltage; }

bool CH224K::isSettled() { return settled; }

void CH224K::update() {
  const TickType_t now   = xTaskGetTickCount();
  uint16_t         value = getSettingValue(SettingsOptions::QCIdealVoltage);
  if (value > LEVEL_AUTO) {
    value = LEVEL_AUTO;
  }
  if (value != lastSeen) {
    lastSeen   = value;
    changeTick = now;
  }
  // Apply the setting at boot, and later once the user stops changing it
  if (value != setting && (setting == NO_SETTING || now - changeTick > DEBOUNCE_TICKS)) {
    setting = value;
    request(setting == LEVEL_AUTO ? LEVELS - 1 : setting, now);
    return;
  }
  if (settled) {
    return;
  }
  const bool autoCheck = setting == LEVEL_AUTO && level > 0;
  // Sample here, the PID task does not sample until the pre start checks pass.
  // Sample on every call while settling, so the Vin filter holds only the new voltage.
  const uint32_t inputX10 = autoCheck ? getInputVoltageX10(getSettingValue(SettingsOptions::VoltageDiv), 1) : 0;
  if (now - requestTick < SETTLE_TICKS) {
    return;
  }
  if (!autoCheck) {
    settled = true;
    return;
  }
  // Auto: accept the voltage if VBUS is within 15% of the request, else try the next lower level.
  if (inputX10 * 100 >= (uint32_t)levels[level].voltage * 10 * 85) {
    settled = true;
    return;
  }
  request(level - 1, now);
}

#endif /* POW_CH224 */
