#include "ui.h"

namespace {
constexpr uint16_t CYAN = 0x07FF;
constexpr uint16_t DIM = 0x7BEF;
const char *items[] = {"4F ASSISTANT", "DEVICE STATUS", "LOCAL NOTES", "SETTINGS", "UTILITIES"};
constexpr int ITEM_COUNT = sizeof(items) / sizeof(items[0]);
}

void UI::begin(TFT_eSPI &tft) {
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
}

void UI::drawHome(TFT_eSPI &tft, uint32_t frame, Avatar::Mood mood, const String &message, int menuIndex) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(TL_DATUM);
  tft.setTextColor(CYAN, TFT_BLACK);
  tft.drawString("4F  /  OFFLINE CORE", 8, 7, 2);
  tft.drawFastHLine(8, 28, 304, 0x39E7);
  Avatar::draw(tft, 160, 105, frame, mood);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(message, 160, 194, 2);
  tft.setTextColor(DIM, TFT_BLACK);
  tft.drawString("TURN: MENU   PRESS: SELECT", 160, 222, 1);
  tft.drawString("MIC / SPEAKER: DRIVER PENDING", 160, 235, 1);
  tft.drawFastHLine(8, 250, 304, 0x39E7);
  tft.setTextColor(CYAN, TFT_BLACK);
  tft.drawString(items[menuIndex % ITEM_COUNT], 160, 265, 2);
}

void UI::drawMenu(TFT_eSPI &tft, int menuIndex) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(CYAN, TFT_BLACK);
  tft.drawString("4F / MENU", 10, 8, 2);
  tft.drawFastHLine(8, 30, 304, 0x39E7);
  for (int i = 0; i < ITEM_COUNT; ++i) {
    const int y = 42 + i * 23;
    if (i == menuIndex) {
      tft.fillRoundRect(8, y - 5, 304, 34, 7, 0x10A4);
      tft.setTextColor(TFT_WHITE, 0x10A4);
      tft.drawString("> " + String(items[i]), 18, y + 3, 2);
    } else {
      tft.setTextColor(0x7BEF, TFT_BLACK);
      tft.drawString(String(items[i]), 18, y + 3, 2);
    }
  }
  tft.setTextColor(0x7BEF, TFT_BLACK);
  tft.drawString("ROTATE: MOVE   PRESS: OPEN", 160, tft.height() - 12, 1);
}
