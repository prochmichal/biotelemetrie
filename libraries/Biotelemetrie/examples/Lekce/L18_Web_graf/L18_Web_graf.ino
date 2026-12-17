// =====================================================================
//  Lekce 18 – Živá data v prohlížeči
//  Deska posílá na adrese /data naměřené hodnoty ve formátu JSON.
//  Webová stránka si je každých 200 ms stáhne (JavaScript fetch) a kreslí
//  živý graf pulzu na <canvas>. Tlačítky na stránce měníš barvu LED.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>    // názvy pinů, pripojWifi(), ppg, osyDesky()
#include <WiFi.h>
#include <WebServer.h>
#include <U8g2lib.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_MPU6050.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);
Adafruit_MPU6050 mpu;
WebServer server(80);

// ---------- Webová stránka: HTML + CSS + JavaScript ----------
// R"rawliteral( ... )rawliteral" je "surový" text: uvozovky ani konce řádků
// se v něm nemusí nijak označovat. Stránku tak můžeš psát jako v obyčejném HTML.
// Vše je v desce, nic se nestahuje z internetu (vlastní síť desky internet nemá).
const char STRANKA[] = R"rawliteral(
<!DOCTYPE html>
<html lang="cs">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Biotelemetrie – živá data</title>
<style>
  body { font-family: sans-serif; margin: 16px; background: #eef2f7; color: #222; }
  .karta { background: white; border-radius: 12px; padding: 10px 16px; margin: 12px 0; max-width: 640px; }
  canvas { width: 100%; height: 200px; background: #111; border-radius: 8px; }
  .hodnota { font-size: 1.6em; font-weight: bold; }
  button { font-size: 1em; padding: 8px 12px; margin: 4px; border: 0; border-radius: 8px; color: white; }
</style>
</head>
<body>
<h1>Živá data z desky</h1>
<div class="karta">
  <canvas id="graf" width="600" height="200"></canvas>
  <p>Tep: <span id="tep" class="hodnota">–</span> /min &nbsp;
     Náklon X: <span id="x" class="hodnota">0</span>° &nbsp;
     Y: <span id="y" class="hodnota">0</span>°</p>
  <p id="stav">Připojuji se k desce…</p>
</div>
<div class="karta">
  <p>Barva LED na desce:</p>
  <button style="background:#d22" onclick="led(255, 0, 0)">Červená</button>
  <button style="background:#2a2" onclick="led(0, 255, 0)">Zelená</button>
  <button style="background:#22d" onclick="led(0, 0, 255)">Modrá</button>
  <button style="background:#777" onclick="led(0, 0, 0)">Zhasnout</button>
  <input type="color" value="#ff00ff" onchange="vlastniBarva(this.value)">
</div>
<script>
const BODU = 300;     // kolik vzorků je v grafu (300 × 20 ms = 6 s)
let body = [];        // hodnoty PPG v mV, nejstarší je na začátku

// Stáhne z desky nová data (JSON), vypíše hodnoty a překreslí graf
async function nactiData() {
  try {
    const odpoved = await fetch('/data');     // požadavek na desku
    const data = await odpoved.json();        // text JSON -> objekt
    body = body.concat(data.ppg);             // nové vzorky na konec
    if (body.length > BODU) body = body.slice(-BODU);   // nech jen posledních BODU
    document.getElementById('tep').textContent = data.tep > 0 ? data.tep : '–';
    document.getElementById('x').textContent = Math.round(data.x);
    document.getElementById('y').textContent = Math.round(data.y);
    document.getElementById('stav').textContent =
      data.prst ? 'Prst je na senzoru.' : 'Polož prst na PPG senzor vpravo dole.';
    kresliGraf();
  } catch (chyba) {
    document.getElementById('stav').textContent = 'Spojení s deskou přerušeno…';
  }
  setTimeout(nactiData, 200);                 // za 200 ms znovu
}

// Nakreslí z pole body čáru přes celé plátno
function kresliGraf() {
  const platno = document.getElementById('graf');
  const g = platno.getContext('2d');
  g.fillStyle = '#111';
  g.fillRect(0, 0, platno.width, platno.height);      // smaž plátno
  if (body.length < 2) return;
  let min = Math.min(...body), max = Math.max(...body);
  if (max - min < 50) { min -= 25; max += 25; }       // plochý signál neroztahuj
  g.strokeStyle = '#ff4060';
  g.lineWidth = 2;
  g.beginPath();
  for (let i = 0; i < body.length; i++) {
    const x = i * platno.width / (BODU - 1);
    const y = platno.height - 10 - (body[i] - min) / (max - min) * (platno.height - 20);
    if (i == 0) g.moveTo(x, y); else g.lineTo(x, y);
  }
  g.stroke();
}

// Pošle desce barvu LED, např. /led?r=255&g=0&b=0
function led(r, g, b) {
  fetch('/led?r=' + r + '&g=' + g + '&b=' + b);
}

// Barva z výběru přijde jako text "#rrggbb" (šestnáctkově) -> tři čísla 0–255
function vlastniBarva(hex) {
  led(parseInt(hex.substr(1, 2), 16), parseInt(hex.substr(3, 2), 16), parseInt(hex.substr(5, 2), 16));
}

nactiData();          // první načtení, dál už se volá samo
</script>
</body>
</html>
)rawliteral";

// ---------- Měření ----------
const int MAX_VZORKU = 50;      // místo na 1 s vzorků (50 × 20 ms)
int noveVzorky[MAX_VZORKU];     // vzorky PPG, které prohlížeč ještě nedostal
int pocetNovych = 0;
float nx = 0, ny = 0;           // náklon desky [°]
bool mpuOk = false;
int ledR = 0, ledG = 0, ledB = 0;
unsigned long pocetDotazu = 0;  // kolikrát si prohlížeč řekl o data
unsigned long posledniVzorek = 0, posledniKresleni = 0;

// ---------- WiFi (stejně jako v lekci 17) ----------
bool vlastniSit = false;
String nazevSite, adresa;

void spustWifi() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.drawUTF8(0, 24, "Připojuji se");
  u8g2.drawUTF8(0, 38, "ke školní WiFi...");
  u8g2.sendBuffer();
  // BTN1 držené při zapnutí = rovnou vlastní síť
  if (digitalRead(BTN1) == HIGH && pripojWifi(10000)) {
    adresa = WiFi.localIP().toString();
  } else {
    WiFi.disconnect(true);
    uint64_t mac = ESP.getEfuseMac();
    char nazev[32];
    sprintf(nazev, "Biotelemetrie-%02X%02X", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
    nazevSite = nazev;
    WiFi.mode(WIFI_AP);
    WiFi.softAP(nazevSite);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    vlastniSit = true;
    adresa = WiFi.softAPIP().toString();
  }
  Serial.print("Otevři v prohlížeči: http://");
  Serial.println(adresa);
}

// ---------- Odpovědi serveru ----------
// "/" -> celá stránka (posílá se jen jednou, pak už jen data)
void stranka() {
  server.send(200, "text/html; charset=utf-8", STRANKA);
}

// "/data" -> hodnoty ve formátu JSON, např.
// {"tep":72,"prst":1,"x":3.5,"y":-1.2,"ppg":[1510,1523,1540]}
void posliData() {
  pocetDotazu++;
  String json = "{";
  json += "\"tep\":" + String(ppg.tep());
  json += ",\"prst\":" + String(ppg.prst() ? 1 : 0);
  json += ",\"x\":" + String(nx, 1);
  json += ",\"y\":" + String(ny, 1);
  json += ",\"ppg\":[";
  for (int i = 0; i < pocetNovych; i++) {     // všechny vzorky od minulého dotazu
    if (i > 0) json += ",";
    json += String(noveVzorky[i]);
  }
  json += "]}";
  pocetNovych = 0;                            // odeslané vzorky zapomeň
  server.send(200, "application/json", json);
}

// "/led?r=255&g=0&b=0" -> barva všech LED
void nastavLed() {
  ledR = server.arg("r").toInt();             // text z adresy -> číslo
  ledG = server.arg("g").toInt();
  ledB = server.arg("b").toInt();
  ledR = constrain(ledR, 0, 255);
  ledG = constrain(ledG, 0, 255);
  ledB = constrain(ledB, 0, 255);
  pixels.fill(pixels.Color(ledR, ledG, ledB));
  pixels.show();
  server.send(200, "text/plain", "OK");
}

// ---------- Měření a displej ----------
// Každých 20 ms: jeden vzorek PPG do zásobníku a náklon desky
void zmer() {
  if (pocetNovych < MAX_VZORKU) {             // zásobník plný = nikdo se nedívá
    noveVzorky[pocetNovych] = ppg.signal();
    pocetNovych++;
  }
  if (mpuOk) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    float x = a.acceleration.x, y = a.acceleration.y, z = a.acceleration.z;
    osyDesky(x, y, z);
    nx = naklonX(x, y, z);
    ny = naklonY(x, y, z);
  }
}

void kresliDisplej() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.setCursor(0, 10);
  if (vlastniSit) u8g2.print(nazevSite);
  else u8g2.print("Školní WiFi");
  String url = "http://" + adresa;
  if (url.length() > 21) url = adresa;        // dlouhá adresa by se nevešla
  u8g2.setCursor(0, 22);
  u8g2.print(url);
  u8g2.setCursor(0, 41);
  u8g2.print("Dotazů na data: ");
  u8g2.print(pocetDotazu);
  u8g2.setCursor(0, 55);
  u8g2.print("LED: ");
  u8g2.print(ledR); u8g2.print(", ");
  u8g2.print(ledG); u8g2.print(", ");
  u8g2.print(ledB);
  u8g2.sendBuffer();
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN1, INPUT);
  u8g2.begin();
  u8g2.enableUTF8Print();
  pixels.begin();
  pixels.setBrightness(30);       // s WiFi drž jas LED nízko (méně proudu)
  pixels.show();
  mpuOk = mpu.begin();
  ppg.tep();                      // spustí měření tepu na pozadí
  ppg.prst();                     // první volání změří dotykovou plošku bez prstu

  spustWifi();
  server.on("/", stranka);
  server.on("/data", posliData);
  server.on("/led", nastavLed);
  server.begin();
}

void loop() {
  server.handleClient();

  if (millis() - posledniVzorek >= 20) {      // 50× za sekundu
    posledniVzorek = millis();
    zmer();
  }
  if (millis() - posledniKresleni >= 1000) {  // displej stačí 1× za sekundu
    posledniKresleni = millis();
    kresliDisplej();
  }
}
