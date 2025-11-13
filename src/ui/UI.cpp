#include "UI.h"
#include "../config/Config.h"
#include "heltec.h"

// Heltec font symbols come from the display lib
extern const uint8_t ArialMT_Plain_10[];
extern const uint8_t ArialMT_Plain_24[];

static inline uint32_t ms32() { return millis(); }
static inline float toFeet(float meters) { return meters * 3.280839895f; }

static float easeInOut(float p) {
  if (p < 0) p = 0; if (p > 1) p = 1;
  return p * p * (3.0f - 2.0f * p);
}

void UI::begin() {
  // Ensure OLED rail is powered (Heltec V3)
  pinMode(VEXT_PIN, OUTPUT);
  digitalWrite(VEXT_PIN, LOW);
  delay(50);

  // Heltec: DisplayEnable=true, LoRaEnable=false, SerialEnable=true, PABOOST=true, 115200
  Heltec.begin(true, false, true, true, 115200);

  Heltec.display->clear();
  Heltec.display->setFont(ArialMT_Plain_10);
  Heltec.display->display();

  state_ = UiState::FACE;
  stateStartMs_   = ms32();
  lastActivityMs_ = stateStartMs_;
}

void UI::setState(UiState s) {
  state_ = s;
  stateStartMs_   = ms32();
  lastActivityMs_ = stateStartMs_;
}

void UI::forceStateStartNow() {
  stateStartMs_   = ms32();
  lastActivityMs_ = stateStartMs_;
}

void UI::poke() {
  lastActivityMs_ = ms32();
}

bool UI::isHot(float f) const  { return (!isnan(f) && f > HOT_F_THRESHOLD); }
bool UI::isCold(float f) const { return (!isnan(f) && f < COLD_F_THRESHOLD); }

int UI::centeredX(const String& txt, const uint8_t* font, int xoff) {
  Heltec.display->setFont(font);
  Heltec.display->setTextAlignment(TEXT_ALIGN_LEFT);
  int w = Heltec.display->getStringWidth(txt);
  return (128 - w) / 2 + xoff;
}

// Wake banner shown after deep-sleep wakes if configured in Config.h
void UI::showBanner(const String& line1, const String& line2, uint32_t ms) {
  // Guard: nothing to show or zero duration
  if (ms == 0) return;
  const bool has1 = !line1.isEmpty();
  const bool has2 = !line2.isEmpty();
  if (!has1 && !has2) return;

  const bool twoLines = (has1 && has2);
  const uint32_t start = millis();

  while (millis() - start < ms) {
    Heltec.display->clear();
    Heltec.display->setFont(ArialMT_Plain_10);

    if (twoLines) {
      // Two-line layout (approx 10px tall font → space 12px apart)
      int x1 = centeredX(line1, ArialMT_Plain_10, 0);
      int x2 = centeredX(line2, ArialMT_Plain_10, 0);
      Heltec.display->drawString(x1, 22, line1);
      Heltec.display->drawString(x2, 36, line2);
    } else if (has1) {
      // Single-line layout (center vertically)
      int x = centeredX(line1, ArialMT_Plain_10, 0);
      Heltec.display->drawString(x, 28, line1);
    } else {
      // Only line2 is provided — still valid
      int x = centeredX(line2, ArialMT_Plain_10, 0);
      Heltec.display->drawString(x, 28, line2);
    }

    Heltec.display->display();
    delay(16);
  }
}

void UI::drawDataScene(int xoff, float f, float c, float alt_m) {
  const bool useImperial = (unitSystem_ == UnitSystem::IMPERIAL);
  const bool primaryTemp = PRIMARY_TEMP_DISPLAY;

  // ---- Precompute temperature strings ----
  const String fStr = isnan(f) ? "--.- F" : (String(f, 1) + " F");
  const String cStr = isnan(c) ? "--.- C" : (String(c, 1) + " C");

  // ---- Precompute elevation strings from meters (single source of truth) ----
  String elevFeetStr, elevMetersStr;
  if (isnan(alt_m)) {
    elevFeetStr   = "--'";
    elevMetersStr = "--.-m";
  } else {
    const float alt_ft_f = alt_m * 3.2808399f;
    const int   alt_ft_i = (int)(alt_ft_f + (alt_ft_f >= 0 ? 0.5f : -0.5f)); // round float to nearest int. observed really bizarre numbers with builtin lround.
    elevFeetStr = String(alt_ft_i) + "'"; // e.g.,  1231'
    elevMetersStr = String(alt_m, 1) + "m"; // e.g., 410.3m
  }

  // ----- Title + primary value (center) -----
  String title, primaryVal;
  if (primaryTemp) {
    title = "Temperature";
    primaryVal = useImperial ? fStr : cStr;
  } else {
    title = useImperial ? "Elevation" : "Altitude";
    primaryVal = useImperial ? elevFeetStr : elevMetersStr;
  }

  // Title (top)
  Heltec.display->setFont(ArialMT_Plain_10);
  int x = centeredX(title, ArialMT_Plain_10, xoff);
  Heltec.display->setTextAlignment(TEXT_ALIGN_LEFT);
  Heltec.display->drawString(x, 0, title);

  // Primary big (center)
  Heltec.display->setFont(ArialMT_Plain_24);
  x = centeredX(primaryVal, ArialMT_Plain_24, xoff);
  Heltec.display->drawString(x, 18, primaryVal);

  // ----- Secondary row(s) at bottom -----
  Heltec.display->setFont(ArialMT_Plain_10);

  if (primaryTemp) {
    // Bottom-right: Elevation/Altitude label + value
    Heltec.display->setTextAlignment(TEXT_ALIGN_RIGHT);
    Heltec.display->drawString(127 + xoff, 42, useImperial ? "elevation" : "altitude");
    Heltec.display->drawString(127 + xoff, 54, useImperial ? elevFeetStr : elevMetersStr);

    // Bottom-left: the OTHER temperature if enabled
    if (SHOW_BOTH_TEMPS) {
      Heltec.display->setTextAlignment(TEXT_ALIGN_LEFT);
      Heltec.display->drawString(0 + xoff, 54, useImperial ? cStr : fStr);
    }
  } else {
    // Primary is elevation/altitude; temperature to bottom-right (primary unit)
    Heltec.display->setTextAlignment(TEXT_ALIGN_RIGHT);
    Heltec.display->drawString(127 + xoff, 54, useImperial ? fStr : cStr);

    // Optional other temp bottom-left
    if (SHOW_BOTH_TEMPS) {
      Heltec.display->setTextAlignment(TEXT_ALIGN_LEFT);
      Heltec.display->drawString(0 + xoff, 54, useImperial ? cStr : fStr);
    }
  }

  // Reset alignment
  Heltec.display->setTextAlignment(TEXT_ALIGN_LEFT);
}


void UI::render(float f, float c, float alt_m) {
  Heltec.display->clear();

  int faceX = 0;
  int tempX = 128;

  switch (state_) {
    case UiState::FACE: faceX = 0;    tempX = 128; break;
    case UiState::TEMP: faceX = -128; tempX = 0;   break;
    case UiState::SLIDE_TO_TEMP: {
      float p = easeInOut((ms32() - stateStartMs_) / float(SLIDE_MS));
      faceX = int(-128.0f * p);
      tempX = faceX + 128;
      break;
    }
    case UiState::SLIDE_TO_FACE: {
      float p = easeInOut((ms32() - stateStartMs_) / float(SLIDE_MS));
      tempX = int(128.0f * p);
      faceX = tempX - 128;
      break;
    }
    case UiState::AWAKENING:
    case UiState::GOING_TO_SLEEP:
      faceX = 0; tempX = 128;
      break;
  }

  // Draw layers
  Face::tick();

  if (state_ == UiState::AWAKENING) {
    Face::drawAwakening(faceX, stateStartMs_, AWAKENING_MS + AWAKENING_LINGER_MS);
  } else if (state_ == UiState::GOING_TO_SLEEP) {
    Face::drawGoingToSleep(faceX, stateStartMs_, GOING_TO_SLEEP_MS);
  } else {
    Emotion e = Emotion::Neutral;
    if (isHot(f))       e = Emotion::Hot;
    else if (isCold(f)) e = Emotion::Cold;

    Face::draw(faceX, e);
    drawDataScene(tempX, f, c, alt_m);
  }

  Heltec.display->display();
}

void UI::step() {
  switch (state_) {
    case UiState::AWAKENING: {
      const uint32_t total = AWAKENING_MS + AWAKENING_LINGER_MS;
      if (ms32() - stateStartMs_ >= total) setState(UiState::FACE);
      break;
    }
    case UiState::GOING_TO_SLEEP:
      if (ms32() - stateStartMs_ >= GOING_TO_SLEEP_MS) setState(UiState::FACE);
      break;

    case UiState::FACE:
      if (ms32() - stateStartMs_ >= FACE_SHOW_MS) setState(UiState::SLIDE_TO_TEMP);
      break;

    case UiState::SLIDE_TO_TEMP:
      if (ms32() - stateStartMs_ >= SLIDE_MS) setState(UiState::TEMP);
      break;

    case UiState::TEMP:
      if (ms32() - stateStartMs_ >= MEASUREMENTS_SHOW_MS) setState(UiState::SLIDE_TO_FACE);
      break;

    case UiState::SLIDE_TO_FACE:
      if (ms32() - stateStartMs_ >= SLIDE_MS) setState(UiState::FACE);
      break;
  }
}

void UI::playAwakeningOnce() { setState(UiState::AWAKENING); }
void UI::playGoingToSleepOnce() { setState(UiState::GOING_TO_SLEEP); }
