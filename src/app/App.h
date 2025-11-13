#pragma once
#include <Arduino.h>
#include "../ui/UI.h"
#include "../sensors/Sensor.h"
#include "../config/Config.h"

class App {
public:
  void setup();
  void loop();

private:
  UI ui_;
  Sensor sensor_;
  uint32_t lastLoopMs_ = 0;

  bool buttonActiveLOW() const {
    return digitalRead((int)BUTTON_PIN) == LOW;
  }
};