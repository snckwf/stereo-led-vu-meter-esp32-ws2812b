// =====================================================================
//  temi.h - 6 temi colore, indipendenti dai modi
// =====================================================================
#pragma once
#include <FastLED.h>

void temiImposta(uint8_t tema);          // 0..5
uint8_t temiAttuale();
void temiAggiorna(uint32_t ms);          // anima l'arcobaleno (tema 6)
CRGB temaColore(uint8_t pos, uint8_t lum = 255);  // pos 0 = basso/verde .. 255 = alto/rosso
CRGB temaPicco();                         // colore del picco
const char *temaNome(uint8_t tema);
