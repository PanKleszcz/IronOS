#include "ui_drawing.hpp"

#if defined(OLED_128x32) && !defined(LCD_160x80)
void ui_draw_temperature_change(void) {

  Display::setCursor(8, 4); // vertically centre the 24px large text (4px above/below)
  if (Display::getRotation()) {
    Display::print(getSettingValue(SettingsOptions::ReverseButtonTempChangeEnabled) ? LargeSymbolPlus : LargeSymbolMinus, FontStyle::LARGE);
  } else {
    Display::print(getSettingValue(SettingsOptions::ReverseButtonTempChangeEnabled) ? LargeSymbolMinus : LargeSymbolPlus, FontStyle::LARGE);
  }

  Display::print(LargeSymbolSpace, FontStyle::LARGE);
  Display::printNumber(getSettingValue(SettingsOptions::SolderingTemp), 3, FontStyle::LARGE);
  Display::printSymbolDeg(FontStyle::EXTRAS);
  Display::print(LargeSymbolSpace, FontStyle::LARGE);
  if (Display::getRotation()) {
    Display::print(getSettingValue(SettingsOptions::ReverseButtonTempChangeEnabled) ? LargeSymbolMinus : LargeSymbolPlus, FontStyle::LARGE);
  } else {
    Display::print(getSettingValue(SettingsOptions::ReverseButtonTempChangeEnabled) ? LargeSymbolPlus : LargeSymbolMinus, FontStyle::LARGE);
  }
}
#endif