// =====================================================================
//  light_shows.h - light shows in time (modes 16..23) and automatic show (24)
// =====================================================================
#pragma once
#include <Arduino.h>
#include "audio.h"

void giochiAzzera();
// mode 16..23
void giochiDisegna(uint8_t modo, const DatiAudio &a, uint32_t ms, float dtMs);
// Mode 24: returns the mode to show now (16..23 or some bar modes)
uint8_t showAggiorna(const DatiAudio &a, uint32_t ms);
void showAzzera(const DatiAudio &a, uint32_t ms);
