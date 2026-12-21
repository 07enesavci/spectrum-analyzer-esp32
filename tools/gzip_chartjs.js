// chartjs.h içindeki Chart.js'i sıkıştırıp chartjs_gz.h dosyasını üretir.
// Chart.js sürümü değişirse çalıştır: node tools/gzip_chartjs.js
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const root = path.join(__dirname, '..');
const source = fs.readFileSync(path.join(root, 'chartjs.h'), 'utf8');
const open = 'R"rawliteral(';
const js = source.slice(source.indexOf(open) + open.length, source.lastIndexOf(')rawliteral"')).trim() + '\n';
const gz = zlib.gzipSync(js, { level: 9 });
const lines = [];
for (let i = 0; i < gz.length; i += 24) lines.push([...gz.subarray(i, i + 24)].join(','));
fs.writeFileSync(path.join(root, 'chartjs_gz.h'),
  '#pragma once\n// tools/gzip_chartjs.js tarafından chartjs.h dosyasından üretildi; elle değiştirme.\n' +
  'const uint8_t CHART_JS_GZ[] PROGMEM = {\n' + lines.join(',\n') + '\n};\n');
console.log(js.length + ' -> ' + gz.length + ' bayt');
