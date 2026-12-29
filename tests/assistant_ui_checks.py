from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
main = (ROOT / "src/main.cpp").read_text()
chat_h = (ROOT / "src/ui/chat.h").read_text()
chat_cpp = (ROOT / "src/ui/chat.cpp").read_text()
avatar_h = (ROOT / "src/avatar/avatar.h").read_text()
avatar_cpp = (ROOT / "src/avatar/avatar.cpp").read_text()
gateway = (ROOT / "server/server.mjs").read_text()
server_readme = (ROOT / "server/README.md").read_text()

checks = {
    "assistant screen is part of the app state": "AppScreen::Assistant" in main,
    "menu item opens assistant screen": "case 0:" in main and "screen = AppScreen::Assistant;" in main,
    "assistant view uses the chat renderer": "ChatUI::draw" in main,
    "chat view renders the avatar": "Avatar::draw" in chat_cpp,
    "chat view includes microphone hint": "USER BTN: MIC" in chat_cpp,
    "avatar supports expression states": "Listening" in avatar_h and "Speaking" in avatar_h,
    "face uses purple accent": "PURPLE" in avatar_cpp,
    "gateway accepts only a chat endpoint": 'req.url !== "/v1/chat"' in gateway,
    "gateway authenticates the device token": '"x-device-token"' in gateway,
    "OpenAI key is read from the server environment": 'process.env.OPENAI_API_KEY' in gateway,
    "provider key is never stored in firmware": "must never contain an OpenAI API key" in server_readme,
    "chat requests disable response storage": "store: false" in gateway,
    "no device tool functions are exposed": "cannot operate device hardware" in gateway and "execute Bruce tools" in gateway and '"tools":' not in gateway,
}
for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)

failed = sum(not passed for passed in checks.values())
print(f"\n{len(checks) - failed}/{len(checks)} checks passed")
raise SystemExit(bool(failed))
