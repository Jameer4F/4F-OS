#include <Arduino.h>
#include <TFT_eSPI.h>
#include <RotaryEncoder.h>
#include <FastLED.h>
#include "board_config.h"
#include "avatar/avatar.h"
#include "audio/audio.h"
#include "app/assistant.h"
#include "voice/voice.h"
#include "ui/ui.h"
#include "ui/chat.h"
#include "ui/glass.h"
#include "utilities/utilities.h"

TFT_eSPI tft;
RotaryEncoder encoder(Board::ENCODER_A, Board::ENCODER_B, RotaryEncoder::LatchMode::TWO03);
CRGB leds[Board::LED_COUNT];

enum class AppScreen : uint8_t { Home, Menu, Assistant, Status, Notes, Settings, Utilities };
AppScreen screen = AppScreen::Home;
Avatar::Mood mood = Avatar::Mood::Idle;
int menuIndex = 0;
long lastEncoder = 0;
uint32_t frameNo = 0;
uint32_t lastFrame = 0;
String statusLine = "READY / LOCAL MODE";
String lastUserMessage = "Press the user button to start voice chat.";
String lastAssistantMessage = "Hi. I'm 4F. I'm ready to listen.";
String assistantStatus = "VOICE CONFIGURATION REQUIRED";

void syncAssistantView() {
  if (!Voice::isActive()) return;
  assistantStatus = Voice::status();
  lastUserMessage = Voice::lastUserMessage();
  lastAssistantMessage = Voice::lastAssistantMessage();

  if (Voice::isSpeaking()) mood = Avatar::Mood::Speaking;
  else if (assistantStatus.indexOf("THINKING") >= 0) mood = Avatar::Mood::Thinking;
  else if (Voice::isConnected()) mood = Avatar::Mood::Listening;
}

void drawCurrent() {
  if (screen == AppScreen::Utilities) {
    Utilities::draw(tft);
  } else if (screen == AppScreen::Menu) {
    UI::drawMenu(tft, menuIndex);
  } else if (screen == AppScreen::Assistant) {
    syncAssistantView();
    ChatUI::draw(tft, frameNo, mood, lastUserMessage,
                 lastAssistantMessage, assistantStatus);
  } else if (screen == AppScreen::Status || screen == AppScreen::Notes ||
             screen == AppScreen::Settings) {
    const char *title = screen == AppScreen::Status ? "DEVICE STATUS" :
                        screen == AppScreen::Notes ? "LOCAL NOTES" : "SETTINGS";
    GlassUI::header(tft, title);
    GlassUI::glassButton(tft, 9, 39, tft.width()-18, 75, true);
    tft.setTextDatum(TL_DATUM);
    tft.setTextColor(GlassUI::TEXT, 0x294B);
    if (screen == AppScreen::Status) {
      tft.drawString("ESP32-S3  /  READY", 19, 52, 2);
      tft.drawString("VOICE CHAT READY", 19, 76, 2);
      tft.setTextColor(GlassUI::MUTED, 0x294B);
      tft.drawString(String("MIC: ") + (Audio::microphoneReady() ? "READY" : "NOT FOUND"), 19, 96, 1);
      tft.drawString(String("SPEAKER: ") + (Audio::speakerReady() ? "READY" : "NOT FOUND"), 19, 109, 1);
    } else {
      tft.drawString(screen == AppScreen::Notes ? "LOCAL NOTES" : "SYSTEM PREFERENCES", 19, 56, 2);
      tft.setTextColor(GlassUI::MUTED, 0x294B);
      tft.drawString("THIS SECTION IS PLANNED", 19, 84, 1);
    }
    GlassUI::footer(tft, "PRESS: RETURN");
  } else {
    UI::drawHome(tft, frameNo, mood, statusLine, menuIndex);
  }
}

void openSelected() {
  switch (menuIndex) {
    case 0:
      screen = AppScreen::Assistant;
      mood = Avatar::Mood::Happy;
      assistantStatus = Voice::status();
      break;
    case 1: screen = AppScreen::Status; break;
    case 2: screen = AppScreen::Notes; break;
    case 3: screen = AppScreen::Settings; break;
    case 4: screen = AppScreen::Utilities; Utilities::begin(); break;
  }
  drawCurrent();
}

void handleSerialAssistant() {
  if (!Serial.available()) return;
  String command = Serial.readStringUntil('\n');
  command.trim();
  if (!command.length()) return;

  lastUserMessage = command;
  mood = Avatar::Mood::Thinking;
  screen = AppScreen::Assistant;
  assistantStatus = "LOCAL DEMO RESPONSE";
  drawCurrent();

  // Serial remains a local UI test path; live conversations use the voice gateway.
  lastAssistantMessage = Assistant::replyTo(command);
  Serial.print("4F: ");
  Serial.println(lastAssistantMessage);
  mood = Avatar::Mood::Speaking;
  drawCurrent();
}

void setup() {
  Serial.begin(115200);
  pinMode(Board::POWER_ENABLE, OUTPUT);
  digitalWrite(Board::POWER_ENABLE, HIGH);
  pinMode(Board::USER_BUTTON, INPUT_PULLUP);
  pinMode(Board::ENCODER_KEY, INPUT_PULLUP);

  FastLED.addLeds<WS2812, Board::LED_DATA, GRB>(leds, Board::LED_COUNT);
  FastLED.setBrightness(28);
  fill_solid(leds, Board::LED_COUNT, CRGB(95, 14, 135));
  FastLED.show();

  tft.init();
  UI::begin(tft);
  const bool audioStarted = Audio::begin();
  const bool voiceStarted = Voice::begin();
  Serial.printf("4F audio init: mic=%s speaker=%s voice=%s\n",
                Audio::microphoneReady() ? "ready" : "unavailable",
                Audio::speakerReady() ? "ready" : "unavailable",
                voiceStarted ? "ready" : "unavailable");
  if (audioStarted) Audio::playReadyTone();
  assistantStatus = Voice::status();
  drawCurrent();
  Serial.println("4F OS booted. Open 4F AI and press the user button to start/stop voice chat.");
}

void loop() {
  encoder.tick();
  const long newPos = encoder.getPosition();
  if (newPos != lastEncoder) {
    const long delta = newPos - lastEncoder;
    lastEncoder = newPos;
    if (screen == AppScreen::Menu) {
      menuIndex = (menuIndex + (delta > 0 ? 1 : -1) + 5) % 5;
      drawCurrent();
    } else if (screen == AppScreen::Utilities) {
      Utilities::move(delta > 0 ? 1 : -1);
      drawCurrent();
    }
  }

  static bool oldEnc = true;
  const bool encNow = digitalRead(Board::ENCODER_KEY);
  if (oldEnc && !encNow) {
    if (screen == AppScreen::Home) {
      screen = AppScreen::Menu;
    } else if (screen == AppScreen::Menu) {
      openSelected();
    } else if (screen == AppScreen::Utilities) {
      Utilities::select();
      if (!Utilities::isOpen()) screen = AppScreen::Home;
    } else if (screen == AppScreen::Assistant) {
      Voice::stop();
      screen = AppScreen::Menu;
      mood = Avatar::Mood::Idle;
    } else {
      screen = AppScreen::Home;
      mood = Avatar::Mood::Idle;
    }
    drawCurrent();
    delay(160);
  }
  oldEnc = encNow;

  static bool oldUser = true;
  const bool userNow = digitalRead(Board::USER_BUTTON);
  if (oldUser && !userNow) {
    if (screen == AppScreen::Utilities) {
      Utilities::back();
      if (!Utilities::isOpen()) screen = AppScreen::Home;
      drawCurrent();
    } else {
      screen = AppScreen::Assistant;
      if (Voice::isActive()) {
        Voice::stop();
        mood = Avatar::Mood::Idle;
      } else if (Voice::start()) {
        mood = Avatar::Mood::Listening;
      } else {
        mood = Avatar::Mood::Idle;
      }
      syncAssistantView();
      drawCurrent();
    }
    delay(160);
  }
  oldUser = userNow;

  Voice::tick();
  handleSerialAssistant();

  if (screen == AppScreen::Utilities) {
    Utilities::tick();
    static uint32_t lastUtilityDraw = 0;
    if (millis() - lastUtilityDraw >= 250) {
      lastUtilityDraw = millis();
      drawCurrent();
    }
  }

  if ((screen == AppScreen::Home || screen == AppScreen::Assistant) &&
      millis() - lastFrame > 90) {
    lastFrame = millis();
    ++frameNo;
    if (screen == AppScreen::Assistant) {
      syncAssistantView();
      ChatUI::draw(tft, frameNo, mood, lastUserMessage,
                   lastAssistantMessage, assistantStatus);
    } else {
      UI::drawHome(tft, frameNo, mood, statusLine, menuIndex);
    }
    if (mood == Avatar::Mood::Speaking && frameNo % 28 == 0) {
      mood = Avatar::Mood::Idle;
    }
  }
}
