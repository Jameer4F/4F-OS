# 4F OS nRF24 diagnostics – Phase 6

This phase adds a read-only nRF24 STATUS-register probe to the Utilities menu.

- Holds CE low during the check.
- Uses the documented shared SPI bus and nRF24 chip-select pin.
- Deselects the display, SD, and CC1101 devices before the probe.
- Issues only the nRF24 `R_REGISTER | STATUS` read command (`0x07`).
- Displays the returned STATUS byte in hexadecimal and a conservative response label.
- Encoder press repeats the diagnostic; the user button returns to the Utilities hub.

No payloads are sent. No transmit, receive, pairing, packet capture, replay, or
configuration-write operations are implemented. A raw status byte is diagnostic
evidence only; definitive module detection requires testing on the actual board.

## Validation

Run `python tests/nrf24_diagnostic_checks.py` and
`python tests/utility_source_checks.py` from this project directory.
These are source-level checks only. Firmware compilation and physical testing
remain unverified until the toolchain and board are available.
