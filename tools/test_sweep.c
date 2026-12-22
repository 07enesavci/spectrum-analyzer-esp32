/*
  sweepOnce ve kayan pencere yüzdesi için birim testi.
  Donanım (RF24/digitalWrite) yerine sahte bir "radyo" kullanır: her (modül, kanal)
  için testRPD sonucu önceden belirlenir. Buradaki sweepOnce, spectrum_analyzer.ino
  içindekinin BİREBİR AYNISIDIR; firmware değişirse bu kopya da güncellenmelidir.

  Derle/çalıştır:  gcc -O2 -Wall tools/test_sweep.c -o test_sweep && ./test_sweep
*/
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#define NUM_CHANNELS 126
#define PASSES_PER_FRAME 10
#define FRAMES_IN_WINDOW 10
#define SCAN_COVERAGE 0
#define SCAN_DIVERSITY 1
#define SCAN_FOCUS 2

// Sahte radyo durumu: o modül o kanalda sinyal görür mü (testRPD).
static bool rpd[4][NUM_CHANNELS];
// Her (modül, kanal) kaç kez ölçüldü — kapsama bütünlüğünü denetlemek için.
static int measuredBy[4][NUM_CHANNELS];
// Odak modu kamp kanalları (firmware globalleriyle aynı rol).
static uint8_t campChannels[4];
static int campCount = 0;

static int failures = 0;
static void check(bool cond, const char* name) {
  printf("%s  %s\n", cond ? "ok   " : "HATA ", name);
  if (!cond) failures++;
}

// spectrum_analyzer.ino içindeki pickBusiest ile birebir aynı.
static int pickBusiest(const uint8_t* occ, int n, uint8_t* out) {
  if (n > NUM_CHANNELS) n = NUM_CHANNELS;
  bool used[NUM_CHANNELS];
  memset(used, 0, sizeof(used));
  int count = 0;
  for (int k = 0; k < n; k++) {
    int best = -1;
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
      if (used[ch]) continue;
      if (best < 0 || occ[ch] > occ[best]) best = ch;
    }
    if (best < 0 || occ[best] == 0) break;
    used[best] = true;
    out[count++] = best;
  }
  return count;
}

// ── spectrum_analyzer.ino içindeki sweepOnce ile birebir aynı mantık ──
// Fark yalnız donanım katmanında: setChannel/CE yerine measuredBy sayacı,
// radio.testRPD() yerine rpd[] tablosu. İsabet birleştirme mantığı özdeş.
static void sweepOnce(int* active, int n, uint8_t* hits, uint8_t mode) {
  if (mode == SCAN_FOCUS) {
    for (int r = 0; r < n && r < campCount; r++) {
      measuredBy[active[r]][campChannels[r]]++;
      if (rpd[active[r]][campChannels[r]]) hits[campChannels[r]]++;
    }
    return;
  }
  if (mode == SCAN_DIVERSITY) {
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
      bool seen = false;
      for (int r = 0; r < n; r++) {
        measuredBy[active[r]][ch]++;
        if (rpd[active[r]][ch]) seen = true;  // herhangi bir modül görürse yeter
      }
      if (seen) hits[ch]++;
    }
    return;
  }
  const int chunk = (NUM_CHANNELS + n - 1) / n;
  for (int step = 0; step < chunk; step++) {
    for (int r = 0; r < n; r++) {
      int ch = r * chunk + step;
      if (ch >= NUM_CHANNELS) continue;
      measuredBy[active[r]][ch]++;
      if (rpd[active[r]][ch]) hits[ch]++;
    }
  }
}

static void resetMeasured(void) { memset(measuredBy, 0, sizeof(measuredBy)); }
static void setAllRpd(bool v) { for (int m = 0; m < 4; m++) for (int c = 0; c < NUM_CHANNELS; c++) rpd[m][c] = v; }

int main(void) {
  // ── 1. Kapsama modu bandı tam böler: her kanal turda tam 1 kez ölçülür ──
  for (int n = 1; n <= 4; n++) {
    int active[4]; for (int i = 0; i < n; i++) active[i] = i;
    uint8_t hits[NUM_CHANNELS] = {0};
    resetMeasured();
    sweepOnce(active, n, hits, SCAN_COVERAGE);
    bool exactlyOnce = true;
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
      int total = 0;
      for (int m = 0; m < n; m++) total += measuredBy[m][ch];
      if (total != 1) exactlyOnce = false;  // boşluk da çift ölçüm de hata
    }
    char name[64]; snprintf(name, sizeof(name), "kapsama n=%d: her kanal tam 1 kez ölçülür", n);
    check(exactlyOnce, name);
  }

  // ── 2. Kapsama: dolu bantta kanal başına en çok 1 isabet/tur ──
  {
    int active[4] = {0,1,2,3};
    uint8_t hits[NUM_CHANNELS] = {0};
    setAllRpd(true);
    sweepOnce(active, 4, hits, SCAN_COVERAGE);
    bool ok = true;
    for (int ch = 0; ch < NUM_CHANNELS; ch++) if (hits[ch] != 1) ok = false;
    check(ok, "kapsama: tam dolu bantta her kanal 1 isabet alır");
  }

  // ── 3. Çeşitleme modu: her kanalı tüm modüller ölçer (n kez) ──
  {
    int active[4] = {0,1,2,3};
    uint8_t hits[NUM_CHANNELS] = {0};
    resetMeasured();
    sweepOnce(active, 4, hits, SCAN_DIVERSITY);
    bool ok = true;
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
      int total = 0;
      for (int m = 0; m < 4; m++) total += measuredBy[m][ch];
      if (total != 4) ok = false;
    }
    check(ok, "çeşitleme: her kanalı 4 modül birlikte ölçer");
  }

  // ── 4. Çeşitleme kazancı: sahibi göremediği sinyali başka modül yakalar ──
  // n=2, chunk=63 → kanal 100 kapsamada modül 1'e (active[1]) düşer. Modül 1 o
  // kanalda sağır, modül 0 görüyor. Kapsama kaçırır (0), çeşitleme yakalar (1).
  {
    int active[2] = {0,1};
    setAllRpd(false);
    rpd[0][100] = true;   // modül 0 görür
    rpd[1][100] = false;  // kanalın kapsamadaki sahibi (modül 1) görmez
    uint8_t hc[NUM_CHANNELS] = {0}, hd[NUM_CHANNELS] = {0};
    sweepOnce(active, 2, hc, SCAN_COVERAGE);
    sweepOnce(active, 2, hd, SCAN_DIVERSITY);
    check(hc[100] == 0, "çeşitleme kazancı: kapsama bu sinyali kaçırır");
    check(hd[100] == 1, "çeşitleme kazancı: çeşitleme aynı sinyali yakalar");
  }

  // ── 5. Çeşitleme: kanal başına en çok 1 isabet/tur (OR, çift saymaz) ──
  {
    int active[4] = {0,1,2,3};
    uint8_t hits[NUM_CHANNELS] = {0};
    setAllRpd(true);  // hepsi görüyor; yine de kanal başına en çok 1 olmalı
    sweepOnce(active, 4, hits, SCAN_DIVERSITY);
    bool ok = true;
    for (int ch = 0; ch < NUM_CHANNELS; ch++) if (hits[ch] != 1) ok = false;
    check(ok, "çeşitleme: hepsi görse de kanal başına en çok 1 isabet");
  }

  // ── 6. pickBusiest: en yoğun kanalları doğru seçer ──
  {
    uint8_t occ[NUM_CHANNELS]; memset(occ, 0, sizeof(occ));
    occ[10] = 90; occ[20] = 50; occ[30] = 70; occ[40] = 50;  // 50 beraberliği var
    uint8_t out[4];
    int c = pickBusiest(occ, 4, out);
    check(c == 4, "pickBusiest: 4 kanal seçildi");
    check(out[0] == 10 && out[1] == 30, "pickBusiest: en yoğun ikisi 90,70 sırayla");
    check(out[2] == 20 && out[3] == 40, "pickBusiest: beraberlikte küçük indeks önce (20<40)");
  }
  {
    uint8_t occ[NUM_CHANNELS]; memset(occ, 0, sizeof(occ));
    uint8_t out[4];
    check(pickBusiest(occ, 4, out) == 0, "pickBusiest: boş bantta kamp kurulmaz (0)");
  }
  {
    uint8_t occ[NUM_CHANNELS]; memset(occ, 0, sizeof(occ));
    occ[5] = 40; occ[6] = 30;  // sadece 2 dolu kanal
    uint8_t out[4];
    int c = pickBusiest(occ, 4, out);
    check(c == 2 && out[0] == 5 && out[1] == 6, "pickBusiest: dolu kanal sayısı n'den azsa o kadar döner");
  }

  // ── 7. Odak modu: yalnız kamp kanallarını örnekler, isabeti doğru sayar ──
  {
    int active[4] = {0,1,2,3};
    campChannels[0] = 10; campChannels[1] = 30; campChannels[2] = 20; campChannels[3] = 40;
    campCount = 4;
    setAllRpd(false);
    rpd[0][10] = true;   // modül 0 kendi kamp kanalında görür
    rpd[2][20] = true;   // modül 2 kendi kamp kanalında görür
    uint8_t hits[NUM_CHANNELS] = {0};
    resetMeasured();
    sweepOnce(active, 4, hits, SCAN_FOCUS);
    bool onlyCamp = true;
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
      bool isCamp = ch == 10 || ch == 20 || ch == 30 || ch == 40;
      int total = 0;
      for (int m = 0; m < 4; m++) total += measuredBy[m][ch];
      if (!isCamp && total != 0) onlyCamp = false;  // kamp dışı kanal ölçülmemeli
    }
    check(onlyCamp, "odak: yalnız kamp kanalları ölçülür");
    check(hits[10] == 1 && hits[20] == 1, "odak: gören modülün kamp kanalı isabet alır");
    check(hits[30] == 0 && hits[40] == 0, "odak: görmeyen kamp kanalı isabet almaz");
  }

  // ── 8. Kayan pencere yüzdesi (scanTask mantığının aynası) ──
  // result = sums * 100 / (filled * PASSES_PER_FRAME). Dolu=100, boş=0, yarı=50.
  {
    const int CH = 0;  // tek kanal yeter
    struct { uint8_t perPass; int expect; const char* name; } cases[] = {
      { PASSES_PER_FRAME,     100, "pencere: her turda isabet → %100" },
      { 0,                      0, "pencere: hiç isabet yok → %0" },
      { PASSES_PER_FRAME / 2,  50, "pencere: turların yarısı isabet → %50" },
    };
    for (int t = 0; t < 3; t++) {
      uint8_t history[FRAMES_IN_WINDOW] = {0};
      uint16_t sums = 0;
      int slot = 0, filled = 0, result = 0;
      for (int frame = 0; frame < FRAMES_IN_WINDOW; frame++) {
        uint8_t frameHits = cases[t].perPass;  // bu karede CH'nin toplam isabeti
        if (filled < FRAMES_IN_WINDOW) filled++;
        sums += frameHits - history[slot];
        history[slot] = frameHits;
        result = (sums * 100UL) / (filled * PASSES_PER_FRAME);
        slot = (slot + 1) % FRAMES_IN_WINDOW;
      }
      (void)CH;
      check(result == cases[t].expect, cases[t].name);
    }
  }

  printf(failures ? "\n%d test BAŞARISIZ\n" : "\nTüm sweep testleri geçti\n", failures);
  return failures ? 1 : 0;
}
