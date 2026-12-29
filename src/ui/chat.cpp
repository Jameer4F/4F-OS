#include "chat.h"
#include "glass.h"

namespace {
int drawWrapped(TFT_eSPI &tft, const String &source, int x, int y,
                int maxChars, int maxLines, uint16_t color) {
  String text = source;
  text.replace('\n', ' ');
  text.trim();
  if (text.length() == 0) text = "...";

  int offset = 0;
  int lines = 0;
  while (offset < text.length() && lines < maxLines) {
    int end = offset + maxChars;
    if (end > text.length()) end = text.length();
    int split = end;
    if (end < text.length()) {
      const int space = text.lastIndexOf(' ', end - 1);
      if (space > offset) split = space;
    }

    String line = text.substring(offset, split);
    line.trim();
    tft.setTextColor(color, GlassUI::BG);
    tft.drawString(line, x, y + lines * 11, 1);
    offset = split;
    while (offset < text.length() && text[offset] == ' ') ++offset;
    ++lines;
  }
  return lines;
}
}

void ChatUI::draw(TFT_eSPI &tft, uint32_t frame, Avatar::Mood mood,
                  const String &userMessage, const String &assistantMessage,
                  const String &status) {
  GlassUI::header(tft, "4F AI");

  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(GlassUI::PURPLE, GlassUI::BG);
  tft.drawString("YOU", 9, 33, 1);
  drawWrapped(tft, userMessage, 9, 45, 27, 2, GlassUI::TEXT);

  tft.setTextColor(GlassUI::BLUE, GlassUI::BG);
  tft.drawString("4F", 9, 72, 1);
  drawWrapped(tft, assistantMessage, 9, 84, 27, 4, GlassUI::TEXT);

  // The animated portrait stays on the right, clear of the chat text.
  Avatar::draw(tft, 253, 80, frame, mood);

  tft.setTextColor(GlassUI::MUTED, GlassUI::BG);
  tft.drawString(status.substring(0, 28), 9, 134, 1);
  tft.drawFastHLine(8, 153, tft.width()-16, 0x3186);
  tft.setTextDatum(BC_DATUM);
  tft.setTextColor(GlassUI::MUTED, GlassUI::BG);
  tft.drawString("ENCODER: BACK   USER BTN: MIC", tft.width()/2, 169, 1);
  tft.setTextDatum(TL_DATUM);
}
