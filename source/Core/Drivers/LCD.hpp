#pragma once
#include "configuration.h"
#ifdef LCD_160x80
#include <stdbool.h>
#include <stdint.h>

// Size of the UI framebuffer, shown in the middle of the panel
#define LCD_WIDTH  128
#define LCD_HEIGHT 32

// 1 bit per pixel framebuffer in the OLED page format: each byte is a column of 8 pixels,
// least significant bit at the top. refresh() converts the changed columns to RGB565 and
// sends them to the ST7735.
class LCD {
public:
  static void initialize();
  // Sends the columns that changed since the last refresh
  static void refresh();

  static void setDisplayState(bool state);
  // Can be called from any thread, applied on the next refresh
  static void setRotation(bool leftHanded);
  static void setInverse(bool inverted);
  static void setBrightness(uint8_t brightness);

  static void clearScreen();
  // y must be a multiple of 8, height is rounded up to a multiple of 8
  static void drawArea(int16_t x, int8_t y, uint8_t width, uint8_t height, const uint8_t *ptr);
  // Same as drawArea, for data with the bytes swapped in each 16 bit word
  static void drawAreaSwapped(int16_t x, int8_t y, uint8_t width, uint8_t height, const uint8_t *ptr);
  static void fillArea(int16_t x, int8_t y, uint8_t width, uint8_t height, uint8_t value);
  // Corners are inclusive
  static void drawFilledRect(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, bool clear);
  // Writes one 8 pixel column byte, no bounds check
  static void drawColumn(int16_t x, uint8_t strip, uint8_t value) { drawBuffer[(strip * LCD_WIDTH) + x] = value; }

  static void flushSecondBuffer();
  static void useSecondaryFramebuffer(bool useSecondary);
  static void scrollDown(uint8_t pos);
  static void scrollUp(uint8_t pos);
  static void scrollHorizontal(bool dirForward, uint16_t progress, uint8_t offset);

private:
  static const uint8_t STRIPS = LCD_HEIGHT / 8;
  static const int     SIZE   = LCD_WIDTH * STRIPS;

  static uint8_t  screenBuffer[SIZE];      // Sent by refresh()
  static uint8_t  secondFrameBuffer[SIZE]; // Next screen during transitions
  static uint8_t  shownBuffer[SIZE];       // Last sent contents
  static uint8_t *drawBuffer;              // Target of the drawing functions
  static bool     redrawAll;

  static void sendColumns(uint8_t strip, uint8_t first, uint8_t last);
  // Calls set(index, column) for each visible column byte of an area
  template <typename F> static void forEachColumn(int16_t x, int8_t y, uint8_t width, uint8_t height, F set);
};

#endif // LCD_160x80
