#include <Wire.h>
#include <MPU6050.h>
#include <WiFi.h>
#include <WebServer.h>

// ============================================================
//   KneeTrack IMU — Sistem Monitoring Rehabilitasi Lutut
//   Kelompok 9 · Teknologi Kedokteran ITS · 2026
//   Node A (Paha)  : MPU-6050 I2C address 0x68 (AD0 -> GND)
//   Node B (Betis) : MPU-6050 I2C address 0x69 (AD0 -> 3.3V)
// ============================================================

// --- WIFI STATION (konek ke WiFi yang sudah ada) ---
const char* WIFI_SSID = "dafajaemin";
const char* WIFI_PASS = "dafa2431";
WebServer server(80);

// --- OBJEK SENSOR ---
MPU6050 sensorPaha(0x68);
MPU6050 sensorBetis(0x69);

// --- VARIABEL SUDUT ---
float sudutPaha  = 0.0;
float sudutBetis = 0.0;
float sudutLutut = 0.0;

// --- KLASIFIKASI (global, diakses web handler) ---
String statusROM = "POOR";
String deskripsi = "-";

// --- COMPLEMENTARY FILTER ---
const float ALPHA = 0.96;

// --- WAKTU ---
unsigned long waktuSebelumnya    = 0;
unsigned long waktuPrintTerakhir = 0;
const unsigned long JEDA_PRINT_MS = 3000;

// --- THRESHOLD ROM ---
const float THRESHOLD_POOR = 90.0;
const float THRESHOLD_FAIR = 120.0;
const float THRESHOLD_GOOD = 135.0;

// --- VARIABEL SENSOR ---
int16_t ax_p, ay_p, az_p, gx_p, gy_p, gz_p;
int16_t ax_b, ay_b, az_b, gx_b, gy_b, gz_b;

// ============================================================
// HTML DASHBOARD (flash memory)
// ============================================================
const char HTML_PAGE[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="id">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>KneeTrack IMU — Dashboard Preview</title>
<style>
  @import url('https://fonts.googleapis.com/css2?family=Plus+Jakarta+Sans:wght@400;600;700;800&family=JetBrains+Mono:wght@400;600&display=swap');

  :root {
    --bg: #0d1117;
    --card: #161b22;
    --border: #21262d;
    --text: #e6edf3;
    --text2: #8b949e;
    --green: #00c896;
    --blue: #3b9eff;
    --orange: #ff7b35;
    --red: #e74c3c;
    --yellow: #f39c12;
    --status-color: #00c896;
  }

  * { margin: 0; padding: 0; box-sizing: border-box; }

  body {
    background: var(--bg);
    color: var(--text);
    font-family: 'Plus Jakarta Sans', sans-serif;
    min-height: 100vh;
    padding: 20px 16px 40px;
    max-width: 480px;
    margin: 0 auto;
  }

  /* ── PREVIEW BANNER ── */
  .preview-banner {
    background: rgba(255,123,53,0.12);
    border: 1px solid rgba(255,123,53,0.3);
    border-radius: 8px;
    padding: 8px 14px;
    font-size: 11px;
    font-family: 'JetBrains Mono', monospace;
    color: #ff9060;
    text-align: center;
    margin-bottom: 16px;
  }

  /* ── HEADER ── */
  .header {
    text-align: center;
    margin-bottom: 24px;
    padding-bottom: 20px;
    border-bottom: 1px solid var(--border);
  }
  .header h1 {
    font-size: 24px;
    font-weight: 800;
    letter-spacing: -0.5px;
  }
  .header h1 span { color: var(--green); }
  .header p {
    font-size: 11px;
    color: var(--text2);
    margin-top: 5px;
    font-family: 'JetBrains Mono', monospace;
  }
  .live-dot {
    display: inline-block;
    width: 7px; height: 7px;
    border-radius: 50%;
    background: var(--green);
    margin-right: 5px;
    animation: blink 1.4s infinite;
  }
  @keyframes blink {
    0%,100%{opacity:1} 50%{opacity:0.2}
  }

  /* ── ROM MAIN DISPLAY ── */
  .rom-card {
    background: var(--card);
    border: 1px solid var(--border);
    border-radius: 16px;
    padding: 28px 20px 22px;
    text-align: center;
    margin-bottom: 14px;
    position: relative;
    overflow: hidden;
    transition: border-color 0.5s;
  }
  .rom-card::before {
    content: '';
    position: absolute;
    top: 0; left: 0; right: 0;
    height: 3px;
    background: var(--status-color);
    transition: background 0.5s;
  }
  .rom-tag {
    font-family: 'JetBrains Mono', monospace;
    font-size: 10px;
    letter-spacing: 2px;
    text-transform: uppercase;
    color: var(--text2);
    margin-bottom: 10px;
  }
  .rom-number {
    font-family: 'JetBrains Mono', monospace;
    font-size: 80px;
    font-weight: 800;
    line-height: 1;
    color: var(--status-color);
    transition: color 0.5s;
  }
  .rom-deg {
    font-size: 32px;
    font-weight: 400;
    color: var(--text2);
  }
  .rom-badge {
    display: inline-block;
    margin-top: 14px;
    padding: 8px 28px;
    border-radius: 100px;
    font-size: 15px;
    font-weight: 700;
    letter-spacing: 1.5px;
    border: 1.5px solid var(--status-color);
    color: var(--status-color);
    background: rgba(0,200,150,0.1);
    transition: all 0.5s;
  }
  .rom-desc {
    font-size: 12px;
    color: var(--text2);
    margin-top: 10px;
    line-height: 1.5;
    min-height: 36px;
  }

  /* ── GAUGE ── */
  .gauge-wrap { margin-top: 18px; }
  .gauge-track {
    height: 8px;
    border-radius: 8px;
    background: var(--border);
    overflow: hidden;
    position: relative;
  }
  /* Threshold zone markers */
  .gauge-track::before {
    content: '';
    position: absolute;
    left: 66.7%; /* 90/135 */
    top: 0; bottom: 0;
    width: 1px;
    background: rgba(255,255,255,0.15);
  }
  .gauge-fill {
    height: 100%;
    border-radius: 8px;
    background: var(--status-color);
    transition: width 0.8s cubic-bezier(.4,0,.2,1), background 0.5s;
    position: relative;
  }
  .gauge-labels {
    display: flex;
    justify-content: space-between;
    margin-top: 5px;
    font-family: 'JetBrains Mono', monospace;
    font-size: 9px;
    color: var(--text2);
  }

  /* ── NODE CARDS ── */
  .nodes {
    display: grid;
    grid-template-columns: 1fr 1fr;
    gap: 12px;
    margin-bottom: 14px;
  }
  .node-card {
    background: var(--card);
    border: 1px solid var(--border);
    border-radius: 12px;
    padding: 16px 14px;
  }
  .node-card.a { border-top: 2px solid var(--green); }
  .node-card.b { border-top: 2px solid var(--blue); }
  .node-tag {
    font-family: 'JetBrains Mono', monospace;
    font-size: 9.5px;
    letter-spacing: 1px;
    text-transform: uppercase;
    margin-bottom: 6px;
  }
  .node-card.a .node-tag { color: var(--green); }
  .node-card.b .node-tag { color: var(--blue); }
  .node-val {
    font-family: 'JetBrains Mono', monospace;
    font-size: 34px;
    font-weight: 800;
    line-height: 1;
    transition: color 0.4s;
  }
  .node-card.a .node-val { color: var(--green); }
  .node-card.b .node-val { color: var(--blue); }
  .node-sub {
    font-size: 10.5px;
    color: var(--text2);
    margin-top: 5px;
  }

  /* ── THRESHOLD TABLE ── */
  .thresh-card {
    background: var(--card);
    border: 1px solid var(--border);
    border-radius: 12px;
    padding: 16px;
    margin-bottom: 14px;
  }
  .card-tag {
    font-family: 'JetBrains Mono', monospace;
    font-size: 9.5px;
    letter-spacing: 1.5px;
    text-transform: uppercase;
    color: var(--text2);
    margin-bottom: 12px;
  }
  .thresh-row {
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 8px 10px;
    border-radius: 8px;
    margin-bottom: 4px;
    transition: background 0.3s;
    font-size: 12px;
  }
  .thresh-row:last-child { margin-bottom: 0; }
  .thresh-dot {
    width: 10px; height: 10px;
    border-radius: 50%;
    flex-shrink: 0;
  }
  .thresh-label { font-weight: 600; flex: 1; }
  .thresh-range {
    font-family: 'JetBrains Mono', monospace;
    font-size: 10px;
    color: var(--text2);
  }
  .thresh-row.active {
    background: rgba(255,255,255,0.06);
  }
  .thresh-row.active .thresh-label { color: white; }
  .thresh-tick {
    font-size: 11px;
    opacity: 0;
    transition: opacity 0.3s;
  }
  .thresh-row.active .thresh-tick { opacity: 1; }

  /* ── CHART ── */
  .chart-card {
    background: var(--card);
    border: 1px solid var(--border);
    border-radius: 12px;
    padding: 16px;
    margin-bottom: 14px;
  }
  canvas { display: block; width: 100% !important; }

  /* ── STATS ROW ── */
  .stats-row {
    display: grid;
    grid-template-columns: 1fr 1fr 1fr;
    gap: 10px;
    margin-bottom: 14px;
  }
  .stat-card {
    background: var(--card);
    border: 1px solid var(--border);
    border-radius: 10px;
    padding: 12px 10px;
    text-align: center;
  }
  .stat-val {
    font-family: 'JetBrains Mono', monospace;
    font-size: 20px;
    font-weight: 700;
    color: var(--text);
  }
  .stat-label {
    font-size: 9.5px;
    color: var(--text2);
    margin-top: 3px;
  }

  /* ── SLIDER DEMO ── */
  .demo-card {
    background: rgba(59,158,255,0.06);
    border: 1px solid rgba(59,158,255,0.2);
    border-radius: 12px;
    padding: 14px 16px;
    margin-bottom: 14px;
  }
  .demo-label {
    font-size: 11px;
    font-family: 'JetBrains Mono', monospace;
    color: var(--blue);
    margin-bottom: 10px;
    letter-spacing: 1px;
    text-transform: uppercase;
  }
  input[type=range] {
    width: 100%;
    accent-color: var(--blue);
  }
  .demo-note {
    font-size: 10px;
    color: var(--text2);
    margin-top: 6px;
    text-align: center;
  }

  /* ── FOOTER ── */
  .footer {
    text-align: center;
    font-family: 'JetBrains Mono', monospace;
    font-size: 9.5px;
    color: var(--text2);
    line-height: 1.9;
    padding-top: 4px;
  }
</style>
</head>
<body>

<!-- HEADER -->
<div class="header">
  <h1>Knee<span>Track</span> IMU</h1>
  <p><span class="live-dot"></span>Live Monitoring · Rehabilitasi Lutut</p>
</div>

<!-- ROM UTAMA -->
<div class="rom-card" id="romCard">
  <div class="rom-tag">// Sudut Fleksi Lutut (θ = θ_paha − θ_betis)</div>
  <div>
    <span class="rom-number" id="romVal">72</span>
    <span class="rom-deg">°</span>
  </div>
  <div class="rom-badge" id="romBadge">FAIR</div>
  <div class="rom-desc" id="romDesc">Terbatas — tingkatkan intensitas latihan</div>
  <div class="gauge-wrap">
    <div class="gauge-track">
      <div class="gauge-fill" id="gaugeFill" style="width:53%"></div>
    </div>
    <div class="gauge-labels">
      <span>0°</span>
      <span>45°</span>
      <span>90°</span>
      <span>120°</span>
      <span>135°</span>
    </div>
  </div>
</div>

<!-- NODE CARDS -->
<div class="nodes">
  <div class="node-card a">
    <div class="node-tag">Node A · Paha</div>
    <div class="node-val" id="valPaha">38<span style="font-size:16px;font-weight:400;color:var(--text2)">°</span></div>
    <div class="node-sub">Femur · I2C 0x68</div>
  </div>
  <div class="node-card b">
    <div class="node-tag">Node B · Betis</div>
    <div class="node-val" id="valBetis">110<span style="font-size:16px;font-weight:400;color:var(--text2)">°</span></div>
    <div class="node-sub">Tibia · I2C 0x69</div>
  </div>
</div>

<!-- STATS -->
<div class="stats-row">
  <div class="stat-card">
    <div class="stat-val" id="statMax">--</div>
    <div class="stat-label">Max ROM</div>
  </div>
  <div class="stat-card">
    <div class="stat-val" id="statMin">--</div>
    <div class="stat-label">Min ROM</div>
  </div>
  <div class="stat-card">
    <div class="stat-val" id="statAvg">--</div>
    <div class="stat-label">Rata-rata</div>
  </div>
</div>

<!-- CHART -->
<div class="chart-card">
  <div class="card-tag">// Riwayat 30 detik terakhir</div>
  <canvas id="chart" height="100"></canvas>
</div>

<!-- THRESHOLD -->
<div class="thresh-card">
  <div class="card-tag">// Klasifikasi ROM (Proposal Bab 2.3.4)</div>
  <div class="thresh-row" id="tr-poor">
    <div class="thresh-dot" style="background:#e74c3c"></div>
    <span class="thresh-label">Poor</span>
    <span class="thresh-range">&#60; 90°</span>
    <span class="thresh-tick">✓</span>
  </div>
  <div class="thresh-row" id="tr-fair">
    <div class="thresh-dot" style="background:#f39c12"></div>
    <span class="thresh-label">Fair</span>
    <span class="thresh-range">90° – 119°</span>
    <span class="thresh-tick">✓</span>
  </div>
  <div class="thresh-row" id="tr-good">
    <div class="thresh-dot" style="background:#2ecc71"></div>
    <span class="thresh-label">Good</span>
    <span class="thresh-range">120° – 134°</span>
    <span class="thresh-tick">✓</span>
  </div>
  <div class="thresh-row" id="tr-excellent">
    <div class="thresh-dot" style="background:#00c896"></div>
    <span class="thresh-label">Excellent</span>
    <span class="thresh-range">≥ 135°</span>
    <span class="thresh-tick">✓</span>
  </div>
</div>

<!-- DEMO SLIDER -->
<div class="demo-card">
  <div class="demo-label">// Coba geser — simulasi sudut lutut</div>
  <input type="range" min="0" max="145" value="72" id="slider" oninput="setAngle(this.value)">
  <div class="demo-note">Geser slider untuk lihat perubahan status & warna secara real-time</div>
</div>

<!-- FOOTER -->
<div class="footer">
  KneeTrack IMU · Kelompok 9 · Teknologi Kedokteran ITS · 2026<br>
  Threshold: Proposal Bab 2.3.4 · Lou et al. (2022) · Antunes et al. (2021)
</div>

<script>
// ── KONFIGURASI ──
const COLORS = {
  poor:      '#e74c3c',
  fair:      '#f39c12',
  good:      '#2ecc71',
  excellent: '#00c896'
};
const LABELS = {
  poor:      'POOR',
  fair:      'FAIR',
  good:      'GOOD',
  excellent: 'EXCELLENT'
};
const DESCS = {
  poor:      'Sangat terbatas — perlu evaluasi klinis segera',
  fair:      'Terbatas — tingkatkan intensitas latihan',
  good:      'Mendekati normal — lanjutkan program saat ini',
  excellent: 'Target rehabilitasi tercapai!'
};

// ── HISTORY ──
const MAX = 30;
let hist = [];

// ── KLASIFIKASI ──
function classify(a) {
  if (a < 90)  return 'poor';
  if (a < 120) return 'fair';
  if (a < 135) return 'good';
  return 'excellent';
}

// ── UPDATE UI ──
function updateUI(angle, paha, betis) {
  const s = classify(angle);
  const c = COLORS[s];

  document.getElementById('romVal').textContent   = Math.round(angle);
  document.getElementById('romBadge').textContent = LABELS[s];
  document.getElementById('romDesc').textContent  = DESCS[s];

  document.getElementById('valPaha').innerHTML  = paha.toFixed(1)  + '<span style="font-size:16px;font-weight:400;color:var(--text2)">°</span>';
  document.getElementById('valBetis').innerHTML = betis.toFixed(1) + '<span style="font-size:16px;font-weight:400;color:var(--text2)">°</span>';

  document.getElementById('romVal').style.color          = c;
  document.getElementById('romBadge').style.color        = c;
  document.getElementById('romBadge').style.borderColor  = c;
  document.getElementById('romBadge').style.background   = c + '18';
  document.getElementById('romCard').style.setProperty('--status-color', c);

  const fill = document.getElementById('gaugeFill');
  fill.style.width      = Math.min((angle / 135) * 100, 100) + '%';
  fill.style.background = c;

  ['poor','fair','good','excellent'].forEach(k => {
    document.getElementById('tr-' + k).classList.toggle('active', k === s);
  });

  hist.push(angle);
  if (hist.length > MAX) hist.shift();

  if (hist.length > 0) {
    document.getElementById('statMax').textContent = Math.round(Math.max(...hist)) + '°';
    document.getElementById('statMin').textContent = Math.round(Math.min(...hist)) + '°';
    document.getElementById('statAvg').textContent = Math.round(hist.reduce((a,b)=>a+b,0)/hist.length) + '°';
  }

  drawChart(c);
}

// ── CANVAS CHART ──
function drawChart(activeColor) {
  const canvas = document.getElementById('chart');
  const W = canvas.offsetWidth || 400;
  const H = 100;
  canvas.width  = W;
  canvas.height = H;
  const ctx = canvas.getContext('2d');
  ctx.clearRect(0, 0, W, H);

  [[90,'rgba(244,166,18,0.25)'],[120,'rgba(46,204,113,0.25)'],[135,'rgba(0,200,150,0.25)']].forEach(([val, col]) => {
    const y = H - (val / 145) * H;
    ctx.strokeStyle = col;
    ctx.lineWidth   = 1;
    ctx.setLineDash([3,3]);
    ctx.beginPath();
    ctx.moveTo(0, y); ctx.lineTo(W, y);
    ctx.stroke();
    ctx.setLineDash([]);
  });

  if (hist.length < 2) return;

  ctx.beginPath();
  hist.forEach((v, i) => {
    const x = (i / (MAX - 1)) * W;
    const y = H - (Math.min(v, 145) / 145) * H;
    i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y);
  });
  const lastX = ((hist.length-1)/(MAX-1)) * W;
  ctx.lineTo(lastX, H); ctx.lineTo(0, H); ctx.closePath();
  const grad = ctx.createLinearGradient(0, 0, 0, H);
  grad.addColorStop(0, activeColor + '40');
  grad.addColorStop(1, activeColor + '00');
  ctx.fillStyle = grad;
  ctx.fill();

  ctx.beginPath();
  ctx.strokeStyle = activeColor;
  ctx.lineWidth   = 2.5;
  ctx.lineJoin    = 'round';
  hist.forEach((v, i) => {
    const x = (i / (MAX - 1)) * W;
    const y = H - (Math.min(v, 145) / 145) * H;
    i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y);
  });
  ctx.stroke();

  const last = hist[hist.length - 1];
  const ex = ((hist.length-1)/(MAX-1)) * W;
  const ey = H - (Math.min(last, 145)/145) * H;
  ctx.beginPath(); ctx.arc(ex, ey, 5, 0, Math.PI*2);
  ctx.fillStyle = activeColor; ctx.fill();
  ctx.beginPath(); ctx.arc(ex, ey, 2.5, 0, Math.PI*2);
  ctx.fillStyle = 'white'; ctx.fill();
}

// ── FETCH DATA DARI ESP32 ──
function fetchData() {
  fetch('/data')
    .then(r => r.json())
    .then(d => {
      updateUI(parseFloat(d.lutut), parseFloat(d.paha), parseFloat(d.betis));
    })
    .catch(() => {
      // Jika gagal, tidak crash — coba lagi di interval berikutnya
    });
}

// Init & polling 500ms
updateUI(0, 0, 0);
setInterval(fetchData, 500);
fetchData();
</script>
</body>
</html>
)rawhtml";

// ============================================================
// WEB HANDLERS
// ============================================================
void handleRoot() {
  server.send(200, "text/html", HTML_PAGE);
}

void handleData() {
  String json = "{";
  json += "\"paha\":" + String(sudutPaha, 1) + ",";
  json += "\"betis\":" + String(sudutBetis, 1) + ",";
  json += "\"lutut\":" + String(sudutLutut, 1) + ",";
  json += "\"status\":\"" + statusROM + "\",";
  json += "\"deskripsi\":\"" + deskripsi + "\"";
  json += "}";
  server.send(200, "application/json", json);
}

// ============================================================
void setup() {
  Serial.begin(115200);
  Wire.begin();

  // --- SENSOR ---
  sensorPaha.initialize();
  Serial.println(sensorPaha.testConnection()
    ? "[OK] Node A (Paha)  — 0x68 terhubung"
    : "[ERROR] Node A tidak ditemukan!");

  sensorBetis.initialize();
  Serial.println(sensorBetis.testConnection()
    ? "[OK] Node B (Betis) — 0x69 terhubung"
    : "[ERROR] Node B tidak ditemukan!");

  // --- WIFI STATION ---
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Konek ke WiFi ");
  Serial.print(WIFI_SSID);
  Serial.print(" ");
  int coba = 0;
  while (WiFi.status() != WL_CONNECTED && coba < 20) {
    delay(500);
    Serial.print(".");
    coba++;
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    IPAddress ip = WiFi.localIP();
    Serial.println("--------------------------------------------");
    Serial.println("[OK] WiFi terhubung!");
    Serial.print  ("Buka browser  : http://"); Serial.println(ip);
    Serial.println("(HP harus konek ke WiFi dafajaemin juga)");
    Serial.println("--------------------------------------------");
  } else {
    Serial.println("[ERROR] Gagal konek WiFi! Cek SSID/password.");
  }

  // --- WEB SERVER ---
  server.on("/",     handleRoot);
  server.on("/data", handleData);
  server.begin();

  // --- KALIBRASI AWAL ---
  Serial.println("Posisi awal: berdiri tegak lurus 5 detik...");
  delay(5000);

  waktuSebelumnya = micros();
}

// ============================================================
void loop() {
  server.handleClient();

  // --- DELTA WAKTU ---
  unsigned long waktuSekarang = micros();
  float dt = (waktuSekarang - waktuSebelumnya) / 1000000.0;
  waktuSebelumnya = waktuSekarang;

  // --- BACA SENSOR ---
  sensorPaha.getMotion6(&ax_p, &ay_p, &az_p, &gx_p, &gy_p, &gz_p);
  sensorBetis.getMotion6(&ax_b, &ay_b, &az_b, &gx_b, &gy_b, &gz_b);

  // --- COMPLEMENTARY FILTER (orientasi BERDIRI) ---
  float accel_paha  = atan2(az_p, ay_p) * 180.0 / PI;
  float accel_betis = atan2(az_b, ay_b) * 180.0 / PI;
  float gyro_paha   = gx_p / 131.0;
  float gyro_betis  = gx_b / 131.0;

  sudutPaha  = ALPHA * (sudutPaha  + gyro_paha  * dt) + (1 - ALPHA) * accel_paha;
  sudutBetis = ALPHA * (sudutBetis + gyro_betis * dt) + (1 - ALPHA) * accel_betis;

  // --- SUDUT LUTUT ---
  sudutLutut = abs(sudutPaha - sudutBetis);

  // --- KLASIFIKASI ROM ---
  if (sudutLutut < THRESHOLD_POOR) {
    statusROM = "POOR";
    deskripsi = "Sangat terbatas - perlu evaluasi klinis";
  } else if (sudutLutut < THRESHOLD_FAIR) {
    statusROM = "FAIR";
    deskripsi = "Terbatas - tingkatkan intensitas latihan";
  } else if (sudutLutut < THRESHOLD_GOOD) {
    statusROM = "GOOD";
    deskripsi = "Mendekati normal - lanjutkan program";
  } else {
    statusROM = "EXCELLENT";
    deskripsi = "Target rehabilitasi tercapai!";
  }

  // --- SERIAL MONITOR (setiap 3 detik) ---
  unsigned long sekarangMs = millis();
  if (sekarangMs - waktuPrintTerakhir >= JEDA_PRINT_MS) {
    waktuPrintTerakhir = sekarangMs;
    Serial.println("============================================");
    Serial.print  ("Sudut Paha  (Node A): "); Serial.print(sudutPaha,  1); Serial.println(" deg");
    Serial.print  ("Sudut Betis (Node B): "); Serial.print(sudutBetis, 1); Serial.println(" deg");
    Serial.println("--------------------------------------------");
    Serial.print  ("SUDUT LUTUT         : "); Serial.print(sudutLutut, 1); Serial.println(" deg");
    Serial.print  ("STATUS ROM          : "); Serial.println(statusROM);
    Serial.println("--------------------------------------------");
    if (WiFi.status() == WL_CONNECTED) {
      Serial.print("Dashboard : http://"); Serial.println(WiFi.localIP());
    } else {
      Serial.println("WiFi      : Tidak terhubung!");
    }
    Serial.println("============================================");
    Serial.println();
  }

  delay(10);
} 
