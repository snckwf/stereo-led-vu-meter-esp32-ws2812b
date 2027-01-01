// =====================================================================
//  themes.h - 6 colour themes, independent of the modes
// =====================================================================
#pragma once
#include <FastLED.h>

void temiImposta(uint8_t tema);          // 0..5
uint8_t temiAttuale();
void temiAggiorna(uint32_t ms);          // animates the rainbow (theme 6)
CRGB temaColore(uint8_t pos, uint8_t lum = 255);  // pos 0 = bottom/green .. 255 = top/red
CRGB temaPicco();                         // peak colour
const char *temaNome(uint8_t tema);
