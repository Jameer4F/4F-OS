# 4F AI gateway (server-side)

This is the secure server-side bridge for the 4F assistant. The ESP32 should call
this gateway; it must never contain an OpenAI API key.

## What it does

- Accepts a short conversation history at `POST /v1/chat`.
- Authenticates the device with the `X-Device-Token` header.
- Sends the request to the OpenAI Responses API.
- Returns only the assistant's text.
- Does not expose tool calling or device-control functions.
- Does not store conversation history. Requests use `store: false`.

## Set up

1. Install Node.js 20 or newer on a private server.
2. Copy `.env.example` to `.env`.
3. Have the account owner set `OPENAI_API_KEY` on the server, not in firmware.
4. Set a long random `DEVICE_TOKEN` and choose an available `OPENAI_MODEL`.
5. Run `npm start` from this directory behind HTTPS.
6. Keep the server private to the device; do not expose an unauthenticated proxy.

The ESP32-side network client is a later integration step. The current firmware
branch only renders the chat screen and keeps its serial/offline demonstration.

## Privacy and safety

- Do not log prompts, transcripts, API keys, or device tokens.
- Use a separate token for each device and rotate it if it is exposed.
- This chat service does not operate Bruce's radio, IR, USB, or other hardware tools.
- Keep assistant responses age-appropriate.
- If the device user is under 18, a parent or legal guardian must approve use of
  OpenAI services and any associated account or billing. Review the provider's
  current terms and under-18 API guidance before enabling the service.
