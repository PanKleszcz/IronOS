#include "power.hpp"
#include "ui_drawing.hpp"
#include <OperatingModes.h>
#if defined(OLED_128x32) && !defined(LCD_160x80)
#ifdef OLED_128x32_DENSE_UI // dense layout + compact font, only on models with the flash for it (see Sequre configuration.h)

extern uint8_t disconnectedTipF[sizeof(disconnectedTip)];

/*
 * Idle data view (right handed; blocks swap for left handed):
 *   x 0..59                    x 60..127 (6x8 TINY font)
 *   | 123°C (8x16)            | 41° 5.5Ω   handle / cartridge |  y 0
 *   |                         | Max130W    power limit        |  y 8
 *   |  320°  set point        | 11kHz      chop frequency     |  y 16
 *   | PD 20.1V                |                               |  y 24
 */
void ui_draw_homescreen_detailed(TemperatureType_t tipTemp) {
  const bool    leftHanded = Display::getRotation();
  const int16_t mainX      = leftHanded ? 68 : 0;
  const int16_t infoX      = leftHanded ? 0 : 60;

  if (isTipDisconnected()) {
    if (leftHanded) {
      Display::drawArea(54, 0, 56, 32, disconnectedTipF);
      Display::setCursor(-1, 4);
    } else {
      Display::drawArea(0, 0, 56, 32, disconnectedTip);
      Display::setCursor(56, 4);
    }
    uint32_t Vlt = getInputVoltageX10(getSettingValue(SettingsOptions::VoltageDiv), 0);
    Display::printNumber(Vlt / 10, 2, FontStyle::LARGE);
    Display::print(LargeSymbolDot, FontStyle::LARGE);
    Display::printNumber(Vlt % 10, 1, FontStyle::LARGE);
    Display::setCursor(Display::getCursorX(), 12);
    Display::print(SmallSymbolVolts, FontStyle::SMALL);
    return;
  }

  if (!(getSettingValue(SettingsOptions::CoolingTempBlink) && (tipTemp > 55) && (xTaskGetTickCount() % 1000 < 300))) {
    // Blink temp if setting enable and temp < 55°
    Display::setCursor(mainX, 0);
    ui_draw_tip_temperature(true, FontStyle::SMALL);
  }
  Display::setCursor(mainX, 16);
  Display::print(SmallSymbolSpace, FontStyle::TINY);
  Display::printNumber(getSettingValue(SettingsOptions::SolderingTemp), 3, FontStyle::TINY);
  Display::print(SmallSymbolDegreeSign, FontStyle::TINY);
  Display::setCursor(mainX, 24);
  Display::print(PowerSourceNames[getPowerSourceNumber()], FontStyle::TINY, 2);
  Display::print(SmallSymbolSpace, FontStyle::TINY);
  {
    uint32_t voltX10 = getInputVoltageX10(getSettingValue(SettingsOptions::VoltageDiv), 0);
    Display::printNumber(voltX10 / 10, 2, FontStyle::TINY);
    Display::print(SmallSymbolDot, FontStyle::TINY);
    Display::printNumber(voltX10 % 10, 1, FontStyle::TINY);
    Display::print(SmallSymbolVolts, FontStyle::TINY);
  }

  // Info block
  Display::setCursor(infoX, 0);
  Display::printNumber(getHandleTemperature(0) / 10, 2, FontStyle::TINY);
  Display::print(SmallSymbolDegreeSign, FontStyle::TINY);
  Display::print(SmallSymbolSpace, FontStyle::TINY);
  {
    uint8_t tipRx10 = getTipResistanceX10();
    Display::printNumber(tipRx10 / 10, 1, FontStyle::TINY);
    Display::print(SmallSymbolDot, FontStyle::TINY);
    Display::printNumber(tipRx10 % 10, 1, FontStyle::TINY);
    Display::print(SmallSymbolOhm, FontStyle::TINY);
  }
  Display::setCursor(infoX, 8);
  {
    int32_t x10Limit = getX10WattageLimits();
    Display::print(SmallSymbolMax, FontStyle::TINY);
    Display::printNumber(x10Limit > 0 ? (uint16_t)(x10Limit / 10) : 0, 3, FontStyle::TINY);
    Display::print(SmallSymbolWatts, FontStyle::TINY);
  }
#ifdef TIP_CURRENT_LIMIT_CHOP
  Display::setCursor(infoX, 16);
  Display::printNumber((getTipChopFrequencyHzX10() + 5000) / 10000, 2, FontStyle::TINY);
  Display::print(SmallSymbolKiloHertz, FontStyle::TINY);
#endif
#ifdef DUAL_TIP_SOCKETS
  Display::setCursor(infoX, 24);
  Display::print(getActiveTipChannel() ? SmallSymbolSocketTS : SmallSymbolSocketT12, FontStyle::TINY);
#endif
}

#else  /* upstream layout */

extern uint8_t buttonAF[sizeof(buttonA)];
extern uint8_t buttonBF[sizeof(buttonB)];
extern uint8_t disconnectedTipF[sizeof(disconnectedTip)];

void ui_draw_homescreen_detailed(TemperatureType_t tipTemp) {
  if (isTipDisconnected()) {
    if (Display::getRotation()) {
      // in right handed mode we want to draw over the first part
      Display::drawArea(54, 0, 56, 32, disconnectedTipF);
    } else {
      Display::drawArea(0, 0, 56, 32, disconnectedTip);
    }
    if (Display::getRotation()) {
      Display::setCursor(-1, 0);
    } else {
      Display::setCursor(56, 0);
    }
    uint32_t Vlt = getInputVoltageX10(getSettingValue(SettingsOptions::VoltageDiv), 0);
    Display::printNumber(Vlt / 10, 2, FontStyle::LARGE);
    Display::print(LargeSymbolDot, FontStyle::LARGE);
    Display::printNumber(Vlt % 10, 1, FontStyle::LARGE);
    if (Display::getRotation()) {
      Display::setCursor(48, 8);
    } else {
      Display::setCursor(91, 8);
    }
    Display::print(SmallSymbolVolts, FontStyle::SMALL);
  } else {
    // One-line LARGE (12x24) tip temperature flush to one edge, vertically
    // centred; two SMALL (8x16) status rows (set-temp, voltage) flush to the
    // other edge. Sides flip with rotation.
    const bool    rot      = Display::getRotation();
    const uint8_t statusW  = 5 * 8;              // "NNN°C" / "NN.NV" are 5 cells in the 8x16 small font
    const uint8_t tempW    = (3 * 12) + (2 * 8); // 3 large digits + small "°C" = 52px
    const uint8_t tempZone = 68;                 // temperature right-aligned within this zone (left of the status block)
    const int16_t tempX    = rot ? (DISPLAY_WIDTH - tempZone) : (tempZone - tempW);
    const int16_t statusX  = rot ? 0 : (DISPLAY_WIDTH - statusW);

    if (!(getSettingValue(SettingsOptions::CoolingTempBlink) && (tipTemp > 55) && (xTaskGetTickCount() % 1000 < 300))) {
      // Blink temp if setting enable and temp < 55° (OFF 300ms / ON 700ms)
      Display::setCursor(tempX, 4); // 24px number, vertically centred (4px above/below)
      ui_draw_tip_temperature(false, FontStyle::LARGE);
      // Degree + unit in the small font, bottom-aligned with the 24px number (like the TS100)
      Display::setCursor(Display::getCursorX(), 12);
      Display::printSymbolDeg(FontStyle::SMALL);
    }

    // Set temperature (top row)
    Display::setCursor(statusX, 0);
    Display::printNumber(getSettingValue(SettingsOptions::SolderingTemp), 3, FontStyle::SMALL);
    Display::printSymbolDeg(FontStyle::SMALL);

    // Input voltage (bottom row)
    Display::setCursor(statusX, 16);
    printVoltage(); // draw voltage then symbol (v)
    Display::print(SmallSymbolVolts, FontStyle::SMALL);
  }
}
#endif /* OLED_128x32_DENSE_UI */
#endif
