// =====================================================================
//  ritmo.h - rilevamento dei colpi (cassa) e stima BPM con aggancio di fase
//  Chiamato SOLO dal task audio (core 0): nessuna protezione interna.
// =====================================================================
#pragma once
#include <Arduino.h>

struct StatoRitmo {
  uint32_t contatoreColpi;
  uint32_t contatoreBattiti;
  uint32_t msUltimoBattito;
  float periodoMs;
  float bpm;
  bool aggancio;
};

void ritmoAzzera();
// Un frame FFT: energia dei bassi (40-150 Hz) e se il segnale e' sopra il gate
void ritmoAnalizza(float energiaBassi, bool sopraGate, uint32_t ms);
// Orologio dei battiti: da chiamare spesso (a ogni passo audio, ~10 ms)
void ritmoTick(uint32_t ms);
void ritmoStato(StatoRitmo &s);
