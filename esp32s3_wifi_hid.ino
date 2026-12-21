/*
 * ESP32-S3 Wi-Fi AP + Native TinyUSB HID Remote & Macro Controller
 * Target: Adafruit Qualia ESP32-S3 RGB666 (or any ESP32-S3 with USB-OTG TinyUSB)
 *
 * Wi-Fi AP:
 *   SSID:     ESP32-HID
 *   Password: hidpassword1
 *   Web UI:   http://192.168.4.1
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "USBHIDMouse.h"
#include "USBHIDConsumerControl.h"

static const char* AP_SSID = "ESP32-HID";
static const char* AP_PASS = "hidpassword1";
static const IPAddress AP_IP(192, 168, 4, 1);
static const IPAddress AP_GW(192, 168, 4, 1);
static const IPAddress AP_MASK(255, 255, 255, 0);

USBHIDKeyboard Keyboard;
USBHIDMouse Mouse;
USBHIDConsumerControl Consumer;

WebServer server(80);
DNSServer dnsServer;
Preferences prefs;

volatile bool g_running = false;
volatile bool g_abort = false;
int g_currentLine = 0;
int g_totalLines = 0;
String g_lastStatus = "Ready";
String g_pendingScript = "";
SemaphoreHandle_t g_mutex = nullptr;

static const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>ESP32-S3 USB HID Console</title>
<style>
  :root {
    --bg: #0f172a; --card: #1e293b; --border: #334155;
    --fg: #f8fafc; --muted: #94a3b8; --accent: #38bdf8;
    --accent2: #22c55e; --danger: #ef4444; --btn: #283548;
  }
  * { box-sizing: border-box; font-family: system-ui, -apple-system, sans-serif; }
  body { margin: 0; background: var(--bg); color: var(--fg); padding: 12px; max-width: 920px; margin-inline: auto; }
  header { display: flex; justify-content: space-between; align-items: center; margin-bottom: 12px; padding-bottom: 8px; border-bottom: 1px solid var(--border); }
  h1 { font-size: 1.15rem; margin: 0; color: var(--accent); }
  .badge { font-size: 0.8rem; padding: 4px 10px; border-radius: 999px; background: var(--card); border: 1px solid var(--border); }
  .card { background: var(--card); border: 1px solid var(--border); border-radius: 10px; padding: 12px; margin-bottom: 12px; }
  .card h2 { font-size: 0.92rem; margin: 0 0 10px 0; color: var(--muted); text-transform: uppercase; letter-spacing: 0.04em; }
  .row { display: flex; gap: 8px; flex-wrap: wrap; align-items: center; }
  input[type=text], input[type=number], textarea, select {
    background: #0b1220; color: var(--fg); border: 1px solid var(--border);
    border-radius: 7px; padding: 9px 10px; font-size: 0.95rem;
  }
  input[type=text] { flex: 1; min-width: 180px; }
  textarea { width: 100%; min-height: 170px; font-family: ui-monospace, Consolas, monospace; font-size: 0.88rem; resize: vertical; }
  button {
    background: var(--btn); color: var(--fg); border: 1px solid var(--border);
    border-radius: 7px; padding: 9px 12px; font-size: 0.88rem; font-weight: 600;
    cursor: pointer; user-select: none; touch-action: manipulation;
  }
  button:active { transform: translateY(1px); filter: brightness(1.2); }
  button.primary { background: #0284c7; border-color: #38bdf8; }
  button.green { background: #15803d; border-color: #22c55e; }
  button.danger { background: #b91c1c; border-color: #ef4444; }
  .grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(92px, 1fr)); gap: 6px; }
  #pad {
    width: 100%; height: 150px; background: #0b1220; border: 1px dashed var(--border);
    border-radius: 8px; display: flex; align-items: center; justify-content: center;
    color: var(--muted); font-size: 0.88rem; touch-action: none; user-select: none; margin-bottom: 8px;
  }
  .hint { font-size: 0.78rem; color: var(--muted); margin-top: 6px; line-height: 1.4; }
</style>
</head>
<body>
<header>
  <h1>ESP32-S3 USB HID Console</h1>
  <div class="badge" id="status">Ready</div>
</header>

<div class="card">
  <h2>Live Text Entry</h2>
  <div class="row">
    <input type="text" id="liveText" placeholder="Type text to send over USB..." onkeydown="if(event.key==='Enter')sendLive(true)">
    <button class="primary" onclick="sendLive(false)">Send</button>
    <button class="green" onclick="sendLive(true)">Send + Enter</button>
  </div>
</div>

<div class="card">
  <h2>Quick Keys &amp; Android / PC Shortcuts</h2>
  <div class="grid">
    <button onclick="sendKey('ENTER')">Enter</button>
    <button onclick="sendKey('ESC')">Esc</button>
    <button onclick="sendKey('TAB')">Tab</button>
    <button onclick="sendKey('BACKSPACE')">Bksp</button>
    <button onclick="sendKey('SPACE')">Space</button>
    <button onclick="sendKey('DELETE')">Del</button>
    <button onclick="sendKey('UP')">▲ Up</button>
    <button onclick="sendKey('DOWN')">▼ Down</button>
    <button onclick="sendKey('LEFT')">◄ Left</button>
    <button onclick="sendKey('RIGHT')">► Right</button>
    <button onclick="sendKey('ANDROID_HOME')" class="primary">Android Home</button>
    <button onclick="sendKey('ANDROID_BACK')" class="primary">Android Back</button>
    <button onclick="sendKey('GUI')">Win / GUI</button>
    <button onclick="sendKey('GUI_R')">Win + R</button>
    <button onclick="sendKey('ALT_TAB')">Alt + Tab</button>
    <button onclick="sendKey('CTRL_C')">Ctrl + C</button>
    <button onclick="sendKey('CTRL_V')">Ctrl + V</button>
    <button onclick="sendKey('CTRL_ALT_DEL')">Ctrl+Alt+Del</button>
    <button onclick="sendKey('VOL_UP')">Vol +</button>
    <button onclick="sendKey('VOL_DOWN')">Vol -</button>
    <button onclick="sendKey('MUTE')">Mute</button>
    <button onclick="sendKey('PLAY_PAUSE')">Play/Pause</button>
  </div>
</div>

<div class="card">
  <h2>Touchpad &amp; Mouse</h2>
  <div id="pad">Drag here to move mouse • Tap to Left Click</div>
  <div class="row">
    <button onclick="mouseClick('left')" style="flex:1">Left Click</button>
    <button onclick="mouseClick('middle')">Middle</button>
    <button onclick="mouseClick('right')" style="flex:1">Right Click</button>
    <button onclick="mouseMove(0,0,3)">Scroll ▲</button>
    <button onclick="mouseMove(0,0,-3)">Scroll ▼</button>
  </div>
</div>

<div class="card">
  <h2>Macro Script Runner &amp; Saved Slots</h2>
  <div class="row" style="margin-bottom:8px">
    <select id="slot" onchange="loadSlot()">
      <option value="0">Slot 1</option>
      <option value="1">Slot 2</option>
      <option value="2">Slot 3</option>
      <option value="3">Slot 4</option>
      <option value="4">Slot 5</option>
    </select>
    <button onclick="saveSlot()">Save Slot</button>
    <button class="green" onclick="runScript()">▶ Run Script</button>
    <button class="danger" onclick="stopScript()">■ Stop</button>
  </div>
  <textarea id="script" spellcheck="false">REM Example macro
DELAY 500
ANDROID_HOME
DELAY 400
STRING hello from ESP32-S3
ENTER</textarea>
  <div class="hint">
    Commands: <code>STRING text</code>, <code>STRINGLN text</code>, <code>DELAY ms</code>, <code>DEFAULT_DELAY ms</code>,
    <code>ENTER</code>, <code>ESC</code>, <code>TAB</code>, <code>SPACE</code>, <code>BACKSPACE</code>, <code>DELETE</code>,
    <code>UP</code>/<code>DOWN</code>/<code>LEFT</code>/<code>RIGHT</code>, <code>F1</code>..<code>F12</code>,
    <code>GUI [key]</code>, <code>CTRL key</code>, <code>ALT key</code>, <code>SHIFT key</code>, <code>CTRL-ALT key</code>,
    <code>ANDROID_HOME</code>, <code>ANDROID_BACK</code>, <code>VOL_UP</code>, <code>VOL_DOWN</code>, <code>MUTE</code>,
    <code>MOUSE_MOVE dx dy</code>, <code>MOUSE_CLICK [LEFT|RIGHT|MIDDLE]</code>
  </div>
</div>

<script>
const st = document.getElementById('status');
function setStatus(t){ st.textContent = t; }

async function api(path, body) {
  try {
    const r = await fetch(path, {
      method: 'POST',
      headers: {'Content-Type': 'application/x-www-form-urlencoded'},
      body: new URLSearchParams(body).toString()
    });
    const j = await r.json();
    if (j.status) setStatus(j.status);
    return j;
  } catch (e) { setStatus('Offline'); }
}

function sendLive(enter) {
  const el = document.getElementById('liveText');
  api('/api/text', { text: el.value, enter: enter ? '1' : '0' });
  el.select();
}

function sendKey(k) { api('/api/key', { key: k }); }
function mouseClick(b) { api('/api/mouse', { btn: b }); }
function mouseMove(dx, dy, wheel=0) { api('/api/mouse', { dx, dy, wheel }); }

async function runScript() {
  await api('/api/run', { script: document.getElementById('script').value });
}
async function stopScript() { await api('/api/stop', {}); }

async function loadSlot() {
  const s = document.getElementById('slot').value;
  const r = await fetch('/api/slot?id=' + s);
  const j = await r.json();
  if (j.script !== undefined && j.script.length > 0) {
    document.getElementById('script').value = j.script;
  }
  setStatus('Loaded Slot ' + (parseInt(s)+1));
}
async function saveSlot() {
  const s = document.getElementById('slot').value;
  await api('/api/slot', { id: s, script: document.getElementById('script').value });
}

// Trackpad handling
const pad = document.getElementById('pad');
let active = false, moved = false, lx = 0, ly = 0, accX = 0, accY = 0, busy = false;
pad.addEventListener('pointerdown', e => {
  active = true; moved = false; lx = e.clientX; ly = e.clientY;
  pad.setPointerCapture(e.pointerId);
});
pad.addEventListener('pointermove', e => {
  if (!active) return;
  const dx = (e.clientX - lx) * 1.6, dy = (e.clientY - ly) * 1.6;
  if (Math.abs(dx) > 2 || Math.abs(dy) > 2) moved = true;
  lx = e.clientX; ly = e.clientY;
  accX += dx; accY += dy;
  if (!busy && (Math.abs(accX) >= 2 || Math.abs(accY) >= 2)) {
    const sx = Math.max(-127, Math.min(127, Math.round(accX)));
    const sy = Math.max(-127, Math.min(127, Math.round(accY)));
    accX -= sx; accY -= sy;
    busy = true;
    mouseMove(sx, sy, 0).finally(() => { busy = false; });
  }
});
pad.addEventListener('pointerup', () => {
  if (active && !moved) mouseClick('left');
  active = false;
});

setInterval(async () => {
  try {
    const r = await fetch('/api/status');
    const j = await r.json();
    if (j.status) setStatus(j.status);
  } catch(e) {}
}, 1500);

loadSlot();
</script>
</body>
</html>
)rawliteral";

static void tapConsumer(uint16_t usage) {
  Consumer.press(usage);
  delay(25);
  Consumer.release();
}

static void tapKey(uint8_t k) {
  Keyboard.press(k);
  delay(15);
  Keyboard.releaseAll();
}

static uint8_t parseNamedKey(const String& token) {
  String u = token;
  u.toUpperCase();
  if (u == "ENTER" || u == "RETURN") return KEY_RETURN;
  if (u == "ESC" || u == "ESCAPE") return KEY_ESC;
  if (u == "TAB") return KEY_TAB;
  if (u == "SPACE") return ' ';
  if (u == "BACKSPACE" || u == "BKSP") return KEY_BACKSPACE;
  if (u == "DELETE" || u == "DEL") return KEY_DELETE;
  if (u == "UP" || u == "UPARROW") return KEY_UP_ARROW;
  if (u == "DOWN" || u == "DOWNARROW") return KEY_DOWN_ARROW;
  if (u == "LEFT" || u == "LEFTARROW") return KEY_LEFT_ARROW;
  if (u == "RIGHT" || u == "RIGHTARROW") return KEY_RIGHT_ARROW;
  if (u == "HOME") return KEY_HOME;
  if (u == "END") return KEY_END;
  if (u == "PAGEUP") return KEY_PAGE_UP;
  if (u == "PAGEDOWN") return KEY_PAGE_DOWN;
  if (u == "INSERT") return KEY_INSERT;
  if (u == "CAPSLOCK") return KEY_CAPS_LOCK;
  if (u == "F1") return KEY_F1;
  if (u == "F2") return KEY_F2;
  if (u == "F3") return KEY_F3;
  if (u == "F4") return KEY_F4;
  if (u == "F5") return KEY_F5;
  if (u == "F6") return KEY_F6;
  if (u == "F7") return KEY_F7;
  if (u == "F8") return KEY_F8;
  if (u == "F9") return KEY_F9;
  if (u == "F10") return KEY_F10;
  if (u == "F11") return KEY_F11;
  if (u == "F12") return KEY_F12;
  if (token.length() == 1) return (uint8_t)token[0];
  return 0;
}

static void typeStringSlow(const String& s) {
  for (size_t i = 0; i < s.length(); i++) {
    if (g_abort) return;
    Keyboard.write((uint8_t)s[i]);
    delay(6);
  }
}

static void execQuickKey(const String& k) {
  if (k == "ANDROID_HOME") { tapConsumer(CONSUMER_CONTROL_HOME); return; }
  if (k == "ANDROID_BACK") { tapConsumer(CONSUMER_CONTROL_BACK); return; }
  if (k == "VOL_UP")       { tapConsumer(CONSUMER_CONTROL_VOLUME_INCREMENT); return; }
  if (k == "VOL_DOWN")     { tapConsumer(CONSUMER_CONTROL_VOLUME_DECREMENT); return; }
  if (k == "MUTE")         { tapConsumer(CONSUMER_CONTROL_MUTE); return; }
  if (k == "PLAY_PAUSE")   { tapConsumer(CONSUMER_CONTROL_PLAY_PAUSE); return; }
  if (k == "GUI")          { tapKey(KEY_LEFT_GUI); return; }
  if (k == "GUI_R")        { Keyboard.press(KEY_LEFT_GUI); Keyboard.press('r'); delay(20); Keyboard.releaseAll(); return; }
  if (k == "ALT_TAB")      { Keyboard.press(KEY_LEFT_ALT); Keyboard.press(KEY_TAB); delay(20); Keyboard.releaseAll(); return; }
  if (k == "CTRL_C")       { Keyboard.press(KEY_LEFT_CTRL); Keyboard.press('c'); delay(20); Keyboard.releaseAll(); return; }
  if (k == "CTRL_V")       { Keyboard.press(KEY_LEFT_CTRL); Keyboard.press('v'); delay(20); Keyboard.releaseAll(); return; }
  if (k == "CTRL_ALT_DEL") {
    Keyboard.press(KEY_LEFT_CTRL);
    Keyboard.press(KEY_LEFT_ALT);
    Keyboard.press(KEY_DELETE);
    delay(30);
    Keyboard.releaseAll();
    return;
  }
  uint8_t code = parseNamedKey(k);
  if (code) tapKey(code);
}

static void waitAbortable(uint32_t ms) {
  uint32_t start = millis();
  while (!g_abort && (millis() - start < ms)) {
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

static void executeLine(String line, uint32_t& defaultDelay) {
  while (line.endsWith("\r") || line.endsWith("\n")) line.remove(line.length() - 1);
  String trimmed = line;
  trimmed.trim();
  if (trimmed.length() == 0) return;

  int sp = trimmed.indexOf(' ');
  String cmd = (sp < 0) ? trimmed : trimmed.substring(0, sp);
  String arg = (sp < 0) ? "" : trimmed.substring(sp + 1);
  cmd.toUpperCase();

  if (cmd == "REM" || cmd.startsWith("#") || cmd.startsWith("//")) return;
  if (cmd == "DEFAULT_DELAY" || cmd == "DEFAULTDELAY") {
    defaultDelay = (uint32_t)max(0L, arg.toInt());
    return;
  }
  if (cmd == "DELAY") {
    waitAbortable((uint32_t)max(0L, arg.toInt()));
    return;
  }
  if (cmd == "STRING") {
    // Preserve exact argument after "STRING " from untrimmed-right line
    int rawIdx = line.indexOf("STRING ");
    if (rawIdx < 0) rawIdx = line.indexOf("string ");
    String text = (rawIdx >= 0) ? line.substring(rawIdx + 7) : arg;
    typeStringSlow(text);
  } else if (cmd == "STRINGLN") {
    int rawIdx = line.indexOf("STRINGLN ");
    if (rawIdx < 0) rawIdx = line.indexOf("stringln ");
    String text = (rawIdx >= 0) ? line.substring(rawIdx + 9) : arg;
    typeStringSlow(text);
    tapKey(KEY_RETURN);
  } else if (cmd == "ANDROID_HOME" || cmd == "ANDROID_BACK" || cmd == "VOL_UP" ||
             cmd == "VOL_DOWN" || cmd == "MUTE" || cmd == "PLAY_PAUSE") {
    execQuickKey(cmd);
  } else if (cmd == "GUI" || cmd == "WINDOWS") {
    arg.trim();
    if (arg.length() == 0) {
      tapKey(KEY_LEFT_GUI);
    } else {
      uint8_t k = parseNamedKey(arg);
      Keyboard.press(KEY_LEFT_GUI);
      if (k) Keyboard.press(k);
      delay(25);
      Keyboard.releaseAll();
    }
  } else if (cmd == "CTRL" || cmd == "CONTROL") {
    arg.trim();
    uint8_t k = parseNamedKey(arg);
    Keyboard.press(KEY_LEFT_CTRL);
    if (k) Keyboard.press(k);
    delay(25);
    Keyboard.releaseAll();
  } else if (cmd == "ALT") {
    arg.trim();
    uint8_t k = parseNamedKey(arg);
    Keyboard.press(KEY_LEFT_ALT);
    if (k) Keyboard.press(k);
    delay(25);
    Keyboard.releaseAll();
  } else if (cmd == "SHIFT") {
    arg.trim();
    uint8_t k = parseNamedKey(arg);
    Keyboard.press(KEY_LEFT_SHIFT);
    if (k) Keyboard.press(k);
    delay(25);
    Keyboard.releaseAll();
  } else if (cmd == "CTRL-ALT") {
    arg.trim();
    uint8_t k = parseNamedKey(arg);
    Keyboard.press(KEY_LEFT_CTRL);
    Keyboard.press(KEY_LEFT_ALT);
    if (k) Keyboard.press(k);
    delay(25);
    Keyboard.releaseAll();
  } else if (cmd == "CTRL-SHIFT") {
    arg.trim();
    uint8_t k = parseNamedKey(arg);
    Keyboard.press(KEY_LEFT_CTRL);
    Keyboard.press(KEY_LEFT_SHIFT);
    if (k) Keyboard.press(k);
    delay(25);
    Keyboard.releaseAll();
  } else if (cmd == "MOUSE_MOVE") {
    arg.trim();
    int s2 = arg.indexOf(' ');
    if (s2 > 0) {
      int dx = constrain(arg.substring(0, s2).toInt(), -127, 127);
      int dy = constrain(arg.substring(s2 + 1).toInt(), -127, 127);
      Mouse.move(dx, dy, 0);
    }
  } else if (cmd == "MOUSE_CLICK") {
    arg.trim();
    arg.toUpperCase();
    if (arg == "RIGHT") Mouse.click(MOUSE_RIGHT);
    else if (arg == "MIDDLE") Mouse.click(MOUSE_MIDDLE);
    else Mouse.click(MOUSE_LEFT);
  } else if (cmd == "MOUSE_SCROLL") {
    int w = constrain(arg.toInt(), -127, 127);
    Mouse.move(0, 0, w);
  } else {
    uint8_t k = parseNamedKey(cmd);
    if (k) tapKey(k);
  }

  if (defaultDelay > 0 && !g_abort) {
    waitAbortable(defaultDelay);
  }
}

static void scriptRunnerTask(void* param) {
  for (;;) {
    bool hasWork = false;
    String scriptCopy;
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    if (g_running && g_pendingScript.length() > 0) {
      scriptCopy = g_pendingScript;
      g_pendingScript = "";
      hasWork = true;
    }
    xSemaphoreGive(g_mutex);

    if (!hasWork) {
      vTaskDelay(pdMS_TO_TICKS(30));
      continue;
    }

    int linesCount = 1;
    for (size_t i = 0; i < scriptCopy.length(); i++) {
      if (scriptCopy[i] == '\n') linesCount++;
    }
    g_totalLines = linesCount;
    g_currentLine = 0;
    uint32_t defaultDelay = 0;

    int pos = 0;
    while (!g_abort && pos <= (int)scriptCopy.length()) {
      int nl = scriptCopy.indexOf('\n', pos);
      String line = (nl < 0) ? scriptCopy.substring(pos) : scriptCopy.substring(pos, nl);
      g_currentLine++;
      xSemaphoreTake(g_mutex, portMAX_DELAY);
      g_lastStatus = String("Running ") + g_currentLine + "/" + g_totalLines;
      xSemaphoreGive(g_mutex);

      executeLine(line, defaultDelay);
      if (nl < 0) break;
      pos = nl + 1;
    }

    Keyboard.releaseAll();
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    g_lastStatus = g_abort ? "Stopped" : "Done";
    g_running = false;
    g_abort = false;
    xSemaphoreGive(g_mutex);
  }
}

static void sendJsonStatus(const String& msg) {
  String out = "{\"ok\":true,\"running\":";
  out += (g_running ? "true" : "false");
  out += ",\"status\":\"";
  out += msg;
  out += "\"}";
  server.send(200, "application/json", out);
}

void setup() {
  Serial.begin(115200);
  g_mutex = xSemaphoreCreateMutex();
  prefs.begin("hidslots", false);

  USB.productName("ESP32-S3 HID Controller");
  USB.manufacturerName("Adafruit");
  Keyboard.begin();
  Mouse.begin();
  Consumer.begin();
  USB.begin();

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_GW, AP_MASK);
  WiFi.softAP(AP_SSID, AP_PASS, 6, 0, 4);
  dnsServer.start(53, "*", AP_IP);

  server.on("/", HTTP_GET, []() {
    server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
  });

  server.on("/api/status", HTTP_GET, []() {
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    String s = g_lastStatus;
    xSemaphoreGive(g_mutex);
    sendJsonStatus(s);
  });

  server.on("/api/text", HTTP_POST, []() {
    String txt = server.arg("text");
    bool enter = server.arg("enter") == "1";
    g_abort = false;
    typeStringSlow(txt);
    if (enter) tapKey(KEY_RETURN);
    sendJsonStatus("Sent text");
  });

  server.on("/api/key", HTTP_POST, []() {
    String k = server.arg("key");
    execQuickKey(k);
    sendJsonStatus("Key: " + k);
  });

  server.on("/api/mouse", HTTP_POST, []() {
    if (server.hasArg("btn")) {
      String b = server.arg("btn");
      if (b == "right") Mouse.click(MOUSE_RIGHT);
      else if (b == "middle") Mouse.click(MOUSE_MIDDLE);
      else Mouse.click(MOUSE_LEFT);
      sendJsonStatus("Click: " + b);
      return;
    }
    int dx = constrain(server.arg("dx").toInt(), -127, 127);
    int dy = constrain(server.arg("dy").toInt(), -127, 127);
    int wheel = constrain(server.arg("wheel").toInt(), -127, 127);
    Mouse.move(dx, dy, wheel);
    sendJsonStatus("Mouse");
  });

  server.on("/api/run", HTTP_POST, []() {
    String sc = server.arg("script");
    if (sc.length() == 0) {
      sendJsonStatus("Empty script");
      return;
    }
    xSemaphoreTake(g_mutex, portMAX_DELAY);
    if (g_running) {
      xSemaphoreGive(g_mutex);
      sendJsonStatus("Busy");
      return;
    }
    g_abort = false;
    g_pendingScript = sc;
    g_running = true;
    g_lastStatus = "Starting...";
    xSemaphoreGive(g_mutex);
    sendJsonStatus("Running...");
  });

  server.on("/api/stop", HTTP_POST, []() {
    g_abort = true;
    Keyboard.releaseAll();
    sendJsonStatus("Stopping...");
  });

  server.on("/api/slot", HTTP_GET, []() {
    int id = constrain(server.arg("id").toInt(), 0, 4);
    String key = String("s") + id;
    String val = prefs.getString(key.c_str(), "");
    // JSON-escape script
    String esc;
    esc.reserve(val.length() + 16);
    for (size_t i = 0; i < val.length(); i++) {
      char c = val[i];
      if (c == '\\') esc += "\\\\";
      else if (c == '"') esc += "\\\"";
      else if (c == '\n') esc += "\\n";
      else if (c == '\r') esc += "\\r";
      else if (c == '\t') esc += "\\t";
      else esc += c;
    }
    server.send(200, "application/json", String("{\"ok\":true,\"script\":\"") + esc + "\"}");
  });

  server.on("/api/slot", HTTP_POST, []() {
    int id = constrain(server.arg("id").toInt(), 0, 4);
    String key = String("s") + id;
    prefs.putString(key.c_str(), server.arg("script"));
    sendJsonStatus(String("Saved Slot ") + (id + 1));
  });

  // Captive portal redirect to console
  server.onNotFound([]() {
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, "text/plain", "");
  });

  server.begin();
  xTaskCreatePinnedToCore(scriptRunnerTask, "hid_runner", 8192, nullptr, 1, nullptr, 1);

  Serial.println("ESP32-S3 USB HID Console ready!");
  Serial.printf("AP SSID: %s  PASS: %s  URL: http://192.168.4.1\n", AP_SSID, AP_PASS);
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
  delay(2);
}
