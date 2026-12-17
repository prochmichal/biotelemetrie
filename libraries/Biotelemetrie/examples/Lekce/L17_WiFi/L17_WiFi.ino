// =====================================================================
//  Lekce 17 – WiFi a web
//  Deska se připojí ke školní WiFi, nebo si vytvoří vlastní síť
//  Biotelemetrie-XXXX. V prohlížeči pak ukáže stránku s tepem, náklonem
//  a dobou běhu, která se sama obnovuje. Adresa stránky je na displeji.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>    // názvy pinů, pripojWifi(), ppg, osyDesky()
#include <WiFi.h>             // WiFi (je součástí jádra ESP32)
#include <WebServer.h>        // jednoduchý webový server (taky v jádře ESP32)
#include <U8g2lib.h>
#include <Adafruit_MPU6050.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_MPU6050 mpu;
WebServer server(80);         // server na portu 80 = běžný port pro http://

bool mpuOk = false;
bool vlastniSit = false;      // true = deska vysílá vlastní WiFi (přístupový bod)
String nazevSite;             // název vlastní sítě, např. Biotelemetrie-3440
String adresa;                // IP adresa desky, např. 192.168.4.1
float nx = 0, ny = 0;         // náklon desky [°]
unsigned long pocetNavstev = 0;
unsigned long posledniMereni = 0, posledniKresleni = 0;

// Dva řádky textu na displej (třeba během připojování)
void zprava(const char *radek1, const char *radek2) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.drawUTF8(0, 24, radek1);
  u8g2.drawUTF8(0, 38, radek2);
  u8g2.sendBuffer();
}

// Připojí se ke školní WiFi. Když to nejde, vytvoří vlastní síť desky.
void spustWifi() {
  zprava("Připojuji se", "ke školní WiFi...");
  // BTN1 držené při zapnutí = školní WiFi přeskočit a rovnou vytvořit vlastní síť
  if (digitalRead(BTN1) == HIGH && pripojWifi(10000)) {   // čekej nejdéle 10 s
    vlastniSit = false;
    adresa = WiFi.localIP().toString();      // adresu přidělil školní router
  } else {
    WiFi.disconnect(true);                   // přestaň zkoušet školní síť
    // název sítě z MAC adresy čipu: každá deska má jinou, ve třídě se sítě nepletou
    uint64_t mac = ESP.getEfuseMac();
    char nazev[32];
    sprintf(nazev, "Biotelemetrie-%02X%02X", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
    nazevSite = nazev;
    WiFi.mode(WIFI_AP);                      // deska bude přístupový bod (jako router)
    WiFi.softAP(nazevSite);                  // otevřená síť bez hesla
    WiFi.setTxPower(WIFI_POWER_8_5dBm);      // menší vysílací výkon stačí a šetří napájení
    vlastniSit = true;
    adresa = WiFi.softAPIP().toString();     // vlastní síť má desku vždy na 192.168.4.1
  }

  if (vlastniSit) {
    Serial.print("Vlastní síť desky: ");
    Serial.println(nazevSite);
  } else {
    Serial.println("Připojeno ke školní WiFi.");
  }
  Serial.print("Otevři v prohlížeči: http://");
  Serial.println(adresa);
}

// Doba od zapnutí desky jako text, např. "3 min 25 s"
String casBehu() {
  unsigned long s = millis() / 1000;
  return String(s / 60) + " min " + String(s % 60) + " s";
}

// Funkci zavolá server, když prohlížeč chce stránku "/"
void stranka() {
  pocetNavstev++;
  int tep = ppg.tep();

  String html = "<!DOCTYPE html><html lang='cs'><head>";
  html += "<meta charset='utf-8'>";                                           // čeština
  html += "<meta name='viewport' content='width=device-width, initial-scale=1'>";  // pro mobil
  html += "<meta http-equiv='refresh' content='2'>";                         // obnovit za 2 s
  html += "<title>Biotelemetrie</title>";
  html += "<style>body{font-family:sans-serif;margin:20px;background:#eef2f7}";
  html += ".karta{background:white;border-radius:12px;padding:10px 16px;margin:10px 0}";
  html += "b{font-size:2em}</style></head><body>";
  html += "<h1>Moje deska Biotelemetrie</h1>";

  html += "<div class='karta'>Tep: ";
  if (tep > 0) html += "<b>" + String(tep) + "</b> /min";
  else html += "<b>–</b> (polož prst na senzor vpravo dole)";
  html += "</div>";

  if (mpuOk) {
    html += "<div class='karta'>Náklon X: <b>" + String((int)round(nx)) + "°</b> &nbsp; Y: <b>" + String((int)round(ny)) + "°</b></div>";
  }
  html += "<div class='karta'>Deska běží: <b>" + casBehu() + "</b></div>";
  html += "<p>Stránka se sama obnovuje každé 2 s. Zobrazena " + String(pocetNavstev) + "×.</p>";
  html += "</body></html>";

  server.send(200, "text/html; charset=utf-8", html);    // 200 = OK
}

// Přečte akcelerometr a spočítá náklon desky
void zmerNaklon() {
  if (!mpuOk) return;
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  float x = a.acceleration.x, y = a.acceleration.y, z = a.acceleration.z;
  osyDesky(x, y, z);
  nx = naklonX(x, y, z);
  ny = naklonY(x, y, z);
}

// Na displej: kde stránku najdeš a co deska právě měří
void kresliDisplej() {
  int tep = ppg.tep();
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.setCursor(0, 10);
  if (vlastniSit) u8g2.print(nazevSite);
  else u8g2.print("Školní WiFi");
  String url = "http://" + adresa;
  if (url.length() > 21) url = adresa;    // dlouhá adresa by se na řádek nevešla
  u8g2.setCursor(0, 22);
  u8g2.print(url);

  u8g2.setCursor(0, 37);
  if (tep > 0) { u8g2.print("Tep: "); u8g2.print(tep); u8g2.print(" /min"); }
  else u8g2.print("Tep: polož prst");
  u8g2.setCursor(0, 49);
  if (mpuOk) {
    u8g2.print("Náklon X ");
    u8g2.print((int)round(nx));       // zaokrouhleno na celé stupně
    u8g2.print("° Y ");
    u8g2.print((int)round(ny));
    u8g2.print("°");
  }
  u8g2.setCursor(0, 61);
  u8g2.print("Návštěv stránky: ");
  u8g2.print(pocetNavstev);
  u8g2.sendBuffer();
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN1, INPUT);
  u8g2.begin();
  u8g2.enableUTF8Print();
  mpuOk = mpu.begin();
  ppg.tep();                     // spustí měření tepu na pozadí

  spustWifi();
  server.on("/", stranka);       // adresa "/" -> funkce stranka()
  server.begin();                // a server začne poslouchat
}

void loop() {
  server.handleClient();         // vyřiď prohlížeč – musí běžet pořád dokola

  if (millis() - posledniMereni >= 100) {      // 10× za sekundu změř náklon
    posledniMereni = millis();
    zmerNaklon();
  }
  if (millis() - posledniKresleni >= 500) {    // 2× za sekundu překresli displej
    posledniKresleni = millis();
    kresliDisplej();
  }
}
