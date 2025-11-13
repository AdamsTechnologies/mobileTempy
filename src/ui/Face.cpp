#include "Face.h"
#include "heltec.h"
#include <math.h>
#include <esp_system.h>   // esp_random

static inline uint32_t ms() { return millis(); }
static inline long rnd(long a, long b) { return a + (long)(esp_random() % (uint32_t)(b - a + 1)); }

// state
Face::MouthExpr Face::mouth_ = Face::MouthExpr::CUTE;
uint32_t        Face::nextMouthChangeMs_ = 0;

// ---------- low-level primitives ----------
void Face::drawEyeCapsuleV(int cx, int cy, int w, int h, int xoff) {
  const int halfH = h / 2;
  const int r = max(1, w / 2);
  const int top = cy - halfH;
  const int bottom = cy + halfH;
  Heltec.display->setColor(WHITE);
  Heltec.display->fillRect(cx - r + xoff, top + r, w, h - 2 * r);
  Heltec.display->fillCircle(cx + xoff, top + r, r);
  Heltec.display->fillCircle(cx + xoff, bottom - r, r);
}

void Face::drawMouthFlat(int cx, int cy, int r, int xoff) {
  const int rr = max(6, r / 2);
  const int thickness = 3;
  Heltec.display->setColor(WHITE);
  for (int k = 0; k < thickness; ++k) {
    Heltec.display->drawLine(cx - rr + xoff, cy + k, cx + rr + xoff, cy + k);
  }
  Heltec.display->fillCircle(cx - rr + xoff, cy + 1, 1);
  Heltec.display->fillCircle(cx + rr + xoff, cy + 1, 1);
}

void Face::drawMouthPursed(int cx, int cy, int r, int xoff) {
  int pr = max(2, r / 3);
  Heltec.display->setColor(WHITE);
  Heltec.display->fillCircle(cx + xoff, cy, pr);
}

void Face::drawMouthCute(int cx, int cy, int r, int xoff) {
  int rr = max(6, r / 2);
  Heltec.display->setColor(WHITE);
  Heltec.display->drawCircle(cx + xoff, cy, rr);
  Heltec.display->setColor(BLACK);
  Heltec.display->fillRect(cx - (rr + 2) + xoff, 0, 2*(rr + 2), cy); // mask upper half
  Heltec.display->setColor(WHITE);
}

// ---------- base face + overlays ----------
void Face::drawBase(int xoff, bool eyesClosed, int eyeBright) {
  const uint32_t t = ms();

  // global face drift (your values)
  const int faceDX = (int)roundf(10.0f * sinf(t * (2.0f * PI / 7000.0f)));
  const int faceDY = (int)roundf( 4.0f * sinf(t * (2.0f * PI / 5300.0f)));

  const int cx   = 64 + faceDX;
  const int eyeY = 26 + faceDY;
  const int eyeDx = 24;
  const int Lx = cx - eyeDx;
  const int Rx = cx + eyeDx;

  const bool blink = !eyesClosed && ((t % 3000) < 120);

  // subtle wander
  const float rad = (t % 5000) * (2.0f * PI / 5000.0f);
  const int eyeOffsetX = (int)roundf(2.0f * sinf(rad));
  const int eyeOffsetY = (int)roundf(1.5f * sinf(rad * 1.7f));

  // cheeks pulse
  const bool blush = ((t / 500) % 2) == 0;

  // eye size modulated by "brightness"
  int EYE_W = 10 + eyeBright;
  int EYE_H = 20 + eyeBright * 2;

  if (eyesClosed || blink) {
    Heltec.display->drawLine(Lx - 8 + xoff, eyeY, Lx + 8 + xoff, eyeY);
    Heltec.display->drawLine(Rx - 8 + xoff, eyeY, Rx + 8 + xoff, eyeY);
  } else {
    drawEyeCapsuleV(Lx + eyeOffsetX, eyeY + eyeOffsetY, EYE_W, EYE_H, xoff);
    drawEyeCapsuleV(Rx + eyeOffsetX, eyeY + eyeOffsetY, EYE_W, EYE_H, xoff);
  }

  if (blush) {
    Heltec.display->fillCircle(Lx - 10 + xoff, eyeY + 6, 1);
    Heltec.display->fillCircle(Rx + 10 + xoff, eyeY + 6, 1);
  }

  // mouth (randomized style, chosen in tick())
  const int mouthCY = 50 + faceDY;
  const int mouthR  = 18;
  switch (mouth_) {
    case MouthExpr::FLAT:   drawMouthFlat   (cx, mouthCY, mouthR, xoff); break;
    case MouthExpr::PURSED: drawMouthPursed (cx, mouthCY - 2, mouthR, xoff); break;
    case MouthExpr::CUTE:   drawMouthCute   (cx, mouthCY - 2, 12, xoff); break;
  }

  // breathing pixel
  if (((t / 1000) % 2) == 0) {
    Heltec.display->setPixel(cx + xoff, 62);
  }
}

void Face::drawHotOverlay(int xoff) {
  // sweat drops
  static uint32_t nextDrop = 0;
  uint32_t now = ms();
  if (now >= nextDrop) {
    int num = (int)rnd(1, 4);
    for (int i = 0; i < num; ++i) {
      int x = 92 + rnd(-2, 3) + xoff;
      int y = 16 + rnd(-2, 3);
      Heltec.display->fillCircle(x, y, 1);
      Heltec.display->drawLine(x, y+2, x, y+4);
    }
    nextDrop = now + (uint32_t)rnd(1800, 3200);
  }
}

void Face::drawColdOverlay(int xoff) {
  uint32_t t = ms();
  int baseY = 18 + ((t / 250) % 2); // jitter
  for (int i = 0; i < 3; ++i) {
    int y = baseY + i * 6;
    Heltec.display->drawLine(8 + xoff, y, 14 + xoff, y+2);
    Heltec.display->drawLine(114 + xoff, y, 120 + xoff, y+2);
  }
}

// ---------- public API ----------
void Face::tick() {
  const uint32_t now = ms();
  if (now < nextMouthChangeMs_) return;

  // cycle among the three, avoid same twice
  MouthExpr candidates[3] = { MouthExpr::FLAT, MouthExpr::PURSED, MouthExpr::CUTE };
  int idx = (int)rnd(0, 2);
  MouthExpr prev = mouth_;
  mouth_ = candidates[idx];
  if (mouth_ == prev) mouth_ = candidates[(idx+1) % 3];

  nextMouthChangeMs_ = now + (uint32_t)rnd(1000, 2200);
}

void Face::draw(int xoff, Emotion e) {
  // neutral base
  drawBase(xoff, /*eyesClosed=*/false, /*eyeBright=*/0);
  // overlays
  switch (e) {
    case Emotion::Hot:  drawHotOverlay(xoff);  break;
    case Emotion::Cold: drawColdOverlay(xoff); break;
    case Emotion::Neutral: default: break;
  }
}

void Face::drawAwakening(int xoff, uint32_t startMs, uint32_t durationMs) {
  const uint32_t elapsed = ms() - startMs;
  float p = (durationMs == 0) ? 1.0f : (float)elapsed / (float)durationMs;
  if (p < 0) p = 0; if (p > 1) p = 1;

  // Split: first ~75% open-up; last ~25% linger/sparkle
  const float openP   = (p <= 0.75f) ? (p / 0.75f) : 1.0f;
  const float lingerP = (p > 0.75f) ? ((p - 0.75f) / 0.25f) : 0.0f;

  // Closed → bright-open eyes
  const bool eyesClosed = (openP < 0.20f);
  const int eyeBright = (int)roundf(3.0f * max(0.0f, openP - 0.20f) / 0.80f);

  // Start flat, morph to cute mid-way (temporary)
  MouthExpr save = mouth_;
  mouth_ = (openP < 0.50f) ? MouthExpr::FLAT : MouthExpr::CUTE;

  drawBase(xoff, eyesClosed, eyeBright);

  // Tiny sparkle near right eye during linger (cheap pixels/line)
  if (lingerP > 0.0f) {
    const int sx = 90 + xoff;
    const int sy = 18;
    Heltec.display->setPixel(sx,     sy);
    Heltec.display->setPixel(sx + 1, sy - 1);
    Heltec.display->drawLine(sx, sy, sx + 2, sy - 2);
  }

  mouth_ = save; // restore cycler choice
}

void Face::drawGoingToSleep(int xoff, uint32_t startMs, uint32_t durationMs) {
  const uint32_t elapsed = ms() - startMs;
  float p = (durationMs == 0) ? 1.0f : (float)elapsed / (float)durationMs;
  if (p < 0) p = 0; if (p > 1) p = 1;

  const bool eyesClosed = (p > 0.7f);
  drawBase(xoff, eyesClosed, /*eyeBright=*/0);

  // drifting Z’s up/right
  const int zcount = 2;
  for (int i = 0; i < zcount; ++i) {
    int base = (int)(p * 20) + i * 8;
    Heltec.display->drawString(92 + xoff + i*6, 8 - base, "Z");
  }
}