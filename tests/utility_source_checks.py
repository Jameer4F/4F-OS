from pathlib import Path

root = Path(__file__).resolve().parents[1]
utilities = (root / 'src/utilities/utilities.cpp').read_text()
main = (root / 'src/main.cpp').read_text()
platformio = (root / 'platformio.ini').read_text()
checks = {
    'PN532 library included': '#include <Adafruit_PN532.h>' in utilities,
    'PN532 uses board I2C bus': 'Adafruit_PN532 nfc(Board::PN532_IRQ, Board::PN532_RESET, &Wire)' in utilities,
    'firmware presence checked': 'nfc.getFirmwareVersion()' in utilities,
    'SAM mode configured': 'nfc.SAMConfig()' in utilities,
    'bounded passive polling configured': 'nfc.setPassiveActivationRetries(0x01)' in utilities,
    'ISO14443A UID read implemented': 'nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A' in utilities,
    'UID is displayed locally': 'nfcUidText' in utilities and 'TAG UID:' in utilities,
    'read-only policy documented': 'does not authenticate, write' in (root / 'README.md').read_text() and 'alter tags' in (root / 'README.md').read_text(),
    'PN532 PlatformIO dependency present': 'adafruit/Adafruit PN532@^1.3.4' in platformio,
    'utility screen refreshes while scanning': 'lastUtilityDraw' in main,
    'no tag write/authentication calls added': not any(x in utilities for x in ('mifareclassic_AuthenticateBlock(', 'mifareclassic_WriteDataBlock(', 'mifareultralight_WritePage(', 'ntag2xx_WritePage(')),
    'IR receiver library included': '#include <IRrecv.h>' in utilities,
    'IR receiver uses board RX pin': 'new IRrecv(Board::IR_RX' in utilities,
    'IR capture buffer is bounded': 'IR_CAPTURE_MAX=160' in utilities,
    'IR capture decodes and resumes': 'irReceiver->decode(&irResults)' in utilities and 'irReceiver->resume()' in utilities,
    'IR learning has no transmit implementation': 'IRsend' not in utilities and 'sendRaw(' not in utilities,
    'IR dependency present': 'crankyoldgit/IRremoteESP8266@^2.8.6' in platformio,
}
for name, passed in checks.items():
    print(('PASS' if passed else 'FAIL') + ': ' + name)
if not all(checks.values()):
    raise SystemExit(1)
print(f'\n{len(checks)}/{len(checks)} source checks passed')
