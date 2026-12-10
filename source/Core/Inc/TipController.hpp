/*
 * TipController.hpp
 *
 * PI controller with feedforward and filtered derivative on the measurement.
 * Temperatures are in 0.01C, power is in mW.
 */
#ifndef TIP_CONTROLLER_HPP_
#define TIP_CONTROLLER_HPP_
#include <stdint.h>

struct TipControllerGains {
  int32_t kp;          // mW per C
  int32_t ki;          // mW per C per second
  int32_t kd;          // mW per C/s
  int32_t hold;        // uW per C above ambient
  int32_t dFilterMs;   // Derivative filter time constant
  int32_t maxIntegral; // mW
  int32_t approachRate; // 0.01C per second. Above this rate towards the target, the integral is held.
};

struct TipController {
  static const int32_t maxIntervalMs = 200; // Reset the state after a longer pause

  int32_t integral; // uW
  int32_t rate;     // Filtered, 0.01C per second
  int32_t lastReading;
  bool    running;

  void reset() { running = false; }

  int32_t update(const TipControllerGains &g, const int32_t target, const int32_t reading, const int32_t ambient, const uint32_t interval, const int32_t maxOutput) {
    if (!running || interval == 0 || interval > (uint32_t)maxIntervalMs) {
      running     = true;
      integral    = 0;
      rate        = 0;
      lastReading = reading;
    }
    const int32_t dt    = (interval == 0 || interval > (uint32_t)maxIntervalMs) ? 1 : (int32_t)interval;
    const int32_t error = target - reading;

    const int32_t newRate = (reading - lastReading) * 1000 / dt;
    rate += (newRate - rate) * dt / (g.dFilterMs + dt);
    lastReading = reading;

    const int32_t hold   = target > ambient ? g.hold * ((target - ambient) / 100) / 1000 : 0;
    const int32_t base   = hold + g.kp * error / 100 - (int32_t)((int64_t)g.kd * rate / 100);
    const int32_t output = base + integral / 1000;

    // Hold the integral when moving fast to the target, or when it would push further into saturation.
    // In saturation it can still move towards zero: the output is pulsed, so it is 0 most of the time.
    const bool approaching = (error > 0 && rate > g.approachRate) || (error < 0 && rate < -g.approachRate);
    const bool saturated   = (output >= maxOutput && error > 0 && integral >= 0) || (output <= 0 && error < 0 && integral <= 0);
    if (!approaching && !saturated) {
      const int32_t limit = g.maxIntegral * 1000;
      integral += (int32_t)((int64_t)g.ki * error * dt / 100);
      if (integral > limit) {
        integral = limit;
      } else if (integral < -limit) {
        integral = -limit;
      }
    }

    const int32_t result = base + integral / 1000;
    return result > maxOutput ? maxOutput : (result < 0 ? 0 : result);
  }
};
#endif /* TIP_CONTROLLER_HPP_ */
