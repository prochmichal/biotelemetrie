// =====================================================================
//  Biotelemetrie_Obnova – záchranný firmware desky Biotelemetrie
//
//  Běží z oddílu "obnova" (0x290000), kam studentské nahrávání z Arduino IDE
//  nezasahuje. Spustí se:
//   - podržením BOOT 10 s v programu s #include <Biotelemetrie.h> (demo, studenti),
//   - z webové stránky pro obnovu desky.
//  Připojí se k WiFi, stáhne z GitHubu nejnovější demo a nahraje ho do app0.
//  Je-li na GitHubu novější verze obnovy (např. s další WiFi), nejdřív
//  aktualizuje sama sebe.
//
//  WiFi: seznam napevno (wifi_secrets.h, na GitHubu ze secretu OBNOVA_WIFI)
//  + až 6 sítí přidaných mobilem (deska vytvoří WiFi Biotelemetrie-XXXX)
//  nebo přes sériovou konzoli.
//
//  Instalace z Arduino IDE: deska "ESP32 Dev Module", nahrát tento sketch.
//  Program se po startu sám zkopíruje do oddílu "obnova" a pak stáhne demo.
//
//  Ovládání: BTN1 (horní) / BTN2 (dolní), sériová konzole 115200:
//    !wifi+=NAZEV;HESLO   přidat síť        !wifi-=NAZEV   odebrat síť
//    !site   výpis sítí   !url=ADRESA (prázdné = GitHub)
//    !znovu  !zpet  !wifi (nastavení mobilem)  !info
// =====================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Update.h>
#include <Preferences.h>
#include <U8g2lib.h>
#include <Adafruit_NeoPixel.h>
#include <esp_ota_ops.h>
#include <esp_flash.h>
#include <Biotelemetrie.h>
#include <biotel_flash.h>

#if __has_include("wifi_secrets.h")
#include "wifi_secrets.h"  // seznam sítí napevno – soubor není v gitu
#endif
#if __has_include("obnova_id.h")
#include "obnova_id.h"     // ID buildu z GitHub Actions (pro samoaktualizaci)
#endif
#ifndef OBNOVA_ID
#define OBNOVA_ID "local"  // lokální build se sám neaktualizuje
#endif

#define OBNOVA_VERSION "1.3"
#define DEFAULT_URL    "https://github.com/prochmichal/biotelemetrie/releases/latest/download/"
#define DEMO_FILE      "biotelemetrie_demo.bin"
#define VER_FILE       "version.txt"
#define OBNOVA_FILE    "biotelemetrie_obnova.bin"
#define ID_FILE        "obnova_id.txt"
#define MAX_SITI       6

enum Akce { NIC, ZNOVU, ZPET, WIFI };  // musí být před první funkcí (prototypy Arduina)

// Podle této značky hlídač BOOT pozná platný záchranný firmware. Neměnit!
extern "C" __attribute__((used)) const char BIOTEL_OBNOVA_MARKER[] = "BIOTEL-OBNOVA-IMG-v1";

// Jádro Arduino nepotvrdí platnost obrazu samo. Když se nová (stažená) obnova
// z app0 nedokáže nainstalovat, bootloader se po resetu vrátí ke staré.
extern "C" bool verifyRollbackLater() { return true; }

// Sada kořenových certifikátů zabudovaná v ESP-IDF (pro HTTPS na GitHub)
extern const uint8_t crt_bundle_start[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t crt_bundle_end[] asm("_binary_x509_crt_bundle_end");

// Jádro 3.2.0: NetworkClientSecure::stop() vynuluje kontext TLS i s odkazem
// na sadu certifikátů. Druhé spojení (GitHub přesměruje stahování na
// release-assets.githubusercontent.com) pak skončí chybou "No CA Chain"
// a HTTPClient hlásí "connection refused". Sada se proto připojí znovu
// před každým spojením.
class TlsKlient : public NetworkClientSecure {
public:
  using NetworkClientSecure::connect;
  int connect(const char *host, uint16_t port, int32_t timeout) override {
    attach_ssl_certificate_bundle(sslclient.get(), true);
    return NetworkClientSecure::connect(host, port, timeout);
  }
};

struct Sit { const char *ssid; const char *pass; };
static const Sit SITE_NAPEVNO[] = {
#ifdef OBNOVA_WIFI_LIST
  OBNOVA_WIFI_LIST,
#endif
  {nullptr, nullptr}};

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);
Adafruit_NeoPixel leds(5, PIN_LED, NEO_GRB + NEO_KHZ800);
Preferences prefs;
WebServer server(80);
DNSServer dns;

String nvsSsid[MAX_SITI], nvsPass[MAX_SITI], cfgUrl;
bool portalBezi = false, portalUlozeno = false;

// ---------------------------------------------------------------- displej, LED
void hlavicka() {
  u8g2.setDrawColor(1);
  u8g2.drawBox(0, 0, 128, 12);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_helvB08_te);
  u8g2.drawUTF8(3, 10, "OBNOVA DEMA");
  u8g2.drawUTF8(127 - u8g2.getUTF8Width("v" OBNOVA_VERSION), 10, "v" OBNOVA_VERSION);
  u8g2.setDrawColor(1);
}

void obrazovka(const String &a, const String &b = "", const String &c = "", const String &d = "") {
  u8g2.clearBuffer();
  hlavicka();
  u8g2.setFont(u8g2_font_helvR08_te);
  u8g2.drawUTF8(0, 24, a.c_str());
  u8g2.drawUTF8(0, 36, b.c_str());
  u8g2.drawUTF8(0, 48, c.c_str());
  u8g2.drawUTF8(0, 61, d.c_str());
  u8g2.sendBuffer();
}

void ledy(uint8_t r, uint8_t g, uint8_t b, int pocet = 5) {
  for (int i = 0; i < 5; i++) leds.setPixelColor(i, i < pocet ? leds.Color(r, g, b) : 0);
  leds.show();
}

void stav(const char *s) { Serial.printf("#OBN %s\n", s); }

// ---------------------------------------------------------------- uložené sítě
void nactiNastaveni() {
  for (int i = 0; i < MAX_SITI; i++) {
    nvsSsid[i] = prefs.getString(("s" + String(i)).c_str(), "");
    nvsPass[i] = prefs.getString(("p" + String(i)).c_str(), "");
  }
  cfgUrl = prefs.getString("url", "");
}

void ulozNastaveni() {
  for (int i = 0; i < MAX_SITI; i++) {
    prefs.putString(("s" + String(i)).c_str(), nvsSsid[i]);
    prefs.putString(("p" + String(i)).c_str(), nvsPass[i]);
  }
  prefs.putString("url", cfgUrl);
}

bool odeberSit(const String &s) {
  for (int i = 0; i < MAX_SITI; i++) {
    if (!nvsSsid[i].equalsIgnoreCase(s)) continue;   // velikost písmen v názvu sítě nerozhoduje
    for (int j = i; j < MAX_SITI - 1; j++) { nvsSsid[j] = nvsSsid[j + 1]; nvsPass[j] = nvsPass[j + 1]; }
    nvsSsid[MAX_SITI - 1] = nvsPass[MAX_SITI - 1] = "";
    return true;
  }
  return false;
}

void pridejSit(const String &s, const String &p) {  // nová/změněná síť jde na začátek seznamu
  odeberSit(s);
  for (int j = MAX_SITI - 1; j > 0; j--) { nvsSsid[j] = nvsSsid[j - 1]; nvsPass[j] = nvsPass[j - 1]; }
  nvsSsid[0] = s;
  nvsPass[0] = p;
  ulozNastaveni();
}

int pocetZnamychSiti() {
  int n = 0;
  for (int i = 0; i < MAX_SITI; i++) n += nvsSsid[i].length() > 0;
  for (int i = 0; SITE_NAPEVNO[i].ssid; i++) n++;
  return n;
}

void vypisSite() {
  for (int i = 0; i < MAX_SITI; i++)
    if (nvsSsid[i].length()) Serial.printf("#OBN sit (pridana) %s\n", nvsSsid[i].c_str());
  for (int i = 0; SITE_NAPEVNO[i].ssid; i++) Serial.printf("#OBN sit (napevno) %s\n", SITE_NAPEVNO[i].ssid);
}

// ---------------------------------------------------------------- vstupy
struct Tl { uint8_t pin; bool dole; uint32_t t; };
Tl tl[2] = {{PIN_BTN1, false, 0}, {PIN_BTN2, false, 0}};

int tlacitko() {  // 0 = BTN1, 1 = BTN2 (nový stisk), -1 = nic
  for (int i = 0; i < 2; i++) {
    bool d = digitalRead(tl[i].pin) == LOW;
    if (d != tl[i].dole && millis() - tl[i].t > 40) {
      tl[i].dole = d;
      tl[i].t = millis();
      if (d) return i;
    }
  }
  return -1;
}

bool app0Platny() { return biotel::imageValid(BIOTEL_APP0_ADDR, BIOTEL_APP0_SIZE); }

String radek;
Akce konzole() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (radek.length() < 200) radek += c; continue; }
    String r = radek;
    radek = "";
    r.trim();
    if (r.startsWith("!wifi+=")) {
      int d = r.indexOf(';');
      String s = d < 0 ? r.substring(7) : r.substring(7, d);
      if (s.length()) { pridejSit(s, d < 0 ? "" : r.substring(d + 1)); Serial.printf("#OBN pridana sit %s\n", s.c_str()); }
    } else if (r.startsWith("!wifi-=")) {
      bool ok = odeberSit(r.substring(7));
      ulozNastaveni();
      Serial.printf("#OBN odebrani site: %s\n", ok ? "OK" : "nenalezena");
    } else if (r == "!site") vypisSite();
    else if (r.startsWith("!url=")) { cfgUrl = r.substring(5); ulozNastaveni(); Serial.println("#OBN url ulozeno"); }
    else if (r == "!znovu") return ZNOVU;
    else if (r == "!zpet") return ZPET;
    else if (r == "!wifi") return WIFI;
    else if (r == "!info") {
      Serial.printf("#OBN obnova v%s id=%s url=%s wifi=%d ip=%s app0=%d\n", OBNOVA_VERSION, OBNOVA_ID,
                    cfgUrl.length() ? cfgUrl.c_str() : DEFAULT_URL, WiFi.status() == WL_CONNECTED,
                    WiFi.localIP().toString().c_str(), app0Platny());
      vypisSite();
    }
  }
  return NIC;
}

// Čeká ms milisekund; obsluhuje portál, konzoli a tlačítka (btn1/btn2 = jejich akce).
Akce cekej(uint32_t ms, Akce btn1 = NIC, Akce btn2 = NIC) {
  uint32_t t0 = millis();
  do {
    if (portalBezi) { dns.processNextRequest(); server.handleClient(); }
    Akce a = konzole();
    if (a != NIC) return a;
    int t = tlacitko();
    if (t == 0 && btn1 != NIC) return btn1;
    if (t == 1 && btn2 != NIC) return btn2;
    delay(5);
  } while (millis() - t0 < ms);
  return NIC;
}

// ESP32 při restartu čte IO0 – kdyby bylo BOOT ještě držené, skončil by v režimu stahování.
void restartBezpecne() {
  uint32_t t0 = millis();
  while (digitalRead(PIN_BOOT) == LOW && millis() - t0 < 30000) delay(20);
  delay(150);
  ESP.restart();
}

void zpet() {
  if (!app0Platny()) {
    stav("zpet: app0 neplatny");
    obrazovka("Na desce není jiný", "platný program.", "", "Pokračuji obnovou...");
    ledy(40, 0, 0);
    delay(2500);
    return;
  }
  stav("zpet do app0");
  obrazovka("Vracím se", "k původnímu programu...");
  ledy(0, 0, 0);
  biotel::selectSlot(0);
  delay(600);
  restartBezpecne();
}

// ---------------------------------------------------------------- instalace z app0
// Obnova běží z app0 (nahraná z Arduino IDE, nebo právě stažená nová verze)
// -> zkopíruje se do oddílu obnova.
bool samaInstalace() {
  uint32_t len = 0;
  if (!biotel::imageValid(BIOTEL_APP0_ADDR, BIOTEL_APP0_SIZE, &len) || len > BIOTEL_OBNOVA_SIZE) return false;
  uint32_t mazat = (len + 0xFFF) & ~0xFFFu;
  if (esp_flash_erase_region(NULL, BIOTEL_OBNOVA_ADDR, mazat) != ESP_OK) return false;
  static uint8_t buf[4096];
  for (uint32_t off = 0; off < len; off += sizeof buf) {
    uint32_t n = min<uint32_t>(len - off, sizeof buf);
    if (esp_flash_read(NULL, buf, BIOTEL_APP0_ADDR + off, n) != ESP_OK) return false;
    if (esp_flash_write(NULL, buf, BIOTEL_OBNOVA_ADDR + off, n) != ESP_OK) return false;
  }
  return biotel::obnovaValid();
}

// ---------------------------------------------------------------- WiFi
bool pripojWifi(bool &chceWifi) {
  // kandidáti: přidané sítě (nejnovější první) + sítě napevno, bez duplicit
  const int MAXK = MAX_SITI + 16;
  String ks[MAXK], kp[MAXK];
  int n = 0;
  auto pridat = [&](const String &s, const String &p) {
    if (!s.length() || n >= MAXK) return;
    for (int i = 0; i < n; i++)
      if (ks[i].equalsIgnoreCase(s)) return;
    ks[n] = s;
    kp[n] = p;
    n++;
  };
  for (int i = 0; i < MAX_SITI; i++) pridat(nvsSsid[i], nvsPass[i]);
  for (int i = 0; SITE_NAPEVNO[i].ssid; i++) pridat(SITE_NAPEVNO[i].ssid, SITE_NAPEVNO[i].pass);
  if (!n) return false;

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  obrazovka("Hledám známé WiFi sítě...");
  ledy(0, 0, 30);
  int nalez = WiFi.scanNetworks();
  int sila[MAXK];
  bool nejakaVidet = false;
  // název se porovnává bez ohledu na velikost písmen (TUONET-IoT = tuonet-iot);
  // připojuje se pak pod přesným názvem, který síť vysílá
  for (int i = 0; i < n; i++) {
    sila[i] = -1000;
    for (int j = 0; j < nalez; j++)
      if (WiFi.SSID(j).equalsIgnoreCase(ks[i]) && WiFi.RSSI(j) > sila[i]) {
        sila[i] = WiFi.RSSI(j);
        ks[i] = WiFi.SSID(j);
      }
    nejakaVidet |= sila[i] > -1000;
  }
  WiFi.scanDelete();
  // pořadí: viditelné podle síly signálu; když není vidět žádná, zkusí všechny (skrytá SSID)
  int poradi[MAXK];
  for (int i = 0; i < n; i++) poradi[i] = i;
  for (int i = 0; i < n; i++)
    for (int j = i + 1; j < n; j++)
      if (sila[poradi[j]] > sila[poradi[i]]) { int t = poradi[i]; poradi[i] = poradi[j]; poradi[j] = t; }

  for (int k = 0; k < n; k++) {
    int i = poradi[k];
    if (nejakaVidet && sila[i] == -1000) break;
    Serial.printf("#OBN pripojuji k %s (%d dBm)\n", ks[i].c_str(), sila[i]);
    WiFi.begin(ks[i].c_str(), kp[i].c_str());
    uint32_t t0 = millis();
    int krok = 0;
    while (millis() - t0 < 20000) {
      if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("#OBN wifi OK %s\n", WiFi.localIP().toString().c_str());
        return true;
      }
      String tecky = String("....").substring(0, krok % 4 + 1);
      obrazovka("Připojuji k WiFi" + tecky, "\"" + ks[i] + "\"", "", "BTN1 = jiná WiFi (mobilem)");
      for (int q = 0; q < 5; q++) leds.setPixelColor(q, q == krok % 5 ? leds.Color(0, 0, 60) : 0);
      leds.show();
      krok++;
      Akce a = cekej(300, WIFI, NIC);
      if (a == WIFI) { chceWifi = true; WiFi.disconnect(true); return false; }
      if (a == ZPET) zpet();
    }
    WiFi.disconnect(true);
    delay(200);
  }
  return false;
}

String html(const String &s) {
  String o;
  for (char c : s) {
    if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '&') o += "&amp;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

String volbySiti;

void webKoren() {
  String h = F("<!DOCTYPE html><html lang=cs><head><meta charset=utf-8>"
               "<meta name=viewport content='width=device-width,initial-scale=1'>"
               "<title>Biotelemetrie – WiFi</title><style>"
               "body{font-family:system-ui,sans-serif;max-width:420px;margin:24px auto;padding:0 16px}"
               "input,select,button{width:100%;font-size:18px;padding:10px;margin:6px 0 16px;box-sizing:border-box}"
               "button{background:#08a;color:#fff;border:0;border-radius:8px}"
               "</style></head><body><h2>Obnova dema – WiFi</h2>"
               "<p>Vyber síť, přes kterou si deska stáhne demo z internetu. "
               "Deska si ji zapamatuje.</p>"
               "<form method=post action=/ulozit><label>Síť</label><select name=s>");
  h += volbySiti;
  h += F("</select><label>…nebo napiš název sítě ručně</label><input name=m>"
         "<label>Heslo</label><input name=p type=password>"
         "<button type=submit>Uložit a připojit</button></form></body></html>");
  server.send(200, "text/html; charset=utf-8", h);
}

void webUlozit() {
  String s = server.arg("m");
  s.trim();
  if (!s.length()) s = server.arg("s");
  if (!s.length()) { server.send(400, "text/plain; charset=utf-8", "Chybí název sítě."); return; }
  pridejSit(s, server.arg("p"));
  portalUlozeno = true;
  server.send(200, "text/html; charset=utf-8",
              "<!DOCTYPE html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
              "<h2>Uloženo</h2><p>Deska se teď připojí k síti <b>" + html(s) +
              "</b> a stáhne demo. Tuhle stránku můžeš zavřít.</p>");
}

void webPresmeruj() {
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

String nazevAP() {
  uint8_t m[6];
  WiFi.macAddress(m);
  char b[32];
  snprintf(b, sizeof b, "Biotelemetrie-%02X%02X", m[4], m[5]);
  return b;
}

void portal() {
  String ap = nazevAP();
  stav("portal");
  obrazovka("Hledám WiFi sítě...");
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP_STA);
  int n = WiFi.scanNetworks();
  volbySiti = "";
  bool pouzito[64] = {false};  // seřadit podle síly signálu, bez duplicit
  for (int k = 0; k < n && k < 64; k++) {
    int best = -1;
    for (int i = 0; i < n && i < 64; i++)
      if (!pouzito[i] && (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best))) best = i;
    pouzito[best] = true;
    String s = WiFi.SSID(best);
    if (!s.length() || volbySiti.indexOf(">" + html(s) + "<") >= 0) continue;
    volbySiti += "<option value=\"" + html(s) + "\">" + html(s) + "</option>";
  }
  WiFi.scanDelete();
  WiFi.softAP(ap.c_str());
  delay(100);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());
  server.begin();
  portalBezi = true;
  portalUlozeno = false;
  bool znameSite = pocetZnamychSiti() > 0;
  uint32_t krok = 0;
  while (!portalUlozeno) {
    obrazovka("Nastav WiFi mobilem:", "1) připoj se k síti", ap,
              znameSite ? "2) 192.168.4.1  BTN1=znovu" : "2) otevři 192.168.4.1");
    uint8_t v = 10 + 30 * ((krok++ % 10) < 5);
    ledy(v, 0, v);
    Akce a = cekej(500, znameSite ? ZNOVU : NIC, ZPET);
    if (a == ZNOVU && znameSite) break;
    if (a == ZPET) zpet();
  }
  cekej(1500);  // ať odpověď stihne dojít do mobilu
  portalBezi = false;
  server.stop();
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
}

// ---------------------------------------------------------------- stahování
bool httpZacni(HTTPClient &http, NetworkClientSecure &tls, NetworkClient &tcp, const String &url) {
  bool https = url.startsWith("https://");
  if (https) tls.setCACertBundle(crt_bundle_start, crt_bundle_end - crt_bundle_start);
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setConnectTimeout(15000);
  http.setTimeout(20000);
  return https ? http.begin(tls, url) : http.begin(tcp, url);
}

String stahniText(const String &url) {
  TlsKlient tls;
  NetworkClient tcp;
  HTTPClient http;
  String v;
  if (httpZacni(http, tls, tcp, url) && http.GET() == HTTP_CODE_OK) v = http.getString();
  http.end();
  v.trim();
  if (v.length() > 40) v = v.substring(0, 40);
  return v;
}

void kresliPrubeh(const String &titulek, uint32_t hotovo, uint32_t celkem) {
  int pct = celkem ? (int)((uint64_t)hotovo * 100 / celkem) : 0;
  u8g2.clearBuffer();
  hlavicka();
  u8g2.setFont(u8g2_font_helvR08_te);
  u8g2.drawUTF8(0, 24, titulek.c_str());
  u8g2.drawFrame(0, 30, 128, 12);
  u8g2.drawBox(2, 32, 124 * pct / 100, 8);
  char s[40];
  snprintf(s, sizeof s, "%d %%   %lu / %lu kB", pct, (unsigned long)(hotovo / 1024), (unsigned long)(celkem / 1024));
  u8g2.drawUTF8(0, 54, s);
  u8g2.sendBuffer();
  for (int i = 0; i < 5; i++) {
    int f = pct * 5 - i * 100;  // 0..100 pro i-tou LED
    f = f < 0 ? 0 : (f > 100 ? 100 : f);
    leds.setPixelColor(i, leds.Color(0, f * 25 / 100, f * 70 / 100));
  }
  leds.show();
}

// Stáhne obraz aplikace z url do app0 a nastaví ho jako spouštěný.
bool stahniDoApp0(const String &url, const String &titulek, String &chyba) {
  TlsKlient tls;
  NetworkClient tcp;
  HTTPClient http;
  if (!httpZacni(http, tls, tcp, url)) { chyba = "špatná adresa"; return false; }
  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    chyba = code < 0 ? http.errorToString(code) : "HTTP " + String(code);
    http.end();
    return false;
  }
  int len = http.getSize();
  if (len <= 0 || len > BIOTEL_APP0_SIZE) {
    chyba = "neplatná velikost " + String(len);
    http.end();
    return false;
  }
  Serial.printf("#OBN stahuji %s (%d B)\n", url.c_str(), len);
  if (!Update.begin(len, U_FLASH)) {
    chyba = Update.errorString();
    http.end();
    return false;
  }
  NetworkClient *st = http.getStreamPtr();
  static uint8_t buf[4096];
  int hotovo = 0, posl = -1;
  uint32_t data = millis();
  kresliPrubeh(titulek, 0, len);
  while (hotovo < len) {
    int k = st->available();
    if (k > 0) {
      int n = st->read(buf, min<int>(k, sizeof buf));
      if (n <= 0) continue;
      if (Update.write(buf, n) != (size_t)n) { chyba = Update.errorString(); break; }
      hotovo += n;
      data = millis();
      int pct = (int)((int64_t)hotovo * 100 / len);
      if (pct != posl) { posl = pct; kresliPrubeh(titulek, hotovo, len); }
    } else {
      if (!st->connected()) { chyba = "spojení ukončeno"; break; }
      if (millis() - data > 20000) { chyba = "spojení se zastavilo"; break; }
      delay(2);
    }
  }
  http.end();
  if (hotovo != len) {
    Update.abort();
    if (!chyba.length()) chyba = "stahování přerušeno";
    return false;
  }
  if (!Update.end()) {  // ověří obraz (SHA-256) a nastaví ho jako spouštěný
    chyba = Update.errorString();
    return false;
  }
  return true;
}

String zakladniUrl() {
  String base = cfgUrl.length() ? cfgUrl : String(DEFAULT_URL);
  if (!base.endsWith("/")) base += "/";
  return base;
}

// Je na GitHubu jiná verze obnovy? Pak ji stáhne do app0 a restartuje se do ní
// (nová obnova se z app0 sama nainstaluje do svého oddílu a stáhne demo).
void zkusAktualizovatObnovu() {
  if (!strcmp(OBNOVA_ID, "local")) return;
  obrazovka("Kontroluji verzi obnovy...");
  String id = stahniText(zakladniUrl() + ID_FILE);
  Serial.printf("#OBN obnova id: mam %s, GitHub %s\n", OBNOVA_ID, id.c_str());
  if (!id.length() || id == OBNOVA_ID) return;
  String chyba;
  if (!stahniDoApp0(zakladniUrl() + OBNOVA_FILE, "Aktualizuji obnovu", chyba)) {
    Serial.printf("#OBN aktualizace obnovy selhala: %s\n", chyba.c_str());
    return;  // pokračuje se stažením dema starou obnovou
  }
  stav("nova obnova stazena, instaluji");
  obrazovka("Nová obnova stažena,", "instaluji ji...");
  delay(800);
  restartBezpecne();
}

bool stahniDemo(String &chyba, String &verze) {
  obrazovka("Zjišťuji verzi dema...");
  verze = stahniText(zakladniUrl() + VER_FILE);
  if (verze.length() > 20) verze = verze.substring(0, 20);
  Serial.printf("#OBN verze dema '%s' z %s\n", verze.c_str(), zakladniUrl().c_str());
  return stahniDoApp0(zakladniUrl() + DEMO_FILE, "Stahuji demo " + verze, chyba);
}

// ---------------------------------------------------------------- hlavní běh
void setup() {
  Serial.begin(115200);
  pinMode(PIN_BTN1, INPUT);
  pinMode(PIN_BTN2, INPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  for (int p : {PIN_VIBRO, PIN_BUZZER, PIN_PPG_R, PIN_PPG_IR}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  leds.begin();
  leds.setBrightness(60);
  ledy(0, 0, 0);
  u8g2.begin();
  u8g2.setBusClock(400000);
  prefs.begin("biotel_obn", false);
  nactiNastaveni();
  server.on("/", HTTP_GET, webKoren);
  server.on("/ulozit", HTTP_POST, webUlozit);
  server.onNotFound(webPresmeruj);

  const esp_partition_t *run = esp_ota_get_running_partition();
  Serial.printf("\n#OBN Biotelemetrie obnova v%s id=%s, bezi z 0x%06lx, reset=%d (%s)\n", OBNOVA_VERSION,
                OBNOVA_ID, (unsigned long)run->address, (int)esp_reset_reason(), BIOTEL_OBNOVA_MARKER);

  if (run->address == BIOTEL_APP0_ADDR) {
    stav("instalace do oddilu obnova");
    obrazovka("Instaluji záchranný", "firmware do oddílu", "\"obnova\"...");
    ledy(40, 30, 0);
    if (samaInstalace() && biotel::prepareObnova()) {
      stav("instalace OK");
      obrazovka("Záchranný firmware", "je nainstalovaný.", "", "Teď stáhnu demo...");
      ledy(0, 60, 0);
      delay(1500);
      restartBezpecne();
    }
    stav("instalace SELHALA");
    obrazovka("Instalace selhala.", "Resetuj desku, nebo", "použij webovou", "obnovu desky.");
    ledy(60, 0, 0);
    for (;;) delay(1000);
  }
  if (run->address != BIOTEL_OBNOVA_ADDR) {
    obrazovka("Obnova běží", "ze špatného místa.", "Použij webovou", "obnovu desky.");
    ledy(60, 0, 0);
    for (;;) delay(1000);
  }
}

void loop() {
  bool lzeZpet = app0Platny();
  bool chceWifi = false;
  ledy(0, 20, 20);
  for (int s = 5; s > 0; s--) {
    obrazovka("Za " + String(s) + " s stáhnu nejnovější", "demo z internetu.", "BTN1 = nastavit WiFi",
              lzeZpet ? "BTN2 = zpět k programu" : "");
    Akce a = cekej(1000, WIFI, lzeZpet ? ZPET : NIC);
    if (a == ZPET) zpet();
    if (a == WIFI) { chceWifi = true; break; }
    if (a == ZNOVU) break;
  }

  for (;;) {
    if (chceWifi || !pripojWifi(chceWifi)) {
      chceWifi = false;
      portal();
      continue;
    }
    zkusAktualizovatObnovu();
    String chyba, verze;
    stav("stahuji demo");
    if (stahniDemo(chyba, verze)) {
      stav("HOTOVO");
      obrazovka("Hotovo!", "Demo " + verze + " je nahrané.", "", "Spouštím ho...");
      ledy(0, 80, 0);
      digitalWrite(PIN_VIBRO, HIGH);
      delay(250);
      digitalWrite(PIN_VIBRO, LOW);
      delay(1200);
      restartBezpecne();
    }
    Serial.printf("#OBN CHYBA %s\n", chyba.c_str());
    ledy(70, 0, 0);
    lzeZpet = app0Platny();
    Akce a = NIC;
    for (int s = 30; s > 0 && a == NIC; s--) {
      obrazovka("Stažení se nepovedlo:", chyba, "BTN1 = znovu (za " + String(s) + " s)",
                lzeZpet ? "BTN2 = zpět k programu" : "BTN2 = nastavit WiFi");
      a = cekej(1000, ZNOVU, lzeZpet ? ZPET : WIFI);
    }
    if (a == ZPET) zpet();
    if (a == WIFI) chceWifi = true;
  }
}
