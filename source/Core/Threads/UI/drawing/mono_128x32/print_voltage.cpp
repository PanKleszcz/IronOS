#include "ui_drawing.hpp"
#if defined(OLED_128x32) && !defined(LCD_160x80)

void printVoltage(void) {
  uint32_t volt = getInputVoltageX10(getSettingValue(SettingsOptions::VoltageDiv), 0);
  Display::printNumber(volt / 10, 2, FontStyle::SMALL);
  Display::print(SmallSymbolDot, FontStyle::SMALL);
  Display::printNumber(volt % 10, 1, FontStyle::SMALL);
}
#endif