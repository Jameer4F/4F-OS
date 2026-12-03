#pragma once
#include <TFT_eSPI.h>

// Compact Liquid Glass-inspired primitives for the 320x170 T-Embed display.
// Uses native RGB565 fills/outlines; no framebuffer or heap allocation.
namespace GlassUI {
constexpr uint16_t BG = 0x0000;
constexpr uint16_t PANEL = 0x1082;
constexpr uint16_t PANEL_HI = 0x2104;
constexpr uint16_t EDGE = 0x7BEF;
constexpr uint16_t TEXT = 0xFFFF;
constexpr uint16_t MUTED = 0x9CF3;
constexpr uint16_t PURPLE = 0xA2DF;
constexpr uint16_t BLUE = 0x5DDF;
inline void background(TFT_eSPI &t) {
  t.fillScreen(BG);
  t.drawFastHLine(7, 22, t.width()-14, 0x3186);
}
inline void header(TFT_eSPI &t, const char *section) {
  t.fillScreen(BG);
  t.setTextDatum(TL_DATUM);
  t.setTextColor(TEXT, BG); t.drawString("4F OS", 9, 5, 2);
  t.setTextColor(PURPLE, BG); t.drawString(section, 75, 7, 1);
  t.drawFastHLine(8, 25, t.width()-16, 0x4208);
}
inline void glassButton(TFT_eSPI &t, int x, int y, int w, int h, bool selected) {
  const uint16_t fill = selected ? 0x294B : PANEL;
  t.fillRoundRect(x, y, w, h, 7, fill);
  t.drawRoundRect(x, y, w, h, 7, selected ? PURPLE : 0x4208);
  t.drawFastHLine(x+8, y+2, w-16, selected ? 0xBDF7 : 0x630C);
  if (selected) t.drawRoundRect(x+1, y+1, w-2, h-2, 6, BLUE);
}
inline void footer(TFT_eSPI &t, const char *hint) {
  t.drawFastHLine(8, t.height()-19, t.width()-16, 0x3186);
  t.setTextDatum(BC_DATUM);
  t.setTextColor(MUTED, BG);
  t.drawString(hint, t.width()/2, t.height()-3, 1);
  t.setTextDatum(TL_DATUM);
}
}
