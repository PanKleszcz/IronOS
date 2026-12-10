#pragma once
#include <stddef.h>
#include <stdint.h>

// SPI bus to a display with chip select, data/command and reset lines.
// Only the GUI thread uses it, so there is no lock.
class FRToSSPI {
public:
  // Pulses the reset line
  static void reset();
  // Sends a command byte and its parameters
  static void sendCommand(uint8_t cmd, const uint8_t *params, size_t length);

  // Data transfer: beginData, then startData/waitData pairs, then endData.
  // startData uses DMA and returns at once. The data must stay valid until waitData returns.
  static void beginData();
  static void startData(const uint8_t *data, size_t length);
  static void waitData();
  static void endData();
};
