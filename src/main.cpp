#include <Arduino.h>
#include <TFT_eSPI.h>
#include <RotaryEncoder.h>
#include <FastLED.h>
#include "board_config.h"
#include "avatar/avatar.h"
#include "audio/audio.h"
#include "app/assistant.h"
#include "ui/ui.h"
#include "utilities/utilities.h"

TFT_eSPI tft;
RotaryEncoder encoder(Board::ENCODER_A, Board::ENCODER_B, RotaryEncoder::LatchMode::TWO03);
CRGB leds[Board::LED_COUNT];

enum class Screen : uint8_t { Home, Menu, Status, Notes, Settings, Utilities };
Screen screen = Screen::Home;
Avatar::Mood mood = Avatar::Mood::Idle;
int menuIndex = 0;
long lastEncoder = 0;
uint32_t frameNo = 0;
uint32_t lastFrame = 0;
String statusLine = "READY / LOCAL MODE";

void drawCurrent() {
  if (screen == Screen::Utilities) Utilities::draw(tft);
  else if (screen == Screen::Menu) UI::drawMenu(tft, menuIndex);
  else if (screen == Screen::Status) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.drawString("DEVICE STATUS", 10, 10, 2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("ESP32-S3: RUNNING", 12, 55, 2);
    tft.drawString("MODE: OFFLINE", 12, 85, 2);
    tft.drawString("VOICE: NOT ENABLED YET", 12, 115, 2);
    tft.drawString("Use BACK to return", 12, 220, 2);
  } else if (screen == Screen::Notes || screen == Screen::Settings) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.drawString(screen == Screen::Notes ? "LOCAL NOTES" : "SETTINGS", 10, 10, 2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawString("This section is planned", 12, 65, 2);
    tft.drawString("for a later build.", 12, 90, 2);
    tft.drawString("Press to return", 12, 220, 2);
  } else {
    UI::drawHome(tft, frameNo, mood, statusLine, menuIndex);
  }
}

void openSelected() {
  switch (menuIndex) {
    case 0: screen = Screen::Home; statusLine = "4F IS READY"; mood = Avatar::Mood::Happy; break;
    case 1: screen = Screen::Status; break;
    case 2: screen = Screen::Notes; break;
    case 3: screen = Screen::Settings; break;
    case 4: screen = Screen::Utilities; Utilities::begin(); break;
  }
  drawCurrent();
}

void handleSerialAssistant() {
  if (!Serial.available()) return;
  String command = Serial.readStringUntil('\n');
  command.trim();
  if (command.length()) {
    mood = Avatar::Mood::Thinking;
    statusLine = Assistant::replyTo(command);
    Serial.print("4F: ");
    Serial.println(statusLine);
    mood = Avatar::Mood::Speaking;
    screen = Screen::Home;
    drawCurrent();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(Board::POWER_ENABLE, OUTPUT);
  digitalWrite(Board::POWER_ENABLE, HIGH);
  pinMode(Board::USER_BUTTON, INPUT_PULLUP);
  pinMode(Board::ENCODER_KEY, INPUT_PULLUP);

  FastLED.addLeds<WS2812, Board::LED_DATA, GRB>(leds, Board::LED_COUNT);
  FastLED.setBrightness(28);
  fill_solid(leds, Board::LED_COUNT, CRGB(0, 90, 110));
  FastLED.show();

  tft.init();
  UI::begin(tft);
  Audio::begin();
  drawCurrent();
  Serial.println("4F OS starter booted. Type 'help' and press Enter to test the offline command engine.");
}

void loop() {
  encoder.tick();
  const long newPos = encoder.getPosition();
  if (newPos != lastEncoder) {
    const long delta = newPos - lastEncoder;
    lastEncoder = newPos;
    if (screen == Screen::Menu) {
      menuIndex = (menuIndex + (delta > 0 ? 1 : -1) + 5) % 5;
      drawCurrent();
    } else if (screen == Screen::Utilities) {
      Utilities::move(delta > 0 ? 1 : -1);
      drawCurrent();
    }
  }

  static bool oldEnc = true;
  const bool encNow = digitalRead(Board::ENCODER_KEY);
  if (oldEnc && !encNow) {
    if (screen == Screen::Home) screen = Screen::Menu;
    else if (screen == Screen::Menu) openSelected();
    else if (screen == Screen::Utilities) { Utilities::select(); if (!Utilities::isOpen()) screen = Screen::Home; }
    else { screen = Screen::Home; mood = Avatar::Mood::Idle; }
    drawCurrent();
    delay(160);
  }
  oldEnc = encNow;

  static bool oldUser = true;
  const bool userNow = digitalRead(Board::USER_BUTTON);
  if (oldUser && !userNow) {
    if (screen == Screen::Utilities) { Utilities::back(); if (!Utilities::isOpen()) screen = Screen::Home; drawCurrent(); delay(160); oldUser = userNow; return; }
    screen = Screen::Home;
    mood = Avatar::Mood::Listening;
    statusLine = "VOICE INPUT NOT YET ENABLED";
    drawCurrent();
    delay(160);
  }
  oldUser = userNow;

  handleSerialAssistant();
  if (screen == Screen::Utilities) {
    Utilities::tick();
    static uint32_t lastUtilityDraw = 0;
    if (millis() - lastUtilityDraw >= 250) {
      lastUtilityDraw = millis();
      drawCurrent();
    }
  }

  if (screen == Screen::Home && millis() - lastFrame > 90) {
    lastFrame = millis();
    ++frameNo;
    UI::drawHome(tft, frameNo, mood, statusLine, menuIndex);
    if (mood == Avatar::Mood::Speaking && frameNo % 28 == 0) mood = Avatar::Mood::Idle;
  }
}
