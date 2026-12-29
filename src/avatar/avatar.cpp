#include "avatar.h"

namespace {
constexpr uint16_t BG = TFT_BLACK;
constexpr uint16_t PURPLE = 0xA2DF;
constexpr uint16_t LAVENDER = 0xD75F;
constexpr uint16_t FACE = 0x2024;
constexpr uint16_t HALO = 0x39E7;
}

void Avatar::draw(TFT_eSPI &tft, int cx, int cy, uint32_t frame, Mood mood) {
  const int bob = (mood == Mood::Idle) ? ((frame / 8) % 2) : 0;
  const int y = cy + bob;
  const bool blink = (mood == Mood::Idle && (frame % 96) < 5);
  const int eyeH = blink ? 2 : (mood == Mood::Thinking ? 4 :
                    mood == Mood::Listening ? 10 : 7);

  // Compact neon portrait sized for the T-Embed 320x170 landscape display.
  tft.drawRoundRect(cx - 65, y - 74, 130, 148, 26, PURPLE);
  tft.drawRoundRect(cx - 61, y - 70, 122, 140, 23, LAVENDER);
  tft.drawCircle(cx, y - 3, 49, HALO);

  // Face silhouette and animated purple eyes.
  tft.fillRoundRect(cx - 37, y - 47, 74, 91, 30, FACE);
  tft.drawRoundRect(cx - 37, y - 47, 74, 91, 30, LAVENDER);
  tft.fillRoundRect(cx - 26, y - 18, 13, eyeH, 5, PURPLE);
  tft.fillRoundRect(cx + 13, y - 18, 13, eyeH, 5, PURPLE);

  // Mood-dependent mouth.
  tft.drawFastVLine(cx, y - 5, 13, LAVENDER);
  if (mood == Mood::Speaking) {
    const int mouthH = 7 + ((frame / 3) % 9);
    tft.drawRoundRect(cx - 12, y + 17, 24, mouthH, 5, PURPLE);
  } else if (mood == Mood::Happy) {
    tft.drawRoundRect(cx - 13, y + 18, 26, 12, 5, PURPLE);
    tft.drawFastHLine(cx - 8, y + 23, 16, LAVENDER);
  } else if (mood == Mood::Thinking) {
    tft.drawFastHLine(cx - 8, y + 24, 16, PURPLE);
  } else {
    tft.drawFastHLine(cx - 11, y + 24, 22, PURPLE);
  }

  // Slow scan highlight; no extra framebuffer is required.
  const int scanY = y - 62 + (frame % 48);
  tft.drawFastHLine(cx - 54, scanY, 108, HALO);
  (void)BG;
}
