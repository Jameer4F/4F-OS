#pragma once
#include <TFT_eSPI.h>

namespace Avatar {
enum class Mood : uint8_t { Idle, Listening, Thinking, Speaking, Happy };
void draw(TFT_eSPI &tft, int centerX, int centerY, uint32_t frame, Mood mood);
}
