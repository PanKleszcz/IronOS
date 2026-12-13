#include "BSP.h"
#include "BSP_Power.h"

// CH224K::update() runs from the power task
void power_check() {}

// The CH224K does the PD negotiation, so IronOS sees a DC input
bool getIsPoweredByDCIN() { return true; }
