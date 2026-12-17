// =====================================================================
//  telemetry.cpp – WiFi přístupový bod + malý HTTP server
//   /         webová stránka (web_page.h)
//   /events   Server-Sent Events: živá data 25x za sekundu
//   /info     JSON se seznamem efektů, melodií a aplikací
//   /cmd?..   ovládání desky z mobilu (LED, zvuk, vibrace, zpráva...)
//   DNS server odpovídá na vše -> telefon sám otevře stránku (captive portal)
// =====================================================================
#include "apps.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <lwip/sockets.h>
#include "web_page.h"

char remoteMsg[96];
uint32_t remoteMsgUntil = 0;

static bool on = false;
static char ssid[32] = "Biotelemetrie";
static DNSServer dns;
static WiFiServer server(80);

struct Pending { WiFiClient c; char req[600]; uint16_t n; uint32_t t0; bool used; };
static Pending pend[4];
struct Sse { WiFiClient c; bool used; uint16_t stalls; };
static Sse sse[3];
static uint32_t lastFrameMs = 0, sentBytes = 0, lastIdx = 0, lastImuIdx = 0;
static char jbuf[3072];
static uint8_t teleLed = 1;        // přísvit PPG z webu: 0 vyp, 1 červená, 2 IR, 3 SpO2 (střídání)
static uint8_t prevClients = 0;
static bool prevInTele = false;

bool telemetryOn() { return on; }
const char *telemetrySsid() { return ssid; }
const char *telemetryUrl() { return "http://192.168.4.1"; }
uint32_t telemetryBytes() { return sentBytes; }
uint8_t telemetryClients() {
  uint8_t n = 0;
  for (auto &s : sse) if (s.used) n++;
  return n;
}

void telemetryStart() {
  if (on) return;
  uint64_t mac = ESP.getEfuseMac();
  snprintf(ssid, sizeof(ssid), "Biotelemetrie-%02X%02X", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
  on = true;           // LED se hned ztlumí (strop jasu při WiFi) – ochrana proti brownoutu
  ledsUpdate();
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(ssid, nullptr, 6, 0, 4);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", IPAddress(192, 168, 4, 1));
  server.begin();
  server.setNoDelay(true);
  lastIdx = sampleIndex();
  lastImuIdx = imu.hw;
}

void telemetryStop() {
  if (!on) return;
  for (auto &p : pend) if (p.used) { p.c.stop(); p.used = false; }
  for (auto &s : sse) if (s.used) { s.c.stop(); s.used = false; }
  dns.stop();
  server.end();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  on = false;
}

// ------------------------------------------------------------ HTTP
static void sendAll(WiFiClient &c, const char *data, size_t len) {
  size_t off = 0;
  uint32_t t0 = millis();
  while (off < len && c.connected() && millis() - t0 < 3000) {
    size_t chunk = min((size_t)1400, len - off);
    size_t w = c.write((const uint8_t *)data + off, chunk);
    if (w == 0) { delay(2); continue; }
    off += w;
  }
  sentBytes += off;
}
static void sendText(WiFiClient &c, int code, const char *type, const char *body, size_t len) {
  char h[200];
  int n = snprintf(h, sizeof(h), "HTTP/1.1 %d OK\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
                   code, type, (unsigned)len);
  sendAll(c, h, n);
  if (len) sendAll(c, body, len);
}
static void redirect(WiFiClient &c) {
  const char *h = "HTTP/1.1 302 Found\r\nLocation: http://192.168.4.1/\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
  sendAll(c, h, strlen(h));
}

static void urlDecode(char *s) {
  char *o = s;
  while (*s) {
    if (*s == '%' && s[1] && s[2]) { char hx[3] = {s[1], s[2], 0}; *o++ = (char)strtol(hx, nullptr, 16); s += 3; }
    else if (*s == '+') { *o++ = ' '; s++; }
    else *o++ = *s++;
  }
  *o = 0;
}

static void applyCmd(const char *k, char *v) {
  int iv = atoi(v);
  if (!strcmp(k, "led")) { cfg.ledEffect = iv % LED_EFFECT_COUNT; ledsRemote(2); }
  else if (!strcmp(k, "px")) {             // px=i,RRGGBB  jedna LED
    char *c = strchr(v, ',');
    if (c) ledsRemotePixel(iv, strtoul(c + 1, nullptr, 16));
    return;
  }
  else if (!strcmp(k, "pxa")) {            // pxa=RRGGBB,RRGGBB,...  všechny LED
    char *p = v;
    for (int i = 0; i < LED_COUNT && p && *p; i++) {
      ledsRemotePixel(i, strtoul(p, nullptr, 16));
      p = strchr(p, ',');
      if (p) p++;
    }
    return;
  }
  else if (!strcmp(k, "lrel")) { ledsRemote(0); return; }   // vrátit LED desce
  else if (!strcmp(k, "bri")) cfg.ledBright = constrain(iv, 5, 100);
  else if (!strcmp(k, "spd")) cfg.ledSpeed = constrain(iv, 0, 4);
  else if (!strcmp(k, "ledn")) { cfg.ledCount = iv == 1 ? 1 : LED_COUNT; settingsSaveLater(); }   // počet LED na desce (1 = starší)
  else if (!strcmp(k, "col")) { cfg.ledColor = strtoul(v, nullptr, 16) & 0xFFFFFF; cfg.ledEffect = 17; ledsRemote(2); }
  else if (!strcmp(k, "vib")) vibrate(constrain(iv, 20, 1500));
  else if (!strcmp(k, "beep")) tonePlay(constrain(iv, 100, 5000), 150, 70);
  else if (!strcmp(k, "song")) musicPlay(iv);
  else if (!strcmp(k, "app")) { if (iv >= 0 && iv < APP_COUNT) appOpenIndex(iv); }
  else if (!strcmp(k, "ppg")) {
    teleLed = constrain(iv, 0, 3);
    if (teleLed == 1 || teleLed == 2) cfg.ppgIR = teleLed == 2;
    if (appCurrent() == &A_PPG) signalsSetPpgLed(teleLed == 3 ? 3 : (teleLed ? 1 : 0));
    else signalsSetPpgLed(teleLed == 3 ? 3 : (teleLed ? 1 : 0));
  }
  else if (!strcmp(k, "cal")) {           // kalibrace SpO2: aktuální R odpovídá zadané hodnotě
    if (spo2Calibrate(iv)) uiToast("SpO2 zkalibrováno");
  }
  else if (!strcmp(k, "spo2k")) {         // přímé nastavení sklonu (ladicí konzole)
    float fv = atof(v);
    if (fv > 3 && fv < 40) {
      cfg.spo2K = fv;
      if (sig.spo2R > 0) sig.spo2 = spo2FromR(sig.spo2R);
    }
  }
  else if (!strcmp(k, "msg")) {
    urlDecode(v);
    strncpy(remoteMsg, v, sizeof(remoteMsg) - 1);
    remoteMsg[sizeof(remoteMsg) - 1] = 0;
    remoteMsgUntil = millis() + 4000;
    sfxOk();
    vibrate(80);
    return;
  }
  settingsSaveLater();
}

static void handleCmd(char *q) {
  char *save = nullptr;
  for (char *kv = strtok_r(q, "&", &save); kv; kv = strtok_r(nullptr, "&", &save)) {
    char *eq = strchr(kv, '=');
    if (!eq) continue;
    *eq = 0;
    applyCmd(kv, eq + 1);
  }
}

void telemetryCmd(char *q) { handleCmd(q); }

static void sendInfo(WiFiClient &c) {
  int n = snprintf(jbuf, sizeof(jbuf), "{\"name\":\"%s\",\"fw\":\"%s\",\"ppg\":%u,\"effect\":%u,\"bright\":%u,\"speed\":%u,\"colorFx\":17,\"effects\":[",
                   ssid, FW_VERSION, teleLed, cfg.ledEffect, cfg.ledBright, cfg.ledSpeed);
  for (int i = 0; i < LED_EFFECT_COUNT; i++) n += snprintf(jbuf + n, sizeof(jbuf) - n, "%s\"%s\"", i ? "," : "", LED_EFFECT_NAMES[i]);
  n += snprintf(jbuf + n, sizeof(jbuf) - n, "],\"songs\":[");
  for (int i = 0; i < musicSongCount(); i++) n += snprintf(jbuf + n, sizeof(jbuf) - n, "%s\"%s\"", i ? "," : "", musicSongName(i));
  n += snprintf(jbuf + n, sizeof(jbuf) - n, "],\"apps\":[");
  for (int i = 0; i < APP_COUNT; i++) n += snprintf(jbuf + n, sizeof(jbuf) - n, "%s\"%s\"", i ? "," : "", APPS[i]->name());
  n += snprintf(jbuf + n, sizeof(jbuf) - n, "]}");
  sendText(c, 200, "application/json; charset=utf-8", jbuf, n);
}

static void handleRequest(Pending &p) {
  // "GET /cesta?dotaz HTTP/1.1"
  char *sp1 = strchr(p.req, ' ');
  if (!sp1) { p.c.stop(); return; }
  char *path = sp1 + 1;
  char *sp2 = strchr(path, ' ');
  if (sp2) *sp2 = 0;
  char *q = strchr(path, '?');
  if (q) *q++ = 0;
  if (!strcmp(path, "/") || !strcmp(path, "/index.html")) {
    sendText(p.c, 200, "text/html; charset=utf-8", WEB_PAGE, sizeof(WEB_PAGE) - 1);
  } else if (!strcmp(path, "/events")) {
    const char *h = "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\nConnection: keep-alive\r\nAccess-Control-Allow-Origin: *\r\n\r\nretry: 1000\n\n";
    sendAll(p.c, h, strlen(h));
    int slot = -1;
    for (int i = 0; i < 3; i++) if (!sse[i].used) { slot = i; break; }
    if (slot < 0) { sse[0].c.stop(); slot = 0; }
    sse[slot].c = p.c;
    sse[slot].used = true;
    sse[slot].stalls = 0;
    p.used = false;     // klient zůstává otevřený v seznamu SSE
    return;
  } else if (!strcmp(path, "/cmd")) {
    if (q) handleCmd(q);
    sendText(p.c, 200, "text/plain", "OK", 2);
  } else if (!strcmp(path, "/info")) {
    sendInfo(p.c);
  } else if (!strcmp(path, "/favicon.ico")) {
    sendText(p.c, 204, "text/plain", "", 0);
  } else {
    redirect(p.c);       // detekce captive portálu (Android, iOS, Windows) -> naše stránka
  }
  p.c.stop();
  p.used = false;
}

// ------------------------------------------------------------ SSE snímek
static int jsonArr(char *o, size_t cap, const char *key, const Ring16 &r, uint32_t from, uint32_t to, int step) {
  int n = snprintf(o, cap, "\"%s\":[", key);
  bool first = true;
  for (uint32_t i = from; i < to; i += step) {
    n += snprintf(o + n, cap - n, first ? "%d" : ",%d", r.at(i));
    first = false;
    if ((size_t)n > cap - 16) break;
  }
  n += snprintf(o + n, cap - n, "],");
  return n;
}

static void sendFrame() {
  uint32_t w = sampleIndex();
  if (w - lastIdx > 100) lastIdx = w - 100;
  uint32_t from = lastIdx;
  // zarovnání na 5 kvůli decimaci obálky EMG
  int n = snprintf(jbuf, sizeof(jbuf), "data: {\"t\":%lu,", (unsigned long)millis());
  n += jsonArr(jbuf + n, sizeof(jbuf) - n, "p", rPpg, from, w, 1);
  n += jsonArr(jbuf + n, sizeof(jbuf) - n, "b", rEcg, from, w, 1);
  n += jsonArr(jbuf + n, sizeof(jbuf) - n, "m", rEmg, from - (from % 5), w, 5);
  lastIdx = w;
  n += snprintf(jbuf + n, sizeof(jbuf) - n,
                "\"hr\":%.1f,\"hc\":%lu,\"er\":%.1f,\"ec\":%lu,\"lo\":%d,\"f\":%d,\"s\":%d,\"ep\":%.3f,"
                "\"tr\":%u,\"tt\":%d,\"th\":%u,\"im\":%d,",
                ppgBeat.bpm, (unsigned long)ppgBeat.count, ecgBeat.bpm, (unsigned long)ecgBeat.count, sig.leadOff,
                sig.ppgFinger, sig.ppgSettling, sig.emgPct, touch.raw, touch.touched, touch.thrOn, imu.present);
  if (imu.present)
    n += snprintf(jbuf + n, sizeof(jbuf) - n, "\"a\":[%.3f,%.3f,%.3f],\"o\":[%.1f,%.1f,%.1f],\"st\":%lu,",
                  imu.ax, imu.ay, imu.az, imu.roll, imu.pitch, imu.yaw, (unsigned long)imu.steps);
  n += snprintf(jbuf + n, sizeof(jbuf) - n, "\"o2\":%.1f,\"rr\":%.3f,\"ph\":%u,\"pb\":%u,\"pm\":%u,\"ir\":%d,\"pl\":%u,",
                sig.spo2, sig.spo2R, sig.spo2Phase, sig.spo2Beats, sig.spo2Msg, sig.ppgLedIr, teleLed);
  n += snprintf(jbuf + n, sizeof(jbuf) - n, "\"lr\":%u,\"l\":[%lu,%lu,%lu,%lu,%lu]}\n\n", ledsRemoteMode(),
                (unsigned long)ledOut[0], (unsigned long)ledOut[1], (unsigned long)ledOut[2], (unsigned long)ledOut[3], (unsigned long)ledOut[4]);
  for (auto &s : sse) {
    if (!s.used) continue;
    if (!s.c.connected()) { s.c.stop(); s.used = false; continue; }
    // neblokující odeslání: pomalý / uspaný telefon nesmí zastavit desku
    int r = send(s.c.fd(), jbuf, n, MSG_DONTWAIT);
    if (r == n) { s.stalls = 0; sentBytes += n; }
    else if (r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) { if (++s.stalls > 75) { s.c.stop(); s.used = false; } }
    else { s.c.stop(); s.used = false; }   // částečný zápis rozbije proud – prohlížeč se sám připojí znovu
  }
}

void telemetryLoop() {
  if (!on) return;
  dns.processNextRequest();
  WiFiClient nc = server.accept();
  if (nc) {
    int slot = -1;
    for (int i = 0; i < 4; i++) if (!pend[i].used) { slot = i; break; }
    if (slot < 0) nc.stop();
    else { pend[slot].c = nc; pend[slot].n = 0; pend[slot].t0 = millis(); pend[slot].used = true; }
  }
  for (auto &p : pend) {
    if (!p.used) continue;
    while (p.c.available() && p.n < sizeof(p.req) - 1) p.req[p.n++] = p.c.read();
    p.req[p.n] = 0;
    if (strstr(p.req, "\r\n\r\n") || p.n >= sizeof(p.req) - 1) handleRequest(p);
    else if (millis() - p.t0 > 3000 || !p.c.connected()) { p.c.stop(); p.used = false; }
  }
  // přísvit PPG pro telemetrii (mimo aplikace, které LED řídí samy)
  uint8_t ncl = telemetryClients();
  bool own = appCurrent() == &A_PPG || appCurrent() == &A_HAPTIC;
  // v aplikaci Telemetrie svítí přísvit i bez připojeného mobilu, aby výpadek WiFi nepřerušil měření
  bool inTele = appCurrent() == &A_TELE;
  if ((ncl || inTele) && !own) {
    uint8_t want = teleLed == 3 ? 3 : (teleLed ? 1 : 0);
    if (teleLed == 1 || teleLed == 2) cfg.ppgIR = teleLed == 2;
    if (signalsPpgLedMode() != want) signalsSetPpgLed(want);
  } else if (!ncl && (prevClients || prevInTele) && !own) signalsSetPpgLed(0);
  prevInTele = inTele;
  if (!ncl && prevClients) ledsRemote(0);   // poslední mobil odešel -> LED zpět desce
  prevClients = ncl;
  if (millis() - lastFrameMs >= 40) {
    lastFrameMs = millis();
    if (telemetryClients()) sendFrame();
    else lastIdx = sampleIndex();
  }
}
