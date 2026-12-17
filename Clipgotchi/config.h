// ============================================================================
//  Clipgotchi — hardware and tuning settings
//  Board: Seeed XIAO ESP32S3 + Adafruit 0.96" 160x80 TFT (3533)
// ============================================================================
#pragma once
#include <Arduino.h>

// ---- Pins (match the wiring diagram) ---------------------------------------
#define PIN_LADDER   D0   // vol-, vol+, back, next on one resistor ladder
#define PIN_OK       D1   // the button on its own pin — also the only one that wakes from sleep
#define DIRECT_BUTTON BDOWN  // what that button does: VOL- (your wiring). Default was BOK
#define PIN_SPK      D2   // PWM audio -> 1k -> 2N3904 base
#define PIN_BATT     D3   // battery divider (2 x 1M)
#define PIN_TFT_DC   D4
#define PIN_PWR      D5   // LOW = screen + SD powered (BC327 high-side switch)
#define PIN_TFT_CS   D6
#define PIN_SD_CS    D7   // "CCS" on the Adafruit board
#define PIN_SCK      D8
#define PIN_MISO     D9   // "SO"
#define PIN_MOSI     D10  // "SI"
#define WAKE_GPIO    GPIO_NUM_2   // must be PIN_OK's GPIO number: D0=1 D1=2 D2=3 D3=4 D4=5 D5=6
                                  // (only D0-D5 can wake the board; D6-D10 can't)

// ---- Display ---------------------------------------------------------------
// The 3533 has had two screen panels. Newer boards (push-pull microSD slot) need
// INITR_MINI160x80_PLUGIN; older ones (push-push slot) need INITR_MINI160x80.
// The wrong one shows random pixels along the edges and a shifted picture.
#define TFT_INIT       INITR_MINI160x80_PLUGIN
// Colour inversion, if the picture looks like a photo negative (white background):
//   -1 = leave it as TFT_INIT sets it (default)
//    1 = force inversion on      0 = force inversion off
// If it looks wrong on -1, try 1, then 0. The background should be dark navy.
#define TFT_INVERT     -1
#define TFT_ROTATION   3          // use 1 if the picture is upside down
#define TFT_SPI_HZ     40000000
#define SD_SPI_HZ      20000000
#define SCREEN_W       160
#define SCREEN_H       80

// ---- Button ladder (mV at PIN_LADDER) --------------------------------------
// 10k pull-up to 3V3. Each button connects PIN_LADDER to GND through its own
// resistor, which gives it its own voltage ("step"):
//   step 0: no resistor ~0 mV | step 1: 2.2k ~600 mV | step 2: 4.7k ~1050 mV | step 3: 10k ~1650 mV
// Nothing pressed reads 3100+ mV.
//
// Rebinding: say which button you wired on each step. Use BDOWN (VOL-), BUP (VOL+),
// BBACK, BNEXT, BOK, or BN for a step with no button. Each button should appear once
// across the ladder and DIRECT_BUTTON.
#define LADDER_STEP_0       BUP     // straight to GND: VOL+
#define LADDER_STEP_1       BBACK   // through 2.2k: BACK
#define LADDER_STEP_2       BOK     // through 4.7k: OK
#define LADDER_STEP_3       BNEXT   // through 10k: NEXT
// Where one step ends and the next begins (mV). Only change these if your
// resistors are different values; DEBUG_LADDER shows the real readings.
#define LADDER_STEP0_MAX    300
#define LADDER_STEP1_MAX    825
#define LADDER_STEP2_MAX    1350
#define LADDER_STEP3_MAX    2400
#define DEBUG_LADDER        0       // 1 = print every press (mV and step) to Serial Monitor

// ---- Breadboard testing ----------------------------------------------------
// Set a part to 0 until it is wired, so the firmware doesn't read a floating pin
// (a floating D0 makes phantom button presses; a floating D3 can look like a flat
// battery and keep sending it to sleep).
#define HAS_BUTTON_LADDER  1   // VOL-, VOL+, BACK, NEXT on D0
#define HAS_BATTERY_SENSE  1   // 2 x 1M divider on D3 (0 = assume USB power)
#define SERIAL_CONTROLS    1   // press buttons from Serial Monitor: w s a d e, l = hold OK

// ---- Audio -----------------------------------------------------------------
#define PWM_HZ        62500       // PWM carrier, well above hearing
#define BEEP_DUTY_MAX 60          // keeps UI chirps quiet and low-current

// ---- Battery ---------------------------------------------------------------
#define BATT_DIVIDER  2.0f
#define LOW_BATT_MV   3350        // go to sleep below this
#define NO_BATT_MV    2500        // below this we assume USB-only power

// ---- Battery test (temporary) ----------------------------------------------
// Settings > Battery test: drain or charge runs logged to /battlog on the SD card.
// Set to 0 to remove it from the firmware before the final players ship.
#define BATTERY_TEST   1
#define BT_LOG_SECS    30          // one log line every 30 s
#define BT_CUTOFF_MV   3400        // drain tests stop here (about 5%), well above harm
#define BT_FULL_MINS   30          // charge test: "full" after this long at 4.15 V+
// Phone-style percentage: the voltage dips while the player is busy, so these
// are added back before working out the percentage. They are estimates: if the
// percentage reads low while a clip plays or WiFi is on, raise them a little.
#define SAG_PLAYBACK_MV  50
#define MIN_UPDATE_PCT   30   // firmware updates need at least this much battery (or USB power)
#define SAG_WIFI_MV      60
// Charging is worked out from the battery voltage (see chargeDetect in the .ino):
#define CHG_STEP_MV    20          // a jump this big between readings = plugged in or unplugged
#define CHG_FULL_MV    4150        // at or above this and steady while plugged in = full
#define CHG_RISE_MV    40          // how much the charger lifts the reading while charging

// ---- WiFi upload -----------------------------------------------------------
#define AP_PASS       "clips1234" // change me (8+ characters)
#define WIFI_IDLE_MS  (10UL * 60UL * 1000UL)
// Lower transmit power cuts the current surge when WiFi starts (a surge can reset
// the board on a weak supply). The phone is right next to it, so this is plenty.
// Options: WIFI_POWER_2dBm ... WIFI_POWER_8_5dBm ... WIFI_POWER_19_5dBm (full)
#define WIFI_TX_POWER WIFI_POWER_8_5dBm

// ---- Online updates (Settings > Update online) ------------------------------
// Where the player looks for new versions: update.json from tools/make_update.py,
// published somewhere public, e.g. your GitHub repo's raw file. Online updates
// stay off until this is set AND update_key.h has your public key (see README 8b).
#define UPDATE_MANIFEST_URL "https://raw.githubusercontent.com/StevonS/clipgotchi/main/update.json"

// ---- Pet -------------------------------------------------------------------
#define FUN_DECAY_S   600         // lose 1 fun every 10 minutes (Normal; Relaxed is half as fast, Needy twice)
#define FUN_PER_CLIP  15
#define XP_PER_LEVEL  5

// ---- Helpers ---------------------------------------------------------------
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
