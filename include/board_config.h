#pragma once

// LILYGO T-Embed CC1101 / CC1101 Plus family pin map.
// The Plus variant adds an nRF24 module; this starter intentionally does
// not initialize or transmit with any radio hardware.

namespace Board {
constexpr int USER_BUTTON = 6;
constexpr int POWER_ENABLE = 15;
constexpr int LED_DATA = 14;
constexpr int LED_COUNT = 8;

constexpr int DISPLAY_BL = 21;
constexpr int DISPLAY_CS = 41;
constexpr int DISPLAY_DC = 16;
constexpr int DISPLAY_MOSI = 9;
constexpr int DISPLAY_MISO = 10;
constexpr int DISPLAY_SCLK = 11;

constexpr int ENCODER_A = 4;
constexpr int ENCODER_B = 5;
constexpr int ENCODER_KEY = 0;

// Audio connections documented by LILYGO for the CC1101 board.
// Microphone is PDM; speaker uses I2S and the onboard MAX98357A amplifier.
constexpr int MIC_DATA = 42;
constexpr int MIC_CLK = 39;
constexpr int SPEAKER_BCLK = 46;
constexpr int SPEAKER_LRCLK = 40;
constexpr int SPEAKER_DOUT = 7;

constexpr int I2C_SDA = 8;
constexpr int I2C_SCL = 18;
constexpr int SD_CS = 13;
constexpr int CC1101_CS = 12;
constexpr int CC1101_GDO0 = 3;
constexpr int CC1101_GDO2 = 38;
constexpr int CC1101_SW1 = 47;
constexpr int CC1101_SW0 = 48;
constexpr int NRF24_CE = 43;
constexpr int NRF24_CS = 44;
constexpr int PN532_RESET = 45;
constexpr int PN532_IRQ = 17;
constexpr int IR_TX = 2;
constexpr int IR_RX = 1;
}
