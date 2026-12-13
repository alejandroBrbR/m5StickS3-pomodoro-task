#include "web.h"

#include <ESPmDNS.h>
#include <M5Unified.h>
#include <stdarg.h>
#include <WebServer.h>
#include <WiFi.h>

#include "clock.h"
#include "config.h"
#include "net.h"
#include "pomodoro.h"
#include "sound.h"
#include "storage.h"
#include "ui.h"

namespace web {

volatile bool dirty = false;
static WebServer server(80);
static bool started = false;

static const char PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="es"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Pomodoro</title>
<style>
:root{--bg:#0d1117;--card:#161b22;--line:#30363d;--tx:#e6edf3;--mut:#8b949e;--acc:#f4b656;--g:#39d353}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--tx);font:15px/1.4 system-ui,sans-serif}
main{max-width:860px;margin:0 auto;padding:16px}h1{font-size:20px;margin:4px 0 16px}h2{font-size:15px;margin:0 0 10px;color:var(--mut);font-weight:600}
section{background:var(--card);border:1px solid var(--line);border-radius:8px;padding:14px;margin-bottom:14px}
.row{display:flex;align-items:center;gap:12px;flex-wrap:wrap}.big{font:600 34px ui-monospace,monospace}
button,input,select{font:inherit;color:var(--tx);background:#21262d;border:1px solid var(--line);border-radius:6px;padding:6px 10px}
button{cursor:pointer}button:hover{border-color:var(--mut)}button.pri{background:#238636;border-color:#2ea043}
.hm{overflow-x:auto}.grid{display:grid;grid-auto-flow:column;grid-template-rows:repeat(7,11px);gap:3px}
.grid i{width:11px;height:11px;border-radius:2px;background:#161b22;outline:1px solid #ffffff0d}
.l1{background:#0e4429!important}.l2{background:#006d32!important}.l3{background:#26a641!important}.l4{background:#39d353!important}
.stats{display:flex;gap:24px;margin-top:10px;color:var(--mut)}.stats b{color:var(--g);font-size:18px;display:block}
.set{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:8px}.set label{color:var(--mut);font-size:13px}.set input,.set select{width:100%}
</style></head><body><main>
<h1>&#8987; Pomodoro &middot; M5StickS3<span id="bat" style="float:right;font-size:14px;font-weight:400;color:var(--mut)"></span></h1>
<section><div class="row"><div><div id="ph" style="color:var(--acc);font-weight:600"></div><div class="big" id="tm">--:--</div></div>
<button onclick="act('toggle')" id="tg">Iniciar</button><button onclick="act('reset')">Reiniciar</button><button onclick="act('skip')">Saltar fase</button><button class="pri" onclick="post('/api/done',{a:'add'})">&#10003; Tarea completada</button></div></section>
<section><h2>Tareas completadas</h2><div class="row" style="margin-bottom:12px"><button onclick="post('/api/done',{a:'undo'})">Deshacer &uacute;ltima</button></div>
<div class="hm"><div class="grid" id="hm"></div></div>
<div class="stats"><div><b id="sToday">0</b>hoy</div><div><b id="sStreak">0</b>racha (d&iacute;as)</div><div><b id="sTotal">0</b>total</div></div></section>
<section><h2>Settings</h2><form class="set" onsubmit="saveSet(event)">
<div><label>Focus (min)</label><input type="number" id="w" min="1" max="120"></div>
<div><label>Short break (min)</label><input type="number" id="s" min="1" max="60"></div>
<div><label>Long break (min)</label><input type="number" id="l" min="1" max="60"></div>
<div><label>Long break every</label><input type="number" id="e" min="1" max="12"></div>
<div><label>Theme</label><select id="t"><option value="0">Dark</option><option value="1">Light</option><option value="2">Energy saver</option></select></div>
<div style="align-self:end"><button>Save</button></div></form></section>
</main><script>
const $=id=>document.getElementById(id);let S=null,synced=0;
const post=(u,d)=>fetch(u,{method:'POST',body:new URLSearchParams(d||{})}).then(load);
const act=a=>post('/api/timer',{a});
function saveSet(e){e.preventDefault();post('/api/settings',{w:$('w').value,s:$('s').value,l:$('l').value,e:$('e').value,t:$('t').value})}
function lv(n){return n<=0?0:n<=2?1:n<=4?2:n<=7?3:4}
function render(){
 const t=S.timer,sec=Math.ceil(t.rem/1000);
 $('tm').textContent=String(Math.floor(sec/60)).padStart(2,'0')+':'+String(sec%60).padStart(2,'0');
 $('ph').textContent=t.phase+(t.alert?' · terminó':'');$('tg').textContent=t.running?'Pausar':'Iniciar';
 const m={};S.hist.forEach(([d,c])=>m[d]=c);
 if(S.today>0){const wd=(S.today+4)%7,last=S.today+(6-wd),first=last-52*7-6;let h='';
  for(let d=first;d<=last;d++){const c=m[d]||0;const dt=S.valid?new Date(d*864e5).toISOString().slice(0,10):'day';
   h+=d>S.today?'<i style="visibility:hidden"></i>':`<i class="l${lv(c)}" title="${dt}: ${c}"></i>`}
  $('hm').innerHTML=h}
 const b=S.bat;$('bat').textContent='Bater\u00eda '+b.pct+'% \u00b7 '+(b.mv/1000).toFixed(2)+' V'+(b.chg?' \u00b7 cargando':'');
 $('sToday').textContent=S.stats.today;$('sStreak').textContent=S.stats.streak;$('sTotal').textContent=S.stats.total;
 if(!document.activeElement||!document.activeElement.closest('.set')){$('w').value=S.cfg.w;$('s').value=S.cfg.s;$('l').value=S.cfg.l;$('e').value=S.cfg.e;$('t').value=S.cfg.t}
}
function load(){return fetch('/api/state').then(r=>r.json()).then(j=>{S=j;render();
 if(!synced){synced=1;post('/api/time',{t:Date.now(),tz:new Date().getTimezoneOffset()})}})}
load();setInterval(load,2000);
</script></body></html>)HTML";

// Streams the JSON in small chunks through a fixed buffer instead of
// building it in one String (up to 400 history entries, ~5 KB).
static char chunk[512];
static size_t chunkLen = 0;

static void flush() {
  if (chunkLen) server.sendContent(chunk, chunkLen);
  chunkLen = 0;
}

static void out(const char* fmt, ...) {
  char tmp[160];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);
  if (n <= 0) return;
  n = min(n, (int)sizeof(tmp) - 1);
  if (chunkLen + n > sizeof(chunk)) flush();
  memcpy(chunk + chunkLen, tmp, n);
  chunkLen += n;
}

// WiFi setup page, served while the device runs its own access point
static const char SETUP_PAGE[] PROGMEM = R"HTML(<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Pomodoro WiFi setup</title>
<style>
body{margin:0;background:#0d1117;color:#e6edf3;font:16px/1.4 system-ui,sans-serif}main{max-width:420px;margin:0 auto;padding:20px}
h1{font-size:20px}label{display:block;color:#8b949e;font-size:14px;margin:14px 0 4px}p{color:#8b949e;font-size:14px}
input,select,button{width:100%;box-sizing:border-box;font:inherit;color:#e6edf3;background:#21262d;border:1px solid #30363d;border-radius:6px;padding:10px}
button{margin-top:18px;background:#238636;border-color:#2ea043;cursor:pointer}
</style></head><body><main>
<h1>&#8987; Pomodoro WiFi setup</h1>
<p id="clk">Setting the date from this phone&hellip;</p>
<form method="post" action="/api/wifi" onsubmit="stamp()">
<label>Network</label><select id="n" onchange="if(this.value)$('s').value=this.value"><option value="">Scanning&hellip;</option></select>
<input name="ssid" id="s" placeholder="Network name" maxlength="32" required style="margin-top:8px">
<label>Password</label><input name="pass" type="password" maxlength="64" placeholder="Empty for open networks">
<input type="hidden" name="t" id="t"><input type="hidden" name="tz" id="tz">
<button>Save and connect</button></form>
<p>No WiFi? You can close this page: the date is already set and tasks work offline. Hold A on the device to leave setup.</p>
<script>
const $=i=>document.getElementById(i);
const esc=s=>s.replace(/[&<>"]/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
function stamp(){$('t').value=Date.now();$('tz').value=new Date().getTimezoneOffset()}
stamp();fetch('/api/time',{method:'POST',body:new URLSearchParams({t:$('t').value,tz:$('tz').value})})
 .then(()=>$('clk').textContent='Date and time set from this phone.');
function scan(){fetch('/api/scan').then(r=>r.json()).then(l=>{if(!l.length){setTimeout(scan,1500);return}
 $('n').innerHTML='<option value="">Choose a network&hellip;</option>'+l.map(x=>'<option value="'+esc(x)+'">'+esc(x)+'</option>').join('')})
 .catch(()=>setTimeout(scan,1500))}
scan();
</script></main></body></html>)HTML";

static void sendState() {
  int32_t today = clockx::today();
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  chunkLen = 0;
  out("{\"today\":%ld,\"valid\":%s,\"hist\":[", (long)today, clockx::valid() ? "true" : "false");
  bool first = true;
  store::forEachDay([&](int32_t d, uint16_t c) {
    out("%s[%ld,%u]", first ? "" : ",", (long)d, c);
    first = false;
  });
  out("],\"stats\":{\"today\":%u,\"streak\":%d,\"total\":%lu}", store::countForDay(today), store::streak(today),
      (unsigned long)store::total());
  const auto& s = store::settings;
  out(",\"cfg\":{\"w\":%u,\"s\":%u,\"l\":%u,\"e\":%u,\"t\":%u}", s.workMin, s.shortMin, s.longMin, s.longEvery,
      s.theme);
  out(",\"timer\":{\"phase\":\"%s\",\"running\":%s,\"alert\":%s,\"rem\":%lu}", pomo::phaseName(),
      pomo::st.running ? "true" : "false", pomo::st.alert ? "true" : "false", (unsigned long)pomo::st.remainingMs);
  out(",\"bat\":{\"pct\":%d,\"mv\":%d,\"chg\":%s}}", (int)M5.Power.getBatteryLevel(), (int)M5.Power.getBatteryVoltage(),
      M5.Power.isCharging() == m5::Power_Class::is_charging ? "true" : "false");
  flush();
  server.sendContent("");  // end of chunked response
}

static void ok() {
  dirty = true;
  server.send(204);
}

void begin() {
  if (started) return;
  started = true;
  MDNS.begin(MDNS_NAME);
  MDNS.addService("http", "tcp", 80);

  server.on("/", HTTP_GET, [] {
    server.send_P(200, "text/html; charset=utf-8", net::setupActive() ? SETUP_PAGE : PAGE);
  });
  server.on("/api/time", HTTP_POST, [] {
    clockx::setFromBrowser(atoll(server.arg("t").c_str()), server.arg("tz").toInt());
    ok();
  });
  server.on("/api/scan", HTTP_GET, [] {
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_FAILED) WiFi.scanNetworks(true);
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "");
    chunkLen = 0;
    out("[");
    int shown = 0;
    for (int i = 0; i < n && shown < 20; i++) {
      String s = WiFi.SSID(i);  // results come sorted by signal strength
      if (!s.length()) continue;
      bool dup = false;
      for (int j = 0; j < i && !dup; j++) dup = WiFi.SSID(j) == s;
      if (dup) continue;
      out("%s\"", shown++ ? "," : "");
      for (char ch : s) {
        if (ch == '"' || ch == '\\') out("\\%c", ch);
        else if ((uint8_t)ch >= 0x20) out("%c", ch);
      }
      out("\"");
    }
    out("]");
    flush();
    server.sendContent("");
  });
  server.on("/api/wifi", HTTP_POST, [] {
    if (server.hasArg("t")) clockx::setFromBrowser(atoll(server.arg("t").c_str()), server.arg("tz").toInt());
    String ssid = server.arg("ssid");
    ssid.trim();
    if (!ssid.length() || ssid.length() > 32 || server.arg("pass").length() > 64) {
      server.send(400, "text/plain", "Invalid network name or password");
      return;
    }
    server.send(200, "text/html; charset=utf-8",
                "<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'>"
                "<body style='background:#0d1117;color:#e6edf3;font:16px system-ui;padding:20px'>"
                "<h2>Saved</h2><p>The device is connecting to your network. You can close this page and "
                "reconnect your phone to your usual WiFi. To save battery it only connects to set the time; "
                "set WiFi to Always on in the device settings to use the web UI at http://pomodoro.local</p>");
    net::saveNetwork(ssid.c_str(), server.arg("pass").c_str());
    dirty = true;
  });

  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/done", HTTP_POST, [] {
    int32_t today = clockx::today();
    if (server.arg("a") == "undo") {
      if (store::undoDone(today)) {
        ui::toast(-1);
        sound::taskUndo();
      }
    } else {
      store::addDone(today);
      ui::toast(1);
      sound::taskDone();
    }
    ok();
  });
  server.on("/api/settings", HTTP_POST, [] {
    auto& s = store::settings;
    s.workMin = constrain(server.arg("w").toInt(), 1, 120);
    s.shortMin = constrain(server.arg("s").toInt(), 1, 60);
    s.longMin = constrain(server.arg("l").toInt(), 1, 60);
    s.longEvery = constrain(server.arg("e").toInt(), 1, 12);
    if (server.hasArg("t")) s.theme = constrain(server.arg("t").toInt(), 0, 2);
    store::saveSettings();
    ok();
  });
  server.on("/api/timer", HTTP_POST, [] {
    String a = server.arg("a");
    if (a == "toggle") pomo::toggle();
    else if (a == "reset") pomo::reset();
    else if (a == "skip") pomo::skip();
    ok();
  });
  server.onNotFound([] {
    if (net::setupActive()) {  // captive portal: send every OS check to the setup page
      server.sendHeader("Location", "http://192.168.4.1/");
      server.send(302, "text/plain", "");
    } else {
      server.send(404, "text/plain", "404");
    }
  });
  server.begin();
}

void loop() {
  if (started) server.handleClient();
}

}  // namespace web
