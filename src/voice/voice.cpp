#include "voice.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <WebSocketsClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <stdint.h>
#include <string.h>

#include "audio/audio.h"
#include "voice_config.h"

namespace {
constexpr size_t MIC_INPUT_SAMPLES = 320;       // 20 ms at the PDM driver's 16 kHz
constexpr size_t MIC_OUTPUT_SAMPLES = 480;      // Resampled to 24 kHz for Realtime
constexpr size_t MAX_DECODED_SAMPLES = 4096;
constexpr size_t SPEAKER_CHUNK_SAMPLES = 480;   // 20 ms at 24 kHz
constexpr UBaseType_t SPEAKER_QUEUE_LENGTH = 32;

struct SpeakerChunk {
  uint16_t count;
  int16_t samples[SPEAKER_CHUNK_SAMPLES];
};

WebSocketsClient socket;
QueueHandle_t speakerQueue = nullptr;
TaskHandle_t speakerTaskHandle = nullptr;

bool initialized = false;
bool active = false;
bool socketStarted = false;
bool sessionReady = false;
volatile bool speaking = false;
volatile bool outputComplete = false;
uint32_t lastMicSend = 0;
String currentStatus = "VOICE NOT STARTED";
String userText = "Press the user button to start voice chat.";
String assistantText = "Hi. I'm 4F. I'm ready to listen.";

const char *base64Alphabet =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

bool voiceConfigurationAvailable() {
  return strlen(VOICE_WIFI_SSID) > 0 &&
         strlen(VOICE_GATEWAY_HOST) > 0 &&
         strlen(VOICE_GATEWAY_PATH) > 0 &&
         strlen(VOICE_DEVICE_TOKEN) > 0 &&
         strlen(VOICE_GATEWAY_CA_CERT) > 0 &&
         strstr(VOICE_GATEWAY_CA_CERT, "BEGIN CERTIFICATE") != nullptr &&
         strstr(VOICE_GATEWAY_CA_CERT, "PASTE_THE_GATEWAY") == nullptr;
}

size_t encodeBase64(const uint8_t *input, size_t inputLength,
                    char *output, size_t outputCapacity) {
  const size_t required = 4 * ((inputLength + 2) / 3) + 1;
  if (!input || !output || outputCapacity < required) return 0;

  size_t out = 0;
  for (size_t i = 0; i < inputLength; i += 3) {
    const size_t remaining = inputLength - i;
    const uint32_t a = input[i];
    const uint32_t b = remaining > 1 ? input[i + 1] : 0;
    const uint32_t c = remaining > 2 ? input[i + 2] : 0;
    const uint32_t triple = (a << 16) | (b << 8) | c;

    output[out++] = base64Alphabet[(triple >> 18) & 0x3F];
    output[out++] = base64Alphabet[(triple >> 12) & 0x3F];
    output[out++] = remaining > 1 ? base64Alphabet[(triple >> 6) & 0x3F] : '=';
    output[out++] = remaining > 2 ? base64Alphabet[triple & 0x3F] : '=';
  }
  output[out] = '\0';
  return out;
}

int decodeBase64Value(char ch) {
  if (ch >= 'A' && ch <= 'Z') return ch - 'A';
  if (ch >= 'a' && ch <= 'z') return ch - 'a' + 26;
  if (ch >= '0' && ch <= '9') return ch - '0' + 52;
  if (ch == '+') return 62;
  if (ch == '/') return 63;
  return -1;
}

size_t decodeBase64(const char *input, size_t inputLength,
                    uint8_t *output, size_t outputCapacity) {
  if (!input || !output || inputLength == 0 || inputLength % 4 != 0) return 0;
  size_t out = 0;
  uint32_t accumulator = 0;
  int bits = 0;

  for (size_t i = 0; i < inputLength; ++i) {
    if (input[i] == '=') break;
    const int value = decodeBase64Value(input[i]);
    if (value < 0) return 0;
    accumulator = (accumulator << 6) | static_cast<uint32_t>(value);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      if (out >= outputCapacity) return 0;
      output[out++] = static_cast<uint8_t>((accumulator >> bits) & 0xFF);
    }
  }
  return out;
}

void speakerTask(void *unused) {
  (void)unused;
  SpeakerChunk chunk{};

  for (;;) {
    if (speakerQueue &&
        xQueueReceive(speakerQueue, &chunk, pdMS_TO_TICKS(20)) == pdTRUE) {
      Audio::writeSamples(chunk.samples, chunk.count);
    }

    if (outputComplete && speakerQueue &&
        uxQueueMessagesWaiting(speakerQueue) == 0) {
      outputComplete = false;
      speaking = false;
      if (active && sessionReady) {
        currentStatus = "LISTENING";
        Audio::setListening(true);
      }
    }
  }
}

void queueSpeakerPcm(const char *base64, size_t encodedLength) {
  static uint8_t decoded[MAX_DECODED_SAMPLES * sizeof(int16_t)];
  const size_t decodedBytes = decodeBase64(
      base64, encodedLength, decoded, sizeof(decoded));
  if (decodedBytes < 2 || (decodedBytes % 2) != 0) return;

  const size_t totalSamples = decodedBytes / sizeof(int16_t);
  size_t offset = 0;
  while (offset < totalSamples) {
    SpeakerChunk chunk{};
    size_t count = totalSamples - offset;
    if (count > SPEAKER_CHUNK_SAMPLES) count = SPEAKER_CHUNK_SAMPLES;
    chunk.count = static_cast<uint16_t>(count);

    for (size_t i = 0; i < count; ++i) {
      const size_t byteIndex = (offset + i) * 2;
      const uint16_t value = static_cast<uint16_t>(decoded[byteIndex]) |
          (static_cast<uint16_t>(decoded[byteIndex + 1]) << 8);
      chunk.samples[i] = static_cast<int16_t>(value);
    }

    if (xQueueSend(speakerQueue, &chunk, 0) != pdTRUE) {
      currentStatus = "AUDIO BUFFER FULL";
      return;
    }
    offset += count;
  }
}

void onSocketEvent(WStype_t type, uint8_t *payload, size_t length) {
  if (type == WStype_CONNECTED) {
    currentStatus = "CONNECTED / CONFIGURING VOICE";
    return;
  }

  if (type == WStype_DISCONNECTED) {
    sessionReady = false;
    speaking = false;
    outputComplete = false;
    Audio::setListening(false);
    currentStatus = "VOICE CONNECTION LOST";
    return;
  }

  if (type != WStype_TEXT || !payload || length == 0) return;

  JsonDocument event;
  const DeserializationError parseError =
      deserializeJson(event, reinterpret_cast<const char *>(payload), length);
  if (parseError) return;

  const char *eventType = event["type"] | "";
  if (strcmp(eventType, "session.updated") == 0) {
    sessionReady = true;
    currentStatus = "LISTENING / VOICE READY";
    Audio::setListening(true);
  } else if (strcmp(eventType, "input_audio_buffer.speech_started") == 0) {
    userText = "Listening...";
    currentStatus = "LISTENING";
    if (!speaking) Audio::setListening(true);
  } else if (strcmp(eventType, "input_audio_buffer.speech_stopped") == 0) {
    currentStatus = "THINKING";
    Audio::setListening(false);
  } else if (strcmp(eventType, "conversation.item.input_audio_transcription.completed") == 0) {
    const char *transcript = event["transcript"] | "";
    if (transcript[0]) userText = transcript;
  } else if (strcmp(eventType, "response.created") == 0) {
    assistantText = "";
  } else if (strcmp(eventType, "response.output_audio_transcript.delta") == 0) {
    const char *delta = event["delta"] | "";
    if (delta[0]) {
      if (assistantText.length() > 180) assistantText = "";
      assistantText += delta;
      currentStatus = "4F SPEAKING";
    }
  } else if (strcmp(eventType, "response.output_audio.delta") == 0) {
    const char *delta = event["delta"] | "";
    if (delta[0]) {
      speaking = true;
      Audio::setListening(false);
      queueSpeakerPcm(delta, strlen(delta));
      currentStatus = "4F SPEAKING";
    }
  } else if (strcmp(eventType, "response.done") == 0) {
    outputComplete = true;
  } else if (strcmp(eventType, "error") == 0) {
    sessionReady = false;
    Audio::setListening(false);
    currentStatus = "VOICE SERVICE ERROR";
  } else if (strcmp(eventType, "gateway.status") == 0) {
    const char *status = event["status"] | "CONNECTING";
    currentStatus = status;
  }
}

void sendMicrophoneChunk() {
  static int16_t micSamples[MIC_INPUT_SAMPLES];
  static int16_t resampled[MIC_OUTPUT_SAMPLES];
  static char encoded[4 * ((MIC_OUTPUT_SAMPLES * sizeof(int16_t) + 2) / 3) + 1];

  if (!active || !sessionReady || speaking || !socket.isConnected()) return;
  if (millis() - lastMicSend < 18) return;
  lastMicSend = millis();

  const size_t count = Audio::readSamples(micSamples, MIC_INPUT_SAMPLES, 4);
  if (count != MIC_INPUT_SAMPLES) return;

  // Linear interpolation converts 16 kHz PDM mic samples to the 24 kHz
  // PCM format required by the Realtime API.
  for (size_t i = 0; i < MIC_OUTPUT_SAMPLES; ++i) {
    const size_t positionNumerator = i * 2;
    const size_t index = positionNumerator / 3;
    const size_t fraction = positionNumerator % 3;
    const int32_t first = micSamples[index];
    const int32_t second = (index + 1 < MIC_INPUT_SAMPLES)
        ? micSamples[index + 1] : first;
    const int32_t interpolated = first + ((second - first) * static_cast<int32_t>(fraction)) / 3;
    resampled[i] = static_cast<int16_t>(interpolated);
  }

  const size_t encodedLength = encodeBase64(
      reinterpret_cast<const uint8_t *>(resampled),
      MIC_OUTPUT_SAMPLES * sizeof(int16_t),
      encoded,
      sizeof(encoded));
  if (encodedLength == 0) return;

  String message;
  message.reserve(encodedLength + 64);
  message = "{\"type\":\"input_audio_buffer.append\",\"audio\":\"";
  message += encoded;
  message += "\"}";
  socket.sendTXT(message);
}

}  // namespace

bool Voice::begin() {
  if (initialized) return true;

  speakerQueue = xQueueCreate(SPEAKER_QUEUE_LENGTH, sizeof(SpeakerChunk));
  if (!speakerQueue) {
    currentStatus = "AUDIO QUEUE UNAVAILABLE";
    return false;
  }

  if (xTaskCreatePinnedToCore(speakerTask, "4F speaker", 4096, nullptr, 1,
                              &speakerTaskHandle, 1) != pdPASS) {
    vQueueDelete(speakerQueue);
    speakerQueue = nullptr;
    currentStatus = "AUDIO TASK UNAVAILABLE";
    return false;
  }

  socket.onEvent(onSocketEvent);
  socket.setReconnectInterval(3000);
  socket.enableHeartbeat(15000, 3000, 2);
  initialized = true;
  currentStatus = voiceConfigurationAvailable()
      ? "VOICE READY TO CONNECT" : "VOICE CONFIGURATION REQUIRED";
  return true;
}

bool Voice::start() {
  if (!initialized && !begin()) return false;
  if (active) return true;

  if (!voiceConfigurationAvailable()) {
    currentStatus = "VOICE SETUP REQUIRED";
    return false;
  }
  if (!Audio::microphoneReady() || !Audio::speakerReady()) {
    currentStatus = "MIC / SPEAKER UNAVAILABLE";
    return false;
  }

  active = true;
  sessionReady = false;
  speaking = false;
  outputComplete = false;
  lastMicSend = 0;
  userText = "Listening for your voice...";
  assistantText = "I'm connecting to the secure voice service.";
  currentStatus = "CONNECTING TO WI-FI";
  Audio::setListening(false);

  WiFi.mode(WIFI_STA);
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.begin(VOICE_WIFI_SSID, VOICE_WIFI_PASSWORD);
  }
  return true;
}

void Voice::stop() {
  active = false;
  sessionReady = false;
  speaking = false;
  outputComplete = false;
  Audio::setListening(false);

  if (socketStarted) {
    socket.disconnect();
    socketStarted = false;
  }
  if (speakerQueue) xQueueReset(speakerQueue);
  currentStatus = "VOICE STOPPED";
  userText = "Voice chat stopped.";
}

void Voice::tick() {
  if (!initialized) return;

  if (active && WiFi.status() != WL_CONNECTED) {
    sessionReady = false;
    Audio::setListening(false);
    currentStatus = "CONNECTING TO WI-FI";
  }

  if (active && WiFi.status() == WL_CONNECTED && !socketStarted) {
    // Certificate validation is mandatory. The CA PEM is supplied in the
    // private, gitignored voice_secrets.h file; insecure TLS is never used.
    String headers = String("X-Device-Token: ") + VOICE_DEVICE_TOKEN + "\r\n";
    socket.setExtraHeaders(headers.c_str());
    socket.beginSslWithCA(VOICE_GATEWAY_HOST, VOICE_GATEWAY_PORT,
                          VOICE_GATEWAY_PATH, VOICE_GATEWAY_CA_CERT);
    socketStarted = true;
    currentStatus = "OPENING VERIFIED TLS LINK";
  }

  if (socketStarted) socket.loop();
  if (active && sessionReady) sendMicrophoneChunk();
}

bool Voice::isActive() { return active; }
bool Voice::isConnected() { return active && sessionReady && socket.isConnected(); }
bool Voice::isSpeaking() { return speaking; }
String Voice::status() { return currentStatus; }
String Voice::lastUserMessage() { return userText; }
String Voice::lastAssistantMessage() { return assistantText; }
