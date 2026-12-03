# 4F OS — T-Embed CC1101 Plus starter

An original PlatformIO / Arduino starter for the LILYGO T-Embed CC1101 Plus family.

## What this first build includes

- 320x170 ST7789 display interface
- Animated futuristic face avatar for 4F
- Rotary encoder navigation and home/menu/status screens
- Eight onboard WS2812 LEDs
- Small offline text-command engine over the USB serial monitor (`hello`, `help`, `status`, `who are you`)
- Board pin definitions for the microphone and I2S speaker

## Important current limitations

This is **starter firmware**, not a finished Bruce replacement and not yet a voice assistant. The microphone and speaker drivers are deliberately placeholders; the screen labels them as pending. The first milestone is a reliable booting UI and local command loop. The next milestone is enabling and testing PDM microphone capture and I2S speaker playback on the exact board revision, followed by offline speech recognition. A genuinely open-ended conversational model is not realistic on the ESP32-S3 alone; offline operation will use a limited local command/intent engine unless an external compute device is added.

The T-Embed CC1101 Plus is the CC1101 board with an added nRF24 module. This starter does not initialize radio hardware. It uses the base T-Embed CC1101 documented display, encoder, LED, microphone and speaker pins. Verify the board label/revision before flashing.

## Build

1. Install Visual Studio Code and the PlatformIO IDE extension.
2. Extract this folder and open it in VS Code.
3. Let PlatformIO install the dependencies.
4. Connect the board over USB-C.
5. Select the detected serial port.
6. Build with the PlatformIO checkmark, then upload with the arrow.
7. Open the PlatformIO Serial Monitor at **115200 baud**. Type `help` and press Enter to test 4F's local text command engine.

The target settings follow LILYGO's published ESP32-S3, 16 MB flash, 8 MB PSRAM and upload guidance. If your board has a different hardware revision, stop and confirm its pinout before uploading.

## Controls

- Rotate encoder: move through menu items.
- Press encoder: open menu / select / return.
- User button: return to home and show the voice-input placeholder.
- USB serial: type a local assistant command.

## Source layout

- `src/main.cpp` — application and input loop
- `src/avatar/` — animated face
- `src/ui/` — screen drawing
- `src/audio/` — reserved audio driver interface
- `src/app/` — offline command responses
- `include/board_config.h` — published board pin map

## Hardware reference

LILYGO's T-Embed CC1101 documentation and source repository:
- https://wiki.lilygo.cc/products/t-embed-series/t-embed-cc1101/
- https://github.com/Xinyuan-LilyGO/T-Embed-CC1101

## Bruce-style utilities — phase 1
- Utility hub added to the main menu.
- Wi-Fi: asynchronous local SSID discovery only; no credentials or automatic connection.
- NFC: PN532 ISO14443A UID reading plus read-only Type 2 and Type 4A NDEF text/URI summaries (bounded to 192 bytes).
- SD: read-only browser for folders and files, with bounded text previews.
- Bluetooth, IR learning, CC1101 status, and nRF24 status have menu entries with explicit pending states.
- RF pages are diagnostics-only; no transmission, replay, disruption, or packet injection.
- Board pin definitions are based on LILYGO T-Embed CC1101 documentation.
- Firmware has passed the GitHub Actions PlatformIO build; physical validation on the exact board revision remains pending.


## Bluetooth discovery (utilities phase)
- Uses NimBLE-Arduino 2.x on the ESP32-S3.
- Performs a 15-second **passive BLE advertisement scan**; it does not connect, pair, request scan responses, or display device addresses.
- Shows up to five nearby advertising devices with their advertised name (or an unnamed label) and received signal strength (RSSI).
- Rotary encoder selects/navigates the displayed list. Encoder press stops an active scan or starts a fresh scan; the user button returns to the utilities hub.
- Results are kept only in a small RAM list for the current screen session.
- Requires hardware testing on the exact T-Embed CC1101 Plus board.


### NFC tag reader (Phase 3)
- Uses the onboard PN532 over I2C (SDA 8, SCL 18; IRQ 17; reset 45).
- Detects ISO14443A tags and displays the UID locally on the screen.
- Reads Type 2 NDEF TLV data and Type 4A NDEF files using read-only commands.
- Displays supported UTF-8 text and URI records, plus record counts; unsupported record types are reported.
- Bounded parsing: at most 192 bytes of NDEF message data; Type 4A reads in chunks up to 32 bytes.
- Read-only: does not authenticate, write, format, clone, or alter tags.
- Requires the PN532 hardware to be populated and connected on the exact board revision.

### Validation notes
- GitHub Actions runs source checks, NFC NDEF checks, integration checks, and a PlatformIO ESP32-S3 firmware build.
- The latest successful firmware build is available from the GitHub Actions run linked in the project repository.
- Automated checks and compilation do not replace physical validation. No physical T-Embed board or representative NFC tag test has been performed yet.


## Infrared remote learning (Phase 4)

- Uses the onboard IR receiver input (GPIO 1) to passively capture a button press from a remote the user owns.
- Shows the decoded protocol name and stores a bounded capture of up to 160 timing entries in RAM for the current session.
- The encoder button clears the previous capture and starts listening again; the user button exits and disables the receiver.
- This phase is learning-only: it does not transmit, replay, or persist captured signals.
- Add-on dependency: IRremoteESP8266. Physical validation is required on the exact board revision.


### NFC NDEF compatibility update
- Type 2 tags: reads the Capability Container and a bounded NDEF TLV area (maximum 192 bytes).
- Type 4A tags: selects the standard NDEF application and Capability Container, discovers the NDEF file, and reads the NDEF message in bounded 32-byte chunks.
- Type 4A support is read-only and currently limited to ISO14443A activation, public NDEF files, UTF-8 text and URI summaries, and NDEF messages up to 192 bytes. Type 4B, protected files, UTF-16 text, and physical tag validation remain unsupported/unverified.
- No tag writes, authentication, formatting, or modification are performed.


### NFC hardware validation checklist (pending board access)
1. Confirm the exact T-Embed CC1101 Plus board revision and PN532 presence.
2. Confirm the PN532 responds over I2C at the documented board wiring.
3. Test a known Type 2 tag containing a short UTF-8 text record and a URI record.
4. Test a known Type 4A tag with a public NDEF file, including a message whose CC file extends beyond the initial 15-byte read.
5. Confirm malformed, oversized, unsupported, and protected NDEF data produce safe error messages without hanging the UI.
6. Verify repeated tag placement/removal, encoder navigation, and return-to-menu behavior.
7. Confirm the NFC reader does not write to or modify tags.

Type 4A is not claimed to support Type 4B, protected NDEF files, UTF-16 text, or messages larger than 192 bytes. Physical results should be recorded before marking NFC compatibility complete.


### SD card browser (utilities update)
- Opens the SD card root and lists up to 16 entries per folder, showing directory/file labels and file sizes.
- Encoder navigation selects entries; selecting a folder enters it, and the Back button moves to the parent folder.
- Opens bounded previews (up to 384 bytes) for common text formats: TXT, Markdown, CSV, JSON, LOG, INI, CFG, and XML.
- Binary and unsupported file formats are not opened for preview.
- Read-only operation: no file writes, deletes, renames, formatting, or directory creation.
- The browser is bounded to 16 listed entries and a 96-character folder path. Physical SD card and card-format compatibility testing remains pending.


### Utility settings and device status

- The utility settings screen now has Device Information, Module Status, and Controls / About sections.
- Device Information reports the detected ESP chip model, CPU clock, flash size, PSRAM size, free heap, and ESP-IDF SDK version.
- Module Status reports current software initialization or diagnostic state for SD, PN532/NFC, BLE, IR, CC1101, and nRF24.
- Controls / About explains encoder and back-button navigation and the local-first, diagnostics-only design.
- These pages are informational and read-only; they do not change persistent settings or alter stored data.
- Hardware-specific values and module presence must be confirmed on the physical board.
