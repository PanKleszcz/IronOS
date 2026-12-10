#pragma once
#include <stdint.h>
/**
 * Configuration.h
 * Fnirsi HS-02A and HS-02B
 */

#if defined(MODEL_HS02A) + defined(MODEL_HS02B) == 0
#error "No model defined!"
#endif

#if defined(MODEL_HS02A) + defined(MODEL_HS02B) > 1
#error "Multiple models defined!"
#endif

//===========================================================================
//============================= Default Settings ============================
//===========================================================================
/**
 * Default soldering temp is 320.0 C
 * Temperature the iron sleeps at - default 150.0 C
 */

#define SLEEP_TEMP         150 // Default sleep temperature
#define BOOST_TEMP         420 // Default boost temp.
#define BOOST_MODE_ENABLED 1   // 0: Disable 1: Enable

/**
 * Blink the temperature on the cooling screen when its > 50C
 */
#define COOLING_TEMP_BLINK 0 // 0: Disable 1: Enable

/**
 * How many seconds/minutes we wait until going to sleep/shutdown.
 * Values -> SLEEP_TIME * 10; i.e. 5*10 = 50 Seconds!
 */
#define SLEEP_TIME    5  // x10 Seconds
#define SHUTDOWN_TIME 10 // Minutes

/**
 * Auto start off for safety.
 * Pissible values are:
 *  0 - none
 *  1 - Soldering Temperature
 *  2 - Sleep Temperature
 *  3 - Sleep Off Temperature
 */
#define AUTO_START_MODE 0 // Default to none

/**
 * Locking Mode
 * When in soldering mode a long press on both keys toggle the lock of the buttons
 * Possible values are:
 *  0 - Desactivated
 *  1 - Lock except boost
 *  2 - Full lock
 */
#define LOCKING_MODE 0 // Default to desactivated for safety

/**
 * Screen orientation
 */
#define ORIENTATION_MODE           2 // 0: Right 1:Left 2:Automatic - Default Automatic
#define MAX_ORIENTATION_MODE       2 // Up to auto
#define HAS_OK_BUTTON              // Third button, A is down and B is up
#define REVERSE_BUTTON_TEMP_CHANGE 0 // 0:Default 1:Reverse - Reverse the plus and minus button assigment for temperature change

/**
 * LCD brightness
 */
#define MIN_BRIGHTNESS     1  // Min LCD brightness selectable
#define MAX_BRIGHTNESS     81 // Max LCD brightness selectable, 9 levels show as one digit
#define BRIGHTNESS_STEP    10 // LCD brightness increment
#define DEFAULT_BRIGHTNESS 81 // default LCD brightness
#define MIN_BACKLIGHT_PWM  8  // About 6% of the TIM1 period

#define LED_PWM_PERIOD_US 1000 // Button backlight software PWM period
#define LED_MIN_PULSE_US  20   // Button backlight pulse at the lowest brightness
#define LED_BREATH_MS     4000 // Button backlight breathing cycle while the screen is off

/**
 * Temp change settings
 */
#define TEMP_CHANGE_SHORT_STEP     1  // Default temp change short step +1
#define TEMP_CHANGE_LONG_STEP      10 // Default temp change long step +10
#define TEMP_CHANGE_SHORT_STEP_MAX 50 // Temp change short step MAX value
#define TEMP_CHANGE_LONG_STEP_MAX  90 // Temp change long step MAX value

/* Power pulse for keeping power banks awake*/
#define POWER_PULSE_INCREMENT    1
#define POWER_PULSE_MAX          100 // x10 max watts
#define POWER_PULSE_WAIT_MAX     9   // 9*2.5s = 22.5 seconds
#define POWER_PULSE_DURATION_MAX 9   // 9*250ms = 2.25 seconds

#define POWER_PULSE_DEFAULT 0
#define POWER_PULSE_WAIT_DEFAULT     4 // Default rate of the power pulse: 4*2500 = 10000 ms = 10 s
#define POWER_PULSE_DURATION_DEFAULT 1 // Default duration of the power pulse: 1*250 = 250 ms

/**
 * OLED Orientation Sensitivity on Automatic mode!
 * Motion Sensitivity <0=Off 1=Least Sensitive 9=Most Sensitive>
 */
#define SENSITIVITY 7 // Default 7

/**
 * Detailed soldering screen
 * Detailed idle screen (off for first time users)
 */
#define DETAILED_SOLDERING 0 // 0: Disable 1: Enable - Default 0
#define DETAILED_IDLE      0 // 0: Disable 1: Enable - Default 0

#define THERMAL_RUNAWAY_TIME_SEC 5
#define THERMAL_RUNAWAY_TEMP_C   3
#define THERMAL_RUNAWAY_ADC_MARGIN 512 // The raw reading can not reach ADC_MAX_READING
#define THERMAL_RUNAWAY_SKIP_IDLE      // The tip can be removed when idle

#define CUT_OUT_SETTING          0  // default to no cut-off voltage
#define RECOM_VOL_CELL           33 // Minimum voltage per cell (Recommended 3.3V (33))
#define TEMPERATURE_INF          0  // default to 0
#define DESCRIPTION_SCROLL_SPEED 0  // 0: Slow 1: Fast - default to slow
#define ANIMATION_LOOP           1  // 0: off 1: on
#define ANIMATION_SPEED          settingOffSpeed_t::MEDIUM

#define ADC_MAX_READING  (4096 * 8)  // oversample 12bit adc 8 times
#define ADC_VDD_MV        3300       // ADC max reading millivolts

#define POW_PD_EXT 3
#define POW_CH224 // Voltage selected with the CFG2 and CFG3 pins
// CH224K level: 0 to 3 for 9V, 12V, 15V, 20V, 4 for auto
#define QC_VOLTAGE_MIN     0
#define QC_VOLTAGE_MAX     4
#define QC_VOLTAGE_STEP    1
#define QC_VOLTAGE_DEFAULT 4
#define DC_MIN_VOLTAGE_X10 75 // 9V can be selected, leave a margin for the voltage drop
#define USB_PD_TIMEOUT     0  // No PD stack (setting unused)
#define POW_DC

// Deriving the Voltage div:
// Vin_max = (3.3*(r1+r2))/(r2)
// vdiv = (32768*4)/(vin_max*10)

#define ACCEL_KXTJ3

#define MIN_CALIBRATION_OFFSET 0   // Min value for calibration
#define SOLDERING_TEMP         320 // Default soldering temp is 320.0 °C
#define MAX_TEMP_C             450 // Max soldering temp selectable °C
#define MAX_TEMP_F             850 // Max soldering temp selectable °F
#define MIN_TEMP_C             10  // Min soldering temp selectable °C
#define MIN_TEMP_F             50  // Min soldering temp selectable °F
#define MIN_BOOST_TEMP_C       250 // The min settable temp for boost mode °C
#define MIN_BOOST_TEMP_F       480 // The min settable temp for boost mode °F

#define FILTER_DISPLAYED_TIP_TEMP   8


#define VOLTAGE_DIV        540 // Default divider, see getInputVoltageX10
#define CALIBRATION_OFFSET 0   // Default adc offset in uV

#define USB_PD_VMAX        20 // Maximum voltage for PD to negotiate
#define MAX_POWER_LIMIT    100
#define POWER_LIMIT_STEPS  5

#define HARDWARE_MAX_WATTAGE_X10 1000    // 100W
#define ENFORCE_HARDWARE_MAX_WATTAGE 1 // Always cap the PID output at HARDWARE_MAX_WATTAGE_X10

#define TIP_CONTROL_PI_FF            // PI with feedforward and filtered derivative
#define TIP_POWER_DITHER             // Carry the PWM rounding error to the next cycle
#define TIP_UV_PER_C            26   // Approximate thermocouple slope
#define TIP_THERMAL_MASS        0    // Not used for PI
#define TIP_THERMAL_INERTIA     0    // Not used for PI
#ifdef MODEL_HS02A
#define OP_AMP_GAIN_STAGE       52   // 1 + 51k / 1k
#define TIP_RESISTANCE          25   // C245 is around 2.5R
#define POWER_LIMIT             60   // Default limit in watts
#define TIP_PI_FF_KP            2000 // mW per C
#define TIP_PI_FF_KI            300  // mW per C per second
#define TIP_PI_FF_KD            800  // mW per C/s
#define TIP_PI_FF_HOLD          11000 // uW per C above ambient
#define TIP_PI_FF_MAX_INTEGRAL  10000 // mW
#define TIP_PI_FF_D_FILTER_MS   100
#define TIP_HOLDOFF_TICKS       3    // 193us TIM2 ticks from the power pulse end to the cycle end. The ADC starts one tick before the end.
#endif
#ifdef MODEL_HS02B
// Effective gain for TIP_UV_PER_C, from the stock V2.0.1 table: 219 counts at 340C above ambient.
// The same method gives 52 for the HS02A. Reads about 20C low at 265C.
#define OP_AMP_GAIN_STAGE       20
#define TIP_RESISTANCE          20   // C210 is around 2.0R
#define POWER_LIMIT             50   // Default limit in watts
// C210 has about 1/3 of the C245 thermal mass, so the gains are lower
#define TIP_PI_FF_KP            1000 // mW per C
#define TIP_PI_FF_KI            150  // mW per C per second
#define TIP_PI_FF_KD            400  // mW per C/s
#define TIP_PI_FF_HOLD          4200 // uW per C above ambient. Measured: 1.2W at 320C.
#define TIP_PI_FF_MAX_INTEGRAL  5000 // mW
// The reading is noisy: 1.5C per ADC count per sample. The longer D filter reduces the noise in the D term.
// The higher approach rate lets the integral run near the target.
#define TIP_PI_FF_D_FILTER_MS   300
#define TIP_PI_FF_APPROACH_RATE 30   // C per second
// 0.4ms after the power pulse the amplifier is still recovering and the reading is about 20C high
#define TIP_HOLDOFF_TICKS       8
#endif
#define TIP_RESISTANCE_MEASURE       // Show the measured tip resistance in the debug menu
#define TIP_RESISTANCE_MEASURE_COLD // Full current pulse at boot, can reset a weak supply

#define FLASH_LOGOADDR      (0x08000000 + (122 * 1024)) // 2KB, ends at 0x0801F000
#define SETTINGS_START_PAGE (0x08000000 + (120 * 1024))

#define BUZZER_SETTING 1    // Buzzer on/off user setting
#define BUZZER_FREQ    4000 // Hz
#define BUZZER_MAX_MS  400  // Stop the buzzer after this time
#define BUZZER_RAMP_MS 40   // Linear ramp-up and ramp-down of the pulse width
#define BUZZER_HIGH_US 29   // Pulse width after the ramp. At 11.6% duty the fundamental is 9dB below a 50% square wave.

#define LCD_160x80          1
#define OLED_128x32         1 // UI size, shown in the middle of the LCD
