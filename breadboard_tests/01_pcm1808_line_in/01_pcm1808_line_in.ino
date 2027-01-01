// =====================================================================
//  Breadboard test 1 - PCM1808 line input, L/R levels over serial
//  Board: ESP32 DevKit WROOM-32D   FQBN: esp32:esp32:esp32
//  Libraries: none (i2s_std driver included in the esp32 core)
//  Same pins, I2S port and clock settings as stereo_vu_meter (config.h, audio.cpp).
//
//  PCM1808 SCKI -> GPIO0 (MCLK)   BCK -> GPIO26   LRCK -> GPIO25   DOUT -> GPIO33
//  FMT, MD0, MD1 -> GND    VCC -> 5 V    VDD -> 3.3 V
//  GPIO0 is a boot pin and is NOT on the header of 30-pin boards: see README.md.
//  Serial monitor: 115200
// =====================================================================
#include <Arduino.h>
#include "driver/i2s_std.h"
#include "soc/soc_caps.h"
#include <math.h>

constexpr int PIN_MCLK = 0;
constexpr int PIN_BCK  = 26;
constexpr int PIN_WS   = 25;              // LRCK
constexpr int PIN_DIN  = 33;              // PCM1808 DOUT

constexpr uint32_t SAMPLE_RATE = 48000;
constexpr int STEP = 512;                 // samples per channel for each read
constexpr int DMA_DESC = 6;
constexpr int DMA_FRAMES = 256;
constexpr float DC_CUTOFF_HZ = 5.0f;      // high-pass that removes the DC, as in the firmware
constexpr uint32_t REPORT_FRAMES = SAMPLE_RATE / 2;   // one line every 0.5 s
constexpr uint32_t SETTLE_FRAMES = SAMPLE_RATE;       // first second ignored

i2s_chan_handle_t rx = nullptr;
int32_t samples[STEP * 2];                // interleaved L, R
float hpfCoeff, hpfX[2], hpfY[2];

struct Channel {
  double sumSquares, sumRaw;
  float peak;
  int32_t minRaw, maxRaw;                 // 24-bit values, to detect a stuck data line
};
Channel ch[2];
uint32_t frames = 0, settling = SETTLE_FRAMES, msReport = 0;

float toDb(float v) { return 20.0f * log10f(v + 1e-9f); }

void resetMeasure() {
  for (Channel &c : ch) c = { 0.0, 0.0, 0.0f, INT32_MAX, INT32_MIN };
  frames = 0;
  msReport = millis();
}

esp_err_t startI2S() {
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  cc.dma_desc_num = DMA_DESC;
  cc.dma_frame_num = DMA_FRAMES;
  esp_err_t err = i2s_new_channel(&cc, nullptr, &rx);
  if (err != ESP_OK) return err;

  i2s_std_config_t sc = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
      .mclk = (gpio_num_t)PIN_MCLK,
      .bclk = (gpio_num_t)PIN_BCK,
      .ws = (gpio_num_t)PIN_WS,
      .dout = I2S_GPIO_UNUSED,
      .din = (gpio_num_t)PIN_DIN,
      .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
    },
  };
  sc.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;   // as in the firmware; see README.md for the real MCLK
#if SOC_I2S_SUPPORTS_APLL
  sc.clk_cfg.clk_src = I2S_CLK_SRC_APLL;
#endif
  sc.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
  err = i2s_channel_init_std_mode(rx, &sc);
  if (err != ESP_OK) return err;
  return i2s_channel_enable(rx);
}

void printReport() {
  static const char *const NAME[2] = { "L", "R" };
  uint32_t ms = millis() - msReport;
  for (int c = 0; c < 2; c++) {
    if (ch[c].minRaw == ch[c].maxRaw) {
      Serial.printf("%s  NO DATA (stuck at 0x%06lX)        | ", NAME[c],
                    (unsigned long)(ch[c].minRaw & 0xFFFFFF));
      continue;
    }
    // +3.01 dB: a full-scale sine reads 0 dBFS, as in the firmware
    float rms = toDb(sqrtf((float)(ch[c].sumSquares / frames))) + 3.01f;
    float dc = (float)(ch[c].sumRaw / frames) * 100.0f;
    Serial.printf("%s %6.1f dBFS pk %6.1f DC %+5.2f%%%s | ", NAME[c], rms, toDb(ch[c].peak), dc,
                  ch[c].peak > 0.99f ? " CLIP" : "");
  }
  Serial.printf("%lu Hz\n", ms ? (unsigned long)((uint64_t)frames * 1000 / ms) : 0UL);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println(F("Test 1: PCM1808 on I2S0"));
  hpfCoeff = expf(-2.0f * (float)PI * DC_CUTOFF_HZ / (float)SAMPLE_RATE);
  esp_err_t err = startI2S();
  if (err != ESP_OK) {
    Serial.printf("ERROR: I2S not started (%s). Stopped.\n", esp_err_to_name(err));
    while (true) delay(1000);
  }
#if SOC_I2S_SUPPORTS_APLL
  Serial.println(F("MCLK source: APLL"));
#else
  Serial.println(F("MCLK source: default clock (APLL not enabled in this core)"));
#endif
  resetMeasure();
}

void loop() {
  size_t bytes = 0;
  esp_err_t err = i2s_channel_read(rx, samples, sizeof(samples), &bytes, 200);
  if (err != ESP_OK || bytes == 0) {
    Serial.printf("ERROR: I2S read (%s)\n", esp_err_to_name(err));
    delay(500);
    return;
  }
  int n = (int)(bytes / (2 * sizeof(int32_t)));
  for (int i = 0; i < n; i++) {
    for (int c = 0; c < 2; c++) {
      int32_t raw = samples[2 * i + c];
      float x = (float)raw / 2147483648.0f;      // 24 bits left-aligned in 32
      float y = x - hpfX[c] + hpfCoeff * hpfY[c];
      hpfX[c] = x;
      hpfY[c] = y;
      if (settling) continue;                    // the filter runs, nothing is measured
      Channel &k = ch[c];
      int32_t v = raw >> 8;
      if (v < k.minRaw) k.minRaw = v;
      if (v > k.maxRaw) k.maxRaw = v;
      k.sumSquares += (double)(y * y);
      k.sumRaw += x;
      if (fabsf(y) > k.peak) k.peak = fabsf(y);
    }
    if (settling) {
      if (--settling == 0) resetMeasure();
    } else {
      frames++;
    }
  }
  if (frames >= REPORT_FRAMES) {
    printReport();
    resetMeasure();
  }
}
