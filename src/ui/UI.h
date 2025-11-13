#pragma once
#include <Arduino.h>
#include "../config/Config.h"
#include "Face.h"

// Animation states
enum class UiState {
  FACE,
  TEMP,
  SLIDE_TO_TEMP,
  SLIDE_TO_FACE,
  AWAKENING,
  GOING_TO_SLEEP
};

class UI {
public:
  void begin();

  // altitude-aware render
  void render(float f, float c, float alt_m);

  void setState(UiState s);
  void step();
  void poke();
  void forceStateStartNow();

  void playAwakeningOnce();
  void playGoingToSleepOnce();

  void showBanner(const String& line1, const String& line2, uint32_t ms);
  void setUnitSystem(UnitSystem u) { unitSystem_ = u; }

  bool isHot(float f)  const;
  bool isCold(float f) const;

  uint32_t lastActivityMs() const { return lastActivityMs_; }

private:
  // helpers
  void drawDataScene(int xoff, float f, float c, float alt_m);
  int  centeredX(const String& txt, const uint8_t* font, int xoff);

  UiState  state_          = UiState::FACE;
  uint32_t stateStartMs_   = 0;
  uint32_t lastActivityMs_ = 0;

  UnitSystem unitSystem_ = UNIT_OF_MEASUREMENT;
};
