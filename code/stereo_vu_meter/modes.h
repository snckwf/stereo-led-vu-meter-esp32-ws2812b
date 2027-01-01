// =====================================================================
//  modes.h - level ballistics and 15 bar modes (columns) with 2 s peak
// =====================================================================
#pragma once
#include <Arduino.h>
#include "audio.h"

// Levels normalised 0..1 (scale -50..0 dB) with ~10 ms attack and ~300 ms release
struct Livelli {
  float L, R, M;            // channels and mono (L+R)
  float b32[32];            // 32-band mono spectrum
  float l16[16], r16[16];   // stereo spectrum
  float b8[8];              // spectrogram
};

void livelliAggiorna(const DatiAudio &a, float dtMs);
const Livelli &livelli();

void modiAzzera();                                   // at every mode change
void modiDisegna(uint8_t modo, uint32_t ms);         // mode 1..15
const char *modoNome(uint8_t modo);                  // 1..24
