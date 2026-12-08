// =====================================================================
//  modi.h - balistica dei livelli e 15 modi a barre (a colonne) con picco 2 s
// =====================================================================
#pragma once
#include <Arduino.h>
#include "audio.h"

// Livelli normalizzati 0..1 (scala -50..0 dB) con attacco ~10 ms e rilascio ~300 ms
struct Livelli {
  float L, R, M;            // canali e mono (L+R)
  float b32[32];            // spettro mono 32 bande
  float l16[16], r16[16];   // spettro stereo
  float b8[8];              // spettrogramma
};

void livelliAggiorna(const DatiAudio &a, float dtMs);
const Livelli &livelli();

void modiAzzera();                                   // a ogni cambio modo
void modiDisegna(uint8_t modo, uint32_t ms);         // modo 1..15
const char *modoNome(uint8_t modo);                  // 1..24
