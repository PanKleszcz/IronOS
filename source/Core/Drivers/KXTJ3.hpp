/*
 * KXTJ3.hpp
 */

#ifndef CORE_DRIVERS_KXTJ3_HPP_
#define CORE_DRIVERS_KXTJ3_HPP_
#include "BSP.h"
#include "accelerometers_common.h"

class KXTJ3 {
public:
  static bool detect();
  static bool initalize();
  // Uses the last axis readings
  static Orientation getOrientation();
  // Readings are not changed if the read fails
  static void getAxisReadings(int16_t &x, int16_t &y, int16_t &z);

private:
  static int16_t lastX;
};

#endif /* CORE_DRIVERS_KXTJ3_HPP_ */
