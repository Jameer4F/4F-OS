#pragma once

// Example only. Copy this file to voice_secrets.h on the development computer.
// Do not commit voice_secrets.h. The gateway API key is NOT placed here.
#define VOICE_WIFI_SSID "YOUR_WIFI_NAME"
#define VOICE_WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#define VOICE_GATEWAY_HOST "YOUR_GATEWAY_HOSTNAME"
#define VOICE_GATEWAY_PORT 443
#define VOICE_GATEWAY_PATH "/v1/voice"
#define VOICE_DEVICE_TOKEN "A_LONG_RANDOM_DEVICE_TOKEN"

// Use the PEM CA certificate that issued the HTTPS certificate for your gateway.
// TLS verification must remain enabled; do not replace this with an insecure mode.
#define VOICE_GATEWAY_CA_CERT R"4FCA(
-----BEGIN CERTIFICATE-----
PASTE_THE_GATEWAY_CA_CERTIFICATE_HERE
-----END CERTIFICATE-----
)4FCA"
