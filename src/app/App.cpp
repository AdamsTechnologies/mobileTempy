#include "App.h"
#include <Wire.h>
#include "heltec.h"
#include "sensors/Sensor.h"
#include "ui/UI.h"
#include "ui/Face.h"
#include "sleep/Sleep.h"
#include "config/Config.h"
#include <esp_sleep.h>

// -----------------------------------------------------------------------------
// Global externs
// -----------------------------------------------------------------------------
extern UI ui_;
extern Sensor sensor_;

// -----------------------------------------------------------------------------
// Local helpers / state
// -----------------------------------------------------------------------------
static bool buttonActiveLOW() {
  pinMode((int)BUTTON_PIN, INPUT_PULLUP);
  return digitalRead((int)BUTTON_PIN) == LOW;
}

static uint32_t awakeWindowStartMs = 0;
static uint32_t awakeWindowMs      = 0;
static uint32_t stayAwakeUntilMs   = 0; // button-linger holdoff

static void startNewAwakeWindow() {
  const uint32_t awakeMin = urand(AWAKE_MIN_MIN, AWAKE_MAX_MIN);
  awakeWindowMs = awakeMin * 60UL * 1000UL;
  awakeWindowStartMs = ms();
}

// -----------------------------------------------------------------------------
// Second I2C controller for external sensors
// -----------------------------------------------------------------------------
static TwoWire WireExt(1);  // Controller #1 (OLED uses default Wire)

// -----------------------------------------------------------------------------
// App lifecycle
// -----------------------------------------------------------------------------
void App::setup() {
  Serial.begin(115200);
  delay(100);

  // Power OLED rail early (active-LOW VEXT)
  pinMode(VEXT_PIN, OUTPUT);
  digitalWrite(VEXT_PIN, LOW);
  delay(50);

  // UI (initializes Heltec display on its own I2C bus)
  ui_.setUnitSystem(UNIT_OF_MEASUREMENT);
  ui_.begin();

  if (INTRO_MSG_MS > 0 &&
      ((INTRO_MSG_LINE_1[0] != '\0') || (INTRO_MSG_LINE_2[0] != '\0'))) {
    ui_.showBanner(INTRO_MSG_LINE_1, INTRO_MSG_LINE_2, INTRO_MSG_MS);
  }

  // Button
  pinMode((int)BUTTON_PIN, INPUT_PULLUP);

  // External sensor I2C (separate bus to avoid OLED conflict)
  WireExt.begin(I2C_SDA, I2C_SCL, 400000);
  WireExt.setTimeout(1000);

  if (!sensor_.begin(&WireExt)) {
    Serial.println("[WARN] No BMP sensor detected");
  } else {
    Serial.println("[INFO] Sensor initialized OK");
    // No NVS: calibration comes from Config.h at boot or runtime serial cmds
  }

  // Wake cause -> if button, hold awake briefly
  const auto wc = esp_sleep_get_wakeup_cause();
  const bool wokeFromButton = (wc == ESP_SLEEP_WAKEUP_EXT0 || wc == ESP_SLEEP_WAKEUP_EXT1);
  if (wokeFromButton) {
    stayAwakeUntilMs = ms() + BUTTON_LINGER_SECS * 1000UL;
  }

  ui_.setState(UiState::FACE);
  startNewAwakeWindow();
}

// -----------------------------------------------------------------------------
// Main loop
// -----------------------------------------------------------------------------
void App::loop() {
  // ---- Serial calibration commands (runtime only; no persistence) ----
  // slp=1018.6 | alt=152 | tare
  while (Serial.available()) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    if (!cmd.length()) break;

    if (cmd.startsWith("slp=")) {
      const float hPa = cmd.substring(4).toFloat();
      sensor_.setSeaLevelHpa(hPa);
      Serial.printf("[CAL] SLP set: %.2f hPa (runtime)\n", hPa);
    } else if (cmd.startsWith("alt=")) {
      const float m = cmd.substring(4).toFloat();
      sensor_.setKnownAltitudeMeters(m);
      Serial.printf("[CAL] Known altitude: %.1f m -> SLP=%.2f hPa (runtime)\n",
                    m, sensor_.seaLevelHpa());
    } else if (cmd.equalsIgnoreCase("tare")) {
      sensor_.tareAltitude();
      Serial.println("[CAL] Δ-altitude tared (runtime)");
    } else {
      Serial.println("[CAL] cmds: slp=<hPa> | alt=<m> | tare");
    }
  }

  // ---- Button handling: short vs long press ----
  static uint32_t pressStart = 0;
  const bool pressed = buttonActiveLOW();

  if (pressed && pressStart == 0) {
    pressStart = ms();
  } else if (!pressed && pressStart != 0) {
    const uint32_t held = ms() - pressStart;
    pressStart = 0;

    if (held > 800) {
      // Long hold -> deep sleep immediately
      digitalWrite(VEXT_PIN, HIGH);      // disable VEXT before sleep (active LOW)
      Sleep::enterDeepSleepSeconds(0);   // never returns
    } else {
      // Short tap -> show temp/alt, extend linger
      ui_.setState(UiState::SLIDE_TO_TEMP);
      ui_.poke();
      stayAwakeUntilMs = ms() + BUTTON_LINGER_SECS * 1000UL;
    }
  }

  // Continuous press -> keep awake
  if (pressed) {
    stayAwakeUntilMs = ms() + BUTTON_LINGER_SECS * 1000UL;
  }

  // ---- Sensor + UI ----
  sensor_.tick();
  ui_.step();
  ui_.render(sensor_.fahrenheit(), sensor_.celsius(), sensor_.altitudeM());
  delay(16); // ~60 FPS

  const uint32_t now = ms();

  // ---- Idle auto-sleep ----
  if ((now - ui_.lastActivityMs()) > IDLE_SLEEP_MS) {
    digitalWrite(VEXT_PIN, HIGH);        // disable VEXT before sleep
    Sleep::enterDeepSleepSeconds(0);
  }

  // ---- Respect linger period ----
  if (now < stayAwakeUntilMs) return;

  // ---- Time-based auto-sleep ----
  if ((now - awakeWindowStartMs) >= awakeWindowMs) {
    const float ratio = (float)urand((uint32_t)(SLEEP_RATIO_MIN * 100),
                                     (uint32_t)(SLEEP_RATIO_MAX * 100)) / 100.0f;
    const uint32_t lastAwakeMs = (now - awakeWindowStartMs);
    const uint32_t sleepSec    = (uint32_t)((lastAwakeMs * ratio) / 1000.0f);

    digitalWrite(VEXT_PIN, HIGH);        // disable VEXT before sleep
    Sleep::enterDeepSleepSeconds(sleepSec); // never returns
  }
}
