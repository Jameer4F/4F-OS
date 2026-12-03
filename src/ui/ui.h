#pragma once
#include <TFT_eSPI.h>
#include "../avatar/avatar.h"

namespace UI {
void begin(TFT_eSPI &tft);
void drawHome(TFT_eSPI &tft, uint32_t frame, Avatar::Mood mood, const String &message, int menuIndex);
void drawMenu(TFT_eSPI &tft, int menuIndex);
}
