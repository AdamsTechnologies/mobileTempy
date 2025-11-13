#pragma once
#include <Arduino.h>

enum class Emotion { Neutral, Hot, Cold };

class Face {
public:
  static void tick();                    // mouth/expression cycler
  static void draw(int xoff, Emotion e); // normal face

  // NEW: animations (time-based)
  static void drawAwakening(int xoff, uint32_t startMs, uint32_t durationMs);
  static void drawGoingToSleep(int xoff, uint32_t startMs, uint32_t durationMs);

private:
  enum class MouthExpr { FLAT, PURSED, CUTE };

  static void drawEyeCapsuleV(int cx, int cy, int w, int h, int xoff);
  static void drawMouthFlat(int cx, int cy, int r, int xoff);
  static void drawMouthPursed(int cx, int cy, int r, int xoff);
  static void drawMouthCute(int cx, int cy, int r, int xoff);

  static void drawBase(int xoff, bool eyesClosed, int eyeBright /*0..3*/);
  static void drawHotOverlay(int xoff);
  static void drawColdOverlay(int xoff);

  static MouthExpr mouth_;
  static uint32_t  nextMouthChangeMs_;
};
