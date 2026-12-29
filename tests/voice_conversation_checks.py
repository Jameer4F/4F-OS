from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
voice = (ROOT / "src/voice/voice.cpp").read_text()
audio = (ROOT / "src/audio/audio.cpp").read_text()
header = (ROOT / "src/voice/voice.h").read_text()
gateway = (ROOT / "server/server.mjs").read_text()
ini = (ROOT / "platformio.ini").read_text()
secrets_example = (ROOT / "include/voice_secrets.example.h").read_text()
gitignore = (ROOT / ".gitignore").read_text()

checks = {
    "voice API is exposed": "bool start();" in header and "void tick();" in header,
    "Realtime model is proxied by gateway": "OPENAI_REALTIME_MODEL" in gateway,
    "gateway uses Realtime WebSocket": "wss://api.openai.com/v1/realtime?model=" in gateway,
    "gateway keeps provider key server-side": 'Authorization: \\`Bearer ${API_KEY}\\`' in gateway,
    "gateway requires device token": 'req.headers["x-device-token"]' in gateway,
    "gateway configures 24 kHz PCM input and output": gateway.count('rate: 24000') >= 2,
    "gateway uses server VAD": 'type: "server_vad"' in gateway,
    "gateway does not expose device tools": "cannot operate Bruce hardware" in gateway,
    "firmware uses verified TLS CA": "beginSslWithCA" in voice,
    "firmware streams PCM append events": "input_audio_buffer.append" in voice,
    "firmware handles Realtime output audio": "response.output_audio.delta" in voice,
    "firmware pauses microphone during playback": "Audio::setListening(false)" in voice,
    "microphone remains 16 kHz": "MIC_SAMPLE_RATE = 16000" in audio,
    "speaker output is 24 kHz": "SPEAKER_SAMPLE_RATE = 24000" in audio,
    "websocket dependency is present": "links2004/WebSockets" in ini,
    "private firmware secrets are gitignored": "include/voice_secrets.h" in gitignore,
    "example explicitly keeps API key off device": "OPENAI_API_KEY" not in secrets_example,
}
for name, passed in checks.items():
    print(("PASS" if passed else "FAIL") + ": " + name)

failed = sum(not passed for passed in checks.values())
print(f"\n{len(checks) - failed}/{len(checks)} checks passed")
raise SystemExit(bool(failed))
