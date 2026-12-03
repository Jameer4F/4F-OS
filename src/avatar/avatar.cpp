#include "avatar.h"

namespace {
constexpr uint16_t BG = TFT_BLACK;
constexpr uint16_t CYAN = 0x07FF;
constexpr uint16_t PALE = 0xBFFF;
constexpr uint16_t PURPLE = 0xA2DF;
}

void Avatar::draw(TFT_eSPI &tft, int cx, int cy, uint32_t frame, Mood mood) {
  const int bob = (mood == Mood::Idle) ? ((frame / 8) % 2) : 0;
  const int y = cy + bob;
  const int eyeH = (mood == Mood::Thinking && (frame % 24) < 5) ? 2 : 7;

  // Neon portrait frame and soft halo.
  tft.drawRoundRect(cx - 65, y - 74, 130, 148, 26, PURPLE);
  tft.drawRoundRect(cx - 61, y - 70, 122, 140, 23, CYAN);
  tft.drawCircle(cx, y - 3, 49, 0x39E7);

  // Face silhouette.
  tft.fillRoundRect(cx - 37, y - 47, 74, 91, 30, 0x18E3);
  tft.drawRoundRect(cx - 37, y - 47, 74, 91, 30, PALE);
  tft.fillRoundRect(cx - 26, y - 18, 13, eyeH, 5, CYAN);
  tft.fillRoundRect(cx + 13, y - 18, 13, eyeH, 5, CYAN);

  // Small nose and mood-dependent mouth.
  tft.drawFastVLine(cx, y - 5, 13, PALE);
  if (mood == Mood::Speaking || mood == Mood::Happy) {
    tft.drawRoundRect(cx - 13, y + 19, 26, 10 + ((frame / 3) % 5), 5, CYAN);
  } else if (mood == Mood::Thinking) {
    tft.drawFastHLine(cx - 10, y + 24, 20, PURPLE);
  } else {
    tft.drawFastHLine(cx - 11, y + 24, 22, CYAN);
  }

  // Animated scan accent.
  const int scanY = y - 62 + (frame % 48);
  tft.drawFastHLine(cx - 54, scanY, 108, 0x39E7);
}
