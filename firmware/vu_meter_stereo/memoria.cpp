// =====================================================================
//  memoria.cpp - Preferences (NVS), namespace "vumeter"
//  Scrive solo i valori cambiati, 5 s dopo l'ultima modifica (meno usura della flash).
// =====================================================================
#include "memoria.h"
#include "config.h"
#include <Preferences.h>

namespace {
Preferences prefs;
Impostazioni daSalvare;
Impostazioni salvate;
bool inSospeso = false;
uint32_t msModifica = 0;
}

void memoriaCarica(Impostazioni &imp) {
  prefs.begin("vumeter", true);
  imp.modo = prefs.getUChar("modo", 1);
  imp.tema = prefs.getUChar("tema", 0);
  imp.luminosita = prefs.getUChar("lum", LUM_DEFAULT);
  imp.sorgente = prefs.getUChar("sorg", SORG_LIN);
  imp.autoGuadagno = prefs.getBool("agc", true);
  prefs.end();
  // valori fuori campo (memoria vuota o corrotta) -> predefiniti
  if (imp.modo < 1 || imp.modo > NUM_MODI) imp.modo = 1;
  if (imp.tema >= NUM_TEMI) imp.tema = 0;
  if (imp.luminosita >= NUM_LIVELLI_LUM) imp.luminosita = LUM_DEFAULT;
  if (imp.sorgente > SORG_MIC) imp.sorgente = SORG_LIN;
  salvate = imp;
  daSalvare = imp;
}

void memoriaModificata(const Impostazioni &imp, uint32_t ms) {
  daSalvare = imp;
  inSospeso = true;
  msModifica = ms;
}

void memoriaServizio(uint32_t ms) {
  if (!inSospeso || (ms - msModifica) < SALVATAGGIO_RITARDO_MS) return;
  inSospeso = false;
  prefs.begin("vumeter", false);
  if (daSalvare.modo != salvate.modo) prefs.putUChar("modo", daSalvare.modo);
  if (daSalvare.tema != salvate.tema) prefs.putUChar("tema", daSalvare.tema);
  if (daSalvare.luminosita != salvate.luminosita) prefs.putUChar("lum", daSalvare.luminosita);
  if (daSalvare.sorgente != salvate.sorgente) prefs.putUChar("sorg", daSalvare.sorgente);
  if (daSalvare.autoGuadagno != salvate.autoGuadagno) prefs.putBool("agc", daSalvare.autoGuadagno);
  prefs.end();
  salvate = daSalvare;
  Serial.println(F("[NVS] impostazioni salvate"));
}
