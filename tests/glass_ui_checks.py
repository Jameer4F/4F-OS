from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
glass = (ROOT / "src/ui/glass.h").read_text()
ui = (ROOT / "src/ui/ui.cpp").read_text()
main = (ROOT / "src/main.cpp").read_text()
utilities = (ROOT / "src/utilities/utilities.cpp").read_text()

checks = {
    "shared glass theme exists": "namespace GlassUI" in glass,
    "black background palette": "constexpr uint16_t BG = 0x0000" in glass,
    "gloss panel highlights": "drawFastHLine(x+8, y+2" in glass,
    "rounded glass buttons": "fillRoundRect" in glass and "drawRoundRect" in glass,
    "selection has purple and blue edge accents": "PURPLE" in glass and "BLUE" in glass,
    "home screen fits landscape display": "drawString(message.substring(0, 35), 22, 117" in ui,
    "main menu uses compact glass buttons": "GlassUI::glassButton" in ui,
    "system screens use shared theme": 'GlassUI::header(tft, title)' in main,
    "utilities use shared glass header": "GlassUI::header(t,title)" in utilities,
    "utility selections use glass buttons": "GlassUI::glassButton" in utilities,
}
for name, ok in checks.items():
    print(("PASS" if ok else "FAIL") + ": " + name)
print(f"\\n{sum(checks.values())}/{len(checks)} glass UI checks passed")
raise SystemExit(0 if all(checks.values()) else 1)
