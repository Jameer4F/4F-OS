#pragma once

// Secret values belong in include/voice_secrets.h, which is ignored by Git.
// Copy include/voice_secrets.example.h locally and rename it to voice_secrets.h.
#if __has_include("voice_secrets.h")
#include "voice_secrets.h"
#endif

#ifndef VOICE_WIFI_SSID
#define VOICE_WIFI_SSID ""
#endif
#ifndef VOICE_WIFI_PASSWORD
#define VOICE_WIFI_PASSWORD ""
#endif
#ifndef VOICE_GATEWAY_HOST
#define VOICE_GATEWAY_HOST ""
#endif
#ifndef VOICE_GATEWAY_PORT
#define VOICE_GATEWAY_PORT 443
#endif
#ifndef VOICE_GATEWAY_PATH
#define VOICE_GATEWAY_PATH "/v1/voice"
#endif
#ifndef VOICE_DEVICE_TOKEN
#define VOICE_DEVICE_TOKEN ""
#endif
#ifndef VOICE_GATEWAY_CA_CERT
#define VOICE_GATEWAY_CA_CERT ""
#endif
