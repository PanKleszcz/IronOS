/*
 * flash.c
 *
 *  Created on: 29 May 2020
 *      Author: Ralim
 */
#include "BSP.h"
#include "BSP_Flash.h"
#include "n32l40x_flash.h"
#include "string.h"
#define FLASH_PAGE_SIZE (0x800)

// The settings own the whole page, so it is not backed up
void flash_save_buffer(const uint8_t *buffer, const uint16_t length) {
  if (length > FLASH_PAGE_SIZE) {
    return;
  }

  FLASH_Unlock();
  resetWatchdog();

  if (FLASH_EraseOnePage(SETTINGS_START_PAGE) == FLASH_COMPL) {
    resetWatchdog();
    for (uint16_t offset = 0; offset < length; offset += 4) {
      uint32_t       word  = 0xFFFFFFFF;
      const uint16_t count = (length - offset) < 4 ? (length - offset) : 4;
      memcpy(&word, buffer + offset, count);
      if (FLASH_ProgramWord(SETTINGS_START_PAGE + offset, word) != FLASH_COMPL) {
        break;
      }
      resetWatchdog();
    }
  }

  FLASH_Lock();
  resetWatchdog();
}

void flash_read_buffer(uint8_t *buffer, const uint16_t length) { memcpy(buffer, (uint8_t *)SETTINGS_START_PAGE, length); }
