// index_html.h içindeki <analysis> bloğunu test eder: node tools/test_analysis.js
// Spektrumlar test_spectra.json dosyasındadır; karttan alınmış gerçek kayıtların ortalamasıdır.
const fs = require('fs'), path = require('path'), assert = require('assert');
const page = fs.readFileSync(path.join(__dirname, '..', 'index_html.h'), 'utf8');
const block = page.slice(page.indexOf('// <analysis>'), page.indexOf('// </analysis>'));
const A = new Function('const NUM_CH = 126;' + block +
  ';return { classify, scoreChannels, occupancyOf, pickChannel, spectrumCsv, networkCsv, csvText, vendorSummary, OUI };')();
const spectra = JSON.parse(fs.readFileSync(path.join(__dirname, 'test_spectra.json'), 'utf8'));

const networks = [
  { ssid:'ev', ch:1, rssi:-51, pps:12 }, { ssid:'komsu', ch:11, rssi:-60, pps:5 }, { ssid:'uzak', ch:6, rssi:-88, pps:60 },
];
const stateOf = (spectrum, id, nets = networks) => A.classify(spectrum, nets, 1).find(r => r.id === id).state;
const flat = (value, from = 0, to = 125) => Array.from({ length:126 }, (_, i) => i >= from && i <= to ? value : 0);

const tests = {
  'gerçek kayıt: sessiz ortamda Bluetooth yok'() { assert.equal(stateOf(spectra.quiet, 'bt'), 'no'); },
  'gerçek kayıt: Bluetooth araması bulunur'() { assert.equal(stateOf(spectra.bluetooth, 'bt'), 'yes'); },
  'gerçek kayıt: WiFi yükü Bluetooth sanılmaz'() {
    assert.equal(stateOf(spectra.wifi, 'bt'), 'no');
    assert.equal(stateOf(spectra.wifi, 'wifi'), 'yes');
  },
  'gerçek kayıt: WiFi yükü kanal 1 puanını düşürür'() {
    const score = s => A.scoreChannels(A.occupancyOf(s), networks, '')[0].score;
    assert.ok(score(spectra.wifi) < score(spectra.quiet) - 3);
  },
  'gerçek kayıtlarda mikrodalga alarmı yok'() {
    for (const s of Object.values(spectra)) assert.equal(stateOf(s, 'mw'), 'no');
  },
  'boş bantta hiçbir kaynak yok'() {
    for (const r of A.classify(flat(0), networks, 1)) assert.equal(r.state, 'no', r.id);
  },
  'yapay: ağ olmayan geniş bant mikrodalga olabilir'() {
    assert.equal(stateOf(flat(45, 40, 78), 'mw', [networks[0]]), 'maybe');
    assert.equal(stateOf(flat(45, 40, 78), 'bt', [networks[0]]), 'unknown');
  },
  'yapay: bilinen WiFi ağı mikrodalga sanılmaz'() { assert.equal(stateOf(flat(60, 52, 72), 'mw'), 'no'); },
  'yapay: parazit (bant dışı da dolu) Bluetooth sanılmaz'() { assert.equal(stateOf(flat(1), 'bt'), 'no'); },
  'bant WiFi ile kaplıysa Bluetooth belirsiz'() {
    const nets = [1, 6, 11, 13].map(ch => ({ ssid:'x', ch, rssi:-50, pps:0 }));
    assert.equal(stateOf(flat(0), 'bt', nets), 'unknown');
    assert.equal(stateOf(flat(0), 'ble', nets), 'unknown');
  },
  'puan: boş ortam 100, tam dolu 0'() {
    assert.ok(A.scoreChannels(Array(13).fill(0), [], '').every(s => s.score === 100));
    const full = [1, 1, 1].map(() => ({ ssid:'x', ch:6, rssi:-40, pps:500 }));
    assert.equal(A.scoreChannels(Array(13).fill(100), full, '')[5].score, 0);
  },
  'puan: kendi ağım trafik ve ağ sayısına katılmaz'() {
    const s = A.scoreChannels(Array(13).fill(0), [{ ssid:'ev', ch:1, rssi:-40, pps:900 }], 'ev')[0];
    assert.deepEqual([s.score, s.count, s.traffic], [100, 0, 0]);
  },
  'puan: uzak ağın trafiği yakındakinden az düşürür'() {
    const score = rssi => A.scoreChannels(Array(13).fill(0), [{ ssid:'x', ch:6, rssi, pps:200 }], '')[5].score;
    assert.ok(score(-85) > score(-55) + 10);
  },
  'öneri: en iyi kanal seçilir, küçük farkta değişmez'() {
    const s = (a, b, c) => { const r = Array.from({ length:13 }, (_, i) => ({ ch:i + 1, score:0 })); r[0].score = a; r[5].score = b; r[10].score = c; return r; };
    assert.equal(A.pickChannel(s(50, 90, 70), 0).ch, 6);
    assert.equal(A.pickChannel(s(50, 90, 94), 6).ch, 6);
    assert.equal(A.pickChannel(s(50, 90, 95), 6).ch, 11);
  },
  'üretici: bilinen OUI isme çevrilir, bilinmeyen hex kalır'() {
    assert.equal(A.vendorSummary([['240ac4', 2]], 0), '2 Espressif');
    assert.equal(A.vendorSummary([['abcdef', 1]], 0), '1 ab:cd:ef');
  },
  'üretici: aynı üreticinin farklı önekleri toplanır, çok olan önce'() {
    assert.equal(A.vendorSummary([['3c0630', 1], ['001cb3', 2], ['240ac4', 1]], 0), '3 Apple · 1 Espressif');
  },
  'üretici: rastgele MAC ayrı sayılır, boşsa boş metin'() {
    assert.equal(A.vendorSummary([['240ac4', 1]], 3), '1 Espressif · 3 rastgele MAC');
    assert.equal(A.vendorSummary([], 0), '');
    assert.equal(A.vendorSummary(undefined, 0), '');
  },
  'üretici: OUI tablosunda bozuk giriş yok'() {
    for (const [k, v] of Object.entries(A.OUI)) { assert.ok(/^[0-9a-f]{6}$/.test(k), 'oui ' + k); assert.ok(v.length > 0, 'bos ' + k); }
  },
  'CSV: formül ve tırnak içeren ağ adı zararsız'() {
    assert.equal(A.csvText('=1+1'), '"\'=1+1"');
    assert.equal(A.csvText(' @x'), '"\' @x"');
    assert.equal(A.csvText('a"b;c'), '"a""b;c"');
  },
  'CSV: sütun sayısı ve ondalık virgül'() {
    const spec = A.spectrumCsv([{ t:0, d:Uint8Array.from(flat(3)) }]).split('\r\n');
    assert.equal(spec[0].split(';').length, 127);
    assert.equal(spec[1].split(';').length, 127);
    const net = A.networkCsv([{ t:0, ssid:'ev', ch:1, rssi:-50, pps:12.5, beacons:9.8, clients:2 }]).split('\r\n');
    assert.ok(net[1].endsWith(';"ev";1;-50;12,5;9,8;2'));
  },
};

let failed = 0;
for (const [name, run] of Object.entries(tests)) {
  try { run(); console.log('ok    ' + name); } catch (e) { failed++; console.log('HATA  ' + name + '\n      ' + e.message); }
}
console.log((Object.keys(tests).length - failed) + '/' + Object.keys(tests).length + ' test geçti');
process.exitCode = failed ? 1 : 0;
