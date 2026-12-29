#pragma once

#include <Arduino.h>

namespace Voice {
bool begin();
bool start();
void stop();
void tick();

bool isActive();
bool isConnected();
bool isSpeaking();
String status();
String lastUserMessage();
String lastAssistantMessage();
}
