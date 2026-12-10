#include "power.hpp"
#include "ui_drawing.hpp"
#include <OperatingModes.h>
#if defined(OLED_128x32) && !defined(LCD_160x80)
#ifdef OLED_128x32_DENSE_UI // dense layout + compact font, only on models with the flash for it (see Sequre configuration.h)

// [heat / boost column 16px][LARGE temp + °C 48px][info column: 20.0V / source / set point in the 6x8 font]
// The side columns swap over for left handed mode so the heat indicator stays next to the buttons.
void ui_draw_soldering_basic_status(bool boostModeOn) {
  const bool    leftHanded = Display::getRotation();
  const int16_t heatX      = leftHanded ? 116 : 0;
  const int16_t tempX      = leftHanded ? 62 : 16;
  const int16_t infoX      = leftHanded ? 8 : 70;

  Display::setCursor(heatX, 0);
  Display::drawHeatSymbol(X10WattsToPWM(x10WattHistory.average()));
  if (boostModeOn) {
    Display::setCursor(heatX, 16);
    Display::drawSymbol(2); // Up arrow
  }

  Display::setCursor(tempX, 4); // y=4 centres the 24px digits
  ui_draw_tip_temperature(true, FontStyle::LARGE);

  Display::setCursor(infoX, 0); // info rows on strip boundaries: unaligned y would clobber the neighbouring row
  {
    uint32_t voltX10 = getInputVoltageX10(getSettingValue(SettingsOptions::VoltageDiv), 0);
    Display::printNumber(voltX10 / 10, 2, FontStyle::TINY);
    Display::print(SmallSymbolDot, FontStyle::TINY);
    Display::printNumber(voltX10 % 10, 1, FontStyle::TINY);
    Display::print(SmallSymbolVolts, FontStyle::TINY);
  }
  Display::setCursor(infoX, 8);
#ifdef POW_DC
  if (getIsPoweredByDCIN() && getSettingValue(SettingsOptions::MinDCVoltageCells)) {
    ui_draw_power_source_icon(); // battery gauge
  } else
#endif
  {
    Display::print(PowerSourceNames[getPowerSourceNumber()], FontStyle::TINY, 2);
  }
  Display::setCursor(infoX, 16);
  Display::print(SmallSymbolSpace, FontStyle::TINY);
  Display::printNumber(getSettingValue(boostModeOn ? SettingsOptions::BoostTemp : SettingsOptions::SolderingTemp), 3, FontStyle::TINY);
  Display::print(SmallSymbolDegreeSign, FontStyle::TINY);
#ifdef DUAL_TIP_SOCKETS
  Display::setCursor(infoX + 6, 24);
  Display::print(getActiveTipChannel() ? SmallSymbolSocketTS : SmallSymbolSocketT12, FontStyle::TINY);
#endif
}

#else  /* upstream layout */

void ui_draw_soldering_basic_status(bool boostModeOn) {
  Display::setCursor(0, 0);
  // We switch the layout direction depending on the orientation of the oled
  if (Display::getRotation()) {
    // battery
    ui_draw_power_source_icon();
    // Space out gap between battery <-> temp
    Display::print(LargeSymbolSpace, FontStyle::LARGE);
    // Draw current tip temp (y=4 centres the 24px number; +12 nudges it one digit right; restore after)
    Display::setCursor(Display::getCursorX() + 12, 4);
    ui_draw_tip_temperature(true, FontStyle::LARGE);
    Display::setCursor(Display::getCursorX(), 0);

    // We draw boost arrow if boosting,
    // or else gap temp <-> heat indicator
    if (boostModeOn) {
      Display::drawSymbol(2);
    } else {
      Display::print(LargeSymbolSpace, FontStyle::LARGE);
    }

    // Draw heating/cooling symbols
    Display::drawHeatSymbol(X10WattsToPWM(x10WattHistory.average()));
  } else {
    // Draw heating/cooling symbols
    Display::drawHeatSymbol(X10WattsToPWM(x10WattHistory.average()));
    // We draw boost arrow if boosting,
    // or else gap temp <-> heat indicator
    if (boostModeOn) {
      Display::drawSymbol(2);
    } else {
      Display::print(LargeSymbolSpace, FontStyle::LARGE);
    }
    // Draw current tip temp (y=4 centres the 24px number; +12 nudges it one digit right; restore after)
    Display::setCursor(Display::getCursorX() + 12, 4);
    ui_draw_tip_temperature(true, FontStyle::LARGE);
    Display::setCursor(Display::getCursorX(), 0);
    // Power source icon near the right edge (matches the simplified idle screen)
    Display::setCursor(116, 0);
    ui_draw_power_source_icon();
  }
}
#endif /* OLED_128x32_DENSE_UI */
#endif
