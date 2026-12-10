/*
 * ThermoModel.cpp
 *
 *  Created on: 1 May 2021
 *      Author: Ralim
 */
#include "Setup.h"
#include "TipThermoModel.h"
#include "Types.h"
#include "Utils.hpp"
#include "configuration.h"

TemperatureType_t TipThermoModel::convertuVToDegC(uint32_t tipuVDelta) { return tipuVDelta / TIP_UV_PER_C; }
