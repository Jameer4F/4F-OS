from pathlib import Path
root = Path(__file__).resolve().parents[1]
s = (root / 'src/utilities/utilities.cpp').read_text()
checks = {
    'read-only nRF24 status probe exists': 'readNrf24Status()' in s,
    'uses STATUS register read command': 'SPI.transfer(0x07)' in s,
    'keeps CE low during diagnostics': 'digitalWrite(Board::NRF24_CE, LOW)' in s,
    'nRF24 CS initialized inactive': 'digitalWrite(Board::NRF24_CS, HIGH)' in s,
    'shared SPI bus initialized': 'SPI.begin(Board::DISPLAY_SCLK, Board::DISPLAY_MISO, Board::DISPLAY_MOSI)' in s,
    'other shared-bus chip selects deselected': 'digitalWrite(Board::CC1101_CS, HIGH)' in s and 'digitalWrite(Board::SD_CS, HIGH)' in s and 'digitalWrite(Board::DISPLAY_CS, HIGH)' in s,
    'nRF24 menu starts diagnostic': 'case 5:page=NRF_PAGE;statusText="CHECKING NRF24...";checkNrf24()' in s,
    'encoder reruns diagnostic': 'if(page==NRF_PAGE){checkNrf24();statusText=nrf24Diagnostic;return;}' in s,
    'raw status displayed': 'STATUS: 0x' in s and 'String(nrf24Status,HEX)' in s,
    'diagnostic page labels read-only': 'READ-ONLY SPI DIAGNOSTICS' in s,
    'no transmit/payload helpers added': all(x not in s for x in ['radio.write(', 'startListening(', 'stopListening(', 'openWritingPipe(', 'writeFast(']),
    'no nRF24 register-write command': 'SPI.transfer(0x20)' not in s and 'SPI.transfer(0x27)' not in s,
}
for name, ok in checks.items(): print(('PASS' if ok else 'FAIL') + ': ' + name)
if not all(checks.values()): raise SystemExit(1)
print(f'\\n{sum(checks.values())}/{len(checks)} nRF24 diagnostic checks passed')
