#pragma once
#include <Arduino.h>

namespace Sleep {
  // Animate “going to sleep” and enter deep sleep for N seconds.
  // If seconds==0, sleep until button press only.
  void enterDeepSleepSeconds(uint32_t seconds);
}
