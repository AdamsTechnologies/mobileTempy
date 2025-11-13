#pragma once
#include <Arduino.h>
#include "../config/Config.h"
class TwoWire;

class Sensor {
public:
  // Bind to a specific I2C controller (e.g., TwoWire(1))
  bool begin(TwoWire* bus);

  // Periodic read (~750ms throttle)
  void tick();

  // Readouts
  float celsius()        const { return lastC_; }
  float fahrenheit()     const { return lastF_; }
  float pressureHpa()    const { return lastP_hPa_; }
  float altitudeM()      const { return lastAlt_m_; }
  float deltaAltitudeM() const { return deltaAlt_m_; }

  // Calibration state
  bool  hasSensor()      const { return has_; }
  bool  calibrated()     const { return hasCal_; }
  float seaLevelHpa()    const { return seaLevel_hPa_; }

  // Calibration controls (code/runtime only; no persistence)
  void  setSeaLevelHpa(float hPa);          // mode 1: user enters QNH
  void  setKnownAltitudeMeters(float m);    // mode 2: derive SLP from known site altitude
  void  tareAltitude();                     // mode 3: zero Δ-altitude to current point

private:
  bool has_           = false;
  bool hasCal_        = false;
  TwoWire* bus_       = nullptr;

  float lastC_        = NAN;
  float lastF_        = NAN;
  float lastP_hPa_    = NAN;
  float lastAlt_m_    = NAN;
  float deltaAlt_m_   = NAN;

  float seaLevel_hPa_ = 1013.25f;   // default fallback (ISA)
  float baseAlt_m_    = NAN;        // Δ-altitude baseline

  uint32_t lastReadMs_ = 0;

  // simple altitude smoothing ring buffer
  static constexpr uint8_t MAX_ALT_BUF = 10;
  float   altBuf_[MAX_ALT_BUF] = {0};
  uint8_t altBufSize_ = 0;
  uint8_t altBufIdx_  = 0;
};
