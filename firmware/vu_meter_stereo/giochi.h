// =====================================================================
//  giochi.h - giochi di luce a ritmo (modi 16..23) e show automatico (24)
// =====================================================================
#pragma once
#include <Arduino.h>
#include "audio.h"

void giochiAzzera();
// modo 16..23
void giochiDisegna(uint8_t modo, const DatiAudio &a, uint32_t ms, float dtMs);
// Modo 24: restituisce il modo da mostrare adesso (16..23 o alcuni modi a barre)
uint8_t showAggiorna(const DatiAudio &a, uint32_t ms);
void showAzzera(const DatiAudio &a, uint32_t ms);
