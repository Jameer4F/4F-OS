# 4F AI assistant — Phase 1

## Scope

This branch adds a dedicated 4F assistant view to the existing T-Embed 4F-OS
project, with the animated purple face on the right and a compact conversation
area on the left.

It also adds a server-side Responses API gateway template. The gateway keeps the
OpenAI API key off the ESP32 and exposes chat text only. It has no device-control
or Bruce-tool execution functions.

## Current status

- [x] Dedicated assistant screen in the T-Embed UI.
- [x] Reuse the existing avatar and mood animation.
- [x] Keep existing utility screens and their current behavior.
- [x] Add a server-side, device-token-authenticated chat gateway template.
- [ ] Add the ESP32 HTTPS client to call the gateway.
- [ ] Add speech-to-text and response audio transport.
- [ ] Test on the physical T-Embed CC1101 Plus.
- [ ] Integrate the assistant view into a Bruce source fork while retaining
      Bruce's original LinuxDroid-referenced menus.

## Important repository distinction

This repository is the user's separate 4F-OS project, not a fork of
`BruceDevices/firmware`. The first implementation milestone is being built here
so the assistant screen and gateway can be developed without changing the
official Bruce source. A flashable Bruce + 4F image is not produced by this phase.

## Hardware target

- ESP32-S3
- ST7789 display, 170 x 320 panel rotated to 320 x 170
- PDM microphone and I2S speaker pin definitions in `include/board_config.h`
- 8-pixel WS2812 LED ring

Exact hardware behavior still requires a physical-device test.
