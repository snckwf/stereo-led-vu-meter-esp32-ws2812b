// =====================================================================
//  rhythm.h - hit (kick drum) detection and BPM estimate with phase lock
//  Called ONLY by the audio task (core 0): no internal protection.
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
// One FFT frame: bass energy (40-150 Hz) and whether the signal is above the gate
void ritmoAnalizza(float energiaBassi, bool sopraGate, uint32_t ms);
// Beat clock: to be called often (at every audio step, ~10 ms)
void ritmoTick(uint32_t ms);
void ritmoStato(StatoRitmo &s);
