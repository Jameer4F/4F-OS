from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
main = (ROOT / 'src/main.cpp').read_text()
util = (ROOT / 'src/utilities/utilities.cpp').read_text()
header = (ROOT / 'include/board_config.h').read_text()
ini = (ROOT / 'platformio.ini').read_text()
checks = {
    'main includes utilities module': '#include "utilities/utilities.h"' in main,
    'utilities tick runs from main loop': 'Utilities::tick();' in main,
    'utilities screen redraw is throttled': 'millis() - lastUtilityDraw >= 250' in main,
    'BLE discovery uses passive scan': 'setActiveScan(false)' in util,
    'BLE scan does not connect or pair': 'NimBLEClient' not in util and '->connect(' not in util,
    'NFC reads ISO14443A UID': 'readPassiveTargetID(PN532_MIFARE_ISO14443A' in util,
    'IR capture has bounded buffer': 'IR_CAPTURE_MAX=160' in util,
    'CC1101 probe reads status registers only': 'readCc1101StatusRegister(0x30)' in util and 'readCc1101StatusRegister(0x31)' in util,
    'CC1101 wait for ready is bounded': 'millis() - waitStart < 20' in util,
    'CC1101 deselects other SPI devices': all(x in util for x in ['digitalWrite(Board::NRF24_CS, HIGH);','digitalWrite(Board::SD_CS, HIGH);','digitalWrite(Board::DISPLAY_CS, HIGH);']),
    'nRF24 diagnostic holds CE low': 'digitalWrite(Board::NRF24_CE, LOW)' in util,
    'nRF24 uses STATUS read command': 'SPI.transfer(0x07)' in util,
    'SD browser lists nested folders and files': 'dir.openNextFile()' in util and 'entry.isDirectory()' in util,
    'SD browser supports read-only text previews': 'READ-ONLY TEXT PREVIEW' in util and 'FILE_READ' in util,
    'SD browser bounds directory enumeration': 'fileCount<16' in util and 'FOLDER PATH LIMIT' in util,
    'SD browser contains no file mutation calls': all(x not in util for x in ['SD.remove(', 'FILE_WRITE', 'SD.mkdir(']),
    'SD mount deselects radio/display devices': 'case 6:page=SD_PAGE;pinMode(Board::CC1101_CS,OUTPUT)' in util,
    'expected BLE, NFC, IR, CC1101 and nRF24 pins defined': all(x in header for x in ['NRF24_CE = 43','NRF24_CS = 44','PN532_IRQ = 17','IR_RX = 1','CC1101_CS = 12']),
    'PlatformIO includes BLE dependency': 'h2zero/NimBLE-Arduino' in ini,
    'PlatformIO includes NFC dependency': 'adafruit/Adafruit PN532' in ini,
    'PlatformIO includes IR dependency': 'crankyoldgit/IRremoteESP8266' in ini,
    'no radio transmit helper introduced': all(x not in util for x in ['startTransmit','writePayload','startFastWrite','sendPacket']),
    'settings submenu is reachable from utilities hub': 'case 7:page=SETTINGS_PAGE' in util,
    'settings includes device and peripheral status': all(x in util for x in ['DEVICE_INFO_VIEW','MODULE_STATUS_VIEW','ESP.getFreeHeap()','PN532 NFC: ','CC1101: ','NRF24: ']),
    'settings reports runtime memory and SDK metrics': all(x in util for x in ['ESP.getPsramSize()','ESP.getFlashChipSize()','ESP.getSdkVersion()']),
    'settings navigation returns to utility hub': 'if(page==SETTINGS_PAGE){if(settingsView!=SETTINGS_MENU)' in util,
}
for name, ok in checks.items():
    print(('PASS' if ok else 'FAIL') + ': ' + name)
print(f'\n{sum(checks.values())}/{len(checks)} integration checks passed')
raise SystemExit(0 if all(checks.values()) else 1)
