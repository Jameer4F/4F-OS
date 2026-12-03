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
    'SD browser enumerates folders and files': 'entry.isDirectory()' in utilities and 'openNextFile()' in utilities,
    'SD browser supports nested folder navigation': 'sdCurrentPath' in utilities and 'sdGoParent()' in utilities,
    'SD browser opens supported text previews': 'sdTextExtension' in utilities and 'READ-ONLY TEXT PREVIEW' in utilities,
    'SD text preview is bounded': 'const size_t limit=384' in utilities,
    'SD browser listing is bounded': 'fileNames[16]' in utilities and 'fileCount<16' in utilities,
    'SD browser enforces folder path limit': 'FOLDER PATH LIMIT' in utilities,
    'SD browser opens files read-only': 'SD.open(path.c_str(),FILE_READ)' in utilities,
    'SD browser does not delete or write files': 'SD.remove(' not in utilities and 'FILE_WRITE' not in utilities and 'SD.mkdir(' not in utilities,
    'SD browser back navigates to parent folder': 'else if(sdCurrentPath!="/"){sdGoParent();return;}' in utilities,
    'settings page has three navigable sections': all(x in utilities for x in ['DEVICE INFORMATION','MODULE STATUS','CONTROLS / ABOUT']),
    'device information reports ESP32-S3 metrics': all(x in utilities for x in ['ESP.getChipModel()','ESP.getCpuFreqMHz()','ESP.getFlashChipSize()','ESP.getPsramSize()','ESP.getFreeHeap()','ESP.getSdkVersion()']),
    'module status reports SD NFC BLE IR CC1101 and nRF24': all(x in utilities for x in ['SD CARD: ','PN532 NFC: ','BLE: ','IR RX: ','CC1101: ','NRF24: ']),
    'settings submenu supports back navigation': 'if(page==SETTINGS_PAGE){if(settingsView!=SETTINGS_MENU)' in utilities,
    'settings remains read-only': 'FILE_WRITE' not in utilities and 'SD.remove(' not in utilities,
}
for name, passed in checks.items():
    print(('PASS' if passed else 'FAIL') + ': ' + name)
if not all(checks.values()):
    raise SystemExit(1)
print(f'\n{len(checks)}/{len(checks)} source checks passed')
