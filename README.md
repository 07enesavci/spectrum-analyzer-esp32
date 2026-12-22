# 2.4GHz Spektrum Analizörü
[![Release](https://img.shields.io/github/v/release/07enesavci/spectrum-analyzer-esp32?sort=semver)](https://github.com/07enesavci/spectrum-analyzer-esp32/releases)
[![License: MIT](https://img.shields.io/github/license/07enesavci/spectrum-analyzer-esp32)](LICENSE)

ESP32 + 4x nRF24L01+ PA+LNA ile 2.4GHz bandını tarayan, sonuçları WiFi üzerinden tarayıcıda canlı grafik olarak gösteren bir araç. Amaç: ortamdaki RF doluluğunu görmek (ağ planlama, kanal seçimi).

**Durum: Çalışıyor.** Watchdog reset sorunu çözüldü (bkz. "Çözülen Sorun: Watchdog Reset"). Açık donanım sorunu: Modül 2 sinyal almıyor (bkz. "Açık Donanım Sorunu: Modül 2").

## Özellikler

- Canlı spektrum grafiği (bar / çizgi), zaman içinde akan ısı haritası, tepe tutma.
- **Tarama modu (Kapsama / Çeşitleme / Odak):** Kapsama'da modüller bandı bölüşür, tam tarama en hızlıdır. Çeşitleme'de tüm modüller her kanalı birlikte dinler; biri sinyali kaçırsa diğeri yakalar (anten/konum çeşitlemesi), yavaş ama kesik/zayıf sinyale daha duyarlı. Odak'ta moda girildiği andaki en yoğun kanallar seçilir ve her modül birine kamp kurup sürekli örnekler (o kanallarda yüksek zaman çözünürlüğü; diğer kanallar görünmez). Yüzde ölçeği üç modda da aynıdır.
- nRF24 ile bant doluluğu; ESP32'nin kendi WiFi alıcısıyla çevredeki ağların adı, kanalı, trafiği, cihaz sayısı ve **cihaz üreticisi** (MAC öneki).
- **Güvenlik tipi ve PMF:** her ağın şifrelemesi (Açık / WPA2 / WPA3 …) ve 802.11w (PMF) durumu (yok / destekli / zorunlu) arayüzde görünür.
- **WiFi deauth (yalnız yetkili test):** seçilen ağa deauthentication/disassociation çerçevesi gönderir. PMF zorunlu ağlarda etkisizdir ve arayüz bunu önceden belirtir.
- **Kanal puanı:** doluluk, trafik ve ağ gücünü birleştirip 1/6/11 arasından en iyi kanalı önerir.
- **Sinyal kaynağı tahmini:** WiFi, Bluetooth, Bluetooth LE, mikrodalga/bilinmeyen geniş bant.
- **Kayıt + CSV indirme** (spektrum ve ağ trafiği), Türkçe Excel uyumlu.
- **Doluluk uyarısı:** eşik aşılınca ekranda, istenirse sesli.
- **Son 24 saat:** 15 dakikalık ortalamalar kartta (NVS) saklanır, sayfa kapalıyken de kayıt sürer.
- Chart.js gömülü; tarayıcı internete çıkmadan çalışır.

## Sorumlu kullanım

Spektrum tarama tarafı (nRF24) **yalnızca dinler** (`setPALevel(RF24_PA_MIN)`, promiscuous RX); 2.4GHz'de hiçbir sinyal yaymaz. Yakalanan WiFi paketlerinin yalnızca başlık alanları (BSSID, uzunluk, tür) okunur; içerik ve tam cihaz adresleri saklanmaz. Cihaz sayısı için adresin her açılışta değişen tuzlu özeti, üretici tahmini için yalnızca ilk 3 baytı (OUI, üretici öneki) RAM'de tutulur; OUI milyonlarca cihazın paylaştığı bir önektir, kişiyi tanımlamaz.

**WiFi deauth özelliği aktiftir ve yalnızca yetkili test içindir.** Bu özellik, bitirme projesi kapsamında danışman onayıyla, kablosuz güvenlik savunmasını (WPA3/PMF'nin deauth'u nasıl engellediğini) göstermek için eklenmiştir. ESP32'nin WiFi radyosuyla deauthentication/disassociation çerçevesi gönderir. Başkasının ağına izinsiz deauth göndermek Türkiye'de suçtur (TCK bilişim suçları; 5809 sayılı kanun). Yalnızca sahibi olduğun ya da yazılı izinli bir ağda, tercihen izole bir ortamda kullan. İzinsiz kullanımın tüm sorumluluğu kullanıcıya aittir.

## Dosyalar

| Dosya | Açıklama |
|-------|----------|
| `spectrum_analyzer.ino` | Ana firmware: nRF24 tarama, WiFi AP, web sunucu, WebSocket |
| `index_html.h` | Web arayüzü (HTML/CSS/JS), `INDEX_HTML` adında PROGMEM string olarak gömülü |
| `chartjs_gz.h` | Sıkıştırılmış Chart.js 4.4.0 (70 KB). `chartjs.h` dosyasından üretilir, elle değiştirilmez |
| `chartjs.h` | Chart.js 4.4.0 kaynağı (205 KB). Firmware'e girmez, sadece `chartjs_gz.h` üretmek içindir |
| `tools/gzip_chartjs.js` | `chartjs_gz.h` dosyasını üretir: `node tools/gzip_chartjs.js` |
| `tools/test_analysis.js` | Puan, kaynak tahmini ve CSV testleri: `node tools/test_analysis.js` |
| `tools/test_sweep.c` | Sweep/çeşitleme ve pencere yüzdesi testleri: `gcc tools/test_sweep.c -o t && ./t` |
| `tools/test_spectra.json` | Testlerin kullandığı, karttan alınmış gerçek spektrum ortalamaları |
| `README.md` | Bu dosya |

Chart.js gömülü olduğu için tarayıcı internete çıkmadan grafiği çizer.

## Donanım

- ESP32 Dev Module (ESP32-D0WD-V3 ile test edildi)
- 4x nRF24L01+ PA+LNA modülü, her biri 2 dBi anten
- Her modül için 10µF elektrolitik + 0.1µF seramik kondansatör (VCC–GND)
- AMS1117 3.3V regülatör (nRF24 modülleri için)
- Buton: GPIO32, dahili pull-up, aktif LOW

Bu donanım, `2.4ghz-jammer-esp32` projesindeki donanımla aynıdır. Sadece firmware farklıdır.

## Pin Bağlantıları

Modül atamaları SPI bus'a göre:

| Modül | SPI Bus | CE  | CSN |
|-------|---------|-----|-----|
| 1     | HSPI    | 26  | 15  |
| 2     | HSPI    | 27  | 25  |
| 3     | VSPI    | 4   | 2   |
| 4     | VSPI    | 16  | 17  |

- HSPI: SCK=14, MISO=12, MOSI=13
- VSPI: SCK=18, MISO=19, MOSI=23
- Buton: GPIO32

Pinler `spectrum_analyzer.ino` başındaki `#define RFx_CE` / `#define RFx_CSN` satırlarında tanımlı. Devre farklıysa oradan değiştir.

## Kütüphaneler

Arduino IDE veya `arduino-cli` ile kurulu olmalı:

- **RF24** (TMRh20) 1.6.2
- **ArduinoJson** 7.x (kodda `JsonDocument` ve `to<JsonArray>()` kullanılıyor, v6 ile çalışmaz)
- **Async TCP** 3.6.1 (GitHub `ESP32Async/AsyncTCP`)
- **ESP Async WebServer** 3.12.1 (GitHub `ESP32Async/ESPAsyncWebServer`)

Library Manager'daki `ESPAsyncWebServer` 3.1.0 (lacamera fork) ESP32 Core 4.0.0 ile derlenmiyor (`mbedtls/sha1.h` hatası). Bu yüzden ESP32Async sürümü kullanılıyor (mathieucarbou fork'unun devamı).

Board: `esp32:esp32` 4.0.0. Board seçimi: **ESP32 Dev Module**.

## Derleme ve Yükleme

```cmd
arduino-cli compile --fqbn esp32:esp32:esp32 "%USERPROFILE%\Documents\spectrum_analyzer"
arduino-cli upload --fqbn esp32:esp32:esp32 --port COM3 "%USERPROFILE%\Documents\spectrum_analyzer"
```

`arduino-cli` PATH'te yoksa Arduino IDE içindeki kopya kullanılabilir:
`%LOCALAPPDATA%\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe`

Son derleme: flash %88 (1157256 / 1310720 byte), RAM %20.

Port için `arduino-cli board list` kullan. Bu bilgisayarda CP2102 sürücüsü kuruldu, cihaz COM3.

## Çalışma Mantığı

1. **Setup:** 4 nRF24 modülü başlatılır, ESP32 kendi WiFi AP'sini açar, web sunucu ve tarama görevi başlar.
2. **Modül karşılaştırma (`compareRadios`):** Açılışta her modül aynı kanalları (2400–2483 MHz) ölçer. Diğerleri sinyal görürken hiç görmeyen modül "sağır" sayılır ve taramadan çıkarılır.
3. **Tarama (`sweepOnce`):** 126 kanal (2400–2525 MHz), çalışan modüllere eşit bölünür. Modüller aynı anda dinler: kanal yazılır, CE açılır, 175 µs beklenir, CE kapatılır, RPD okunur.
4. **Yüzde:** 10 tur = 1 kare. Gösterilen değer son 10 karenin, yani kanal başına son 100 örneğin doluluk oranıdır. Kayan pencere sayesinde ekran her karede yenilenir.
5. **Web:** `/` arayüzü, `/chart.js` gömülü Chart.js'i verir. Tarayıcı `/ws` üzerinden şu JSON'u alır:
   `{"scanning":true,"rate":6.6,"apChannel":1,"modules":[1,2,1,1],"spectrum":[...126 değer...]}`
   (`modules`: 0 = SPI yanıtı yok, 1 = çalışıyor, 2 = sağır)
6. **Ağ trafiği (`onPacket`, `updateNetworks`):** ESP32'nin kendi WiFi alıcısı monitor (promiscuous) modda çevredeki paketleri dinler ve her paketi BSSID'sine göre bir ağa yazar. Başka kanallara 120 ms'lik pasif taramalarla gidip döner, böylece bağlı telefon kopmaz. Tarayıcıya `{"networks":[{"ssid":"...","ch":1,"rssi":-50,"sec":3,"pmf":2,"pps":85.2,"beacons":9.8,"total":1200,"clients":2,"vendors":[["240ac4",1]],"rand":1}]}` olarak gider (`sec`: `wifi_auth_mode_t` kodu — 0 açık, 3 WPA2, 6 WPA3, 7 WPA2/WPA3; `pmf`: 802.11w durumu — 0 yok, 1 destekli, 2 zorunlu; `vendors`: `[[OUI_hex, adet], ...]`, `rand`: rastgele MAC sayısı). Paket içeriği saklanmaz. Cihaz sayısı için adresin kendisi değil, her açılışta değişen tuzlu özeti; üretici için yalnızca ilk 3 bayt (OUI) RAM'de tutulur.
7. **24 saatlik geçmiş (`recordHistory`):** 13 WiFi kanalının doluluğu 15 dakikalık ortalamalarla kartta tutulur (96 kayıt) ve flash'a (NVS) yazılır. ESP32'nin saati yoktur; sayfa açılınca tarayıcı `T<unix zamanı>` mesajıyla saati gönderir. O ana kadarki kayıtlar gerçek zamana taşınır. Sayfa `/history` adresinden okur.
8. **Sağlık kontrolü:** 2 saniyede bir. Kopan modülün kanalları diğerlerine dağıtılır, geri gelen modül yeniden ayarlanır.

### Görevler

| Core | Görev | İş |
|------|-------|----|
| 0 | WiFi (sistem) | Kablosuz ağ, paket sayımı (`onPacket`) |
| 1 | `scanTask` | Tüm nRF24/SPI erişimi |
| 1 | `loop()` | WebSocket yayını, buton, seri port |

### Arayüz

- Bar / Çizgi görünümü, zaman içinde doluluk (ısı haritası), Tepe tut, Mod (Kapsama/Çeşitleme/Odak), Durdur (sadece görüntüyü dondurur).
- Ağ trafiği: çevredeki ağların adı, kanalı, sinyal gücü (dBm), saniyedeki trafik, cihaz sayısı, cihaz üreticisi ve güvenlik tipi (WPA2/WPA3/Açık + PMF durumu). Grafikteki bantlar da ağ adıyla etiketlenir.
- WiFi deauth kartı (yalnız yetkili test): hedef ağ seçilir, PMF korumalıysa "deauth etkisiz" uyarısı gösterilir. Ayrıntı için "WiFi Deauth" bölümüne bak.
- Kanal puanı ve 1/6/11 arasından kanal önerisi. "Benim ağım" seçilirse kendi trafiğin puanı düşürmez.
- Sinyal kaynağı tahmini: WiFi, Bluetooth, Bluetooth LE, mikrodalga/bilinmeyen geniş bant.
- Kayıt ve CSV indirme (spektrum: saniyede bir satır; ağ trafiği: 2 saniyede bir). En fazla 4 saat.
- Doluluk uyarısı: seçilen kanal eşiği 3 saniye aşınca ekranda, istenirse sesli. Sadece sayfa açıkken çalışır.
- Son 24 saatin kanal yoğunluğu.
- Fiziksel buton (GPIO32) taramayı durdurup başlatır.

### Kanal Puanı

`puan = 100 − (0,5·D + 0,3·T + 0,2·A)`, her terim 0–100 arasındadır:

- **D (doluluk):** kanalın 20 MHz'lik bandının 20 saniyelik ortalaması × 2
- **T (trafik):** Σ binişme × yakınlık × paket/sn ÷ 3; yakınlık = (dBm + 95) / 30, 0–1 arası
- **A (ağ gücü):** Σ binişme × (dBm + 95) / 50 × 40
- **Binişme:** aynı kanalda 1; her kanal farkında 0,2 azalır, 5 kanal farkta 0

Ağırlıklar deneyimle seçilmiştir, bir standarda dayanmaz. Öneri, yenisi en az 5 puan iyi olunca değişir.

### Sinyal Kaynağı Tahmini

| Kaynak | Kural | Doğrulama |
|--------|-------|-----------|
| WiFi | Bilinen ağın bandında ≥ %1,5 doluluk | Gerçek ağ yükü |
| Bluetooth | WiFi dışındaki frekansların ≥ %40'ında dağınık vuruş ve ortalama ≥ %0,25 | Bilgisayardan başlatılan gerçek Bluetooth araması; sessiz ortamda ortalama ≤ %0,09 |
| Bluetooth LE | 2480 MHz, yanlarından ≥ 0,5 puan yüksek | Üç modül de aynı sinyali gördü; kaynağı ayrıca doğrulanmadı |
| Mikrodalga / bilinmeyen | Bilinen ağ olmayan yerde ≥ 9 MHz kesintisiz ≥ %12 | Sadece yapay veri; gerçek mikrodalgayla denenmedi |

Eşikler tek bir ortamda ölçülmüştür. Başka bir yerde yeniden ayarlamak gerekebilir.

### WiFi Deauth (yetkili test)

Seçilen ağa deauthentication (0xC0) ve disassociation (0xA0) yönetim çerçevesi gönderir; amaç o ağa bağlı cihazların bağlantısını düşürmektir. ESP32'nin tek WiFi radyosu kullanılır (nRF24 modülleri bu işe karışmaz; deauth 802.11'dir, nRF24 o protokolü konuşamaz).

Davranış:

- **Kanal yönetimi:** Saldırı başında ESP32 kendi AP'sini hedef kanala taşır (`WiFi.softAP(..., deauthChannel)`). Dashboard kısa süre düşer, aynı SSID'ye yeni kanaldan kendiliğinden döner; böylece "durdur" komutu çalışmaya devam eder. Bitince AP `AP_CHANNEL`'a geri döner.
- **Hedef toplama:** Saldırıdan önce 1,5 saniye yalnız dinler ve hedef ağın istemcilerinin gerçek MAC'lerini toplar (`DEAUTH_MAX_TARGETS` = 24). Modern cihazlar broadcast deauth'u çoğu zaman yok sayar; unicast çerçeve için gerçek MAC gerekir. Cihaz bu pencerede hiç paket yollamazsa (boştaysa) yakalanmaz.
- **Gönderim:** Her turda broadcast + yakalanan her istemciye iki yönde (AP→istemci, istemci→AP), hem deauth hem disassoc, `DEAUTH_BURST` = 16 tekrar. Reason kodu her turda değişir (1, 2, 4, 6, 7, 8).
- **Süre:** En fazla `DEAUTH_DURATION_MS` = 45 saniye, sonra kendiliğinden durur.

**PMF (802.11w) sınırı:** PMF yönetim çerçevelerine bütünlük koruması (MIC) ekler; sahte deauth MIC'siz olduğu için alıcı eler. Dolayısıyla bu özellik **PMF zorunlu ağlarda (WPA3-PSK, OWE ve PMF'yi zorunlu kılan WPA2 ağları) etkisizdir.** Arayüz, her ağın `pmf` durumunu beacon'ın RSN Capabilities alanından okur ve deauth etkisiz olacaksa hedef listesinde "deauth etkisiz" diye önceden belirtir. Bir WPA2 ağında cihaz düşmüyorsa en olası sebep WPA2 üzerinde açık olan PMF'dir; doğru savunma budur, araç hatası değildir.

### Seri Komutlar (115200 baud)

| Komut | İş |
|-------|----|
| `s` | Anlık spektrumu JSON olarak yazar |
| `d` | Modül karşılaştırmasını yeniden çalıştırır |
| `p` | Ağ trafiği tablosunu yazar |
| `m` | Tarama modunu değiştirir (kapsama → çeşitleme → odak → …) |

### WiFi

- SSID: `SpectrumAnalyzer`
- Şifre: `12345678`
- Adres: `http://192.168.4.1`

AP modunda internet yoktur. Telefon "internet yok" uyarısı verirse ağda kalmayı seç; gerekirse mobil veriyi kapat.

## Çözülen Sorun: Watchdog Reset

Belirti: ~10 saniyede bir `task_wdt ... IDLE0 (CPU 0)` hatası ve yeniden başlama.

Sebep: Her core'da iki tarama görevi vardı ve bekleme `delayMicroseconds()` ile, yani CPU meşgul edilerek yapılıyordu. Biri `vTaskDelay` ile uyurken diğeri çalıştığı için IDLE0 görevi 5 saniye boyunca hiç sıra bulamıyordu.

Log'daki tutarsızlığın sebebi: Karttaki firmware, kaynak kodun güncel hali değildi. Kaynak tüm görevleri core 1'e sabitlerken karttaki sürüm `CPU 0: scan_0` yazıyordu. Yani son denemeler karta yüklenmemişti.

Çözüm: Dört görev yerine core 1'de tek görev var. Her turdan sonra `vTaskDelay(1)` ile CPU'yu bırakır. Watchdog açık bırakıldı.

## Açık Donanım Sorunu: Modül 2

Modül 2 SPI'a yanıt veriyor ama hiç sinyal görmüyor. Karşılaştırma çıktısı (doluluk %):

```
           2400-2420  2421-2441  2442-2462  2463-2483
Modül 1:        6.55       4.29      16.19      12.86
Modül 2:        0.00       0.00       0.00       0.00  SAĞIR, devre dışı
Modül 3:        4.76       1.79      19.52      17.98
Modül 4:        4.17       2.02       4.05       1.07
```

Tarama diğer üç modülle bandın tamamını kapsar. Arızayı bulmak için:

1. Gücü kes. Modül 2'nin CE kablosunu (GPIO27) ve lehimini kontrol et. CE çalışmazsa modül hiç dinlemeye geçmez.
2. Sorun sürerse Modül 1 ile Modül 2'yi yer değiştir ve seri porttan `d` gönder.
3. Arıza modülle birlikte taşındıysa modül bozuktur. Aynı yerde kaldıysa kablo veya pin sorunludur.

## Notlar

- Gösterilen değer doluluk oranıdır, sinyal gücü (dBm) değildir. nRF24 sadece "eşik üstü / altı" bilgisi verir.
- CSV ayracı `;`, ondalık işareti `,` (Türkçe Excel). Python: `pandas.read_csv(dosya, sep=";", decimal=",")`.
- 24 saatlik kayıtta, kart kapanırsa o anki 15 dakikalık dilim kaybolur. Kart kapalıyken geçen süre gri görünür. Kart açıldıktan sonra sayfa hiç açılmazsa saat bilinmez ve o açılışın kayıtları flash'a yazılmaz.
- Cihaz üreticisi, MAC adresinin ilk 3 baytından (OUI) tahmin edilir. Arayüzdeki üretici tablosu yaygın markaları tanır, gerisini OUI (hex) olarak gösterir. Modern telefonlar WiFi taramasında **rastgele (yerel yönetimli) MAC** kullandığından çoğu telefon "rastgele MAC" olarak görünür; bu beklenen davranıştır. Tanınan üretici, cihazdaki WiFi yongasının üreticisidir; telefonun markasıyla aynı olmayabilir.
- 2501–2518 MHz'de çalışan üç modül de zayıf bir sinyal görür (~%1). WiFi ve Bluetooth bandının dışındadır, puana ve kaynak tahminine katılmaz. Sebebi kesinleşmedi; kartın kendi yayınının nRF24 alıcılarındaki yan etkisi olabilir.
- Doluluk ağa değil kanala aittir. Aynı kanaldaki ağlar, Bluetooth ve mikrodalga gibi kaynaklar birlikte ölçülür.
- Ağ trafiği paketlerin tam adedi değil, ağları karşılaştırmak için bir göstergedir. Tek antenli ESP32, MIMO ve WiFi 6 veri paketlerini çözemez; bunların eski hızlarda giden izin/onay paketlerini (RTS, CTS, ACK, Block Ack) sayar.
- Kendi kanalı (1) dışındaki kanallar zamanın küçük bir kısmında dinlenir. Hızlar dinleme süresine bölünür ama bu ağlarda daha dalgalıdır.
- Sadece 2.4 GHz ağlar görünür.
- nRF24 RPD eşiği yaklaşık -64 dBm. Bunun altındaki sinyaller görünmez.
- ESP32'nin kendi AP'si kanal 1'de yayın yapar ve 2412 MHz çevresini olduğundan dolu gösterir. Kanal `AP_CHANNEL` ile değişir.
- Modüllerin hassasiyeti birbirinden farklıdır (yukarıdaki tabloya bak). Modüllerin paylaştığı kanal sınırlarında küçük basamaklar görülebilir.
- Ölçülen hız: 4 modülle 7,6, 3 modülle 6,6 kare/sn. `PASSES_PER_FRAME` düşerse hız artar, ölçüm gürültülü olur.
- Modüller sadece alıcı modunda kullanılır, nRF24 ile sinyal yayınlanmaz.
