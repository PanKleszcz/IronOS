/*
 * SPI1 to the LCD. Commands are sent byte by byte, pixel data with DMA.
 */
#include "SPI_Wrapper.hpp"
#include "BSP.h"
#include "Pins.h"
#include "Setup.h"
#include "cmsis_os.h"
#include "n32l40x.h"

#define SPI_TX_DMA       DMA_CH4
#define SPI_TX_DMA_FLAGS (DMA_INT_GLB4 | DMA_INT_TXC4 | DMA_INT_HTX4 | DMA_INT_ERR4)
#define SPI_DMA_TIMEOUT  (TICKS_100MS / 2) // Longest transfer is a few ms

static bool dmaActive = false;

static void csLow() { GPIO_ResetBits(LCD_Port, LCD_CS_Pin); }
static void csHigh() { GPIO_SetBits(LCD_Port, LCD_CS_Pin); }
static void modeCommand() { GPIO_ResetBits(LCD_Port, LCD_CMD_Pin); }
static void modeData() { GPIO_SetBits(LCD_Port, LCD_CMD_Pin); }

static void sendByte(uint8_t byte) {
  while (SPI_I2S_GetStatus(SPI1, SPI_I2S_TE_FLAG) == RESET) {
  }
  SPI_I2S_TransmitData(SPI1, byte);
}

// Waits until the last byte has left the shift register
static void waitIdle() {
  while (SPI_I2S_GetStatus(SPI1, SPI_I2S_TE_FLAG) == RESET) {
  }
  while (SPI_I2S_GetStatus(SPI1, SPI_I2S_BUSY_FLAG) == SET) {
  }
}

void FRToSSPI::reset() {
  GPIO_SetBits(LCD_Port, LCD_RESET_Pin);
  delay_ms(10);
  GPIO_ResetBits(LCD_Port, LCD_RESET_Pin);
  delay_ms(10);
  GPIO_SetBits(LCD_Port, LCD_RESET_Pin);
  delay_ms(120);
}

void FRToSSPI::sendCommand(uint8_t cmd, const uint8_t *params, size_t length) {
  csLow();
  modeCommand();
  sendByte(cmd);
  waitIdle();
  modeData();
  for (size_t i = 0; i < length; i++) {
    sendByte(params[i]);
  }
  waitIdle();
  csHigh();
}

void FRToSSPI::beginData() {
  modeData();
  csLow();
}

void FRToSSPI::startData(const uint8_t *data, size_t length) {
  waitData();
  if (length == 0) {
    return;
  }
  dmaLock();
  DMA_EnableChannel(SPI_TX_DMA, DISABLE);
  DMA->INTCLR       = SPI_TX_DMA_FLAGS;
  SPI_TX_DMA->CHSEL = DMA_REMAP_SPI1_TX;
  SPI_TX_DMA->PADDR = (uint32_t)&SPI1->DAT;
  SPI_TX_DMA->MADDR = (uint32_t)data;
  SPI_TX_DMA->TXNUM = length;
  SPI_TX_DMA->CHCFG = DMA_DIR_PERIPH_DST | DMA_MEM_INC_ENABLE | DMA_PRIORITY_HIGH;
  DMA_EnableChannel(SPI_TX_DMA, ENABLE);
  dmaActive = true;
}

void FRToSSPI::waitData() {
  if (!dmaActive) {
    return;
  }
  const TickType_t start = xTaskGetTickCount();
  while ((DMA->INTSTS & (DMA_INT_TXC4 | DMA_INT_ERR4)) == 0) {
    if (xTaskGetTickCount() - start > SPI_DMA_TIMEOUT) {
      break; // Do not hang the GUI thread, the next refresh redraws the screen
    }
  }
  DMA_EnableChannel(SPI_TX_DMA, DISABLE);
  DMA->INTCLR = SPI_TX_DMA_FLAGS;
  waitIdle();
  dmaActive = false;
  dmaUnlock();
}

void FRToSSPI::endData() {
  waitData();
  csHigh();
}
