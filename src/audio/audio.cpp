#include "audio.h"

#include <math.h>
#include "board_config.h"
#include "driver/i2s.h"
#include "esp_err.h"

namespace {
constexpr i2s_port_t MIC_PORT = I2S_NUM_0;
constexpr i2s_port_t SPEAKER_PORT = I2S_NUM_1;
constexpr uint32_t MIC_SAMPLE_RATE = 16000;
constexpr uint32_t SPEAKER_SAMPLE_RATE = 24000;
constexpr size_t DMA_BUFFER_COUNT = 6;
constexpr size_t DMA_BUFFER_LENGTH = 256;
constexpr size_t OUTPUT_CHUNK_FRAMES = 128;

bool listening = false;
bool micReady = false;
bool speakerReadyFlag = false;
int16_t outputFrames[OUTPUT_CHUNK_FRAMES * 2];

bool beginMicrophone() {
  i2s_config_t config = {};
  config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_RX | I2S_MODE_PDM);
  config.sample_rate = MIC_SAMPLE_RATE;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  config.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  config.dma_buf_count = DMA_BUFFER_COUNT;
  config.dma_buf_len = DMA_BUFFER_LENGTH;
  config.use_apll = false;
  config.tx_desc_auto_clear = false;
  config.fixed_mclk = 0;

  if (i2s_driver_install(MIC_PORT, &config, 0, nullptr) != ESP_OK) return false;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = Board::MIC_CLK;
  pins.ws_io_num = I2S_PIN_NO_CHANGE;
  pins.data_out_num = I2S_PIN_NO_CHANGE;
  pins.data_in_num = Board::MIC_DATA;
  if (i2s_set_pin(MIC_PORT, &pins) != ESP_OK) {
    i2s_driver_uninstall(MIC_PORT);
    return false;
  }
  if (i2s_set_pdm_rx_down_sample(MIC_PORT, I2S_PDM_DSR_8S) != ESP_OK) {
    i2s_driver_uninstall(MIC_PORT);
    return false;
  }
  return true;
}

bool beginSpeaker() {
  i2s_config_t config = {};
  config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
  config.sample_rate = SPEAKER_SAMPLE_RATE;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  config.dma_buf_count = DMA_BUFFER_COUNT;
  config.dma_buf_len = DMA_BUFFER_LENGTH;
  config.use_apll = false;
  config.tx_desc_auto_clear = true;
  config.fixed_mclk = 0;

  if (i2s_driver_install(SPEAKER_PORT, &config, 0, nullptr) != ESP_OK) return false;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = Board::SPEAKER_BCLK;
  pins.ws_io_num = Board::SPEAKER_LRCLK;
  pins.data_out_num = Board::SPEAKER_DOUT;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(SPEAKER_PORT, &pins) != ESP_OK) {
    i2s_driver_uninstall(SPEAKER_PORT);
    return false;
  }
  return true;
}
}

bool Audio::begin() {
  listening = false;
  micReady = beginMicrophone();
  speakerReadyFlag = beginSpeaker();
  return micReady || speakerReadyFlag;
}

void Audio::playReadyTone() {
  if (!speakerReadyFlag) return;
  int16_t tone[320];
  for (size_t i = 0; i < 320; ++i) {
    const float envelope = 1.0f - (static_cast<float>(i) / 320.0f);
    tone[i] = static_cast<int16_t>(4500.0f * envelope *
        sinf(2.0f * 3.14159265f * 660.0f * static_cast<float>(i) / SPEAKER_SAMPLE_RATE));
  }
  writeSamples(tone, 320);
}

void Audio::setListening(bool enabled) {
  listening = enabled && micReady;
  if (micReady) i2s_zero_dma_buffer(MIC_PORT);
}

bool Audio::isListening() { return listening; }
bool Audio::microphoneReady() { return micReady; }
bool Audio::speakerReady() { return speakerReadyFlag; }

size_t Audio::readSamples(int16_t *destination, size_t sampleCapacity,
                          uint32_t timeoutMs) {
  if (!micReady || !listening || !destination || sampleCapacity == 0) return 0;
  size_t bytesRead = 0;
  const size_t requested = sampleCapacity * sizeof(int16_t);
  const TickType_t wait = pdMS_TO_TICKS(timeoutMs);
  if (i2s_read(MIC_PORT, destination, requested, &bytesRead, wait) != ESP_OK) return 0;
  return bytesRead / sizeof(int16_t);
}

size_t Audio::writeSamples(const int16_t *samples, size_t sampleCount) {
  if (!speakerReadyFlag || !samples || sampleCount == 0) return 0;
  size_t writtenSamples = 0;
  while (writtenSamples < sampleCount) {
    size_t frames = sampleCount - writtenSamples;
    if (frames > OUTPUT_CHUNK_FRAMES) frames = OUTPUT_CHUNK_FRAMES;
    for (size_t i = 0; i < frames; ++i) {
      outputFrames[i * 2] = samples[writtenSamples + i];
      outputFrames[i * 2 + 1] = samples[writtenSamples + i];
    }
    size_t bytesWritten = 0;
    const size_t bytes = frames * 2 * sizeof(int16_t);
    if (i2s_write(SPEAKER_PORT, outputFrames, bytes, &bytesWritten, portMAX_DELAY) != ESP_OK) break;
    writtenSamples += (bytesWritten / (2 * sizeof(int16_t)));
    if (bytesWritten == 0) break;
  }
  return writtenSamples;
}
