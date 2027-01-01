// =====================================================================
//  audio.h - I2S acquisition (PCM1808 / INMP441), levels, auto-gain, FFT
//  Runs in a FreeRTOS task on core 0. The graphics read a copy of the data.
// =====================================================================
#pragma once
#include <Arduino.h>
#include "config.h"

// Data published by the audio task (copied under spinlock)
struct DatiAudio {
  uint32_t sequenza;        // increases at every analysis
  uint32_t sequenzaFFT;     // increases at every FFT
  // "Display" levels (raw + sensitivity + gain), dBFS, already with the noise gate
  float rmsDb[2];
  float piccoDb[2];
  // Raw levels (for calibration only)
  float rmsGrezzoDb[2];
  float piccoGrezzoDb[2];
  float guadagnoDb;         // current gain (auto or 0)
  bool  gate;               // true = below the noise gate
  uint32_t msUltimoSuono;   // millis() of the last block above the gate
  // Spectrum in dB (with gain and offset), only if the FFT is active
  float bande32[32];        // mono L+R, bass on the left
  float bandeL16[16];
  float bandeR16[16];
  float bande8[8];          // mono, for the spectrogram
  // Rhythm
  uint32_t contatoreColpi;  // hits detected (bass onsets)
  uint32_t contatoreBattiti;// beats (phase-locked to the BPM)
  uint32_t msUltimoBattito;
  float periodoMs;          // duration of a beat
  float bpm;
  bool  aggancio;           // locked BPM
  float energiaBassi;       // 40-150 Hz energy (linear, relative)
  uint8_t sorgente;         // source actually read
};

void audioInizia();                       // creates the I2S channels and the task on core 0
void audioLeggi(DatiAudio &dest);         // protected copy of the data
void audioImpostaSorgente(uint8_t s);     // LIN / MIC (applied by the audio task)
void audioImpostaAuto(bool autoGuadagno); // auto-gain or fixed scale
void audioImpostaFFT(bool attiva);        // FFT only when needed (modes 13-24)
uint32_t audioBlocchiAlSecondo();         // for calibration
