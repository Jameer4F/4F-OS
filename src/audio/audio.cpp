#include "audio.h"

namespace {
bool listening = false;
}

bool Audio::begin() {
  // Placeholder: PDM microphone + I2S MAX98357A initialization will be added
  // against the exact ESP32 Arduino core version used for the target board.
  return true;
}

void Audio::playReadyTone() {
  // Intentionally silent until I2S output is implemented and verified.
}

void Audio::setListening(bool enabled) { listening = enabled; }
bool Audio::isListening() { return listening; }
