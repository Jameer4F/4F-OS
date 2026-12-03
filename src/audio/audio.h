#pragma once
#include <Arduino.h>

namespace Audio {
// Hardware pin constants are in board_config.h. Audio driver implementation
// is the next milestone; no microphone recording is enabled in this starter.
bool begin();
void playReadyTone();
void setListening(bool enabled);
bool isListening();
}
