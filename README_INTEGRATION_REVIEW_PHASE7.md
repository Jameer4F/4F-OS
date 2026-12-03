# 4F OS Utilities Integration Review — Phase 7

## Scope
This review integrates the existing utilities modules and checks the shared SPI bus interactions for the SD card, display, CC1101 and nRF24. It does not add radio transmission, replay, packet injection, or device-connection features.

## Changes in this phase
- CC1101 status-register reads now wait a bounded interval for the chip's SPI-ready indication before clocking data.
- CC1101 diagnostics explicitly deselect the SD, display and nRF24 chip-select lines before using the shared SPI bus.
- SD mounting explicitly deselects the CC1101, nRF24 and display before initializing the SD device.
- Added an integration source-check script covering module wiring, dependency declarations, bounded waits and read-only behavior.

## Validation
- Run `python3 tests/utility_source_checks.py`
- Run `python3 tests/cc1101_diagnostic_checks.py`
- Run `python3 tests/nrf24_diagnostic_checks.py`
- Run `python3 tests/integration_review.py`

These are source-level checks. A successful PlatformIO firmware build and physical-board test have **not** been established in this environment. The firmware should be compiled with the declared PlatformIO environment and tested on the exact T-Embed CC1101 Plus board before use.

## Known hardware validation items
- Confirm that the specific Plus revision has the nRF24 module populated and connected to the documented CE/CS pins.
- Confirm the display and SD chip-select behavior on the physical board during shared-SPI access.
- Confirm the PN532 module variant and I2C wiring.
- Verify all library APIs against the resolved PlatformIO dependency versions during the first real build.
