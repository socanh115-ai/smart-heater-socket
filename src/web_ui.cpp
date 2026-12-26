#include "web_ui.h"
#include "config.h"
#include <ArduinoJson.h>
#include <WiFi.h>
#include <Update.h>
#include <time.h>

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Ổ Cắm Máy Sưởi 2000W</title>
  <style>
    :root {
      --bg: #0f172a; --card: #1e293b; --text: #f8fafc; --muted: #94a3b8;
      --accent: #f97316; --on: #22c55e; --off: #64748b; --danger: #ef4444; --blue: #3b82f6;
    }
    * { box-sizing: border-box; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
    body { margin: 0; padding: 14px; background: var(--bg); color: var(--text); max-width: 520px; margin-inline: auto; }
    h1 { font-size: 1.2rem; margin: 0 0 12px; display: flex; align-items: center; justify-content: space-between; }
    .badge { font-size: 0.75rem; padding: 4px 10px; border-radius: 999px; font-weight: 600; }
    .badge-on { background: rgba(34,197,94,0.2); color: #4ade80; border: 1px solid #22c55e; }
    .badge-off { background: rgba(100,116,139,0.2); color: #cbd5e1; border: 1px solid #64748b; }
    .card { background: var(--card); border-radius: 16px; padding: 14px; margin-bottom: 12px; box-shadow: 0 4px 12px rgba(0,0,0,0.25); }
    .card-title { font-weight: 600; font-size: 0.95rem; margin-bottom: 8px; display: flex; justify-content: space-between; align-items: center; }
    .metrics { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; text-align: center; }
    .metric-val { font-size: 1.9rem; font-weight: 700; color: var(--accent); }
    .metric-lbl { font-size: 0.78rem; color: var(--muted); margin-top: 2px; }
    .sub-info { font-size: 0.78rem; color: var(--muted); margin-top: 10px; display: flex; justify-content: space-between; border-top: 1px solid #334155; padding-top: 8px; }
    .btn-group { display: grid; grid-template-columns: repeat(3, 1fr); gap: 8px; }
    .btn-row4 { display: grid; grid-template-columns: repeat(4, 1fr); gap: 6px; margin-bottom: 8px; }
    button { border: none; border-radius: 10px; padding: 11px 6px; font-size: 0.88rem; font-weight: 600; cursor: pointer; color: white; background: #334155; transition: 0.15s; }
    button:active { transform: scale(0.97); }
    button.active-auto { background: var(--blue); }
    button.active-on { background: var(--on); color: #052e16; }
    button.active-off { background: var(--danger); }
    button.primary { background: var(--accent); width: 100%; margin-top: 10px; padding: 11px; }
    button.secondary { background: #3b82f6; width: 100%; margin-top: 10px; padding: 11px; }
    button.danger-outline { background: transparent; border: 1px solid var(--danger); color: #fca5a5; width: 100%; padding: 9px; }
    .row { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; margin-top: 6px; }
    label { font-size: 0.78rem; color: var(--muted); display: block; margin-bottom: 4px; }
    input, select { width: 100%; padding: 9px; border-radius: 10px; border: 1px solid #475569; background: #0f172a; color: white; font-size: 0.95rem; }
    .reason { font-size: 0.82rem; color: #e2e8f0; margin-top: 8px; padding: 8px 10px; background: #0f172a; border-radius: 8px; }
    .warn { color: #fca5a5; }
    .tabs { display: grid; grid-template-columns: 1fr 1fr; gap: 6px; margin-bottom: 8px; }
    .tab-btn { padding: 8px; font-size: 0.82rem; background: #0f172a; color: var(--muted); border: 1px solid #334155; }
    .tab-btn.active { background: #1d4ed8; color: white; border-color: #3b82f6; }
    canvas { width: 100%; height: 190px; background: #0b1220; border-radius: 10px; display: block; }
    .legend { display: flex; gap: 14px; font-size: 0.75rem; color: var(--muted); margin-top: 6px; justify-content: center; }
    .dot { display: inline-block; width: 10px; height: 10px; border-radius: 2px; margin-right: 4px; }
  </style>
</head>
<body>
  <h1>
    <span>🔥 Máy Sưởi 2000W</span>
    <span id="relayBadge" class="badge badge-off">ĐANG TẮT</span>
  </h1>

  <div class="card">
    <div class="metrics">
      <div>
        <div class="metric-val" id="tempVal">--.-°C</div>
        <div class="metric-lbl">Nhiệt độ phòng</div>
      </div>
      <div>
        <div class="metric-val" style="color:#38bdf8" id="humVal">--%</div>
        <div class="metric-lbl">Độ ẩm</div>
      </div>
    </div>
    <div class="sub-info">
      <span id="battVal">Pin: --%</span>
      <span id="ageVal">Cập nhật: --s trước</span>
    </div>
    <div class="sub-info" style="border-top:none; padding-top:4px; margin-top:2px;">
      <span id="runtimeVal">24h bật: 0p</span>
      <span id="kwhVal">Ước tính: 0.00 kWh</span>
    </div>
    <div class="reason" id="reasonVal">Đang tải trạng thái...</div>
  </div>

  <div class="card">
    <div class="card-title">Chế độ điều khiển</div>
    <div class="btn-group">
      <button id="btnAuto" onclick="setMode('AUTO')">Tự động</button>
      <button id="btnOn" onclick="setMode('MANUAL_ON')">Bật tay</button>
      <button id="btnOff" onclick="setMode('MANUAL_OFF')">Tắt tay</button>
    </div>
  </div>

  <div class="card">
    <div class="card-title">
      <span>Biểu đồ 24 giờ (lưu tự động)</span>
      <span style="font-size:0.75rem; color:var(--muted)" id="ptsCount">0 điểm</span>
    </div>
    <canvas id="chartCanvas" width="480" height="190"></canvas>
    <div class="legend">
      <span><i class="dot" style="background:#f97316"></i>Nhiệt độ (°C)</span>
      <span><i class="dot" style="background:#38bdf8"></i>Độ ẩm (%)</span>
      <span><i class="dot" style="background:rgba(249,115,22,0.28); border:1px solid #f97316"></i>Sưởi BẬT</span>
    </div>
  </div>

  <div class="card">
    <div class="card-title">Cài đặt chế độ Tự động</div>
    <div class="tabs">
      <button id="tabTarget" class="tab-btn active" onclick="switchSubMode(0)">Giữ nhiệt ổn định</button>
      <button id="tabRange" class="tab-btn" onclick="switchSubMode(1)">Khoảng Bật / Tắt</button>
    </div>
    <div id="panelTarget">
      <div class="row">
        <div>
          <label>Nhiệt độ mục tiêu (°C)</label>
          <input type="number" step="0.5" id="targetTemp" min="5" max="40">
        </div>
        <div>
          <label>Độ trễ ổn định (±°C)</label>
          <select id="hysteresis">
            <option value="0.5">±0.5 °C (Nhạy)</option>
            <option value="1.0">±1.0 °C (Êm relay)</option>
            <option value="1.5">±1.5 °C</option>
          </select>
        </div>
      </div>
    </div>
    <div id="panelRange" style="display:none">
      <div class="row">
        <div>
          <label>Bật khi dưới (°C)</label>
          <input type="number" step="0.5" id="tempOn" min="5" max="39">
        </div>
        <div>
          <label>Tắt khi đạt (°C)</label>
          <input type="number" step="0.5" id="tempOff" min="6" max="40">
        </div>
      </div>
    </div>
    <button class="primary" onclick="saveAutoSettings()">Lưu cài đặt nhiệt độ</button>
  </div>

  <div class="card">
    <div class="card-title">
      <span>Hẹn giờ tự động tắt</span>
      <span id="timerStatus" style="font-size:0.8rem; color:#4ade80;"></span>
    </div>
    <div class="btn-row4">
      <button onclick="setTimer(30)">30 phút</button>
      <button onclick="setTimer(60)">1 giờ</button>
      <button onclick="setTimer(120)">2 giờ</button>
      <button onclick="setTimer(240)">4 giờ</button>
    </div>
    <div class="row">
      <input type="number" id="customTimer" placeholder="Số phút tùy chỉnh..." min="1" max="1440">
      <button onclick="setTimer(parseInt(document.getElementById('customTimer').value || 0))">Đặt hẹn giờ</button>
    </div>
    <button id="btnCancelTimer" class="danger-outline" style="margin-top:8px; display:none;" onclick="setTimer(0)">Hủy hẹn giờ tắt</button>
  </div>

  <div class="card">
    <div class="card-title">Cảm biến Xiaomi BLE & Hệ thống</div>
    <select id="sensorSelect"></select>
    <button class="secondary" onclick="selectSensor()">Chọn cảm biến này</button>
    <div class="row" style="margin-top:10px;">
      <button onclick="location.href='/update'">Cập nhật OTA (.bin)</button>
      <button class="danger-outline" onclick="resetWifi()">Đổi WiFi (Reset)</button>
    </div>
  </div>

<script>
let firstLoad = true;
let currentSubMode = 0;

function switchSubMode(m) {
  currentSubMode = m;
  document.getElementById('tabTarget').className = 'tab-btn' + (m === 0 ? ' active' : '');
  document.getElementById('tabRange').className = 'tab-btn' + (m === 1 ? ' active' : '');
  document.getElementById('panelTarget').style.display = m === 0 ? 'block' : 'none';
  document.getElementById('panelRange').style.display = m === 1 ? 'block' : 'none';
}

function fmtSec(sec) {
  const h = Math.floor(sec / 3600);
  const m = Math.floor((sec % 3600) / 60);
  const s = sec % 60;
  return (h > 0 ? h + 'g ' : '') + m + 'p' + (h === 0 ? ' ' + s + 's' : '');
}

async function fetchStatus() {
  try {
    const res = await fetch('/api/status');
    const d = await res.json();

    const badge = document.getElementById('relayBadge');
    badge.textContent = d.relayOn ? 'ĐANG BẬT' : 'ĐANG TẮT';
    badge.className = 'badge ' + (d.relayOn ? 'badge-on' : 'badge-off');

    document.getElementById('tempVal').textContent = d.sensorValid ? d.temp.toFixed(1) + '°C' : '--.-°C';
    document.getElementById('humVal').textContent = d.sensorValid ? d.hum.toFixed(0) + '%' : '--%';
    document.getElementById('battVal').textContent = 'Pin: ' + (d.battery >= 0 ? d.battery + '%' : '--%');
    document.getElementById('ageVal').textContent = d.sensorValid ? ('Cập nhật: ' + d.ageSec + 's trước') : 'Chưa có tín hiệu';
    document.getElementById('runtimeVal').textContent = '24h bật: ' + fmtSec(d.onSec24h || 0);
    document.getElementById('kwhVal').textContent = 'Ước tính: ' + (d.kwh24h || 0).toFixed(2) + ' kWh';

    const reasonEl = document.getElementById('reasonVal');
    reasonEl.textContent = 'Trạng thái: ' + d.reason + (d.cooldownSec > 0 ? ` (chờ ${d.cooldownSec}s)` : '');
    reasonEl.className = 'reason' + (d.sensorTimeout ? ' warn' : '');

    document.getElementById('btnAuto').className = d.mode === 'AUTO' ? 'active-auto' : '';
    document.getElementById('btnOn').className = d.mode === 'MANUAL_ON' ? 'active-on' : '';
    document.getElementById('btnOff').className = d.mode === 'MANUAL_OFF' ? 'active-off' : '';

    const timerEl = document.getElementById('timerStatus');
    const cancelBtn = document.getElementById('btnCancelTimer');
    if (d.timerSec > 0) {
      timerEl.textContent = 'Tắt sau: ' + fmtSec(d.timerSec);
      cancelBtn.style.display = 'block';
    } else {
      timerEl.textContent = '';
      cancelBtn.style.display = 'none';
    }

    if (firstLoad) {
      switchSubMode(d.autoSubMode || 0);
      document.getElementById('targetTemp').value = d.targetTemp;
      document.getElementById('hysteresis').value = d.hysteresis.toFixed(1);
      document.getElementById('tempOn').value = d.tempOn;
      document.getElementById('tempOff').value = d.tempOff;
      firstLoad = false;
    }

    const sel = document.getElementById('sensorSelect');
    const currentVal = sel.value || d.targetMac;
    sel.innerHTML = '';
    if (d.sensors.length === 0) {
      const opt = document.createElement('option');
      opt.value = d.targetMac || '';
      opt.textContent = d.targetMac ? `${d.targetMac} (Đã lưu)` : 'Đang quét cảm biến Xiaomi...';
      sel.appendChild(opt);
    } else {
      d.sensors.forEach(s => {
        const opt = document.createElement('option');
        opt.value = s.mac;
        opt.textContent = `${s.mac} | ${s.temp.toFixed(1)}°C | Pin ${s.battery}%`;
        if (s.mac === currentVal) opt.selected = true;
        sel.appendChild(opt);
      });
    }
  } catch (e) { console.error(e); }
}

async function fetchHistory() {
  try {
    const res = await fetch('/api/history');
    const pts = await res.json();
    document.getElementById('ptsCount').textContent = pts.length + ' điểm';
    drawChart(pts);
  } catch (e) { console.error(e); }
}

function drawChart(pts) {
  const c = document.getElementById('chartCanvas');
  const ctx = c.getContext('2d');
  const W = c.width, H = c.height;
  ctx.clearRect(0, 0, W, H);

  const padL = 34, padR = 32, padT = 14, padB = 24;
  const gW = W - padL - padR, gH = H - padT - padB;

  if (!pts || pts.length < 2) {
    ctx.fillStyle = '#94a3b8';
    ctx.font = '13px sans-serif';
    ctx.textAlign = 'center';
    ctx.fillText('Đang thu thập dữ liệu biểu đồ (5 phút/điểm)...', W / 2, H / 2);
    return;
  }

  let tMin = 100, tMax = -100;
  pts.forEach(p => {
    if (p.t !== null) {
      if (p.t < tMin) tMin = p.t;
      if (p.t > tMax) tMax = p.t;
    }
  });
  if (tMin > tMax) { tMin = 15; tMax = 30; }
  tMin = Math.floor(tMin - 2);
  tMax = Math.ceil(tMax + 2);
  if (tMax - tMin < 5) tMax = tMin + 5;

  // Lưới ngang
  ctx.strokeStyle = '#1e293b';
  ctx.lineWidth = 1;
  ctx.font = '10px sans-serif';
  for (let i = 0; i <= 4; i++) {
    const y = padT + (gH * i) / 4;
    ctx.beginPath(); ctx.moveTo(padL, y); ctx.lineTo(W - padR, y); ctx.stroke();
    const tLbl = (tMax - ((tMax - tMin) * i) / 4).toFixed(0) + '°';
    const hLbl = (100 - 25 * i) + '%';
    ctx.fillStyle = '#f97316'; ctx.textAlign = 'right'; ctx.fillText(tLbl, padL - 4, y + 3);
    ctx.fillStyle = '#38bdf8'; ctx.textAlign = 'left'; ctx.fillText(hLbl, W - padR + 4, y + 3);
  }

  const n = pts.length;
  const xAt = i => padL + (i / (n - 1)) * gW;

  // Vẽ vùng máy sưởi BẬT
  ctx.fillStyle = 'rgba(249, 115, 22, 0.22)';
  const barW = Math.max(2, gW / (n - 1));
  pts.forEach((p, i) => {
    if (p.r === 1) {
      ctx.fillRect(xAt(i) - barW / 2, padT, barW, gH);
    }
  });

  // Vẽ đường Độ ẩm (0 - 100%)
  ctx.strokeStyle = '#38bdf8';
  ctx.lineWidth = 1.6;
  ctx.beginPath();
  let startedH = false;
  pts.forEach((p, i) => {
    if (p.t === null) return;
    const x = xAt(i), y = padT + gH - (p.h / 100) * gH;
    if (!startedH) { ctx.moveTo(x, y); startedH = true; } else ctx.lineTo(x, y);
  });
  ctx.stroke();

  // Vẽ đường Nhiệt độ
  ctx.strokeStyle = '#f97316';
  ctx.lineWidth = 2.2;
  ctx.beginPath();
  let startedT = false;
  pts.forEach((p, i) => {
    if (p.t === null) return;
    const x = xAt(i), y = padT + gH - ((p.t - tMin) / (tMax - tMin)) * gH;
    if (!startedT) { ctx.moveTo(x, y); startedT = true; } else ctx.lineTo(x, y);
  });
  ctx.stroke();

  // Mốc thời gian trục X
  ctx.fillStyle = '#94a3b8';
  ctx.textAlign = 'center';
  const marks = [0, Math.floor((n - 1) / 2), n - 1];
  marks.forEach(idx => {
    ctx.fillText(pts[idx].lbl, xAt(idx), H - 6);
  });
}

async function setMode(mode) {
  await fetch('/api/control?mode=' + mode, { method: 'POST' });
  fetchStatus();
}

async function saveAutoSettings() {
  let url = `/api/auto-settings?sub=${currentSubMode}`;
  if (currentSubMode === 0) {
    const t = parseFloat(document.getElementById('targetTemp').value);
    const h = parseFloat(document.getElementById('hysteresis').value);
    url += `&target=${t}&hyst=${h}`;
  } else {
    const on = parseFloat(document.getElementById('tempOn').value);
    const off = parseFloat(document.getElementById('tempOff').value);
    if (off - on < 0.5) {
      alert('Nhiệt độ Tắt phải lớn hơn nhiệt độ Bật ít nhất 0.5°C!');
      return;
    }
    url += `&on=${on}&off=${off}`;
  }
  const res = await fetch(url, { method: 'POST' });
  alert(res.ok ? 'Đã lưu cài đặt nhiệt độ!' : 'Giá trị không hợp lệ!');
  fetchStatus();
}

async function setTimer(mins) {
  if (isNaN(mins) || mins < 0) return;
  await fetch('/api/timer?min=' + mins, { method: 'POST' });
  fetchStatus();
}

async function selectSensor() {
  const mac = document.getElementById('sensorSelect').value;
  if (!mac) return;
  await fetch('/api/sensor?mac=' + encodeURIComponent(mac), { method: 'POST' });
  alert('Đã lưu cảm biến: ' + mac);
  fetchStatus();
}

async function resetWifi() {
  if (!confirm('Xóa WiFi đã lưu và khởi động lại để cấu hình WiFi mới?')) return;
  await fetch('/api/reset-wifi', { method: 'POST' });
  alert('Đang khởi động lại... Hãy kết nối WiFi SmartHeater-Setup');
}

fetchStatus();
fetchHistory();
setInterval(fetchStatus, 2000);
setInterval(fetchHistory, 30000);
</script>
</body>
</html>
)rawliteral";

static const char OTA_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Cập nhật Firmware OTA</title>
  <style>
    body { font-family: sans-serif; background: #0f172a; color: #f8fafc; max-width: 440px; margin: 40px auto; padding: 16px; }
    .card { background: #1e293b; padding: 20px; border-radius: 16px; }
    input, button { width: 100%; margin-top: 12px; padding: 12px; border-radius: 10px; border: none; font-size: 1rem; }
    button { background: #f97316; color: white; font-weight: 600; cursor: pointer; }
    a { color: #38bdf8; display: inline-block; margin-top: 14px; text-decoration: none; }
  </style>
</head>
<body>
  <div class="card">
    <h2>Cập nhật Firmware (.bin)</h2>
    <p style="color:#94a3b8;font-size:0.9rem;">Chọn file firmware.bin để nạp qua WiFi mà không cần tháo hộp ổ cắm.</p>
    <form method="POST" action="/update" enctype="multipart/form-data">
      <input type="file" name="update" accept=".bin" required>
      <button type="submit">Tải lên & Cập nhật</button>
    </form>
    <a href="/">← Quay lại bảng điều khiển</a>
  </div>
</body>
</html>
)rawliteral";

void HeaterWebServer::begin(BleSensorManager* sensorMgr, ThermostatController* thermostat, HistoryLogger* history) {
    _sensorMgr = sensorMgr;
    _thermostat = thermostat;
    _history = history;

    _server.on("/", HTTP_GET, [this]() { handleRoot(); });
    _server.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
    _server.on("/api/history", HTTP_GET, [this]() { handleHistory(); });
    _server.on("/api/control", HTTP_POST, [this]() { handleControl(); });
    _server.on("/api/auto-settings", HTTP_POST, [this]() { handleAutoSettings(); });
    _server.on("/api/timer", HTTP_POST, [this]() { handleTimer(); });
    _server.on("/api/sensor", HTTP_POST, [this]() { handleSelectSensor(); });
    _server.on("/api/reset-wifi", HTTP_POST, [this]() { handleResetWifi(); });

    _server.on("/update", HTTP_GET, [this]() { handleOtaPage(); });
    _server.on("/update", HTTP_POST,
        [this]() { handleOtaUploadDone(); },
        [this]() { handleOtaUploadChunk(); }
    );

    _server.begin();
}

void HeaterWebServer::loop() {
    _server.handleClient();
}

void HeaterWebServer::handleRoot() {
    _server.send_P(200, "text/html", INDEX_HTML);
}

void HeaterWebServer::handleStatus() {
    JsonDocument doc;
    bool valid = _sensorMgr->hasValidReading(SENSOR_TIMEOUT_MS);

    doc["relayOn"] = _thermostat->isRelayOn();
    doc["mode"] = _thermostat->getModeString();
    doc["autoSubMode"] = static_cast<uint8_t>(_thermostat->getAutoSubMode());
    doc["reason"] = _thermostat->getStatusReason();
    doc["sensorTimeout"] = _thermostat->isSensorTimeout();
    doc["cooldownSec"] = _thermostat->getRemainingCooldownSec();
    doc["timerSec"] = _thermostat->getRemainingTimerSec();

    doc["targetTemp"] = _thermostat->getTargetTemp();
    doc["hysteresis"] = _thermostat->getHysteresis();
    doc["tempOn"] = _thermostat->getTempOn();
    doc["tempOff"] = _thermostat->getTempOff();
    doc["targetMac"] = _thermostat->getSensorMac();

    doc["onSec24h"] = _history ? _history->getTotalOnSeconds24h() : 0;
    doc["kwh24h"] = _history ? _history->getEstimatedKwh24h() : 0.0f;

    doc["sensorValid"] = valid;
    doc["temp"] = valid ? _sensorMgr->getTemperature() : 0.0f;
    doc["hum"] = valid ? _sensorMgr->getHumidity() : 0.0f;
    doc["battery"] = valid ? _sensorMgr->getBattery() : -1;
    doc["ageSec"] = valid ? (_sensorMgr->getAgeMs() / 1000) : 0;

    JsonArray arr = doc["sensors"].to<JsonArray>();
    for (const auto& s : _sensorMgr->getDiscoveredSensors()) {
        JsonObject o = arr.add<JsonObject>();
        o["mac"] = s.mac;
        o["temp"] = s.temperature;
        o["hum"] = s.humidity;
        o["battery"] = s.battery;
        o["rssi"] = s.rssi;
    }

    String out;
    serializeJson(doc, out);
    _server.send(200, "application/json", out);
}

void HeaterWebServer::handleHistory() {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();

    if (_history) {
        auto points = _history->getPoints();
        char buf[16];
        for (const auto& p : points) {
            JsonObject o = arr.add<JsonObject>();
            if (p.hasNtp) {
                time_t t = static_cast<time_t>(p.timestamp);
                struct tm tmInfo;
                localtime_r(&t, &tmInfo);
                snprintf(buf, sizeof(buf), "%02d:%02d", tmInfo.tm_hour, tmInfo.tm_min);
            } else {
                uint32_t mins = p.timestamp / 60;
                snprintf(buf, sizeof(buf), "%02lu:%02lu", mins / 60, mins % 60);
            }
            o["lbl"] = buf;
            if (p.tempX10 > -900) {
                o["t"] = p.tempX10 / 10.0f;
            } else {
                o["t"] = nullptr;
            }
            o["h"] = p.hum;
            o["r"] = p.relayOn;
        }
    }

    String out;
    serializeJson(doc, out);
    _server.send(200, "application/json", out);
}

void HeaterWebServer::handleControl() {
    if (!_server.hasArg("mode")) {
        _server.send(400, "text/plain", "Missing mode");
        return;
    }
    String m = _server.arg("mode");
    if (m == "AUTO") _thermostat->setMode(MODE_AUTO, false);
    else if (m == "MANUAL_ON") _thermostat->setMode(MODE_MANUAL_ON, false);
    else if (m == "MANUAL_OFF") _thermostat->setMode(MODE_MANUAL_OFF, false);
    else {
        _server.send(400, "text/plain", "Invalid mode");
        return;
    }
    _server.send(200, "text/plain", "OK");
}

void HeaterWebServer::handleAutoSettings() {
    if (!_server.hasArg("sub")) {
        _server.send(400, "text/plain", "Missing sub");
        return;
    }
    int sub = _server.arg("sub").toInt();
    if (sub == 0) {
        float target = _server.arg("target").toFloat();
        float hyst = _server.arg("hyst").toFloat();
        if (_thermostat->setTargetSettings(target, hyst)) {
            _thermostat->setAutoSubMode(AUTO_TARGET);
            _server.send(200, "text/plain", "OK");
            return;
        }
    } else if (sub == 1) {
        float on = _server.arg("on").toFloat();
        float off = _server.arg("off").toFloat();
        if (_thermostat->setThresholds(on, off)) {
            _thermostat->setAutoSubMode(AUTO_RANGE);
            _server.send(200, "text/plain", "OK");
            return;
        }
    }
    _server.send(400, "text/plain", "Invalid settings");
}

void HeaterWebServer::handleTimer() {
    if (!_server.hasArg("min")) {
        _server.send(400, "text/plain", "Missing min");
        return;
    }
    int mins = _server.arg("min").toInt();
    if (mins <= 0) {
        _thermostat->cancelTimer();
    } else {
        _thermostat->setTimerMinutes(static_cast<uint16_t>(min(mins, 1440)));
    }
    _server.send(200, "text/plain", "OK");
}

void HeaterWebServer::handleSelectSensor() {
    if (!_server.hasArg("mac")) {
        _server.send(400, "text/plain", "Missing mac");
        return;
    }
    _thermostat->setSensorMac(_server.arg("mac"));
    _server.send(200, "text/plain", "OK");
}

void HeaterWebServer::handleResetWifi() {
    _server.send(200, "text/plain", "OK");
    delay(300);
    WiFi.disconnect(true, true);
    ESP.restart();
}

void HeaterWebServer::handleOtaPage() {
    _server.send_P(200, "text/html", OTA_HTML);
}

void HeaterWebServer::handleOtaUploadDone() {
    _server.sendHeader("Connection", "close");
    if (Update.hasError()) {
        _server.send(500, "text/plain", "OTA Loi! Vui long thu lai.");
    } else {
        _server.send(200, "text/html", "<meta http-equiv='refresh' content='5;url=/'>Cap nhat thanh cong! Dang khoi dong lai...");
        delay(500);
        ESP.restart();
    }
}

void HeaterWebServer::handleOtaUploadChunk() {
    HTTPUpload& upload = _server.upload();
    if (upload.status == UPLOAD_FILE_START) {
        Update.begin(UPDATE_SIZE_UNKNOWN);
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        Update.write(upload.buf, upload.currentSize);
    } else if (upload.status == UPLOAD_FILE_END) {
        Update.end(true);
    }
}
