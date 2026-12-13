#include "OperatingModes.h"
#include "ui_drawing.hpp"

#ifdef HAS_OK_BUTTON
// Item count and the items this build skips
#ifdef DUAL_TIP_SOCKETS
static constexpr uint16_t DEBUG_ITEMS = 20;
#elif defined(MCU_TEMP_CUTOFF_C)
static constexpr uint16_t DEBUG_ITEMS = 18;
#elif defined(HALL_SENSOR)
static constexpr uint16_t DEBUG_ITEMS = 17;
#else
static constexpr uint16_t DEBUG_ITEMS = 16;
#endif

static bool debugItemSkipped(uint16_t item) {
#if defined(MCU_TEMP_CUTOFF_C) || defined(DUAL_TIP_SOCKETS)
#ifndef HALL_SENSOR
  if (item == 16) {
    return true;
  }
#endif
#ifndef MCU_TEMP_CUTOFF_C
  if (item == 17) {
    return true;
  }
#endif
#endif
  (void)item;
  return false;
}

OperatingMode showDebugMenu(const ButtonState buttons, guiContext *cxt) {
  uint16_t *item = &(cxt->scratch_state.state1);

  ui_draw_debug_menu(*item);

  // Up and Down are swapped in the right hand orientation, as in the settings menu
  const bool swapUpDown = !Display::getRotation();
  switch (buttons) {
  case BUTTON_OK_LONG:
    // Wait for release, so the home screen does not get the long press
    while (getButtonState() != BUTTON_NONE) {
      GUIDelay();
    }
    // Fall through
  case BUTTON_OK_SHORT:
    cxt->transitionMode = TransitionAnimation::Up;
    return OperatingMode::HomeScreen;
  case BUTTON_F_SHORT: // Down
  case BUTTON_B_SHORT: // Up
    if ((buttons == BUTTON_F_SHORT) != swapUpDown) {
      do {
        *item = (*item + 1 >= DEBUG_ITEMS) ? 0 : *item + 1;
      } while (debugItemSkipped(*item));
    } else {
      do {
        *item = (*item == 0) ? DEBUG_ITEMS - 1 : *item - 1;
      } while (debugItemSkipped(*item));
    }
    break;
  default:
    break;
  }
  return OperatingMode::DebugMenuReadout; // Stay in debug menu
}
#else
OperatingMode showDebugMenu(const ButtonState buttons, guiContext *cxt) {

  ui_draw_debug_menu(cxt->scratch_state.state1);

  if (buttons == BUTTON_B_SHORT) {
    cxt->transitionMode = TransitionAnimation::Up;
    return OperatingMode::HomeScreen;
  } else if (buttons == BUTTON_F_SHORT) {
    cxt->scratch_state.state1++;
#if defined(MCU_TEMP_CUTOFF_C) || defined(DUAL_TIP_SOCKETS)
    // Skip the items this build doesn't have
#ifndef HALL_SENSOR
    if (cxt->scratch_state.state1 == 16) {
      cxt->scratch_state.state1++;
    }
#endif
#ifndef MCU_TEMP_CUTOFF_C
    if (cxt->scratch_state.state1 == 17) {
      cxt->scratch_state.state1++;
    }
#endif
#ifdef DUAL_TIP_SOCKETS
    if (cxt->scratch_state.state1 > 19) {
#else
    if (cxt->scratch_state.state1 > 17) {
#endif
      cxt->scratch_state.state1 = 0;
    }
#else
    // Keep these compile time constants: a variable modulo pulls in the division helper
#if defined(HALL_SENSOR)
    cxt->scratch_state.state1 = cxt->scratch_state.state1 % 17;
#else
    cxt->scratch_state.state1 = cxt->scratch_state.state1 % 16;
#endif
#endif
  }
  return OperatingMode::DebugMenuReadout; // Stay in debug menu
}
#endif
