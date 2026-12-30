# Bruce + 4F integration baseline

Status: source inspection only. No firmware code has been merged or flashed.

## Target approach

Keep Bruce as the firmware base and add a separate, benign `4F Assistant` menu item. The assistant screen should use Bruce's existing display, input, and board initialization rather than starting a second TFT/encoder stack.

The assistant scope for this integration is:
- 4F face / idle animation
- text conversation UI
- voice-session start/stop UI and status
- safe connection/error feedback

Do not add or expose wireless attack, disruption, credential-capture, packet-injection, or signal-replay actions as part of the assistant.

## Confirmed Bruce structure

- Main menu class: `src/core/main_menu.h`
- Main menu registration: `src/core/main_menu.cpp`
- Menu item pattern: `MenuItemInterface` subclass with `optionsMenu()` and `drawIcon()`
- T-Embed CC1101 board configuration: `boards/lilygo-t-embed-cc1101/lilygo-t-embed-cc1101.ini`
- Board hardware initialization: `boards/lilygo-t-embed-cc1101/interface.cpp`

The menu registration is an explicit list of menu-item objects. A 4F item therefore needs a header, implementation, a member in `MainMenu`, and one registration entry. Its implementation must call into Bruce's existing display/input abstractions.

## Important board-config difference to resolve

The standalone 4F starter currently uses:
- `board = esp32-s3-devkitc-1`
- `default_16MB.csv`
- `TFT_RST = -1`
- `SPI_FREQUENCY = 40000000`

Bruce's T-Embed CC1101 environment instead specifies:
- `board = esp32s3`
- `custom_16Mb.csv`
- `TFT_RST = 40`
- `SPI_FREQUENCY = 80000000`
- PSRAM and the Bruce board feature flags

These are not interchangeable settings. Do not copy the standalone environment into Bruce or flash a build until the target board environment and display setup are verified against the exact T-Embed CC1101 Plus revision.

## Next implementation sequence

1. Bring the Bruce source into the 4F-OS development workflow with its AGPL-3.0 license and notices preserved.
2. Build the unmodified Bruce T-Embed target first, as a baseline.
3. Add the 4F Assistant menu item only, initially with a simple screen and no network/audio activity.
4. Build and inspect the firmware artifact.
5. Add the voice session layer after the menu-only build is stable.

## Safety and validation

- Do not flash experimental builds to the physical device until the correct board target and a successful build are confirmed.
- Voice service credentials must remain off-device and should be configured by an adult; never commit credentials to this repository.
- A successful compile does not prove the screen, encoder, microphone, or speaker work on the physical board.
