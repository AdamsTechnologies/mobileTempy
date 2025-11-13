#pragma once
#include <Arduino.h>



// --------- Calibration (pick ONE) ---------
static constexpr float SEA_LEVEL_HPA   = 0.0f;   // e.g., 1018.6f  (set > 870 && < 1085 to enable)
static constexpr float SITE_ALTITUDE_M = 125.6f;   // e.g., 125.6f set in meters.

// --------- Display behavior ---------
// Intro banner shown after each wake if non-empty; Make a customized note or clear to remove.
static constexpr char     INTRO_MSG_LINE_1[]  = "Olivia"; // "Your custom message"  or "" to disable
static constexpr char     INTRO_MSG_LINE_2[]  = "Papa loves you."; 
static constexpr uint32_t INTRO_MSG_MS = 1500;          // ms; 0 to disable

// Default measurement system and display behavior
enum class UnitSystem : uint8_t { IMPERIAL = 0, METRIC = 1 };
static constexpr UnitSystem UNIT_OF_MEASUREMENT = UnitSystem::IMPERIAL; // set to Imperial or Metric.

static constexpr bool PRIMARY_TEMP_DISPLAY = true; // false = Elevation/altitude is primary (center), temperature shows secondary (bottom corners).
static constexpr bool SHOW_BOTH_TEMPS = true; // If true, show both °F and °C (the secondary one on the bottom-left corner)
// Optional smoothing of altitude 1=off, 3-5 is good. rolling average applied to altitude readings to keep the number from jittering around.
static constexpr uint8_t ALT_SMOOTH_WINDOW = 4;

// --------- I2C & pins (Heltec WiFi Kit 32 V3) ---------
static constexpr uint8_t    I2C_SDA    = 19;           // external sensor bus
static constexpr uint8_t    I2C_SCL    = 20;
static constexpr int        VEXT_PIN   = 21;           // OLED/sensor rail, ACTIVE-LOW
static constexpr gpio_num_t BUTTON_PIN = GPIO_NUM_0;   // BOOT button, active-LOW

// --------- BMP280 addresses ---------
static constexpr uint8_t BMP_ADDR_PRIMARY   = 0x76;
static constexpr uint8_t BMP_ADDR_SECONDARY = 0x77;

// --------- UI timings (ms) ---------
static constexpr uint32_t SLIDE_MS            = 350; // slide from face <-> data animation time
static constexpr uint32_t FACE_SHOW_MS        = 10000; // miliseconds: How long to display the face animations before transitioning
static constexpr uint32_t MEASUREMENTS_SHOW_MS = 5000; // miliseconds: sensor data shows
static constexpr uint32_t AWAKENING_MS        = 900; // miliseconds: awake emote animation time
static constexpr uint32_t AWAKENING_LINGER_MS = 700; // miliseconds: awake emote linger
static constexpr uint32_t GOING_TO_SLEEP_MS   = 1100; // miliseconds: sleep emote animation time

// --------- Sleep behavior ---------
static constexpr uint32_t IDLE_SLEEP_MS   = 20000; // idle -> sleep
static constexpr uint32_t AWAKE_MIN_MIN   = 1;      // awake window (minutes, inclusive)
static constexpr uint32_t AWAKE_MAX_MIN   = 3;
static constexpr float    SLEEP_RATIO_MIN = 0.6f;   // sleep length = lastAwake * random ratio
static constexpr float    SLEEP_RATIO_MAX = 1.4f;
static constexpr uint32_t BUTTON_LINGER_SECS = 8;   // extend awake after tap/hold

// --------- Temperature thresholds (°F) for face mood ---------
static constexpr float HOT_F_THRESHOLD  = 88.0f; // Adjust to your comfort levels. face will match your energy.
static constexpr float COLD_F_THRESHOLD = 55.0f;

// --------- Helpers ---------
static inline uint32_t ms() { return millis(); }
// uniform random in [a, b]
static inline uint32_t urand(uint32_t a, uint32_t b) { return a + (esp_random() % (b - a + 1)); }
