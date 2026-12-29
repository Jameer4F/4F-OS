# 4F voice conversations — Phase 2

## Included in this phase

- A dedicated firmware voice module for T-Embed CC1101 Plus.
- 24 kHz mono PCM audio transport, matching the Realtime audio format.
- Secure WebSocket connection to the user's configured HTTPS/WSS gateway.
- TLS CA validation; insecure TLS is not enabled.
- A server-side Realtime WebSocket relay with server-held credentials.
- Server VAD for hands-free turn detection and automatic spoken responses.
- Spoken output streamed back to the onboard I2S speaker.
- Input/output transcript fields for the 4F display where the model emits them.
- A bounded speaker queue and a ten-minute gateway session limit.

## Not yet completed

- Wi-Fi provisioning UI. This phase expects credentials in a local ignored
  `include/voice_secrets.h` file.
- A deployed gateway host and adult-managed provider credentials.
- A physical microphone/speaker test on the exact T-Embed CC1101 Plus.
- Barge-in while 4F is speaking. The first implementation pauses microphone
  streaming during assistant playback to avoid speaker-to-microphone feedback.
- Live test of server VAD, transcripts, audio latency, and gateway reconnects.
- Integration into an official Bruce firmware fork. This remains a separate
  phase; the existing 4F-OS utility menus are not the original Bruce menus.

## Privacy and safety

The device sends microphone audio only after the user starts a voice session.
Stop closes the WebSocket and disables microphone capture. The gateway keeps
the provider API key server-side, does not log conversations, and does not
offer device-control tools. Adult approval and management are required for
provider account access and any billing for a user under 18.
