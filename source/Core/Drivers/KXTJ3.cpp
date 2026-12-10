/*
 * KXTJ3.cpp
 */

#include "KXTJ3.hpp"
#include "KXTJ3_defines.h"
#include "cmsis_os.h"

#define ORIENTATION_THRESHOLD 6000 // About 0.37G
#define ORIENTATION_SAMPLES   4    // Equal samples needed to change the orientation

int16_t KXTJ3::lastX = 0;

bool KXTJ3::detect() {
  for (uint8_t attempt = 0; attempt < 2; attempt++) {
    uint8_t id = 0;
    if (ACCEL_I2C_CLASS::Mem_Read(KXTJ3_ADDRESS, KXTJ3_REG_WHO_AM_I, &id, 1) && id == KXTJ3_ID) {
      return true;
    }
    osDelay(30); // Power up takes up to 30ms
  }
  return false;
}

static const ACCEL_I2C_CLASS::I2C_REG i2c_registers[] = {
    {    KXTJ3_REG_CTRL1, 0b00000000, 0}, // Standby, required to change the settings
    {KXTJ3_REG_DATA_CTRL, 0b00000010, 0}, // 50Hz
    {    KXTJ3_REG_CTRL1, 0b11000000, 0}, // Operating, 12 bit, 2G range
};

bool KXTJ3::initalize() { return ACCEL_I2C_CLASS::writeRegistersBulk(KXTJ3_ADDRESS, i2c_registers, sizeof(i2c_registers) / sizeof(i2c_registers[0])); }

void KXTJ3::getAxisReadings(int16_t &x, int16_t &y, int16_t &z) {
  uint8_t temp[6];
  if (!ACCEL_I2C_CLASS::Mem_Read(KXTJ3_ADDRESS, KXTJ3_REG_XOUT_L, temp, sizeof(temp))) {
    return;
  }
  // Data is left aligned, 16384 counts per G
  x = lastX = int16_t(temp[1] << 8 | temp[0]);
  y         = int16_t(temp[3] << 8 | temp[2]);
  z         = int16_t(temp[5] << 8 | temp[4]);
}

// The X axis is across the iron
Orientation KXTJ3::getOrientation() {
  static Orientation candidate = Orientation::ORIENTATION_FLAT;
  static uint8_t     count     = 0;

  Orientation current = Orientation::ORIENTATION_FLAT;
  if (lastX > ORIENTATION_THRESHOLD) {
    current = Orientation::ORIENTATION_RIGHT_HAND;
  } else if (lastX < -ORIENTATION_THRESHOLD) {
    current = Orientation::ORIENTATION_LEFT_HAND;
  }

  if (current != candidate) {
    candidate = current;
    count     = 0;
  }
  if (count < ORIENTATION_SAMPLES) {
    count++;
  }
  return count == ORIENTATION_SAMPLES ? candidate : Orientation::ORIENTATION_FLAT;
}
