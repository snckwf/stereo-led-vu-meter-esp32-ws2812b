// =====================================================================
//  buttons.h - P1 MODE, P2 THEME, P3 SOURCE: debounce and state machine
// =====================================================================
#pragma once
#include <Arduino.h>

enum EventoPulsanti : uint8_t {
  EV_NESSUNO = 0,
  EV_MODO_SUCC,        // P1 short
  EV_LUM_MENO,         // P1 long (and repeat every 250 ms)
  EV_TEMA_SUCC,        // P2 short
  EV_LUM_PIU,          // P2 long (and repeat)
  EV_SORGENTE,         // P3 short
  EV_AUTO_GUADAGNO,    // P1 + P2 held 3 s
};

void pulsantiInizia();
// To be called at every loop round: returns at most one event
EventoPulsanti pulsantiServizio(uint32_t ms);
bool pulsanteP1Premuto();    // direct reading (start-up test)
