#include "ST7735.hpp"
#ifdef LCD_160x80
#include "BSP.h"

namespace {
const uint8_t CMD_SWRESET = 0x01;
const uint8_t CMD_SLPOUT  = 0x11;
const uint8_t CMD_NORON   = 0x13;
const uint8_t CMD_INVOFF  = 0x20;
const uint8_t CMD_INVON   = 0x21;
const uint8_t CMD_DISPON  = 0x29;
const uint8_t CMD_CASET   = 0x2A;
const uint8_t CMD_RASET   = 0x2B;
const uint8_t CMD_RAMWR   = 0x2C;
const uint8_t CMD_MADCTL  = 0x36;
const uint8_t CMD_COLMOD  = 0x3A;
const uint8_t CMD_FRMCTR1 = 0xB1;
const uint8_t CMD_FRMCTR2 = 0xB2;
const uint8_t CMD_FRMCTR3 = 0xB3;
const uint8_t CMD_INVCTR  = 0xB4;
const uint8_t CMD_PWCTR1  = 0xC0;
const uint8_t CMD_PWCTR2  = 0xC1;
const uint8_t CMD_PWCTR3  = 0xC2;
const uint8_t CMD_PWCTR4  = 0xC3;
const uint8_t CMD_PWCTR5  = 0xC4;
const uint8_t CMD_VMCTR1  = 0xC5;
const uint8_t CMD_GMCTRP1 = 0xE0;
const uint8_t CMD_GMCTRN1 = 0xE1;

const uint8_t MADCTL_MY  = 0x80; // Row address order
const uint8_t MADCTL_MX  = 0x40; // Column address order
const uint8_t MADCTL_BGR = 0x08;

const uint8_t MEMORY_ROWS = 162;
const uint8_t MEMORY_COLS = 132;

struct InitCommand {
  uint8_t cmd;
  uint8_t delayMs; // Delay after the command
  uint8_t length;
  uint8_t params[16];
};

const InitCommand initCommands[] = {
    {CMD_SWRESET, 150,  0,                                                                                               {}},
    { CMD_SLPOUT, 200,  0,                                                                                               {}},
    {CMD_FRMCTR1,   0,  3,                                                                               {0x05, 0x3A, 0x3A}},
    {CMD_FRMCTR2,   0,  3,                                                                               {0x05, 0x3A, 0x3A}},
    {CMD_FRMCTR3,   0,  6,                                                             {0x05, 0x3A, 0x3A, 0x05, 0x3A, 0x3A}},
    { CMD_PWCTR1,   0,  3,                                                                               {0x62, 0x02, 0x04}},
    { CMD_PWCTR2,   0,  1,                                                                                           {0xC0}},
    { CMD_PWCTR3,   0,  2,                                                                                     {0x0D, 0x00}},
    { CMD_PWCTR4,   0,  2,                                                                                     {0x8D, 0x6A}},
    { CMD_PWCTR5,   0,  2,                                                                                     {0x8D, 0xEE}},
    {CMD_GMCTRP1,   0, 16, {0x10, 0x0E, 0x02, 0x03, 0x0E, 0x07, 0x02, 0x07, 0x0A, 0x12, 0x27, 0x37, 0x00, 0x0D, 0x0E, 0x10}},
    {CMD_GMCTRN1,   0, 16, {0x10, 0x0E, 0x03, 0x03, 0x0F, 0x06, 0x02, 0x08, 0x0A, 0x13, 0x26, 0x36, 0x00, 0x0D, 0x0E, 0x10}},
    { CMD_INVCTR,   0,  1,                                                                                           {0x03}},
    {  CMD_INVON,   0,  0,                                                                                               {}}, // Normal colours on this panel
    { CMD_VMCTR1,   0,  1,                                                                                           {0x0E}},
    { CMD_MADCTL,   0,  1,                                                                         {MADCTL_MY | MADCTL_BGR}}, // Right handed, see orientations
    { CMD_COLMOD,   0,  1,                                                                                           {0x05}}, // RGB565
    {  CMD_NORON,  10,  0,                                                                                               {}},
    { CMD_DISPON, 100,  0,                                                                                               {}},
};

// x is sent as the row address and y as the column address: the memory write fills a column
// before it moves on, which gives the column by column order. 180 degrees flips both orders.
struct PanelOrientation {
  uint8_t madctl;
  uint8_t xOffset; // 162 rows in the controller, 160 on the panel
  uint8_t yOffset; // 132 columns in the controller, 80 on the panel
};
const PanelOrientation orientations[2] = {
    {MADCTL_MY | MADCTL_BGR, 1, 26}, // Right handed
    {MADCTL_MX | MADCTL_BGR, 1, 26}, // Left handed
};
} // namespace

uint8_t ST7735::orientation = 0;

void ST7735::initialize() {
  FRToSSPI::reset();
  for (const InitCommand &c : initCommands) {
    FRToSSPI::sendCommand(c.cmd, c.params, c.length);
    if (c.delayMs) {
      delay_ms(c.delayMs);
    }
  }
  orientation = 0;
}

void ST7735::setOrientation(bool leftHanded) {
  orientation = leftHanded ? 1 : 0;
  FRToSSPI::sendCommand(CMD_MADCTL, &orientations[orientation].madctl, 1);
}

void ST7735::setInversion(bool inverted) { FRToSSPI::sendCommand(inverted ? CMD_INVOFF : CMD_INVON, nullptr, 0); }

void ST7735::setWindow(uint8_t firstRow, uint8_t lastRow, uint8_t firstCol, uint8_t lastCol) {
  const uint8_t rows[] = {0, firstRow, 0, lastRow};
  const uint8_t cols[] = {0, firstCol, 0, lastCol};
  FRToSSPI::sendCommand(CMD_RASET, rows, sizeof(rows));
  FRToSSPI::sendCommand(CMD_CASET, cols, sizeof(cols));
  FRToSSPI::sendCommand(CMD_RAMWR, nullptr, 0);
  FRToSSPI::beginData();
}

void ST7735::beginPixels(uint8_t x, uint8_t y, uint8_t w, uint8_t h) {
  const PanelOrientation &o = orientations[orientation];
  setWindow(x + o.xOffset, x + w - 1 + o.xOffset, y + o.yOffset, y + h - 1 + o.yOffset);
}

void ST7735::sendColour(size_t pixels, uint16_t colour) {
  static uint8_t pattern[64];
  for (size_t i = 0; i < sizeof(pattern); i += 2) {
    pattern[i]     = colour >> 8;
    pattern[i + 1] = colour & 0xFF;
  }
  size_t remaining = pixels * 2;
  while (remaining) {
    const size_t length = remaining < sizeof(pattern) ? remaining : sizeof(pattern);
    sendPixels(pattern, length);
    remaining -= length;
  }
  endPixels();
}

void ST7735::fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t colour) {
  beginPixels(x, y, w, h);
  sendColour((size_t)w * h, colour);
}

void ST7735::fillMemory(uint16_t colour) {
  setWindow(0, MEMORY_ROWS - 1, 0, MEMORY_COLS - 1);
  sendColour((size_t)MEMORY_ROWS * MEMORY_COLS, colour);
}

#endif // LCD_160x80
