// =====================================================================
//  audio.h - acquisizione I2S (PCM1808 / INMP441), livelli, auto-guadagno, FFT
//  Gira in un task FreeRTOS sul core 0. La grafica legge una copia dei dati.
// =====================================================================
#pragma once
#include <Arduino.h>
#include "config.h"

// Dati pubblicati dal task audio (copiati sotto spinlock)
struct DatiAudio {
  uint32_t sequenza;        // incrementa a ogni analisi
  uint32_t sequenzaFFT;     // incrementa a ogni FFT
  // Livelli "da visualizzare" (grezzo + sensibilita' + guadagno), dBFS, gia' con noise gate
  float rmsDb[2];
  float piccoDb[2];
  // Livelli grezzi (solo per la calibrazione)
  float rmsGrezzoDb[2];
  float piccoGrezzoDb[2];
  float guadagnoDb;         // guadagno attuale (auto o 0)
  bool  gate;               // true = sotto il noise gate
  uint32_t msUltimoSuono;   // millis() dell'ultimo blocco sopra il gate
  // Spettro in dB (con guadagno e offset), solo se FFT attiva
  float bande32[32];        // mono L+R, bassi a sinistra
  float bandeL16[16];
  float bandeR16[16];
  float bande8[8];          // mono, per lo spettrogramma
  // Ritmo
  uint32_t contatoreColpi;  // colpi rilevati (onset dei bassi)
  uint32_t contatoreBattiti;// battiti (agganciati in fase ai BPM)
  uint32_t msUltimoBattito;
  float periodoMs;          // durata di un battito
  float bpm;
  bool  aggancio;           // BPM agganciati
  float energiaBassi;       // energia 40-150 Hz (lineare, relativa)
  uint8_t sorgente;         // sorgente effettivamente letta
};

void audioInizia();                       // crea i canali I2S e il task sul core 0
void audioLeggi(DatiAudio &dest);         // copia protetta dei dati
void audioImpostaSorgente(uint8_t s);     // LIN / MIC (applicata dal task audio)
void audioImpostaAuto(bool autoGuadagno); // auto-guadagno o scala fissa
void audioImpostaFFT(bool attiva);        // FFT solo quando serve (modi 13-24)
uint32_t audioBlocchiAlSecondo();         // per la calibrazione
