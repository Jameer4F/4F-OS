from pathlib import Path

root = Path(__file__).resolve().parents[1]
ini = (root / 'platformio.ini').read_text()
util = (root / 'src/utilities/utilities.cpp').read_text()
checks = {
    'Espressif32 platform is pinned to 6.10.0': 'platform = espressif32@6.10.0' in ini,
    'NimBLE-Arduino 2.x dependency is pinned': 'h2zero/NimBLE-Arduino@^2.3.6' in ini,
    'NimBLE 2.x callback class is used': 'NimBLEScanCallbacks' in util,
    'NimBLE 2.x callback setter is used': 'setScanCallbacks(&bleCallbacks,false)' in util,
    'NimBLE scan uses millisecond duration': 'start(15000,false,true)' in util,
    'NimBLE scan is passive': 'setActiveScan(false)' in util,
    'IRremoteESP8266 dependency is pinned': 'crankyoldgit/IRremoteESP8266@^2.8.6' in ini,
    'IRrecv ESP32 constructor usage exists': 'new IRrecv(Board::IR_RX, 1024, 50, true)' in util,
    'PN532 I2C constructor uses Wire': 'Board::PN532_RESET, &Wire' in util,
    'PN532 UID read has a finite timeout': 'uid,&uidLength,80' in util,
    'No compile result is falsely recorded': 'compile succeeded' not in (root / 'README_BUILD_COMPATIBILITY_PHASE8.md').read_text().lower(),
}
for name, ok in checks.items():
    print(('PASS' if ok else 'FAIL') + ': ' + name)
failed = sum(not x for x in checks.values())
print(f'\n{len(checks)-failed}/{len(checks)} build compatibility source checks passed')
raise SystemExit(bool(failed))
