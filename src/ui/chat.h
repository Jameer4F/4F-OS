#pragma once

#include <TFT_eSPI.h>
#include "../avatar/avatar.h"

namespace ChatUI {
// Draws the compact 4F chat view on the T-Embed's 320x170 landscape display.
// Chat responses are supplied by the application layer; this module only renders.
void draw(TFT_eSPI &tft, uint32_t frame, Avatar::Mood mood,
          const String &userMessage, const String &assistantMessage,
          const String &status);
}
