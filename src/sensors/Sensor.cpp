#include "Sensor.h"
#include "config/Config.h"

#include <Wire.h>
#include <Adafruit_BMP280.h>
#include <math.h>

// -----------------------------------------------------------------------------
// Persist sea-level pressure across deep sleep (clears on true power loss)
// -----------------------------------------------------------------------------
RTC_DATA_ATTR float rtc_seaLevel_hPa = NAN;

static Adafruit_BMP280* bmp = nullptr;
static inline uint32_t now_ms() { return millis(); }

// ------------------ Calibration API ------------------
void Sensor::setSeaLevelHpa(float hPa) {
  if (hPa > 870.0f && hPa < 1085.0f) {
    seaLevel_hPa_ = hPa;
    hasCal_ = true;
    rtc_seaLevel_hPa = seaLevel_hPa_;  // survive deep sleep
    Serial.printf("[CAL] SLP set runtime: %.2f hPa (RTC updated)\n", seaLevel_hPa_);
  }
}

void Sensor::setKnownAltitudeMeters(float m) {
  if (m > -500.0f && m < 9000.0f && bmp) {
    // derive sea-level pressure from current station pressure + known altitude
    const float station_hPa = bmp->readPressure() / 100.0f;
    seaLevel_hPa_ = bmp->seaLevelForAltitude(m, station_hPa);
    hasCal_ = true;
    rtc_seaLevel_hPa = seaLevel_hPa_;  // survive deep sleep
    Serial.printf("[CAL] From known altitude %.1f m -> SLP=%.2f hPa (RTC updated)\n",
                  m, seaLevel_hPa_);
  }
}

void Sensor::tareAltitude() {
  baseAlt_m_  = lastAlt_m_;   // current absolute altitude becomes zero reference
  deltaAlt_m_ = 0.0f;
}

// ------------------ Lifecycle ------------------
bool Sensor::begin(TwoWire* bus) {
  bus_ = bus;
  if (!bus_) { has_ = false; return false; }

  static Adafruit_BMP280 bmpInst(bus_);
  bmp = &bmpInst;

  if (!(bmp->begin(BMP_ADDR_PRIMARY) || bmp->begin(BMP_ADDR_SECONDARY))) {
    has_ = false;
    return false;
  }

  // 5-arg API (modern Adafruit_BMP280)
  bmp->setSampling(
    Adafruit_BMP280::MODE_NORMAL,
    Adafruit_BMP280::SAMPLING_X2,     // temperature oversampling
    Adafruit_BMP280::SAMPLING_X16,    // pressure oversampling
    Adafruit_BMP280::FILTER_X16,      // strong IIR
    Adafruit_BMP280::STANDBY_MS_63    // ~62.5 ms
  );

  // --- STRICT ORDER for initial calibration ---
  // 1) RTC SLP (from previous run) wins
  if (!isnan(rtc_seaLevel_hPa) && rtc_seaLevel_hPa > 870.0f && rtc_seaLevel_hPa < 1085.0f) {
    seaLevel_hPa_ = rtc_seaLevel_hPa;
    hasCal_ = true;
    Serial.printf("[CAL] From RTC SLP=%.2f hPa\n", seaLevel_hPa_);
  }
  // 2) Config SEA_LEVEL_HPA (static QNH) next
  else if (SEA_LEVEL_HPA > 870.0f && SEA_LEVEL_HPA < 1085.0f) {
    seaLevel_hPa_ = SEA_LEVEL_HPA;
    hasCal_ = true;
    rtc_seaLevel_hPa = seaLevel_hPa_;  // seed RTC
    Serial.printf("[CAL] From Config SEA_LEVEL_HPA=%.2f hPa (RTC seeded)\n", seaLevel_hPa_);
  }
  // 3) Config SITE_ALTITUDE_M (derive SLP once) last
  else if (SITE_ALTITUDE_M > 0.0f) {
    const float station_hPa = bmp->readPressure() / 100.0f;
    seaLevel_hPa_ = bmp->seaLevelForAltitude(SITE_ALTITUDE_M, station_hPa);
    hasCal_ = true;
    rtc_seaLevel_hPa = seaLevel_hPa_;  // seed RTC
    Serial.printf("[CAL] From Config SITE_ALTITUDE_M=%.2f m -> SLP=%.2f hPa (RTC seeded)\n",
                  SITE_ALTITUDE_M, seaLevel_hPa_);
  }
  // 4) Fallback ISA
  else {
    Serial.printf("[CAL] Uncalibrated (ISA 1013.25 hPa)\n");
  }

  has_ = true;
  lastReadMs_ = 0;
  lastC_ = lastF_ = lastP_hPa_ = lastAlt_m_ = deltaAlt_m_ = NAN;
  altBufSize_ = 0;
  altBufIdx_  = 0;

  // Debug: show initial computed altitude at boot for sanity
  const float p_hPa_dbg = bmp->readPressure() / 100.0f;
  if (hasCal_ && p_hPa_dbg > 100.0f) {
    const float alt_dbg = 44330.0f * (1.0f - powf(p_hPa_dbg / seaLevel_hPa_, 0.190294957f));
    Serial.printf("[DBG] Boot: SLP=%.2f hPa, P=%.2f hPa, alt≈%.1f m\n",
                  seaLevel_hPa_, p_hPa_dbg, alt_dbg);
  }

  return true;
}

void Sensor::tick() {
  if (!has_) return;

  const uint32_t t = now_ms();
  if (t - lastReadMs_ < 750) return;
  lastReadMs_ = t;

  const float c     = bmp->readTemperature();
  const float p_hPa = bmp->readPressure() / 100.0f;

  lastC_     = c;
  lastF_     = isnan(c) ? NAN : (c * 9.0f / 5.0f + 32.0f);
  lastP_hPa_ = p_hPa;

  // Absolute altitude using current sea-level reference
  float alt_m;
  if (seaLevel_hPa_ > 870.0f && seaLevel_hPa_ < 1085.0f && !isnan(p_hPa)) {
    // barometric formula: 44330 * (1 - (P/P0)^(1/5.255))
    alt_m = 44330.0f * (1.0f - powf(p_hPa / seaLevel_hPa_, 0.190294957f));
  } else {
    alt_m = NAN;
  }

  // Optional smoothing
  const uint8_t win = ALT_SMOOTH_WINDOW > MAX_ALT_BUF ? MAX_ALT_BUF : ALT_SMOOTH_WINDOW;
  if (win <= 1 || isnan(alt_m)) {
    lastAlt_m_ = alt_m;
  } else {
    if (altBufSize_ < win) altBufSize_++;
    altBuf_[altBufIdx_] = alt_m;
    altBufIdx_ = (uint8_t)((altBufIdx_ + 1) % win);
    float sum = 0.0f;
    for (uint8_t i = 0; i < altBufSize_; ++i) sum += altBuf_[i];
    lastAlt_m_ = sum / altBufSize_;
  }

  // Δ-altitude relative to baseline
  if (!isnan(lastAlt_m_)) {
    if (isnan(baseAlt_m_)) baseAlt_m_ = lastAlt_m_;  // first run: set baseline
    deltaAlt_m_ = lastAlt_m_ - baseAlt_m_;
  } else {
    deltaAlt_m_ = NAN;
  }
}
