#include "ui.h"
#include "glass.h"

namespace {
const char *items[] = {"4F ASSISTANT", "DEVICE STATUS", "LOCAL NOTES", "SETTINGS", "UTILITIES"};
constexpr int ITEM_COUNT = sizeof(items) / sizeof(items[0]);
}

void UI::begin(TFT_eSPI &tft) {
  tft.setRotation(1);
  tft.fillScreen(GlassUI::BG);
}

void UI::drawHome(TFT_eSPI &tft, uint32_t frame, Avatar::Mood mood, const String &message, int menuIndex) {
  (void)frame; (void)mood; (void)menuIndex;
  GlassUI::background(tft);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(GlassUI::PURPLE, GlassUI::BG);
  tft.drawString("4F", 14, 37, 4);
  tft.setTextColor(GlassUI::TEXT, GlassUI::BG);
  tft.drawString("OS", 65, 43, 4);
  tft.setTextColor(GlassUI::MUTED, GlassUI::BG);
  tft.drawString("OFFLINE MULTI-UTILITY", 15, 86, 1);
  GlassUI::glassButton(tft, 12, 108, tft.width()-24, 27, true);
  tft.setTextColor(GlassUI::TEXT, 0x294B);
  tft.drawString(message.substring(0, 35), 22, 117, 2);
  GlassUI::footer(tft, "PRESS: OPEN MENU   /   TURN: NAVIGATE");
}

void UI::drawMenu(TFT_eSPI &tft, int menuIndex) {
  GlassUI::header(tft, "MAIN MENU");
  const int first = max(0, min(menuIndex - 2, ITEM_COUNT - 4));
  for (int row = 0; row < 4 && first + row < ITEM_COUNT; ++row) {
    const int i = first + row;
    const int y = 30 + row * 28;
    GlassUI::glassButton(tft, 8, y, tft.width()-16, 24, i == menuIndex);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(i == menuIndex ? GlassUI::TEXT : GlassUI::MUTED, i == menuIndex ? 0x294B : GlassUI::PANEL);
    tft.drawString(items[i], 18, y+6, 2);
    tft.setTextDatum(TR_DATUM);
    tft.drawString(">", tft.width()-18, y+8, 2);
  }
  GlassUI::footer(tft, "TURN: MOVE   PRESS: SELECT");
}
