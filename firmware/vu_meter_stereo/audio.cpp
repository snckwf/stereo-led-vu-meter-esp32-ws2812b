// =====================================================================
//  audio.cpp - task audio sul core 0
//
//  - Due bus I2S master con il driver i2s_std dell'ESP-IDF (incluso nel core esp32):
//      I2S0 = PCM1808 (MCLK 256 x 48 kHz su GPIO0, APLL), I2S1 = 2 x INMP441.
//    Viene abilitato SOLO il canale della sorgente attiva.
//  - 48 kHz, 24 bit in slot da 32, stereo. Ogni passo legge 512 campioni per canale;
//    livelli RMS e picco calcolati sugli ultimi 1024 campioni (finestra scorrevole).
//  - Rimozione DC (passa-alto 5 Hz), noise gate, auto-guadagno lento per sorgente.
//  - FFT arduinoFFT 1024 punti, finestra di Hann: L nella parte reale e R nella parte
//    immaginaria, una sola FFT da' entrambi gli spettri. Solo quando serve (modi 13-24).
// =====================================================================
#include "audio.h"
#include "ritmo.h"
#include <arduinoFFT.h>
#include "driver/i2s_std.h"
#include <math.h>

namespace {

// ---------------- stato condiviso ----------------
portMUX_TYPE muxDati = portMUX_INITIALIZER_UNLOCKED;
DatiAudio datiCondivisi;          // letto dalla grafica sotto spinlock
DatiAudio dati;                   // copia di lavoro del task

volatile uint8_t sorgenteRichiesta = SORG_LIN;
volatile bool autoRichiesto = true;
volatile bool fftRichiesta = false;
volatile uint32_t blocchiAlSecondo = 0;

// ---------------- I2S ----------------
i2s_chan_handle_t canaleLin = nullptr;
i2s_chan_handle_t canaleMic = nullptr;
uint8_t sorgenteAttiva = 0xFF;    // nessuna all'inizio

int32_t bufferI2S[PASSO * 2];     // campioni interlacciati L,R

// ---------------- analisi ----------------
float anelloL[BLOCCO];
float anelloR[BLOCCO];
int posAnello = 0;
float hpfX[2] = { 0, 0 }, hpfY[2] = { 0, 0 };
float coeffHpf = 0.0f;

float finestraHann[BLOCCO];
float vReal[BLOCCO];
float vImag[BLOCCO];
float potL[BLOCCO / 2 + 1];
float potR[BLOCCO / 2 + 1];
ArduinoFFT<float> fft(vReal, vImag, BLOCCO, (float)FREQ_CAMPIONAMENTO);

// Bande: limiti in "bin" (frazionari) e pendenza
struct Banda { float lo, hi, tiltDb; };
Banda banda32[32], banda16[16], banda8[8];
int binBassiLo = 1, binBassiHi = 3;

// Auto-guadagno per sorgente
float guadagno[2] = { 0.0f, 0.0f };
float inviluppo[2] = { -60.0f, -60.0f };

int contaPassi = 0;
uint32_t contaBlocchi = 0;
uint32_t msConteggio = 0;

constexpr float BIN_HZ = (float)FREQ_CAMPIONAMENTO / (float)BLOCCO;   // 46,875 Hz
constexpr float DB_SILENZIO = DB_MIN - 10.0f;
constexpr float DT_PASSO_S = (float)PASSO / (float)FREQ_CAMPIONAMENTO;

inline float dbDaLineare(float v) { return 20.0f * log10f(v + 1e-9f); }
inline float dbDaPotenza(float p) { return 10.0f * log10f(p + 1e-12f); }

void preparaBande(Banda *b, int n) {
  float rapporto = powf(SPETTRO_F_MAX / SPETTRO_F_MIN, 1.0f / (float)n);
  float f = SPETTRO_F_MIN;
  for (int i = 0; i < n; i++) {
    float f2 = f * rapporto;
    b[i].lo = f / BIN_HZ;
    b[i].hi = f2 / BIN_HZ;
    float centro = sqrtf(f * f2);
    b[i].tiltDb = SPETTRO_PENDENZA_DB_OTT * log2f(centro / 1000.0f);
    f = f2;
  }
}

// Potenza di una banda: somma dei bin con centro nella banda;
// se la banda e' piu' stretta di un bin (bassi) si interpola il bin al centro.
float potenzaBanda(const float *p, const Banda &b) {
  int k0 = (int)ceilf(b.lo);
  int k1 = (int)ceilf(b.hi) - 1;
  if (k1 > BLOCCO / 2) k1 = BLOCCO / 2;
  if (k1 >= k0) {
    float s = 0.0f;
    for (int k = k0; k <= k1; k++) s += p[k];
    return s;
  }
  float c = 0.5f * (b.lo + b.hi);
  int k = (int)c;
  float fr = c - (float)k;
  if (k + 1 > BLOCCO / 2) return p[BLOCCO / 2];
  return p[k] * (1.0f - fr) + p[k + 1] * fr;
}

bool creaCanaleLin() {
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
  cc.dma_desc_num = I2S_DMA_DESC;
  cc.dma_frame_num = I2S_DMA_FRAME;
  if (i2s_new_channel(&cc, nullptr, &canaleLin) != ESP_OK) return false;

  i2s_std_config_t sc = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(FREQ_CAMPIONAMENTO),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
      .mclk = (gpio_num_t)PIN_LIN_MCLK,
      .bclk = (gpio_num_t)PIN_LIN_BCK,
      .ws = (gpio_num_t)PIN_LIN_LRCK,
      .dout = I2S_GPIO_UNUSED,
      .din = (gpio_num_t)PIN_LIN_DIN,
      .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
    },
  };
  sc.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;   // 12,288 MHz per il PCM1808
#if SOC_I2S_SUPPORTS_APLL
  sc.clk_cfg.clk_src = I2S_CLK_SRC_APLL;              // MCLK preciso e pulito
#endif
  sc.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
  if (i2s_channel_init_std_mode(canaleLin, &sc) != ESP_OK) return false;
  return true;
}

bool creaCanaleMic() {
  i2s_chan_config_t cc = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
  cc.dma_desc_num = I2S_DMA_DESC;
  cc.dma_frame_num = I2S_DMA_FRAME;
  if (i2s_new_channel(&cc, nullptr, &canaleMic) != ESP_OK) return false;

  i2s_std_config_t sc = {
    .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(FREQ_CAMPIONAMENTO),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
    .gpio_cfg = {
      .mclk = I2S_GPIO_UNUSED,
      .bclk = (gpio_num_t)PIN_MIC_SCK,
      .ws = (gpio_num_t)PIN_MIC_WS,
      .dout = I2S_GPIO_UNUSED,
      .din = (gpio_num_t)PIN_MIC_SD,
      .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
    },
  };
  sc.slot_cfg.slot_mask = I2S_STD_SLOT_BOTH;
  if (i2s_channel_init_std_mode(canaleMic, &sc) != ESP_OK) return false;
  return true;
}

void azzeraAnalisi() {
  for (int i = 0; i < BLOCCO; i++) { anelloL[i] = 0.0f; anelloR[i] = 0.0f; }
  posAnello = 0;
  hpfX[0] = hpfX[1] = hpfY[0] = hpfY[1] = 0.0f;
}

void cambiaSorgente(uint8_t s) {
  if (s == sorgenteAttiva) return;
  if (sorgenteAttiva == SORG_LIN && canaleLin) i2s_channel_disable(canaleLin);
  if (sorgenteAttiva == SORG_MIC && canaleMic) i2s_channel_disable(canaleMic);
  sorgenteAttiva = s;
  i2s_chan_handle_t c = (s == SORG_LIN) ? canaleLin : canaleMic;
  if (c) i2s_channel_enable(c);
  azzeraAnalisi();
  ritmoAzzera();
}

void calcolaFFT(float gTot) {
  // campioni in ordine cronologico, finestra di Hann; L reale, R immaginaria
  int p = posAnello;
  for (int i = 0; i < BLOCCO; i++) {
    int j = (p + i) & (BLOCCO - 1);
    vReal[i] = anelloL[j] * finestraHann[i];
    vImag[i] = anelloR[j] * finestraHann[i];
  }
  fft.compute(FFTDirection::Forward);

  // separazione dei due spettri reali; seno a fondo scala con Hann: |X| = N/4
  const float norm = 1.0f / ((BLOCCO / 4.0f) * (BLOCCO / 4.0f));
  potL[0] = vReal[0] * vReal[0] * norm;
  potR[0] = vImag[0] * vImag[0] * norm;
  for (int k = 1; k <= BLOCCO / 2; k++) {
    int n = BLOCCO - k;
    float rk = vReal[k], ik = vImag[k];
    float rn = vReal[n], in = vImag[n];
    float aL = 0.5f * (rk + rn), bL = 0.5f * (ik - in);
    float aR = 0.5f * (ik + in), bR = -0.5f * (rk - rn);
    potL[k] = (aL * aL + bL * bL) * norm;
    potR[k] = (aR * aR + bR * bR) * norm;
  }

  const float off = gTot + SPETTRO_OFFSET_DB;
  for (int b = 0; b < 32; b++) {
    float pm = 0.5f * (potenzaBanda(potL, banda32[b]) + potenzaBanda(potR, banda32[b]));
    dati.bande32[b] = dati.gate ? DB_SILENZIO : dbDaPotenza(pm) + off + banda32[b].tiltDb;
  }
  for (int b = 0; b < 16; b++) {
    dati.bandeL16[b] = dati.gate ? DB_SILENZIO : dbDaPotenza(potenzaBanda(potL, banda16[b])) + off + banda16[b].tiltDb;
    dati.bandeR16[b] = dati.gate ? DB_SILENZIO : dbDaPotenza(potenzaBanda(potR, banda16[b])) + off + banda16[b].tiltDb;
  }
  for (int b = 0; b < 8; b++) {
    float pm = 0.5f * (potenzaBanda(potL, banda8[b]) + potenzaBanda(potR, banda8[b]));
    dati.bande8[b] = dati.gate ? DB_SILENZIO : dbDaPotenza(pm) + off + banda8[b].tiltDb;
  }

  // energia dei bassi 40-150 Hz (L+R) per il ritmo
  float e = 0.0f;
  for (int k = binBassiLo; k <= binBassiHi; k++) e += potL[k] + potR[k];
  dati.energiaBassi = e;
  dati.sequenzaFFT++;
  ritmoAnalizza(e, !dati.gate, millis());
}

void elaboraPasso(int frame) {
  const bool scambia = (sorgenteAttiva == SORG_LIN) ? SCAMBIA_LR_LIN : SCAMBIA_LR_MIC;
  const float k32 = 1.0f / 2147483648.0f;   // int32 -> +-1 (24 bit allineati a sinistra)
  for (int i = 0; i < frame; i++) {
    float x[2];
    x[0] = (float)bufferI2S[2 * i] * k32;
    x[1] = (float)bufferI2S[2 * i + 1] * k32;
    if (scambia) { float t = x[0]; x[0] = x[1]; x[1] = t; }
    // passa-alto del primo ordine (rimozione DC)
    for (int c = 0; c < 2; c++) {
      float y = x[c] - hpfX[c] + coeffHpf * hpfY[c];
      hpfX[c] = x[c];
      hpfY[c] = y;
      x[c] = y;
    }
    anelloL[posAnello] = x[0];
    anelloR[posAnello] = x[1];
    posAnello = (posAnello + 1) & (BLOCCO - 1);
  }

  // RMS e picco sugli ultimi 1024 campioni
  float s2[2] = { 0, 0 }, pk[2] = { 0, 0 };
  for (int i = 0; i < BLOCCO; i++) {
    float l = anelloL[i], r = anelloR[i];
    s2[0] += l * l;
    s2[1] += r * r;
    float al = fabsf(l), ar = fabsf(r);
    if (al > pk[0]) pk[0] = al;
    if (ar > pk[1]) pk[1] = ar;
  }
  const uint8_t s = sorgenteAttiva;
  const float base = (s == SORG_LIN) ? BASE_LIN_DB : BASE_MIC_DB;
  const float gate = (s == SORG_LIN) ? GATE_LIN_DBFS : GATE_MIC_DBFS;
  float rmsMax = -200.0f;
  for (int c = 0; c < 2; c++) {
    // +3,01 dB: una sinusoide a fondo scala vale 0 dBFS
    dati.rmsGrezzoDb[c] = dbDaLineare(sqrtf(s2[c] / BLOCCO)) + 3.01f;
    dati.piccoGrezzoDb[c] = dbDaLineare(pk[c]);
    if (dati.rmsGrezzoDb[c] > rmsMax) rmsMax = dati.rmsGrezzoDb[c];
  }
  uint32_t ora = millis();
  dati.gate = rmsMax < gate;
  if (!dati.gate) dati.msUltimoSuono = ora;

  // auto-guadagno lento (fermo durante il silenzio)
  if (autoRichiesto) {
    if (!dati.gate) {
      float liv = rmsMax + base;
      float &inv = inviluppo[s];
      if (liv > inv) inv = liv;
      else inv += (liv - inv) * (DT_PASSO_S / AGC_INVILUPPO_S);
      float voluto = constrain(AGC_OBIETTIVO_DB - inv, 0.0f, AGC_MAX_DB);
      float tau = (voluto < guadagno[s]) ? AGC_DISCESA_S : AGC_SALITA_S;
      guadagno[s] += (voluto - guadagno[s]) * (DT_PASSO_S / tau);
    }
    dati.guadagnoDb = guadagno[s];
  } else {
    dati.guadagnoDb = 0.0f;
  }
  const float gTot = base + dati.guadagnoDb;
  for (int c = 0; c < 2; c++) {
    dati.rmsDb[c] = dati.gate ? DB_SILENZIO : dati.rmsGrezzoDb[c] + gTot;
    dati.piccoDb[c] = dati.gate ? DB_SILENZIO : dati.piccoGrezzoDb[c] + gTot;
  }

  // FFT solo quando serve
  contaPassi++;
  if (fftRichiesta && (contaPassi % FFT_OGNI_PASSI) == 0) calcolaFFT(gTot);

  ritmoTick(ora);
  StatoRitmo r;
  ritmoStato(r);
  dati.contatoreColpi = r.contatoreColpi;
  dati.contatoreBattiti = r.contatoreBattiti;
  dati.msUltimoBattito = r.msUltimoBattito;
  dati.periodoMs = r.periodoMs;
  dati.bpm = r.bpm;
  dati.aggancio = r.aggancio;
  dati.sorgente = s;
  dati.sequenza++;

  taskENTER_CRITICAL(&muxDati);
  datiCondivisi = dati;
  taskEXIT_CRITICAL(&muxDati);

  // passi al secondo (per la seriale)
  contaBlocchi++;
  if (ora - msConteggio >= 1000) {
    blocchiAlSecondo = contaBlocchi;
    contaBlocchi = 0;
    msConteggio = ora;
  }
}

void taskAudio(void *) {
  for (;;) {
    uint8_t richiesta = sorgenteRichiesta;
    if (richiesta != sorgenteAttiva) cambiaSorgente(richiesta);

    i2s_chan_handle_t c = (sorgenteAttiva == SORG_LIN) ? canaleLin : canaleMic;
    if (!c) {
      // canale non disponibile: si pubblica silenzio e si riprova piu' tardi
      memset(bufferI2S, 0, sizeof(bufferI2S));
      elaboraPasso(PASSO);
      vTaskDelay(pdMS_TO_TICKS(11));
      continue;
    }
    size_t letti = 0;
    esp_err_t err = i2s_channel_read(c, bufferI2S, sizeof(bufferI2S), &letti, 200);
    if (err != ESP_OK || letti == 0) continue;
    elaboraPasso((int)(letti / (2 * sizeof(int32_t))));
  }
}

} // namespace

void audioInizia() {
  coeffHpf = expf(-2.0f * (float)PI * DC_TAGLIO_HZ / (float)FREQ_CAMPIONAMENTO);
  for (int i = 0; i < BLOCCO; i++)
    finestraHann[i] = 0.5f * (1.0f - cosf(2.0f * (float)PI * (float)i / (float)(BLOCCO - 1)));
  preparaBande(banda32, 32);
  preparaBande(banda16, 16);
  preparaBande(banda8, 8);
  binBassiLo = max(1, (int)ceilf(BASSI_F_MIN / BIN_HZ));
  binBassiHi = (int)floorf(BASSI_F_MAX / BIN_HZ);

  memset(&dati, 0, sizeof(dati));
  for (int c = 0; c < 2; c++) {
    dati.rmsDb[c] = dati.piccoDb[c] = DB_SILENZIO;
    dati.rmsGrezzoDb[c] = dati.piccoGrezzoDb[c] = -120.0f;
  }
  for (int b = 0; b < 32; b++) dati.bande32[b] = DB_SILENZIO;
  for (int b = 0; b < 16; b++) dati.bandeL16[b] = dati.bandeR16[b] = DB_SILENZIO;
  for (int b = 0; b < 8; b++) dati.bande8[b] = DB_SILENZIO;
  dati.gate = true;
  dati.periodoMs = 500.0f;
  datiCondivisi = dati;
  ritmoAzzera();
  azzeraAnalisi();

  if (!creaCanaleLin()) { Serial.println(F("ERRORE: I2S0 (PCM1808) non inizializzato")); canaleLin = nullptr; }
  if (!creaCanaleMic()) { Serial.println(F("ERRORE: I2S1 (INMP441) non inizializzato")); canaleMic = nullptr; }

  xTaskCreatePinnedToCore(taskAudio, "audio", 8192, nullptr, 10, nullptr, 0);
}

void audioLeggi(DatiAudio &dest) {
  taskENTER_CRITICAL(&muxDati);
  dest = datiCondivisi;
  taskEXIT_CRITICAL(&muxDati);
}

void audioImpostaSorgente(uint8_t s) { sorgenteRichiesta = (s == SORG_MIC) ? SORG_MIC : SORG_LIN; }
void audioImpostaAuto(bool a) { autoRichiesto = a; }
void audioImpostaFFT(bool a) { fftRichiesta = a; }
uint32_t audioBlocchiAlSecondo() { return blocchiAlSecondo; }
