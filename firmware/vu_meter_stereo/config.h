// =====================================================================
//  config.h - VU Meter Stereo 32x8: TUTTE le costanti del firmware
//  Progetto: https://www.emgi.it
// =====================================================================
#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------
//  Matrice logica 32 x 8 (x da sinistra 0..31, y dal basso 0..7)
// ---------------------------------------------------------------------
constexpr int MATRICE_L = 32;            // colonne
constexpr int MATRICE_H = 8;             // righe
constexpr int NUM_PANNELLI = 4;
constexpr int LED_PER_PANNELLO = 64;     // 8x8, indice 0 = primo LED del pannello

// Descrizione di un pannello 8x8.
// Convenzione del pannello con rotazione 0: LED 0 in ALTO A SINISTRA, la prima riga va da
// sinistra a destra, le righe scendono verso il basso. Serpentina = righe dispari al contrario.
// Rotazione = di quanti gradi (senso orario) e' girato il pannello rispetto a questa posizione.
struct Pannello {
  uint8_t gpio;        // linea dati (via 74AHCT125)
  uint8_t offsetX;     // colonna logica dell'angolo in basso a sinistra del pannello
  uint8_t offsetY;     // riga logica dell'angolo in basso a sinistra del pannello
  uint16_t rotazione;  // 0, 90, 180, 270
  bool serpentina;     // true = righe a zig-zag
};

// Cambiare disposizione dei pannelli = modificare SOLO questa tabella.
constexpr Pannello PANNELLI[NUM_PANNELLI] = {
  // gpio  offX offY  rot  serpentina
  { 16,    0,   0,    0,   false },   // pannello 1 (sinistra)
  { 17,    8,   0,    0,   false },   // pannello 2
  { 18,   16,   0,    0,   false },   // pannello 3
  { 19,   24,   0,    0,   false },   // pannello 4 (destra)
};

// Alimentazione LED: limite software (alimentatore 5 V 5 A)
constexpr uint8_t  LED_VOLT = 5;
constexpr uint32_t LED_MAX_MA = 4000;

// Luminosita': 8 livelli, massimo ~40 % (102/255)
constexpr int NUM_LIVELLI_LUM = 8;
constexpr uint8_t LIVELLI_LUM[NUM_LIVELLI_LUM] = { 6, 12, 20, 30, 42, 56, 76, 102 };
constexpr uint8_t LUM_DEFAULT = 4;       // indice 0..7

// Grafica
constexpr uint32_t FPS_OBIETTIVO = 80;   // 60-100 fps
constexpr uint32_t FRAME_US = 1000000UL / FPS_OBIETTIVO;

// ---------------------------------------------------------------------
//  Audio
// ---------------------------------------------------------------------
// Ingresso LINEA: PCM1808 su I2S0 master (PCM1808 slave, FMT=0 formato I2S, 24 bit in slot 32)
constexpr int PIN_LIN_MCLK = 0;          // SCKI 12,288 MHz = 256 x 48 kHz
constexpr int PIN_LIN_BCK  = 26;
constexpr int PIN_LIN_LRCK = 25;
constexpr int PIN_LIN_DIN  = 33;
// Ingresso MIC: 2 x INMP441 su I2S1 master (senza MCLK). Mic sinistro L/R=GND, destro L/R=3,3 V
constexpr int PIN_MIC_SCK  = 14;
constexpr int PIN_MIC_WS   = 13;
constexpr int PIN_MIC_SD   = 4;

constexpr uint32_t FREQ_CAMPIONAMENTO = 48000;
constexpr int BLOCCO = 1024;             // finestra per livelli e FFT
constexpr int PASSO  = 512;              // nuovi campioni per ogni analisi (~10,7 ms)
constexpr int FFT_OGNI_PASSI = 2;        // FFT ogni 2 passi = ~47 fps
constexpr int I2S_DMA_DESC = 6;
constexpr int I2S_DMA_FRAME = 256;

// Se L e R risultano invertiti sul prototipo, mettere true
constexpr bool SCAMBIA_LR_LIN = false;
constexpr bool SCAMBIA_LR_MIC = false;

// Rimozione DC: passa-alto del primo ordine ~5 Hz
constexpr float DC_TAGLIO_HZ = 5.0f;

// Scala del VU
constexpr float DB_MIN = -50.0f;
constexpr float DB_MAX = 0.0f;
constexpr float ATTACCO_MS = 10.0f;
constexpr float RILASCIO_MS = 300.0f;

// Noise gate (livello RMS grezzo, prima del guadagno)
constexpr float GATE_LIN_DBFS = -72.0f;
constexpr float GATE_MIC_DBFS = -66.0f;

// Sensibilita' fissa per sorgente (sommata al guadagno), in dB
constexpr float BASE_LIN_DB = 0.0f;
constexpr float BASE_MIC_DB = 12.0f;     // gli INMP441 danno livelli bassi con musica ambientale

// Auto-guadagno lento
constexpr float AGC_MAX_DB = 24.0f;      // guadagno massimo
constexpr float AGC_OBIETTIVO_DB = -8.0f;// dove deve stare il massimo recente sulla scala
constexpr float AGC_SALITA_S = 10.0f;    // costante di tempo in salita (~10 s)
constexpr float AGC_DISCESA_S = 1.0f;    // in discesa piu' veloce (evita il fondo scala fisso)
constexpr float AGC_INVILUPPO_S = 10.0f; // memoria del massimo recente

// Spettro
constexpr float SPETTRO_F_MIN = 40.0f;
constexpr float SPETTRO_F_MAX = 16000.0f;
constexpr float SPETTRO_OFFSET_DB = 6.0f;   // le singole bande sono piu' basse del livello totale
constexpr float SPETTRO_PENDENZA_DB_OTT = 3.0f; // compensazione +3 dB/ottava (musica ~rosa)

// Silenzio
constexpr uint32_t SILENZIO_MS = 30000;

// ---------------------------------------------------------------------
//  Ritmo (colpi e BPM)
// ---------------------------------------------------------------------
constexpr float BASSI_F_MIN = 40.0f;
constexpr float BASSI_F_MAX = 150.0f;
constexpr int   RITMO_STORIA = 70;            // ~1,5 s di frame FFT (47 fps)
constexpr float RITMO_RAPPORTO = 1.35f;       // energia > media x 1,35
constexpr float RITMO_K_DEV = 1.2f;           // ... e > media + 1,2 deviazioni standard
constexpr uint32_t RITMO_MIN_INTERVALLO_MS = 300;
constexpr float BPM_MIN = 60.0f;
constexpr float BPM_MAX = 180.0f;
constexpr uint32_t RITMO_PERSO_MS = 4000;     // senza colpi per 4 s -> aggancio perso

// ---------------------------------------------------------------------
//  Modi, picco, temi
// ---------------------------------------------------------------------
constexpr int NUM_MODI = 24;             // 1-15 barre, 16-24 giochi di luce
constexpr int NUM_MODI_BARRE = 15;
constexpr int NUM_TEMI = 6;
constexpr uint32_t PEAK_HOLD_MS = 2000;  // picco fermo esattamente 2 s
constexpr uint32_t PEAK_CADUTA_MS = 60;  // poi scende di 1 gradino ogni 60 ms
constexpr uint32_t FLASH_MIN_MS = 334;   // flash pieni: massimo 3 al secondo
constexpr uint8_t  FLASH_MAX_LUM = 190;  // luminosita' massima dei flash (su 255, prima della globale)
constexpr int SHOW_BATTITI = 32;         // modo 24: cambio gioco ogni 32 colpi

// ---------------------------------------------------------------------
//  Pulsanti (verso GND, INPUT_PULLUP)
// ---------------------------------------------------------------------
constexpr int PIN_P1 = 32;               // MODO
constexpr int PIN_P2 = 27;               // TEMA
constexpr int PIN_P3 = 23;               // SORGENTE
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t PRESSIONE_LUNGA_MS = 600;
constexpr uint32_t RIPETIZIONE_MS = 250;
constexpr uint32_t COMBINAZIONE_MS = 3000;

// Feedback sulla matrice
constexpr uint32_t FEEDBACK_MS = 900;

// Memoria NVS
constexpr uint32_t SALVATAGGIO_RITARDO_MS = 5000;

// Seriale
constexpr uint32_t SERIALE_BAUD = 115200;
constexpr uint32_t CALIBRAZIONE_MS = 200;

// Test all'avvio (P1 premuto)
constexpr uint32_t TEST_COLORI_MS = 3000;
constexpr uint32_t TEST_SCANSIONE_MS = 120;

// Sorgenti
enum Sorgente : uint8_t { SORG_LIN = 0, SORG_MIC = 1 };
