from pathlib import Path
root = Path(__file__).resolve().parents[1]
s = (root / 'src/utilities/utilities.cpp').read_text()
checks = {
    'CC1101 status register diagnostic exists': 'readCc1101StatusRegister' in s,
    'PARTNUM status register read': 'readCc1101StatusRegister(0x30)' in s,
    'VERSION status register read': 'readCc1101StatusRegister(0x31)' in s,
    'SPI read uses read/status bits': '0xC0' in s,
    'CC1101 chip select is initialized inactive': 'digitalWrite(Board::CC1101_CS, HIGH)' in s,
    'diagnostic uses shared documented SPI pins': 'SPI.begin(Board::DISPLAY_SCLK, Board::DISPLAY_MISO, Board::DISPLAY_MOSI)' in s,
    'CC1101 menu invokes diagnostics': 'checkCc1101();statusText=cc1101Status' in s,
    'diagnostic shows part number': 'PARTNUM:' in s,
    'diagnostic shows version': 'VERSION:' in s,
    'diagnostic explicitly read-only': 'READ-ONLY SPI DIAGNOSTICS' in s,
    'no RF transmit library added': 'CC1101_TX' not in s and 'sendPacket' not in s,
    'no CC1101 config writes or strobe commands': 'SPI.transfer(0x30)' not in s and 'SPI.transfer(0x36)' not in s,
}
for name, ok in checks.items(): print(('PASS' if ok else 'FAIL') + ': ' + name)
if not all(checks.values()): raise SystemExit(1)
print(f'\n{sum(checks.values())}/{len(checks)} CC1101 diagnostic checks passed')
