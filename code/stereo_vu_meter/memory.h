// =====================================================================
//  memory.h - settings in NVS (Preferences), saved 5 s after the last change
// =====================================================================
#pragma once
#include <Arduino.h>

struct Impostazioni {
  uint8_t modo;          // 1..24
  uint8_t tema;          // 0..5
  uint8_t luminosita;    // 0..7
  uint8_t sorgente;      // SORG_LIN / SORG_MIC
  bool autoGuadagno;     // true = auto-gain, false = fixed scale
};

void memoriaCarica(Impostazioni &imp);
void memoriaModificata(const Impostazioni &imp, uint32_t ms);   // schedules the save
void memoriaServizio(uint32_t ms);                               // saves when it is time
