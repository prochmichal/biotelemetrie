// =====================================================================
//  Lekce 19 – Hra: Lovec srdíček
//  Nakláněním desky posouváš košík a chytáš padající srdíčka (bod,
//  pípnutí, vibrace, záblesk LED). Pozor na viry – každý chycený vir
//  ti vezme život. Čím víc bodů, tím rychleji věci padají.
//  BTN1 = start / nová hra. Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>    // názvy pinů, osyDesky(), naklonX()
#include <U8g2lib.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_MPU6050.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);
Adafruit_MPU6050 mpu;
bool mpuOk = false;

// ---------- Nastavení hry (zkus je měnit!) ----------
const int SNIMEK_MS = 33;        // jeden snímek = 33 ms, tedy asi 30 snímků za sekundu
const int KOSIK_SIRKA = 22;      // šířka košíku [px]
const int KOSIK_Y = 57;          // horní okraj košíku [px]
const float MAX_NAKLON = 20;     // náklon [°], při kterém je košík úplně u kraje
const int ZIVOTY = 3;            // počet životů na začátku hry
const int MAX_PREDMETU = 8;      // kolik věcí může padat najednou

// ---------- Padající předmět ----------
// struct = vlastní datový typ, který drží víc hodnot pohromadě
struct Predmet {
  bool aktivni;      // padá právě teď? (false = volné místo v poli)
  bool virus;        // true = vir, false = srdíčko
  float x, y;        // střed předmětu [px]
  float rychlost;    // rychlost pádu [px/s]
};
Predmet predmety[MAX_PREDMETU];  // pole předmětů

// ---------- Stav hry ----------
bool hraBezi = false;            // false = úvodní obrazovka nebo konec hry
bool prvniHra = true;            // ještě se nehrálo -> ukaž úvod
int skore = 0, rekord = 0, zivoty = ZIVOTY;
bool novyRekord = false;
float kosikX = (128 - KOSIK_SIRKA) / 2;   // levý okraj košíku
unsigned long posledniSnimek = 0;
unsigned long dalsiPredmet = 0;  // kdy spustit další předmět
unsigned long konecHry = 0;      // kdy hra skončila
unsigned long konecVibrace = 0, konecBliku = 0;
bool predchoziBTN1 = HIGH;

// ---------- Efekty: vibrace a záblesk LED bez delay() ----------
void zavibruj(int ms) {
  digitalWrite(Vibrator, HIGH);
  konecVibrace = millis() + ms;
}

void blikni(uint32_t barva, int ms) {
  pixels.fill(barva);
  pixels.show();
  konecBliku = millis() + ms;
}

// Vypne vibrace a LED, když jejich čas vypršel
void obsluzEfekty() {
  if (millis() >= konecVibrace) digitalWrite(Vibrator, LOW);
  if (konecBliku != 0 && millis() >= konecBliku) {
    pixels.clear();
    pixels.show();
    konecBliku = 0;
  }
}

// ---------- Herní logika ----------
void novaHra() {
  skore = 0;
  zivoty = ZIVOTY;
  for (int i = 0; i < MAX_PREDMETU; i++) predmety[i].aktivni = false;
  hraBezi = true;
  prvniHra = false;
  posledniSnimek = millis();
  dalsiPredmet = millis() + 500;
  tone(PiezoBuzz, 988, 80);
}

// Najde volné místo v poli a pustí z něj nový předmět
void pridejPredmet() {
  for (int i = 0; i < MAX_PREDMETU; i++) {
    if (!predmety[i].aktivni) {
      predmety[i].aktivni = true;
      predmety[i].virus = random(100) < 25;          // 25 % předmětů jsou viry
      predmety[i].x = random(6, 122);
      predmety[i].y = 16;                             // těsně pod horní lištou
      predmety[i].rychlost = 18 + skore * 1.2 + random(0, 12);   // s body roste
      return;
    }
  }
}

// Za kolik ms má spadnout další předmět: čím víc bodů, tím častěji
int pauzaMeziPredmety() {
  return max(350, 1000 - skore * 15);
}

// Košík jede na nižší stranu desky: naklonX > 0 = pravý okraj níž = doprava
void posunKosik() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  float x = a.acceleration.x, y = a.acceleration.y, z = a.acceleration.z;
  osyDesky(x, y, z);
  float naklon = naklonX(x, y, z);
  naklon = constrain(naklon, -MAX_NAKLON, MAX_NAKLON);
  // náklon -20..+20 ° -> poloha 0..(128 - šířka košíku)
  float cil = (naklon + MAX_NAKLON) / (2 * MAX_NAKLON) * (128 - KOSIK_SIRKA);
  kosikX += (cil - kosikX) * 0.4;                     // plynule, bez cukání
}

void chytil(Predmet &p) {          // & = měníme přímo předmět v poli, ne jeho kopii
  p.aktivni = false;
  if (!p.virus) {                  // srdíčko = bod
    skore++;
    tone(PiezoBuzz, 1568, 40);
    zavibruj(80);
    blikni(pixels.Color(255, 0, 80), 120);
    return;
  }
  zivoty--;                        // vir = o život méně
  tone(PiezoBuzz, 150, 300);
  zavibruj(300);
  blikni(pixels.Color(255, 0, 0), 400);
  if (zivoty <= 0) {               // konec hry
    hraBezi = false;
    konecHry = millis();
    novyRekord = skore > rekord;
    if (novyRekord) rekord = skore;
    tone(PiezoBuzz, 98, 700);
  }
}

// Posune všechno, co padá, a zjistí, co spadlo do košíku
void posunPredmety(float dt) {
  for (int i = 0; i < MAX_PREDMETU; i++) {
    Predmet &p = predmety[i];
    if (!p.aktivni) continue;
    p.y += p.rychlost * dt;                           // dráha = rychlost × čas
    bool vyskaKosiku = p.y + 4 >= KOSIK_Y && p.y <= KOSIK_Y + 4;
    bool nadKosikem = p.x >= kosikX - 3 && p.x <= kosikX + KOSIK_SIRKA + 3;
    if (vyskaKosiku && nadKosikem) chytil(p);
    else if (p.y > 70) p.aktivni = false;             // propadlo pod displej
    if (!hraBezi) return;                             // poslední život je pryč
  }
}

// ---------- Kreslení ----------
void kresliSrdce(int x, int y) {
  u8g2.drawDisc(x - 2, y - 1, 2);                     // levý oblouček
  u8g2.drawDisc(x + 2, y - 1, 2);                     // pravý oblouček
  u8g2.drawTriangle(x - 4, y, x + 5, y, x, y + 5);    // špička dolů
}

void kresliVirus(int x, int y) {
  u8g2.drawDisc(x, y, 3);                             // tělo viru
  float otoceni = millis() / 300.0;                   // výběžky se pomalu točí
  for (int i = 0; i < 8; i++) {
    float uhel = otoceni + i * PI / 4;
    int konecX = x + (int)round(5 * cos(uhel));
    int konecY = y + (int)round(5 * sin(uhel));
    u8g2.drawLine(x, y, konecX, konecY);              // výběžek
  }
}

void kresliKosik() {
  int x = round(kosikX);
  u8g2.drawRBox(x, KOSIK_Y + 3, KOSIK_SIRKA, 4, 1);  // dno
  u8g2.drawVLine(x, KOSIK_Y, 3);                      // levý okraj
  u8g2.drawVLine(x + KOSIK_SIRKA - 1, KOSIK_Y, 3);    // pravý okraj
}

// Text vodorovně na střed displeje
void naStred(const char *text, int y) {
  u8g2.drawUTF8((128 - u8g2.getUTF8Width(text)) / 2, y, text);
}

void kresliHru() {
  u8g2.clearBuffer();
  // horní lišta: skóre a životy
  u8g2.setFont(u8g2_font_6x12_te);
  u8g2.setCursor(0, 9);
  u8g2.print("Skóre ");
  u8g2.print(skore);
  for (int i = 0; i < zivoty; i++) kresliSrdce(122 - i * 11, 4);
  u8g2.drawHLine(0, 11, 128);

  for (int i = 0; i < MAX_PREDMETU; i++) {
    if (!predmety[i].aktivni) continue;
    int x = round(predmety[i].x), y = round(predmety[i].y);
    if (predmety[i].virus) kresliVirus(x, y);
    else kresliSrdce(x, y);
  }
  kresliKosik();
  u8g2.sendBuffer();
}

// Úvodní obrazovka a obrazovka po konci hry
void kresliUvod() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_helvB10_te);
  if (prvniHra) {
    naStred("Lovec srdíček", 12);
    u8g2.setFont(u8g2_font_6x12_te);
    naStred("Nakláněj desku.", 26);
    kresliSrdce(40, 34);                    // legenda: co je co
    u8g2.drawUTF8(50, 38, "= bod");
    kresliVirus(40, 47);
    u8g2.drawUTF8(50, 50, "= -1 život");
  } else {
    naStred("Konec hry", 12);
    u8g2.setFont(u8g2_font_6x12_te);
    String text = "Skóre: " + String(skore);
    naStred(text.c_str(), 27);
    text = "Rekord: " + String(rekord);
    naStred(text.c_str(), 39);
    if (novyRekord) naStred("Nový rekord!", 51);
  }
  if ((millis() / 500) % 2 == 0) naStred("BTN1 = start", 63);   // bliká
  u8g2.sendBuffer();
}

void setup() {
  pinMode(BTN1, INPUT);
  pinMode(Vibrator, OUTPUT);
  u8g2.begin();
  u8g2.enableUTF8Print();
  pixels.begin();
  pixels.setBrightness(40);
  pixels.show();
  mpuOk = mpu.begin();
}

void loop() {
  obsluzEfekty();

  if (!mpuOk) {                    // bez akcelerometru se hrát nedá
    u8g2.clearBuffer();
    u8g2.setFont(u8g2_font_6x12_te);
    naStred("MPU6050 nenalezen.", 28);
    naStred("Je modul v SV12?", 42);
    u8g2.sendBuffer();
    return;
  }

  // BTN1: start nové hry (po konci hry až za 1 s, ať nezačneš omylem)
  bool btn1 = digitalRead(BTN1);
  bool stisk = predchoziBTN1 == HIGH && btn1 == LOW;
  predchoziBTN1 = btn1;
  if (stisk && !hraBezi && (prvniHra || millis() - konecHry > 1000)) novaHra();

  // herní smyčka: jeden snímek každých SNIMEK_MS
  unsigned long ted = millis();
  if (ted - posledniSnimek < SNIMEK_MS) return;
  float dt = (ted - posledniSnimek) / 1000.0;         // čas od minulého snímku [s]
  if (dt > 0.1) dt = 0.1;
  posledniSnimek = ted;

  if (hraBezi) {
    posunKosik();
    if (ted >= dalsiPredmet) {
      pridejPredmet();
      dalsiPredmet = ted + pauzaMeziPredmety();
    }
    posunPredmety(dt);
  }
  if (hraBezi) kresliHru();
  else kresliUvod();
}
