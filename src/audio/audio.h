#pragma once
#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

namespace Audio {
// ESP32-S3 onboard PDM microphone + MAX98357A I2S speaker.
bool begin();
void playReadyTone();
void setListening(bool enabled);
bool isListening();
bool microphoneReady();
bool speakerReady();

// Capture mono 16-bit PCM from the microphone. Returns samples received.
size_t readSamples(int16_t *destination, size_t sampleCapacity,
                   uint32_t timeoutMs = 20);

// Play mono 16-bit PCM; samples are duplicated into the stereo I2S output.
size_t writeSamples(const int16_t *samples, size_t sampleCount);
}
