#pragma once
#include <stdint.h>

// Tip resistance in milliohms, 0 if unknown
uint16_t getTipResistanceMilliOhm();

// Cold measurement, blocks for up to 80ms. Call it only when the output is off.
// Returns false if the measurement was skipped.
bool tipResistanceMeasureCold();

// Call when the output is turned off. pulse is the TIM1 pulse before it was turned off.
void tipResistanceSampleFromISR(uint16_t pulse);

// Call periodically from the PID thread
void tipResistanceUpdate();
