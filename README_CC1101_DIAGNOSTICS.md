# CC1101 Diagnostics

This module performs a minimal, read-only SPI status-register check of the CC1101 PARTNUM (0x30) and VERSION (0x31) registers. It reports the returned bytes on the local display.

It does not issue CC1101 command strobes, write configuration registers, enter TX mode, transmit packets, replay signals, or perform interference/jamming functions.

The display, SD card, and CC1101 share the SPI bus. The diagnostic selects the CC1101 only for each short register read and leaves its chip-select inactive afterward. Hardware verification is still required to confirm the exact board revision and SPI electrical behavior.
