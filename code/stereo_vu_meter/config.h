// =====================================================================
//  config.h - Stereo VU meter 32x8: ALL the firmware constants
//  Project: https://www.emgi.it
// =====================================================================
#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------
//  32 x 8 logical matrix (x from the left 0..31, y from the bottom 0..7)
// ---------------------------------------------------------------------
constexpr int MATRICE_L = 32;            // columns
constexpr int MATRICE_H = 8;             // rows
constexpr int NUM_PANNELLI = 4;
constexpr int LED_PER_PANNELLO = 64;     // 8x8, index 0 = first LED of the panel

// Description of an 8x8 panel.
// Panel convention with rotation 0: LED 0 at the TOP LEFT, the first row goes from
// left to right, the rows go downwards. Serpentine = odd rows reversed.
// Rotation = how many degrees (clockwise) the panel is turned from this position.
struct Pannello {
  uint8_t gpio;        // data line (through 74AHCT125)
  uint8_t offsetX;     // logical column of the lower left corner of the panel
  uint8_t offsetY;     // logical row of the lower left corner of the panel
  uint16_t rotazione;  // 0, 90, 180, 270
  bool serpentina;     // true = zigzag rows
};

// To change the panel layout, edit ONLY this table.
constexpr Pannello PANNELLI[NUM_PANNELLI] = {
  // gpio  offX offY  rot  serpentine
  { 16,    0,   0,    0,   false },   // panel 1 (left)
  { 17,    8,   0,    0,   false },   // panel 2
  { 18,   16,   0,    0,   false },   // panel 3
  { 19,   24,   0,    0,   false },   // panel 4 (right)
};

// LED power: software limit (5 V 5 A power supply)
constexpr uint8_t  LED_VOLT = 5;
constexpr uint32_t LED_MAX_MA = 4000;

// Brightness: 8 levels, maximum ~40 % (102/255)
constexpr int NUM_LIVELLI_LUM = 8;
constexpr uint8_t LIVELLI_LUM[NUM_LIVELLI_LUM] = { 6, 12, 20, 30, 42, 56, 76, 102 };
constexpr uint8_t LUM_DEFAULT = 4;       // index 0..7

// Graphics
constexpr uint32_t FPS_OBIETTIVO = 80;   // 60-100 fps
constexpr uint32_t FRAME_US = 1000000UL / FPS_OBIETTIVO;

// ---------------------------------------------------------------------
//  Audio
// ---------------------------------------------------------------------
// LINE input: PCM1808 on I2S0 master (PCM1808 slave, FMT=0 I2S format, 24 bit in 32-bit slot)
constexpr int PIN_LIN_MCLK = 0;          // SCKI: 24.576 MHz = 512 x 48 kHz (APLL), 12.288 MHz without APLL
constexpr int PIN_LIN_BCK  = 26;
constexpr int PIN_LIN_LRCK = 25;
constexpr int PIN_LIN_DIN  = 33;
// MIC input: 2 x INMP441 on I2S1 master (no MCLK). Left mic L/R=GND, right mic L/R=3.3 V
constexpr int PIN_MIC_SCK  = 14;
constexpr int PIN_MIC_WS   = 13;
constexpr int PIN_MIC_SD   = 4;

constexpr uint32_t FREQ_CAMPIONAMENTO = 48000;
constexpr int BLOCCO = 1024;             // window for levels and FFT
constexpr int PASSO  = 512;              // new samples for each analysis (~10.7 ms)
constexpr int FFT_OGNI_PASSI = 2;        // FFT every 2 steps = ~47 fps
constexpr int I2S_DMA_DESC = 6;
constexpr int I2S_DMA_FRAME = 256;

// If L and R are swapped on the prototype, set true
constexpr bool SCAMBIA_LR_LIN = false;
constexpr bool SCAMBIA_LR_MIC = false;

// DC removal: first-order high-pass ~5 Hz
constexpr float DC_TAGLIO_HZ = 5.0f;

// VU scale
constexpr float DB_MIN = -50.0f;
constexpr float DB_MAX = 0.0f;
constexpr float ATTACCO_MS = 10.0f;
constexpr float RILASCIO_MS = 300.0f;

// Noise gate (raw RMS level, before the gain)
constexpr float GATE_LIN_DBFS = -72.0f;
constexpr float GATE_MIC_DBFS = -66.0f;

// Fixed sensitivity for each source (added to the gain), in dB
constexpr float BASE_LIN_DB = 0.0f;
constexpr float BASE_MIC_DB = 12.0f;     // the INMP441 give low levels with ambient music

// Slow auto-gain
constexpr float AGC_MAX_DB = 24.0f;      // maximum gain
constexpr float AGC_OBIETTIVO_DB = -8.0f;// where the recent maximum must sit on the scale
constexpr float AGC_SALITA_S = 10.0f;    // time constant going up (~10 s)
constexpr float AGC_DISCESA_S = 1.0f;    // faster going down (avoids constant full scale)
constexpr float AGC_INVILUPPO_S = 10.0f; // memory of the recent maximum

// Spectrum
constexpr float SPETTRO_F_MIN = 40.0f;
constexpr float SPETTRO_F_MAX = 16000.0f;
constexpr float SPETTRO_OFFSET_DB = 6.0f;   // the single bands are lower than the total level
constexpr float SPETTRO_PENDENZA_DB_OTT = 3.0f; // +3 dB/octave compensation (music is roughly pink)

// Silence
constexpr uint32_t SILENZIO_MS = 30000;

// ---------------------------------------------------------------------
//  Rhythm (hits and BPM)
// ---------------------------------------------------------------------
constexpr float BASSI_F_MIN = 40.0f;
constexpr float BASSI_F_MAX = 150.0f;
constexpr int   RITMO_STORIA = 70;            // ~1.5 s of FFT frames (47 fps)
constexpr float RITMO_RAPPORTO = 1.35f;       // energy > average x 1.35
constexpr float RITMO_K_DEV = 1.2f;           // ... and > average + 1.2 standard deviations
constexpr uint32_t RITMO_MIN_INTERVALLO_MS = 300;
constexpr float BPM_MIN = 60.0f;
constexpr float BPM_MAX = 180.0f;
constexpr uint32_t RITMO_PERSO_MS = 4000;     // no hits for 4 s -> lock lost

// ---------------------------------------------------------------------
//  Modes, peak, themes
// ---------------------------------------------------------------------
constexpr int NUM_MODI = 24;             // 1-15 bars, 16-24 light shows
constexpr int NUM_MODI_BARRE = 15;
constexpr int NUM_TEMI = 6;
constexpr uint32_t PEAK_HOLD_MS = 2000;  // peak held for exactly 2 s
constexpr uint32_t PEAK_CADUTA_MS = 60;  // then drops by 1 step every 60 ms
constexpr uint32_t FLASH_MIN_MS = 334;   // full flashes: at most 3 per second
constexpr uint8_t  FLASH_MAX_LUM = 190;  // maximum flash brightness (out of 255, before the global one)
constexpr int SHOW_BATTITI = 32;         // mode 24: the show changes every 32 hits

// ---------------------------------------------------------------------
//  Buttons (to GND, INPUT_PULLUP)
// ---------------------------------------------------------------------
constexpr int PIN_P1 = 32;               // MODE
constexpr int PIN_P2 = 27;               // THEME
constexpr int PIN_P3 = 23;               // SOURCE
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t PRESSIONE_LUNGA_MS = 600;
constexpr uint32_t RIPETIZIONE_MS = 250;
constexpr uint32_t COMBINAZIONE_MS = 3000;

// Feedback on the matrix
constexpr uint32_t FEEDBACK_MS = 900;

// NVS memory
constexpr uint32_t SALVATAGGIO_RITARDO_MS = 5000;

// Serial
constexpr uint32_t SERIALE_BAUD = 115200;
constexpr uint32_t CALIBRAZIONE_MS = 200;

// Start-up test (P1 pressed)
constexpr uint32_t TEST_COLORI_MS = 3000;
constexpr uint32_t TEST_SCANSIONE_MS = 120;

// Sources
enum Sorgente : uint8_t { SORG_LIN = 0, SORG_MIC = 1 };
