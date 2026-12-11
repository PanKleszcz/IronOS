#include "LCD.hpp"
#ifdef LCD_160x80
#include "BSP.h"
#include "ST7735.hpp"
#include "Settings.h"
#include <string.h>

namespace {
// Position of the UI on the panel
const uint8_t ORIGIN_X = (ST7735::WIDTH - LCD_WIDTH) / 2;
const uint8_t ORIGIN_Y = (ST7735::HEIGHT - LCD_HEIGHT) / 2;

const uint16_t COLOUR_FOREGROUND = 0xFFFF;
const uint16_t COLOUR_BACKGROUND = 0x0000;
const uint16_t COLOUR_FRAME      = 0xFFFF;

// Columns converted at a time. Two buffers: one is converted while DMA sends the other.
const uint8_t LINE_COLUMNS = 32;
uint8_t       lineBuffer[2][LINE_COLUMNS * 8 * 2];

volatile bool leftHandedRequested = false;
volatile bool inverseRequested    = false;
bool          leftHandedApplied   = false;
bool          inverseApplied      = false;
} // namespace

alignas(uint32_t) uint8_t LCD::screenBuffer[SIZE];
alignas(uint32_t) uint8_t LCD::secondFrameBuffer[SIZE];
uint8_t  LCD::shownBuffer[SIZE];
uint8_t *LCD::drawBuffer = LCD::screenBuffer;
bool     LCD::redrawAll  = true;

void LCD::initialize() {
  ST7735::initialize();
  leftHandedApplied = false;
  inverseApplied    = false;

  // The panel offset in the controller memory is not certain, so clear all of it
  ST7735::fillMemory(COLOUR_BACKGROUND);
  // Frame around the UI
  ST7735::fill(ORIGIN_X - 4, ORIGIN_Y - 4, LCD_WIDTH + 8, LCD_HEIGHT + 8, COLOUR_FRAME);
  ST7735::fill(ORIGIN_X - 2, ORIGIN_Y - 2, LCD_WIDTH + 4, LCD_HEIGHT + 4, COLOUR_BACKGROUND);

  drawBuffer = screenBuffer;
  redrawAll  = true;
}

void LCD::refresh() {
  const bool leftHanded = leftHandedRequested;
  if (leftHanded != leftHandedApplied) {
    ST7735::setOrientation(leftHanded);
    leftHandedApplied = leftHanded;
    redrawAll         = true;
  }
  const bool inverse = inverseRequested;
  if (inverse != inverseApplied) {
    ST7735::setInversion(inverse);
    inverseApplied = inverse;
  }

  for (uint8_t strip = 0; strip < STRIPS; strip++) {
    const uint8_t *now   = &screenBuffer[strip * LCD_WIDTH];
    uint8_t       *shown = &shownBuffer[strip * LCD_WIDTH];
    uint8_t        first = 0;
    uint8_t        last  = LCD_WIDTH - 1;
    if (!redrawAll) {
      while (first < LCD_WIDTH && now[first] == shown[first]) {
        first++;
      }
      if (first == LCD_WIDTH) {
        continue;
      }
      while (now[last] == shown[last]) {
        last--;
      }
    }
    sendColumns(strip, first, last);
    memcpy(&shown[first], &now[first], last - first + 1);
  }
  redrawAll = false;
}

void LCD::sendColumns(uint8_t strip, uint8_t first, uint8_t last) {
  ST7735::beginPixels(ORIGIN_X + first, ORIGIN_Y + strip * 8, last - first + 1, 8);
  const uint8_t *src  = &screenBuffer[strip * LCD_WIDTH];
  uint8_t        half = 0;
  for (uint16_t x = first; x <= last; x += LINE_COLUMNS) {
    const uint16_t columns = (last + 1 - x) < LINE_COLUMNS ? (last + 1 - x) : LINE_COLUMNS;
    uint8_t       *out     = lineBuffer[half];
    for (uint16_t c = 0; c < columns; c++) {
      uint8_t bits = src[x + c];
      for (uint8_t b = 0; b < 8; b++) {
        const uint16_t colour = (bits & 1) ? COLOUR_FOREGROUND : COLOUR_BACKGROUND;
        *out++                = colour >> 8;
        *out++                = colour & 0xFF;
        bits >>= 1;
      }
    }
    // Waits for the other buffer before it starts this one
    ST7735::sendPixels(lineBuffer[half], columns * 8 * 2);
    half ^= 1;
  }
  ST7735::endPixels();
}

void LCD::setDisplayState(bool state) {
  const uint8_t brightness = getSettingValue(SettingsOptions::DisplayBrightness);
  setBacklight(state ? brightness : 0);
  setButtonBacklight(brightness, !state);
}

void LCD::setRotation(bool leftHanded) { leftHandedRequested = leftHanded; }

// Called on every frame when the setting is displayed
void LCD::setInverse(bool inverted) { inverseRequested = inverted; }

void LCD::setBrightness(uint8_t brightness) {
  setBacklight(brightness);
  setButtonBacklight(brightness, false);
}

void LCD::clearScreen() { memset(drawBuffer, 0, SIZE); }

template <typename F> void LCD::forEachColumn(int16_t x, int8_t y, uint8_t width, uint8_t height, F set) {
  const int16_t xStart = x < 0 ? 0 : x;
  const int16_t xEnd   = (x + width) > LCD_WIDTH ? LCD_WIDTH : (x + width);
  if (xStart >= xEnd || y < 0) {
    return;
  }
  const uint8_t rows = (height + 7) / 8;
  for (uint8_t row = 0; row < rows; row++) {
    const uint8_t strip = (y / 8) + row;
    if (strip >= STRIPS) {
      return;
    }
    for (int16_t col = xStart; col < xEnd; col++) {
      set((row * width) + (col - x), drawBuffer[(strip * LCD_WIDTH) + col]);
    }
  }
}

void LCD::drawArea(int16_t x, int8_t y, uint8_t width, uint8_t height, const uint8_t *ptr) {
  forEachColumn(x, y, width, height, [ptr](uint16_t i, uint8_t &column) { column = ptr[i]; });
}

void LCD::drawAreaSwapped(int16_t x, int8_t y, uint8_t width, uint8_t height, const uint8_t *ptr) {
  forEachColumn(x, y, width, height, [ptr](uint16_t i, uint8_t &column) { column = ptr[i ^ 1]; });
}

void LCD::fillArea(int16_t x, int8_t y, uint8_t width, uint8_t height, uint8_t value) {
  forEachColumn(x, y, width, height, [value](uint16_t, uint8_t &column) { column = value; });
}

void LCD::drawFilledRect(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, bool clear) {
  if (x0 >= LCD_WIDTH || y0 >= LCD_HEIGHT || x1 >= LCD_WIDTH || y1 >= LCD_HEIGHT) {
    return;
  }
  const uint8_t startRow  = y0 / 8;
  const uint8_t endRow    = y1 / 8;
  const uint8_t startMask = 0xFF << (y0 % 8);
  const uint8_t endMask   = 0xFF >> (7 - (y1 % 8));
  for (uint8_t row = startRow; row <= endRow; row++) {
    uint8_t mask = 0xFF;
    if (row == startRow) {
      mask &= startMask;
    }
    if (row == endRow) {
      mask &= endMask;
    }
    for (uint8_t x = x0; x <= x1; x++) {
      uint8_t &column = drawBuffer[(row * LCD_WIDTH) + x];
      column          = clear ? (column & ~mask) : (column | mask);
    }
  }
}

void LCD::flushSecondBuffer() { memcpy(screenBuffer, secondFrameBuffer, SIZE); }

void LCD::useSecondaryFramebuffer(bool useSecondary) { drawBuffer = useSecondary ? secondFrameBuffer : screenBuffer; }

// Moves the current contents out and the second framebuffer in by progress columns
void LCD::scrollHorizontal(bool dirForward, uint16_t progress, uint8_t offset) {
  // When forward, current contents move out to the left. Otherwise they move out to the right.
  const uint8_t oldStart    = dirForward ? 0 : progress;
  const uint8_t oldPrevious = dirForward ? progress - offset : offset;
  // New contents come in from the right when forward, otherwise from the left
  const uint8_t newStart = dirForward ? LCD_WIDTH - progress : 0;
  const uint8_t newEnd   = dirForward ? 0 : LCD_WIDTH - progress;

  for (uint8_t strip = 0; strip < STRIPS; strip++) {
    uint8_t       *current = &drawBuffer[strip * LCD_WIDTH];
    const uint8_t *next    = &secondFrameBuffer[strip * LCD_WIDTH];
    memmove(&current[oldStart], &current[oldPrevious], LCD_WIDTH - progress);
    memmove(&current[newStart], &next[newEnd], progress);
  }
}

// Moves the screen up one pixel row and brings in the top row of the second framebuffer
void LCD::scrollDown(uint8_t pos) {
  (void)pos;
  for (uint8_t x = 0; x < LCD_WIDTH; x++) {
    for (uint8_t strip = 0; strip < STRIPS; strip++) {
      const uint8_t below = (strip + 1 < STRIPS) ? screenBuffer[((strip + 1) * LCD_WIDTH) + x] : secondFrameBuffer[x];
      uint8_t      &cell  = screenBuffer[(strip * LCD_WIDTH) + x];
      cell                = (cell >> 1) | ((below & 0x01) << 7);
    }
    for (uint8_t strip = 0; strip < STRIPS; strip++) {
      uint8_t &cell = secondFrameBuffer[(strip * LCD_WIDTH) + x];
      if (strip + 1 < STRIPS) {
        cell = (cell >> 1) | ((secondFrameBuffer[((strip + 1) * LCD_WIDTH) + x] & 0x01) << 7);
      } else {
        cell >>= 1;
      }
    }
  }
}

// Moves the screen down one pixel row and brings in the bottom row of the second framebuffer
void LCD::scrollUp(uint8_t pos) {
  (void)pos;
  for (uint8_t x = 0; x < LCD_WIDTH; x++) {
    for (int8_t strip = STRIPS - 1; strip >= 0; strip--) {
      const uint8_t above = strip > 0 ? screenBuffer[((strip - 1) * LCD_WIDTH) + x] : secondFrameBuffer[((STRIPS - 1) * LCD_WIDTH) + x];
      uint8_t      &cell  = screenBuffer[(strip * LCD_WIDTH) + x];
      cell                = (cell << 1) | ((above & 0x80) >> 7);
    }
    for (int8_t strip = STRIPS - 1; strip >= 0; strip--) {
      uint8_t &cell = secondFrameBuffer[(strip * LCD_WIDTH) + x];
      if (strip > 0) {
        cell = (cell << 1) | ((secondFrameBuffer[((strip - 1) * LCD_WIDTH) + x] & 0x80) >> 7);
      } else {
        cell <<= 1;
      }
    }
  }
}

#endif // LCD_160x80
