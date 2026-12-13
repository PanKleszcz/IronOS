#pragma once
#include "configuration.h"
#ifdef LCD_160x80
#include "SPI_Wrapper.hpp"
#include <stddef.h>
#include <stdint.h>

// ST7735 controller with a 160x80 panel, RGB565 colours.
// Coordinates are in the landscape panel: x 0..159, y 0..79.
// In a window the pixels go column by column, top to bottom in each column,
// so one byte of a page format framebuffer is 8 consecutive pixels.
class ST7735 {
public:
  static const uint8_t WIDTH  = 160;
  static const uint8_t HEIGHT = 80;

  static void initialize();
  // Rotates the panel by 180 degrees for left handed use
  static void setOrientation(bool leftHanded);
  static void setInversion(bool inverted);

  // Selects a window and starts a memory write
  static void beginPixels(uint8_t x, uint8_t y, uint8_t w, uint8_t h);
  // Starts sending RGB565 pixels, MSB first. The data must stay valid until the next call.
  static void sendPixels(const uint8_t *data, size_t length) { FRToSSPI::startData(data, length); }
  static void endPixels() { FRToSSPI::endData(); }

  static void fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t colour);
  // Fills the whole controller memory, also the rows and columns outside the panel
  static void fillMemory(uint16_t colour);

private:
  static uint8_t orientation;

  static void setWindow(uint8_t firstRow, uint8_t lastRow, uint8_t firstCol, uint8_t lastCol);
  static void sendColour(size_t pixels, uint16_t colour);
};

#endif // LCD_160x80
