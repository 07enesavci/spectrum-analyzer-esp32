#pragma once
const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="tr">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>2.4GHz Spektrum Analizörü</title>
<link rel="icon" href="data:,">
<style>
  :root {
    color-scheme:dark;
    --page:#0a0b0d; --surface:#17191d; --surface2:#1d2026; --ink:#f2f3f5; --ink2:#9aa0a8;
    --grid:#2b2f36; --axis:#454b54; --border:rgba(255,255,255,.08);
    --blue:#3b8ff0; --orange:#f07a32;
    --good:#19b53a; --warn:#fbb315; --bad:#e2484a;
    --radius:14px; --shadow:0 1px 2px rgba(0,0,0,.4),0 6px 20px rgba(0,0,0,.22);
    --ease:cubic-bezier(.4,0,.2,1);
  }
  * { margin:0; padding:0; box-sizing:border-box; }
  html { -webkit-text-size-adjust:100%; }
  body {
    color:var(--ink); font:14px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;
    -webkit-font-smoothing:antialiased; text-rendering:optimizeLegibility;
    background:var(--page);
    background-image:radial-gradient(1100px 560px at 50% -12%,#181b22 0%,rgba(10,11,13,0) 62%);
    background-attachment:fixed; min-height:100vh;
  }
  main { max-width:1280px; margin:0 auto; padding:18px; display:grid; gap:14px; grid-template-columns:minmax(0,1fr); }
  header { display:flex; flex-wrap:wrap; align-items:center; justify-content:space-between; gap:8px 16px; padding-bottom:2px; }
  h1 {
    font-size:21px; font-weight:700; letter-spacing:-.2px;
    background:linear-gradient(92deg,var(--blue),var(--orange)); -webkit-background-clip:text;
    background-clip:text; color:transparent;
  }
  h2 { font-size:14px; font-weight:600; letter-spacing:-.1px; }
  .note { color:var(--ink2); font-size:12px; }
  .status { display:flex; align-items:center; gap:8px; background:var(--surface); border:1px solid var(--border); border-radius:999px; padding:6px 12px; }
  .dot { width:9px; height:9px; border-radius:50%; background:var(--bad); flex:none; transition:background .3s; }
  .dot.good { background:var(--good); animation:pulse 2.4s var(--ease) infinite; }
  .dot.warn { background:var(--warn); } .dot.none { background:var(--axis); }
  @keyframes pulse { 0%{box-shadow:0 0 0 0 rgba(25,181,58,.5)} 70%{box-shadow:0 0 0 7px rgba(25,181,58,0)} 100%{box-shadow:0 0 0 0 rgba(25,181,58,0)} }
  .card {
    background:linear-gradient(180deg,var(--surface2),var(--surface)); border:1px solid var(--border);
    border-radius:var(--radius); padding:16px; min-width:0; box-shadow:var(--shadow);
    transition:transform .2s var(--ease),border-color .2s var(--ease),box-shadow .2s var(--ease);
    animation:rise .45s var(--ease) both;
  }
  .card:hover { border-color:rgba(255,255,255,.16); transform:translateY(-2px); box-shadow:0 2px 4px rgba(0,0,0,.4),0 12px 30px rgba(0,0,0,.3); }
  @keyframes rise { from{opacity:0;transform:translateY(10px)} to{opacity:1;transform:translateY(0)} }
  .tiles { display:grid; grid-template-columns:repeat(auto-fit,minmax(150px,1fr)); gap:14px; }
  .tile { position:relative; overflow:hidden; }
  .tile::before { content:""; position:absolute; inset:0 auto 0 0; width:3px; background:linear-gradient(var(--blue),var(--orange)); opacity:.85; }
  .tile .lbl { color:var(--ink2); font-size:12px; text-transform:uppercase; letter-spacing:.4px; }
  .tile .val { font-size:28px; font-weight:700; line-height:1.2; margin-top:2px; font-variant-numeric:tabular-nums; }
  .controls { display:flex; flex-wrap:wrap; gap:8px; align-items:center; }
  button, select, input[type=number] { padding:8px 14px; border:1px solid var(--axis); border-radius:10px; background:var(--surface); color:var(--ink); font:inherit; transition:border-color .15s,background .15s,transform .08s,color .15s; }
  button { cursor:pointer; font-weight:500; }
  button:hover:not(:disabled) { border-color:var(--ink2); background:var(--surface2); }
  button:active:not(:disabled) { transform:translateY(1px); }
  button:disabled { color:var(--ink2); opacity:.55; cursor:default; }
  select, input[type=number] { padding:7px 9px; max-width:100%; cursor:pointer; }
  select:hover, input[type=number]:hover { border-color:var(--ink2); }
  input[type=number] { width:74px; cursor:text; }
  label { display:inline-flex; align-items:center; gap:6px; }
  :focus-visible { outline:2px solid var(--blue); outline-offset:2px; }
  button[aria-pressed=true] { background:linear-gradient(180deg,#1b5cb0,#124a96); border-color:var(--blue); color:#fff; }
  .head { display:flex; flex-wrap:wrap; justify-content:space-between; gap:4px 16px; margin-bottom:10px; align-items:center; }
  .legend { display:flex; gap:14px; color:var(--ink2); font-size:12px; align-items:center; }
  .key { display:inline-block; width:14px; height:3px; border-radius:2px; margin-right:6px; vertical-align:middle; }
  .scale { display:inline-grid; grid-template-columns:repeat(3,1fr); width:130px; }
  .scale i { grid-column:1/4; height:8px; border-radius:4px; }
  .scale span:nth-of-type(2) { text-align:center; } .scale span:nth-of-type(3) { text-align:right; }
  #plot { position:relative; height:320px; }
  #fall { display:block; width:100%; height:180px; border-radius:8px; }
  #dayWrap { position:relative; }
  #day { display:block; width:100%; height:230px; border-radius:8px; }
  .tip { position:absolute; pointer-events:none; background:#000; border:1px solid var(--axis); border-radius:8px; padding:6px 9px; font-size:12px; white-space:nowrap; z-index:1; box-shadow:var(--shadow); }
  table { width:100%; border-collapse:collapse; font-variant-numeric:tabular-nums; }
  th { text-align:left; color:var(--ink2); font-size:12px; font-weight:500; }
  th,td { padding:7px 8px 7px 0; border-bottom:1px solid var(--grid); }
  th:last-child,td:last-child { padding-right:0; }
  tr:last-child td { border-bottom:0; }
  tbody tr { transition:background .15s; }
  tbody tr:hover td { background:rgba(255,255,255,.03); }
  td.bar { width:40%; }
  .track { height:8px; border-radius:4px; background:var(--grid); overflow:hidden; }
  .fill { height:8px; border-radius:4px; background:linear-gradient(90deg,var(--blue),#5aa6f5); width:0; transition:width .45s var(--ease); }
  .hide { display:none !important; }
  .name { overflow-wrap:anywhere; }
  .num { text-align:right; white-space:nowrap; }
  .name .track { margin-top:5px; max-width:360px; }
  .cols { display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,420px),1fr)); gap:14px; align-items:start; }
  .state { display:flex; align-items:center; gap:8px; white-space:nowrap; }
  .alert { border-color:var(--warn); animation:rise .45s var(--ease) both,alertGlow 1.6s ease-in-out infinite; }
  @keyframes alertGlow { 0%,100%{box-shadow:var(--shadow)} 50%{box-shadow:0 0 0 1px var(--warn),0 8px 26px rgba(251,179,21,.25)} }
  .after { margin-top:10px; }
  .split { margin-top:20px; }
  #alertLog { list-style:none; }
  #alertLog li { animation:rise .35s var(--ease) both; }
  @media (max-width:560px) {
    main { padding:12px; gap:12px; }
    #plot { height:250px; } .tile .val { font-size:23px; } td.bar { width:28%; }
    h1 { font-size:19px; } .card { padding:13px; }
    .controls { gap:6px; } .controls button { flex:1 1 auto; }
  }
  @media (prefers-reduced-motion:reduce) {
    *,.card,.alert,.dot.good,#alertLog li { animation:none !important; transition:none !important; }
    .card:hover { transform:none; }
  }
</style>
</head>
<body>
<main>
  <header>
    <div>
      <h1>2.4GHz Spektrum Analizörü</h1>
      <div class="note">ESP32 + 4x nRF24L01+ · nRF24 enerjiyi, ESP32 paketleri ölçer</div>
    </div>
    <div class="status" role="status"><span class="dot" id="dot"></span><span id="statusText">Bağlanıyor…</span></div>
  </header>

  <section class="card alert hide" id="alertBox" role="alert"><strong>⚠ <span id="alertText"></span></strong></section>

  <section class="tiles">
    <div class="card tile"><div class="lbl">Önerilen WiFi kanalı</div><div class="val" id="best">—</div><div class="note" id="bestNote">&nbsp;</div></div>
    <div class="card tile"><div class="lbl">En yoğun frekans</div><div class="val" id="peak">—</div><div class="note" id="peakNote">&nbsp;</div></div>
    <div class="card tile"><div class="lbl">Bant ortalaması</div><div class="val" id="avg">—</div><div class="note">2400–2483 MHz doluluk</div></div>
    <div class="card tile"><div class="lbl">Ölçüm hızı</div><div class="val" id="rate">—</div><div class="note">kare / saniye</div></div>
    <div class="card tile"><div class="lbl">nRF24 modülleri</div><div class="val" id="mods">—</div><div class="note" id="modsNote">&nbsp;</div></div>
  </section>

  <div class="controls">
    <button id="btnBar" aria-pressed="true">Bar</button>
    <button id="btnLine" aria-pressed="false">Çizgi</button>
    <button id="btnHeat" aria-pressed="true">Isı haritası</button>
    <button id="btnPeak" aria-pressed="false">Tepe tut</button>
    <button id="btnMode" aria-pressed="false" title="Tarama modu (tıkla: sıradaki). Kapsama: modüller bandı bölüşür, en hızlı. Çeşitleme: tüm modüller her kanalı birlikte dinler, duyarlı. Odak: en yoğun kanallara kamp kurar.">Mod: Kapsama</button>
    <button id="btnPause" aria-pressed="false">Durdur</button>
  </div>

  <section class="card">
    <div class="head">
      <h2>Kanal doluluğu (%)</h2>
      <div class="legend hide" id="legend"><span><span class="key" style="background:var(--blue)"></span>Anlık</span><span><span class="key" style="background:var(--orange)"></span>Tepe</span></div>
    </div>
    <div id="plot"><canvas id="spectrum" role="img" aria-label="Frekansa göre kanal doluluğu grafiği"></canvas></div>
  </section>

  <section class="card" id="fallCard">
    <div class="head">
      <h2>Son yarım dakika</h2>
      <div class="legend"><span>en yeni üstte</span><span class="scale"><i class="ramp"></i><span>%0</span><span>%25</span><span>%100</span></span></div>
    </div>
    <canvas id="fall" role="img" aria-label="Zamana göre doluluk ısı haritası"></canvas>
  </section>

  <div class="cols">
    <section class="card">
      <div class="head"><h2>Ağ trafiği</h2><span class="note">yaklaşık son 13 saniye</span></div>
      <table><thead><tr><th>Ağ</th><th class="num">Trafik<br>(paket/sn)</th><th class="num">Cihaz</th><th class="num">Yakalanan</th></tr></thead><tbody id="nets"><tr><td colspan="4" class="note">Ağlar aranıyor…</td></tr></tbody></table>
      <p class="note after">Trafik, ağları karşılaştırmak için bir göstergedir; paketlerin tam adedi değildir. Cihaz, son 5 dakikada paketi duyulan cihaz sayısıdır; sessiz kalan sayılmaz.</p>
    </section>

    <section class="card" id="deauthCard">
      <div class="head"><h2>Ağ kesme (deauth)</h2><span class="note">yalnız kendi test ağında</span></div>
      <div class="controls">
        <label>Hedef <select id="deauthTarget"></select></label>
        <button id="btnDeauth" aria-pressed="false">Kesmeyi başlat</button>
      </div>
      <p class="note after" id="deauthStat">Durdu.</p>
      <p class="note after">Seçilen ağa deauthentication çerçevesi gönderir ve o ağa bağlı cihazların bağlantısını düşürür. En fazla 45 saniye sürer ve kendiliğinden durur. Cihaz kendi AP'sini hedef kanala taşır; bu sayfa kısa süre düşer, aynı ağa yeni kanaldan kendiliğinden döner, "durdur" komutu çalışmaya devam eder. 802.11w (PMF) korumalı ağlarda hedef cihaz düşmeyebilir; bu, ağın güvenlik özelliğidir. Yalnızca sahibi olduğun ya da yazılı izinli ağlarda kullan; izinsiz kullanım suçtur.</p>
    </section>

    <section class="card">
      <div class="head"><h2>Kanal puanı</h2><label class="note">Benim ağım: <select id="mine"></select></label></div>
      <table><thead><tr><th>Kanal</th><th>Doluluk</th><th></th><th class="num">Ağ</th><th class="num">Trafik</th><th class="num">Puan</th></tr></thead><tbody id="wifi"></tbody></table>
      <p class="after" id="advice"></p>
      <p class="note after">Puan 100 üzerindendir, yüksek olan iyidir. Doluluk %50, trafik %30, kanala binen ağların gücü %20 ağırlıklıdır; uzak ağın trafiği daha az sayılır. Öneri birbirine binmeyen 1, 6 ve 11 arasından yapılır. <span id="apNote"></span></p>
    </section>

    <section class="card">
      <div class="head"><h2>Sinyal kaynağı tahmini</h2><span class="note">yaklaşık son 20 saniye</span></div>
      <table><tbody id="sources"><tr><td class="note">Ölçülüyor…</td></tr></tbody></table>
      <p class="note after">Sinyalin frekans desenine bakılarak yapılan tahmindir, kesin teşhis değildir.</p>
    </section>

    <section class="card">
      <div class="head"><h2>Kayıt</h2><span class="note" id="recInfo">kayıt yok</span></div>
      <div class="controls">
        <button id="btnRec" aria-pressed="false">Kaydı başlat</button>
        <button id="btnCsvSpec" disabled>Spektrum CSV</button>
        <button id="btnCsvNet" disabled>Ağ trafiği CSV</button>
      </div>
      <p class="note after">En fazla 4 saat. Kayıt bu sayfada tutulur: sayfa kapanırsa silinir, telefonun ekranı kapanırsa durabilir.</p>
      <div class="head split"><h2>Doluluk uyarısı</h2></div>
      <div class="controls">
        <button id="btnAlert" aria-pressed="false">Uyarı kapalı</button>
        <label>Kanal <select id="alertCh"><option value="0">herhangi</option></select></label>
        <label>Eşik % <input type="number" id="alertPct" min="5" max="95" step="5" value="30"></label>
        <button id="btnSound" aria-pressed="false">Ses</button>
      </div>
      <ul class="note after" id="alertLog"></ul>
    </section>
  </div>

  <section class="card">
    <div class="head">
      <h2>Son 24 saat</h2>
      <div class="legend"><span>gri: kayıt yok</span><span class="scale"><i class="ramp"></i><span>%0</span><span>%25</span><span>%100</span></span></div>
    </div>
    <div id="dayWrap"><canvas id="day" role="img" aria-label="Son 24 saatte WiFi kanallarının 15 dakikalık ortalama doluluğu"></canvas><div class="tip hide" id="dayTip"></div></div>
    <p class="note after">Satırlar WiFi kanalıdır. 15 dakikalık ortalamalar kartta saklanır; sayfa kapalıyken de kayıt sürer.</p>
  </section>

  <p class="note">Doluluk, son 100 ölçümün kaçında yaklaşık −64 dBm üstü sinyal görüldüğüdür. Sinyal gücü (dBm) değildir; daha zayıf sinyaller görünmez.</p>
</main>

<script src="/chart.js"></script>
<script>
const NUM_CH = 126;

// <analysis> Sayfadan bağımsız hesaplar. tools/test_analysis.js bu bloğu test eder.
const mean = (d, from, to) => { let s = 0; for (let i = from; i <= to; i++) s += d[i]; return s/(to - from + 1); };
const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
const centerOf = ch => 7 + 5*ch;  // WiFi kanalı 1-13 -> nRF kanalı

// WiFi kanallarının (1-13) 20 MHz'lik ortalama doluluğu
const occupancyOf = d => Array.from({length:13}, (_, i) => mean(d, centerOf(i + 1) - 10, centerOf(i + 1) + 10));

// Kanal puanı: 100 = boş. "mine" adlı ağ, kendi kanalını kötü göstermesin diye
// ağ ve trafik hesabına katılmaz.
function scoreChannels(occ, networks, mine) {
  return occ.map((o, i) => {
    let crowd = 0, traffic = 0, load = 0, count = 0;
    for (const n of networks) {
      const overlap = 1 - Math.abs(n.ch - (i + 1))/5;  // 5 kanal arayla binişme biter
      if (overlap <= 0 || (mine && n.ssid === mine)) continue;
      count++;
      crowd += overlap*clamp((n.rssi + 95)/50, 0, 1);
      traffic += overlap*n.pps;
      load += overlap*n.pps*clamp((n.rssi + 95)/30, 0, 1);  // uzak ağın trafiği daha az engeller
    }
    const penalty = .5*clamp(o*2, 0, 100) + .3*clamp(load/3, 0, 100) + .2*clamp(crowd*40, 0, 100);
    return { ch:i + 1, occ:o, count, traffic, score:Math.round(100 - penalty) };
  });
}

// Küçük oynamalarda öneri zıplamasın: önceki öneri ancak 5 puan geride kalırsa değişir
function pickChannel(scores, previous) {
  const best = [1, 6, 11].map(ch => scores[ch - 1]).reduce((a, b) => b.score > a.score ? b : a);
  const prev = previous ? scores[previous - 1] : null;
  return prev && best.score - prev.score < 5 ? prev : best;
}

// Sinyal deseninden kaynak tahmini. avg: ~20 saniyelik ortalama spektrum.
function classify(avg, networks, apCh) {
  const strong = networks.filter(n => n.rssi >= -70 && n.ch >= 1 && n.ch <= 13);  // nRF24'ün görebileceği ağlar
  const wifiCh = [...new Set([...strong.map(n => n.ch), ...(apCh ? [apCh] : [])])].sort((a, b) => a - b);
  // Çok yakındaki yayın (bu cihazın kendisi, dipteki modem) bandının dışına da taşar
  const reach = ch => ch === apCh || strong.some(n => n.ch === ch && n.rssi >= -45) ? 18 : 12;
  const covered = i => wifiCh.some(ch => Math.abs(i - centerOf(ch)) <= reach(ch));
  const f1 = v => v.toFixed(1).replace('.', ',');
  const rows = [];

  const busy = wifiCh.map(ch => ({ ch, occ:mean(avg, centerOf(ch) - 8, centerOf(ch) + 8) })).filter(b => b.occ >= 1.5);
  rows.push({ id:'wifi', name:'WiFi', state:busy.length ? 'yes' : 'no',
    why:busy.length ? busy.map(b => 'kanal ' + b.ch + ': %' + f1(b.occ)).join(', ') : 'bilinen ağların bandında belirgin sinyal yok' });

  // Klasik Bluetooth 79 kanalda zıplar: WiFi olmayan yerlerde seyrek ve dağınık vuruşlar bırakır.
  // 2485-2499 MHz Bluetooth bandının dışıdır; orada da vuruş varsa sebep parazittir.
  const beacon = i => [2, 26, 80].some(c => Math.abs(i - c) <= 2);
  const gap = [], ref = [];
  for (let i = 2; i <= 80; i++) if (!covered(i) && !beacon(i)) gap.push(avg[i]);
  for (let i = 85; i <= 99; i++) ref.push(avg[i]);
  const share = a => a.filter(v => v >= .15).length/a.length;
  if (gap.length < 10) {
    rows.push({ id:'bt', name:'Bluetooth', state:'unknown', share:0, level:0, why:'WiFi ağları bandı kapladığı için ayırt edilemiyor' });
  } else {
    const hit = share(gap), noise = share(ref), level = mean(gap, 0, gap.length - 1);
    // Tek tük rastgele vuruş yetmez: hem frekansa yayılmalı hem ortalama düzeyi yüksek olmalı
    const spread = hit - noise;
    const state = level > 12 ? 'unknown' : spread >= .4 && level >= .25 ? 'yes' : spread >= .3 && level >= .12 ? 'maybe' : 'no';
    rows.push({ id:'bt', name:'Bluetooth', state, share:hit, level, why:level > 12 ? 'geniş bant sinyal altında ayırt edilemiyor'
      : 'WiFi dışındaki ' + gap.length + ' frekansın %' + Math.round(hit*100) + ' kadarında dağınık vuruş' });
  }

  // BLE cihazları 2480 MHz'de düzenli duyuru yapar; burası çoğu WiFi kanalının dışındadır
  if (covered(80)) {
    rows.push({ id:'ble', name:'Bluetooth LE duyurusu', state:'unknown', why:'2480 MHz bir WiFi ağının altında kalıyor' });
  } else {
    const peak = mean(avg, 79, 81), side = Math.max(mean(avg, 73, 76), mean(avg, 84, 88));
    rows.push({ id:'ble', name:'Bluetooth LE duyurusu', state:peak - side >= .5 ? 'yes' : peak - side >= .25 ? 'maybe' : 'no',
      why:'2480 MHz: %' + f1(peak) + ', yanları: %' + f1(side) });
  }

  // Mikrodalga: bilinen bir WiFi ağının açıklamadığı, geniş ve kesintisiz yüksek doluluk
  let run = 0, best = 0, end = 0;
  for (let i = 30; i <= 83; i++) {
    run = !covered(i) && avg[i] >= 12 ? run + 1 : 0;
    if (run > best) { best = run; end = i; }
  }
  rows.push({ id:'mw', name:'Mikrodalga / bilinmeyen geniş bant', state:best >= 9 ? 'maybe' : 'no',
    why:best >= 9 ? (2400 + end - best + 1) + '–' + (2400 + end) + ' MHz arası dolu, bilinen WiFi ağı yok' : 'açıklanamayan geniş sinyal yok' });
  return rows;
}

// CSV: Türkçe Excel için ayraç ';', ondalık ','
const csvTime = t => {
  const d = new Date(t), z = v => String(v).padStart(2, '0');
  return d.getFullYear() + '-' + z(d.getMonth() + 1) + '-' + z(d.getDate()) + ' ' + z(d.getHours()) + ':' + z(d.getMinutes()) + ':' + z(d.getSeconds());
};
// Ağ adı dışarıdan gelir: tırnaklanır ve Excel'in formül sanacağı başlangıçlar etkisizleştirilir
const csvText = s => '"' + (/^\s*[=+\-@]/.test(s) ? "'" + s : s).replace(/"/g, '""') + '"';
const csvNum = v => String(v).replace('.', ',');
const spectrumCsv = rows => ['zaman;' + Array.from({length:NUM_CH}, (_, i) => 2400 + i).join(';'),
  ...rows.map(r => csvTime(r.t) + ';' + r.d.join(';'))].join('\r\n') + '\r\n';
const networkCsv = rows => ['zaman;ag;kanal;sinyal_dbm;trafik_paket_sn;beacon_sn;cihaz',
  ...rows.map(r => [csvTime(r.t), csvText(r.ssid), r.ch, r.rssi, csvNum(r.pps), csvNum(r.beacons), r.clients].join(';'))].join('\r\n') + '\r\n';

// MAC önekinden (OUI) üretici. Tam liste değildir; yaygın üreticiler tanınır,
// gerisi hex olarak gösterilir. Modern telefonlar rastgele MAC kullandığından
// genelde "rastgele" çıkar — bu beklenen durumdur.
const OUI = {
  "240ac4":"Espressif","a4cf12":"Espressif","30aea4":"Espressif","7c9ebd":"Espressif","b4e62d":"Espressif",
  "8caab5":"Espressif","246f28":"Espressif","3c71bf":"Espressif","84f3eb":"Espressif","2c3ae8":"Espressif",
  "ecfabc":"Espressif","e868e7":"Espressif","d8bfc0":"Espressif","f4cfa2":"Espressif",
  "b827eb":"Raspberry Pi","dca632":"Raspberry Pi","e45f01":"Raspberry Pi","28cdc1":"Raspberry Pi","d83add":"Raspberry Pi",
  "3c0630":"Apple","001cb3":"Apple","a8667f":"Apple","f01898":"Apple","8c8590":"Apple","dca904":"Apple","68a86d":"Apple",
  "90b0ed":"Apple","bc926b":"Apple","f0dbf8":"Apple","7cd1c3":"Apple","907240":"Apple","00176f":"Apple","ac87a3":"Apple",
  "e0accb":"Apple","6c4008":"Apple","04d3cf":"Apple","b8c75d":"Apple","1c9148":"Apple","f0766f":"Apple",
  "0012fb":"Samsung","3423ba":"Samsung","5c0a5b":"Samsung","781fdb":"Samsung","8c7712":"Samsung","bc8556":"Samsung",
  "e8508b":"Samsung","002119":"Samsung","c0bdd1":"Samsung","ece09b":"Samsung","d0176a":"Samsung","1c62b8":"Samsung",
  "286c07":"Xiaomi","640980":"Xiaomi","508f4c":"Xiaomi","7811dc":"Xiaomi","f8a45f":"Xiaomi","009ec8":"Xiaomi",
  "fc64ba":"Xiaomi","3480b3":"Xiaomi","a4506b":"Xiaomi",
  "00e0fc":"Huawei","4846fb":"Huawei","70723c":"Huawei","80fb06":"Huawei","bc7670":"Huawei","ac853d":"Huawei","e8088b":"Huawei",
  "001b21":"Intel","34415d":"Intel","7cb27d":"Intel","a0a8cd":"Intel","3ca9f4":"Intel","e4a471":"Intel","9cb6d0":"Intel",
  "50c7bf":"TP-Link","60e327":"TP-Link","a42bb0":"TP-Link","f4f26d":"TP-Link","1c61b4":"TP-Link","9c5322":"TP-Link",
  "3c5ab4":"Google","f4f5d8":"Google","1cf29a":"Google","d4f547":"Google",
  "44650d":"Amazon","6837e9":"Amazon","fca183":"Amazon","74c246":"Amazon","0c47c9":"Amazon",
  "0013a9":"Sony","fc0fe6":"Sony","001c62":"LG","10683f":"LG","c49a02":"LG",
  "0017fa":"Microsoft","281878":"Microsoft","7c1e52":"Microsoft","001422":"Dell","180373":"Dell","b8ca3a":"Dell",
  "001f33":"Netgear","204e7f":"Netgear","000c43":"Ralink/Realtek","00e04c":"Realtek"
};
// wifi_auth_mode_t kodunu okunur etikete çevirir
function secName(c) {
  return ['Açık','WEP','WPA','WPA2','WPA/WPA2','WPA2-Ent','WPA3','WPA2/WPA3','WAPI','OWE','WPA3-Ent'][c] ?? '?';
}
// Şifreleme + PMF etiketi. pmf: 0 yok, 1 destekli, 2 zorunlu
function secLabel(n) {
  return secName(n.sec) + (n.pmf === 2 ? ' + PMF zorunlu' : n.pmf === 1 ? ' + PMF destekli' : '');
}
// Deauth bu ağlarda etkisizdir: PMF zorunlu, ya da modu zaten PMF gerektiriyor
// (WPA3-PSK=6, OWE=9, WPA3-Ent-192=10)
function deauthProof(n) { return n.pmf === 2 || n.sec === 6 || n.sec === 9 || n.sec === 10; }

// vendors: [[ouiHex, adet], ...], rand: rastgele MAC sayısı. Kısa özet döndürür.
function vendorSummary(vendors, rand) {
  const byName = new Map();
  for (const [oui, n] of (vendors || [])) {
    const name = OUI[oui] || oui.replace(/(..)(..)(..)/, '$1:$2:$3');
    byName.set(name, (byName.get(name) || 0) + n);
  }
  const parts = [...byName].sort((a, b) => b[1] - a[1]).map(([name, n]) => n + ' ' + name);
  if (rand) parts.push(rand + ' rastgele MAC');
  return parts.join(' · ');
}
// </analysis>

const $ = id => document.getElementById(id);
const css = name => getComputedStyle(document.documentElement).getPropertyValue(name).trim();
const C = { ink:css('--ink'), ink2:css('--ink2'), grid:css('--grid'), axis:css('--axis'), blue:css('--blue'), orange:css('--orange'), surface:css('--surface') };
const pct = v => '%' + (v < 10 ? v.toFixed(1).replace('.', ',') : Math.round(v));
const num = v => v.toFixed(v < 10 ? 1 : 0).replace('.', ',');
const press = (id, on) => $(id).setAttribute('aria-pressed', on);
// Gizli sekmede localStorage kapalı olabilir; ayarlar o zaman sadece hatırlanmaz
const load = (k, d) => { try { const v = localStorage.getItem(k); return v === null ? d : v; } catch (e) { return d; } };
const save = (k, v) => { try { localStorage.setItem(k, v); } catch (e) {} };

let paused = false, holdPeak = false, showFall = true, connected = false;
let last = null, lastMsgAt = 0;
let networks = [], recommended = 0;
let peakData = new Array(NUM_CH).fill(0);

// ── Renk ölçeği ──
// Tek renk: koyu = boş, açık = dolu. Doluluk çoğu zaman %10'un altında kaldığı için
// karekök ölçek kullanılır; %5 ile %0 gözle ayrılabilir.
const RAMP = ['#191919','#0e3d7e','#1757ac','#2370cd','#338ced','#6aabf1','#9dc8f7','#cce3fd'];
const rgb = RAMP.map(h => [1,3,5].map(i => parseInt(h.substr(i, 2), 16)));
const colorAt = v => {
  const p = Math.sqrt(clamp(v, 0, 100)/100)*(RAMP.length - 1), i = Math.min(Math.floor(p), RAMP.length - 2), t = p - i;
  return rgb[i].map((c, k) => Math.round(c + (rgb[i+1][k] - c)*t));
};
const LUT = Array.from({length:101}, (_, v) => colorAt(v));
document.querySelectorAll('.ramp').forEach(e => e.style.background = 'linear-gradient(90deg,' + RAMP.join(',') + ')');

// Isı haritasının ham verisi: satır = kare, sütun = kanal
const ROWS = 200;
const fallBuf = document.createElement('canvas');
fallBuf.width = NUM_CH; fallBuf.height = ROWS;
const hctx = fallBuf.getContext('2d');
hctx.fillStyle = C.surface;
hctx.fillRect(0, 0, NUM_CH, ROWS);

// ── Spektrum grafiği ──
// Arka planda gösterilecek bantlar: her kanalın en güçlü ağı, güçlüden zayıfa.
// Ağ listesi yoksa 1/6/11 gösterilir.
function bands() {
  const byCh = new Map();
  for (const n of [...networks].sort((a, b) => b.rssi - a.rssi)) {
    if (n.ch < 1 || n.ch > 13) continue;
    if (byCh.has(n.ch)) byCh.get(n.ch).more++;
    else byCh.set(n.ch, { ch:n.ch, name:n.ssid || '(gizli ağ)', more:0 });
  }
  if (!byCh.size) return [1, 6, 11].map(ch => ({ ch, name:'Kanal ' + ch, more:0 }));
  return [...byCh.values()];
}
function fit(ctx, text, width) {
  if (ctx.measureText(text).width <= width) return text;
  const chars = [...text];
  while (chars.length && ctx.measureText(chars.join('') + '…').width > width) chars.pop();
  return chars.join('') + '…';
}

const bandPlugin = {
  id:'wifiBands',
  beforeDatasetsDraw(c) {
    const {ctx, chartArea:a, scales:{x}} = c;
    const w = (a.right - a.left)/NUM_CH;
    ctx.save();
    ctx.font = '11px system-ui,sans-serif';
    ctx.textAlign = 'center';
    const drawn = [];
    for (const b of bands()) {
      const f = centerOf(b.ch);
      const l = x.getPixelForValue(f - 10) - w/2, r = x.getPixelForValue(f + 10) + w/2;
      // Üst üste binen kanallarda sadece en güçlü ağ çizilir; hepsi tabloda var
      if (drawn.some(d => l < d.r && r > d.l)) continue;
      drawn.push({ l, r });
      ctx.fillStyle = 'rgba(255,255,255,.045)';
      ctx.fillRect(l, a.top, r - l, a.bottom - a.top);
      ctx.fillStyle = C.ink2;
      const more = b.more ? ' +' + b.more : '';
      ctx.fillText(fit(ctx, b.name, r - l - ctx.measureText(more).width) + more, (l + r)/2, a.top - 6);
    }
    ctx.restore();
  },
  afterRender() { drawFall(); }  // boyut değişse de iki grafik hizalı kalsın
};

const chart = new Chart($('spectrum'), {
  type:'bar',
  data:{
    labels:Array.from({length:NUM_CH}, (_, i) => 2400 + i),
    datasets:[
      { type:'bar', label:'Anlık', data:new Array(NUM_CH).fill(0), backgroundColor:C.blue, borderColor:C.blue,
        borderWidth:0, borderRadius:{topLeft:3, topRight:3}, barPercentage:.8, categoryPercentage:1, order:2 },
      { type:'line', label:'Tepe', data:[], borderColor:C.orange, backgroundColor:C.orange,
        borderWidth:2, pointRadius:0, stepped:'middle', hidden:true, order:1 }
    ]
  },
  options:{
    responsive:true, maintainAspectRatio:false, animation:false,
    layout:{ padding:{ top:18 } },
    interaction:{ mode:'index', intersect:false },
    plugins:{
      legend:{ display:false },
      tooltip:{ callbacks:{
        title:i => i[0].label + ' MHz (nRF kanal ' + i[0].dataIndex + ')',
        label:i => i.dataset.label + ': %' + i.raw
      } }
    },
    scales:{
      x:{ title:{ display:true, text:'Frekans (MHz)', color:C.ink2 },
          border:{ color:C.axis }, grid:{ display:false },
          ticks:{ color:C.ink2, maxRotation:0, autoSkip:false,
            callback(v) { const step = this.width < 560 ? 25 : 10; return v % step ? null : 2400 + v; } } },
      y:{ min:0, max:25, border:{ display:false }, grid:{ color:C.grid },
          ticks:{ color:C.ink2, stepSize:5 } }
    }
  },
  plugins:[bandPlugin]
});

// Eksen üst sınırı 25/50/100 basamaklarında gider: hemen büyür, 10 saniye gerek kalmazsa küçülür
let axisMax = 25, axisNeededAt = 0;
function updateAxis(top) {
  const need = top <= 25 ? 25 : top <= 50 ? 50 : 100, now = Date.now();
  if (need >= axisMax) axisNeededAt = now;
  if (need > axisMax || now - axisNeededAt > 10000) {
    axisMax = need;
    chart.options.scales.y.max = need;
    chart.options.scales.y.ticks.stepSize = need/5;
  }
}

function setLine(line) {
  const d = chart.data.datasets[0];
  d.type = line ? 'line' : 'bar';
  d.borderWidth = line ? 2 : 0;
  d.pointRadius = 0;
  d.fill = line;
  d.backgroundColor = line ? 'rgba(51,140,237,.15)' : C.blue;
  press('btnBar', !line);
  press('btnLine', line);
  chart.update('none');
}

// ── Isı haritası ──
function pushRow(data) {
  hctx.drawImage(fallBuf, 0, 1);
  const row = hctx.createImageData(NUM_CH, 1);
  data.forEach((v, i) => row.data.set([...LUT[clamp(v, 0, 100)], 255], i*4));
  hctx.putImageData(row, 0, 0);
}

function sizeCanvas(cv) {
  const dpr = window.devicePixelRatio || 1;
  const w = Math.round(cv.clientWidth*dpr), h = Math.round(cv.clientHeight*dpr);
  if (!w || !h) return null;
  if (cv.width !== w || cv.height !== h) { cv.width = w; cv.height = h; }
  const ctx = cv.getContext('2d');
  ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
  ctx.clearRect(0, 0, w, h);
  return ctx;
}

function drawFall() {
  if (!showFall) return;
  const ctx = sizeCanvas($('fall'));
  if (!ctx) return;
  ctx.imageSmoothingEnabled = false;
  // Frekans ekseni üstteki grafikle hizalı
  const a = Chart.getChart('spectrum').chartArea;
  ctx.drawImage(fallBuf, a.left, 0, a.right - a.left, $('fall').clientHeight);
}

// ── Hareketli ortalamalar ──
const makeAverage = tau => ({ tau, data:null, seconds:0 });
const fast = makeAverage(4), slow = makeAverage(20);
function average(a, d, dt) {
  if (!a.data) { a.data = [...d]; return; }
  a.seconds += dt;
  const k = 1 - Math.exp(-dt/Math.min(a.tau, Math.max(a.seconds, dt)));  // başta düz ortalamaya yakın
  for (let i = 0; i < NUM_CH; i++) a.data[i] += (d[i] - a.data[i])*k;
}

// ── Ağ tablosu ──
// Ağ adları dışarıdan gelir; HTML olarak değil, düz metin olarak yazılır
let netKey = '', netRows = [];
function renderNetworks() {
  // Satırlar sadece liste değişince yeniden kurulur, değerler yerinde güncellenir
  const key = networks.map(n => n.ch + n.ssid).join('|');
  if (key !== netKey || !networks.length) {
    netKey = key;
    netRows = networks.map(n => {
      const tr = document.createElement('tr'), name = tr.insertCell();
      name.className = 'name';
      const title = document.createElement('div'), sub = document.createElement('div'), vend = document.createElement('div');
      const track = document.createElement('div'), fill = document.createElement('div');
      title.textContent = n.ssid || '(gizli ağ)';
      sub.className = 'note'; vend.className = 'note'; track.className = 'track'; fill.className = 'fill';
      track.append(fill);
      name.append(title, sub, vend, track);
      const cells = [0, 1, 2].map(() => { const td = tr.insertCell(); td.className = 'num'; return td; });
      return { tr, sub, vend, fill, cells };
    });
    if (netRows.length) $('nets').replaceChildren(...netRows.map(r => r.tr));
    else $('nets').innerHTML = '<tr><td colspan="4" class="note">Ağ bulunamadı</td></tr>';
    renderMine();
    renderDeauthTargets();
  }
  const max = Math.max(1, ...networks.map(n => n.pps));
  networks.forEach((n, i) => {
    const r = netRows[i];
    r.sub.textContent = 'kanal ' + n.ch + ' · ' + n.rssi + ' dBm · ' + secLabel(n)
      + (deauthProof(n) ? ' · deauth etkisiz' : '');
    r.vend.textContent = vendorSummary(n.vendors, n.rand);
    r.fill.style.width = n.pps/max*100 + '%';
    r.cells[0].textContent = num(n.pps);
    r.cells[1].textContent = n.clients >= 24 ? '24+' : n.clients;
    r.cells[2].textContent = n.total;
  });
}

// ── Kanal puanı ──
let mine = load('mine', '');
function renderMine() {
  if (document.activeElement === $('mine')) return;  // açık listeyi kullanıcının altından değiştirme
  const names = [...new Set([...networks.map(n => n.ssid).filter(Boolean), ...(mine ? [mine] : [])])];
  $('mine').replaceChildren(new Option('seçilmedi', ''), ...names.map(n => new Option(n, n)));
  $('mine').value = mine;
}
$('mine').onchange = () => { mine = $('mine').value; save('mine', mine); recommended = 0; renderAnalysis(); };
$('mine').onblur = renderMine;

// ── Ağ kesme (deauth) ──
let deauthBssid = '';  // çalışan hedef (firmware bildirir), '' = durdu
function renderDeauthTargets() {
  const sel = $('deauthTarget');
  if (document.activeElement === sel) return;  // açık listeyi kullanıcının altından değiştirme
  const cur = sel.value;
  sel.replaceChildren(...networks.map(n =>
    new Option((n.ssid || '(gizli ağ)') + ' · kanal ' + n.ch + ' · ' + secLabel(n)
      + (deauthProof(n) ? ' (deauth etkisiz)' : ''), n.bssid)));
  if ([...sel.options].some(o => o.value === cur)) sel.value = cur;
}
$('btnDeauth').onclick = () => {
  if (deauthBssid) { sock.send('X'); return; }
  const b = $('deauthTarget').value;
  if (b) sock.send('D' + b);
};
function renderDeauth(m) {
  deauthBssid = m.deauthRunning ? (m.deauthBssid || '') : '';
  const on = !!deauthBssid;
  press('btnDeauth', on);
  $('btnDeauth').textContent = on ? 'Kesmeyi durdur' : 'Kesmeyi başlat';
  if (on) {
    const net = networks.find(n => n.bssid === deauthBssid);
    const name = net ? (net.ssid || '(gizli ağ)') : deauthBssid;
    $('deauthStat').textContent = 'Kesiliyor: ' + name + ' · kanal ' + m.deauthChannel
      + ' · ' + m.deauthPackets + ' paket (' + (m.deauthPps || 0) + '/sn) · '
      + (m.deauthTargets || 0) + ' unicast hedef · ' + m.deauthSeconds + ' / 45 sn';
  } else {
    $('deauthStat').textContent = 'Durdu.';
  }
}

const wifiRows = Array.from({length:13}, (_, i) => {
  const tr = document.createElement('tr');
  tr.innerHTML = '<td>' + (i + 1) + '</td><td class="bar"><div class="track"><div class="fill"></div></div></td><td class="num"></td><td class="num"></td><td class="num"></td><td class="num"></td>';
  $('wifi').append(tr);
  return { name:tr.children[0], fill:tr.querySelector('.fill'), cells:[2, 3, 4, 5].map(k => tr.children[k]) };
});

function renderScores(apCh) {
  const scores = scoreChannels(occupancyOf(slow.data), networks, mine);
  const best = pickChannel(scores, recommended);
  recommended = best.ch;
  scores.forEach((s, i) => {
    const r = wifiRows[i];
    r.name.textContent = s.ch + (s.ch === best.ch ? ' ✓' : '');
    r.fill.style.width = clamp(s.occ, 0, 100) + '%';
    r.cells[0].textContent = pct(s.occ);
    r.cells[1].textContent = s.count;
    r.cells[2].textContent = num(s.traffic);
    r.cells[3].textContent = s.score;
  });
  $('best').textContent = 'Kanal ' + best.ch;
  $('bestNote').textContent = 'puan ' + best.score + ' / 100';

  const own = networks.filter(n => mine && n.ssid === mine).sort((a, b) => b.rssi - a.rssi)[0];
  let advice = '';
  if (mine && !own) advice = 'Seçtiğin ağ şu an görünmüyor.';
  else if (own && own.ch >= 1 && own.ch <= 13) {
    const now = scores[own.ch - 1], gain = best.score - now.score;
    advice = 'Modemin kanal ' + own.ch + ' kullanıyor, puanı ' + now.score + '. ' + (best.ch === own.ch || gain < 10
      ? 'Değiştirmeye değecek fark yok.'
      : 'Kanal ' + best.ch + ' ile ' + gain + ' puan kazanırsın.') +
      ' Kendi ağının trafiği hesaba katılmaz; doluluğu ayrılamadığı için kanalını biraz kötü gösterebilir.';
  }
  $('advice').textContent = advice;
  $('apNote').textContent = apCh ? 'Bu cihazın kendi yayını kanal ' + apCh + ' çevresini olduğundan dolu gösterir.' : '';
}

// ── Kaynak tahmini ──
const STATES = { yes:['good', 'var'], maybe:['warn', 'olabilir'], no:['none', 'yok'], unknown:['none', 'belirsiz'] };
function renderSources(apCh) {
  $('sources').replaceChildren(...classify(slow.data, networks, apCh).map(s => {
    const tr = document.createElement('tr'), name = tr.insertCell(), state = tr.insertCell();
    const why = document.createElement('div'), box = document.createElement('div'), dot = document.createElement('span');
    why.className = 'note'; why.textContent = s.why;
    name.append(s.name, why);
    box.className = 'state'; dot.className = 'dot ' + STATES[s.state][0];
    box.append(dot, STATES[s.state][1]);
    state.append(box);
    return tr;
  }));
}

function renderAnalysis() {
  if (!last || !slow.data) return;
  if (slow.seconds < 10) { $('bestNote').textContent = 'ölçülüyor…'; return; }
  renderScores(last.apChannel);
  renderSources(last.apChannel);
}

// ── Kayıt ──
const MAX_RECORD = 4*3600;
let recording = false, unsaved = false, confirmNew = 0;
let specRows = [], netRecords = [], recSum = new Float32Array(NUM_CH), recCount = 0, recSecond = 0;
function recordFrame(d) {
  if (!recording) return;
  const second = Math.floor(Date.now()/1000);
  if (second !== recSecond && recCount) flushSecond();
  if (!recording) return;  // süre sınırı doldu
  recSecond = second;
  for (let i = 0; i < NUM_CH; i++) recSum[i] += d[i];
  recCount++;
}
function flushSecond() {
  specRows.push({ t:recSecond*1000, d:Uint8Array.from(recSum, v => Math.round(v/recCount)) });
  recSum.fill(0);
  recCount = 0;
  unsaved = true;
  if (specRows.length >= MAX_RECORD) recording = false;
  renderRecord();
}
// Ağ hızları cihazda 2 saniyede bir hesaplanır; her güncelleme bir satır grubudur
function recordNetworks() {
  if (!recording) return;
  const t = Date.now();
  for (const n of networks) netRecords.push({ t, ssid:n.ssid, ch:n.ch, rssi:n.rssi, pps:n.pps, beacons:n.beacons, clients:n.clients });
}
function renderRecord() {
  const s = specRows.length, z = v => String(v).padStart(2, '0');
  $('recInfo').textContent = s || recording ? (recording ? '● kaydediyor · ' : 'durdu · ') + z(Math.floor(s/3600)) + ':' + z(Math.floor(s/60)%60) + ':' + z(s%60) : 'kayıt yok';
  $('btnCsvSpec').disabled = !specRows.length;
  $('btnCsvNet').disabled = !netRecords.length;
  $('btnRec').textContent = recording ? 'Kaydı durdur' : specRows.length ? 'Yeni kayıt' : 'Kaydı başlat';
  press('btnRec', recording);
}
$('btnRec').onclick = () => {
  if (recording) {
    if (recCount) flushSecond();
    recording = false;
    renderRecord();
    return;
  }
  // İndirilmemiş kayıt tek dokunuşla silinmesin
  if (unsaved && Date.now() - confirmNew > 4000) {
    confirmNew = Date.now();
    $('btnRec').textContent = 'Eski kayıt silinsin mi? Tekrar bas';
    setTimeout(renderRecord, 4000);
    return;
  }
  specRows = []; netRecords = []; recSum.fill(0); recCount = 0; unsaved = false; confirmNew = 0;
  recording = true;
  recordNetworks();
  renderRecord();
};
function download(name, text) {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob(['\ufeff' + text], { type:'text/csv;charset=utf-8' }));  // BOM: Excel Türkçe harfleri doğru açsın
  a.download = name + '_' + csvTime(Date.now()).replace(/[: ]/g, '-') + '.csv';
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
  unsaved = false;
}
$('btnCsvSpec').onclick = () => download('spektrum', spectrumCsv(specRows));
$('btnCsvNet').onclick = () => download('ag_trafigi', networkCsv(netRecords));
window.addEventListener('beforeunload', e => { if (recording || unsaved) e.preventDefault(); });

// ── Uyarı ──
for (let ch = 1; ch <= 13; ch++) $('alertCh').append(new Option(ch, ch));
let alertOn = load('alertOn', '0') === '1', soundOn = false, alarm = 0, audio = null, overSince = 0;
$('alertCh').value = load('alertCh', '0');
$('alertPct').value = load('alertPct', '30');
const threshold = () => clamp(Number($('alertPct').value) || 30, 5, 95);
function renderAlertButton() { $('btnAlert').textContent = alertOn ? 'Uyarı açık' : 'Uyarı kapalı'; press('btnAlert', alertOn); }
function clearAlarm() { alarm = 0; overSince = 0; $('alertBox').classList.add('hide'); document.title = '2.4GHz Spektrum Analizörü'; }
$('btnAlert').onclick = () => { alertOn = !alertOn; save('alertOn', alertOn ? '1' : '0'); clearAlarm(); renderAlertButton(); };
$('alertCh').onchange = () => { save('alertCh', $('alertCh').value); clearAlarm(); };
$('alertPct').onchange = () => { $('alertPct').value = threshold(); save('alertPct', threshold()); clearAlarm(); };
$('btnSound').onclick = () => {
  // Tarayıcı sese ancak kullanıcı dokunuşundan sonra izin verir, bu yüzden ayar hatırlanmaz
  soundOn = !soundOn;
  if (soundOn) { audio = audio || new (window.AudioContext || window.webkitAudioContext)(); audio.resume(); beep(); }
  press('btnSound', soundOn);
};
function beep() {
  const o = audio.createOscillator(), g = audio.createGain();
  o.frequency.value = 880;
  g.gain.setValueAtTime(.15, audio.currentTime);
  g.gain.exponentialRampToValueAtTime(.001, audio.currentTime + .4);
  o.connect(g).connect(audio.destination);
  o.start(); o.stop(audio.currentTime + .4);
}
// 3 saniye eşik üstünde kalınca başlar, eşiğin %80'inin altına inince biter
function checkAlarm() {
  if (!alertOn || !fast.data) return;
  const occ = occupancyOf(fast.data), want = Number($('alertCh').value), limit = threshold();
  const ch = alarm || want || occ.indexOf(Math.max(...occ)) + 1, value = occ[ch - 1];
  const text = 'Kanal ' + ch + ' doluluğu ' + pct(value) + ' (eşik %' + limit + ')';
  if (alarm) {
    if (value < limit*.8) clearAlarm();
    else $('alertText').textContent = text;
    return;
  }
  if (value < limit) { overSince = 0; return; }
  overSince = overSince || Date.now();
  if (Date.now() - overSince < 3000) return;
  alarm = ch;
  $('alertText').textContent = text;
  $('alertBox').classList.remove('hide');
  document.title = '⚠ Kanal ' + ch + ' dolu';
  const li = document.createElement('li');
  li.textContent = new Date().toLocaleTimeString('tr-TR') + ' · kanal ' + ch + ' ' + pct(value);
  $('alertLog').prepend(li);
  while ($('alertLog').children.length > 5) $('alertLog').lastElementChild.remove();
  if (soundOn && audio) beep();
}

// ── Son 24 saat ──
let day = null;  // { period, cells: Map(dönem -> 13 değer) }
async function loadDay() {
  try {
    const h = await (await fetch('/history')).json();
    const sum = new Map();
    for (const [p, n, ...occ] of h.slots) {  // Aynı dönem iki kez gelebilir (yeniden açılış)
      const s = sum.get(p) || { n:0, v:new Array(13).fill(0) };
      occ.forEach((o, i) => s.v[i] += o/2*n);
      s.n += n;
      sum.set(p, s);
    }
    day = { period:h.period, cells:new Map([...sum].map(([p, s]) => [p, s.v.map(v => v/s.n)])) };
    drawDay();
  } catch (e) {}  // Bağlantı yoksa bir sonraki dakikada yine denenir
}
const DAY = { left:34, bottom:22, slots:96 };
const dayEnd = () => Math.floor(Date.now()/1000/day.period);
const clockOf = p => new Date(p*day.period*1000).toLocaleTimeString('tr-TR', { hour:'2-digit', minute:'2-digit' });
function drawDay() {
  const cv = $('day'), ctx = day && sizeCanvas(cv);
  if (!ctx) return;
  const w = (cv.clientWidth - DAY.left)/DAY.slots, h = (cv.clientHeight - DAY.bottom)/13, end = dayEnd();
  ctx.font = '11px system-ui,sans-serif';
  for (let c = 0; c < 13; c++) {
    ctx.fillStyle = C.ink2;
    ctx.textAlign = 'right';
    ctx.fillText(c + 1, DAY.left - 8, c*h + h/2 + 4);
    for (let s = 0; s < DAY.slots; s++) {
      const cell = day.cells.get(end - DAY.slots + 1 + s);
      ctx.fillStyle = cell ? 'rgb(' + colorAt(cell[c]).join(',') + ')' : '#2b2b2b';
      ctx.fillRect(DAY.left + s*w, c*h, w + .5, h - 1);
    }
  }
  ctx.fillStyle = C.ink2;
  ctx.textAlign = 'center';
  const every = cv.clientWidth < 560 ? 6 : 3;
  for (let s = 0; s < DAY.slots; s++) {
    const p = end - DAY.slots + 1 + s, d = new Date(p*day.period*1000), x = DAY.left + s*w;
    if (d.getMinutes() === 0 && d.getHours() % every === 0 && x > DAY.left + 14 && x < cv.clientWidth - 16) ctx.fillText(clockOf(p), x, cv.clientHeight - 6);
  }
}
$('day').onpointermove = e => {
  if (!day) return;
  const cv = $('day'), s = Math.floor((e.offsetX - DAY.left)/((cv.clientWidth - DAY.left)/DAY.slots));
  const c = Math.floor(e.offsetY/((cv.clientHeight - DAY.bottom)/13)), tip = $('dayTip');
  if (s < 0 || s >= DAY.slots || c < 0 || c > 12) { tip.classList.add('hide'); return; }
  const p = dayEnd() - DAY.slots + 1 + s, cell = day.cells.get(p);
  tip.textContent = clockOf(p) + '–' + clockOf(p + 1) + ' · kanal ' + (c + 1) + ' · ' + (cell ? pct(cell[c]) : 'kayıt yok');
  tip.classList.remove('hide');
  tip.style.left = clamp(e.offsetX + 12, 0, cv.clientWidth - tip.offsetWidth) + 'px';
  tip.style.top = Math.max(0, e.offsetY - 34) + 'px';
};
$('day').onpointerleave = () => $('dayTip').classList.add('hide');
window.addEventListener('resize', drawDay);
setInterval(loadDay, 60000);

// ── Durum ──
function renderStatus() {
  let cls = 'good', text = 'Taranıyor';
  if (!connected) { cls = ''; text = 'Bağlantı yok, yeniden deneniyor…'; }
  else if (last && !last.modules.includes(1)) { cls = ''; text = 'Çalışan nRF24 modülü yok'; }
  else if (last && !last.scanning) { cls = 'warn'; text = 'Tarama cihazdaki butonla durduruldu'; }
  else if (paused) { cls = 'warn'; text = 'Görüntü donduruldu'; }
  $('dot').className = 'dot ' + cls;
  $('statusText').textContent = text;
}

let lastFrameAt = 0, lastAnalysisAt = 0;
const MODE_NAMES = ['Kapsama', 'Çeşitleme', 'Odak'];
let curMode = 0;
function onData(m) {
  lastMsgAt = Date.now();
  if (m.networks) {
    networks = m.networks;
    recordNetworks();
    if (!paused) renderNetworks();
    return;
  }
  last = m;
  renderStatus();
  renderDeauth(m);
  // 0 = SPI yanıtı yok, 1 = çalışıyor, 2 = sağır
  const problems = m.modules.map((s, i) => s === 1 ? '' : 'modül ' + (i + 1) + (s === 2 ? ' sinyal almıyor' : ' yanıt vermiyor')).filter(Boolean);
  $('mods').textContent = (m.modules.length - problems.length) + ' / ' + m.modules.length;
  $('modsNote').textContent = problems.length ? '⚠ ' + problems.join(', ') : 'hepsi çalışıyor';
  $('rate').textContent = m.rate ? num(m.rate) : '—';
  if (m.scanMode !== undefined) {  // cihaz durumunu yansıt
    curMode = m.scanMode;
    let label = 'Mod: ' + (MODE_NAMES[m.scanMode] || '?');
    if (m.scanMode === 2) label += ' (' + (m.camp && m.camp.length ? m.camp.map(c => 2400 + c).join(', ') + ' MHz' : 'boş') + ')';
    $('btnMode').textContent = label;
    press('btnMode', m.scanMode !== 0);
  }
  if (!m.scanning || !m.modules.includes(1)) return;

  // Kayıt, uyarı ve ortalamalar görüntü dondurulsa da sürer
  const d = m.spectrum, now = Date.now(), dt = clamp((now - lastFrameAt)/1000, .01, 2);
  lastFrameAt = now;
  average(fast, d, dt);
  average(slow, d, dt);
  recordFrame(d);
  checkAlarm();
  if (paused) return;

  chart.data.datasets[0].data = d;
  if (holdPeak) {
    peakData = peakData.map((p, i) => Math.max(p, d[i]));
    chart.data.datasets[1].data = peakData;
  }
  const max = Math.max(...d);
  updateAxis(holdPeak ? Math.max(...peakData) : max);
  pushRow(d);
  chart.update('none');
  $('peak').textContent = max ? (2400 + d.indexOf(max)) + ' MHz' : '—';
  $('peakNote').textContent = max ? 'doluluk %' + max : 'sinyal yok';
  $('avg').textContent = pct(mean(d, 0, 83));
  if (now - lastAnalysisAt >= 1000) { lastAnalysisAt = now; renderAnalysis(); }
}

// ── Kontroller ──
$('btnBar').onclick = () => setLine(false);
$('btnLine').onclick = () => setLine(true);
$('btnHeat').onclick = () => {
  showFall = !showFall;
  $('fallCard').classList.toggle('hide', !showFall);
  press('btnHeat', showFall);
  drawFall();
};
$('btnPeak').onclick = () => {
  holdPeak = !holdPeak;
  peakData = holdPeak ? [...chart.data.datasets[0].data] : new Array(NUM_CH).fill(0);
  chart.data.datasets[1].data = peakData;
  chart.data.datasets[1].hidden = !holdPeak;
  $('legend').classList.toggle('hide', !holdPeak);
  press('btnPeak', holdPeak);
  chart.update('none');
};
$('btnPause').onclick = () => {
  paused = !paused;
  $('btnPause').textContent = paused ? 'Devam et' : 'Durdur';
  press('btnPause', paused);
  renderStatus();
};
$('btnMode').onclick = () => {
  const next = (curMode + 1) % 3;  // kapsama → çeşitleme → odak → kapsama
  if (sock && sock.readyState === 1) sock.send('M' + next);
  curMode = next;
  $('btnMode').textContent = 'Mod: ' + MODE_NAMES[next];
  press('btnMode', next !== 0);  // cihaz da onaylar; durum mesajı senkronlar
};

// ── WebSocket ──
let sock;
function connect() {
  sock = new WebSocket('ws://' + location.host + '/ws');
  sock.onopen = () => {
    connected = true;
    lastMsgAt = Date.now();
    sock.send('T' + Math.floor(Date.now()/1000));  // Kartın saati yok; 24 saatlik kayıt için gönderilir
    setTimeout(loadDay, 1000);
    renderStatus();
  };
  sock.onmessage = e => onData(JSON.parse(e.data));
  sock.onclose = () => { connected = false; renderStatus(); setTimeout(connect, 2000); };
}
// WiFi koptuğunda tarayıcı bunu dakikalarca fark etmeyebilir
setInterval(() => { if (connected && Date.now() - lastMsgAt > 5000) sock.close(); }, 1000);
renderMine();
renderAlertButton();
connect();
</script>
</body>
</html>
)rawliteral";
