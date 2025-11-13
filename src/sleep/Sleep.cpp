#include "Sleep.h"
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include "../config/Config.h"
#include "../ui/Face.h"
#include "heltec.h"

namespace {

void renderGoingToSleepAnim(uint32_t durationMs) {
  const uint32_t start = ms();
  while ((ms() - start) < durationMs) {
    Heltec.display->clear();
    // No slide/temperature overlay during the sleep animation:
    Face::drawGoingToSleep(/*xoff=*/0, /*startMs=*/start, /*durationMs=*/durationMs);
    Heltec.display->display();
    delay(16);
  }

  // Short linger frame (fully closed eyes with drifting Z’s already shown)
  Heltec.display->clear();
  Heltec.display->display(); // OLED off content -> reduces ghosting while sleeping
}

} // namespace

void Sleep::enterDeepSleepSeconds(uint32_t seconds) {
  renderGoingToSleepAnim(GOING_TO_SLEEP_MS);

  pinMode(VEXT_PIN, OUTPUT);
  digitalWrite(VEXT_PIN, HIGH); // VEXT OFF
  delay(2); // let the rail settle before RTC reconfig

  // If this GPIO supports RTC hold, lock the level HIGH across deep sleep.
  if (rtc_gpio_is_valid_gpio((gpio_num_t)VEXT_PIN)) {
    rtc_gpio_init((gpio_num_t)VEXT_PIN);
    rtc_gpio_set_direction((gpio_num_t)VEXT_PIN, RTC_GPIO_MODE_OUTPUT_ONLY);
    rtc_gpio_set_level((gpio_num_t)VEXT_PIN, 1);   // HIGH = off
    rtc_gpio_hold_en((gpio_num_t)VEXT_PIN);
  }

  // Configure wake sources: button (active LOW) and optional timer
  pinMode((int)BUTTON_PIN, INPUT_PULLUP);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_ext0_wakeup(BUTTON_PIN, 0); // wake on LOW

  if (seconds > 0) {
    esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);
  }

  esp_deep_sleep_start(); // never returns
}