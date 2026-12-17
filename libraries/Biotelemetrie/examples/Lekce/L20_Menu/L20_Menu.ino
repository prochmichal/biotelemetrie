// =====================================================================
//  Lekce 20 – Menu a vlastní demo
//  Hlavní menu na displeji a v něm čtyři aplikace z kurzu: Tep, Vodováha,
//  Světla a Reakce. Program je stavový automat (enum + switch).
//  Ovládání: BTN2 = dolů, BTN1 = nahoru, dotyk plošky nebo BOOT = vybrat,
//  BTN1 podržet = zpět do menu.
//  Text lekce: README.md v této složce.
// =====================================================================
#include <Biotelemetrie.h>    // názvy pinů, ppg, osyDesky(), naklonX()
#include <U8g2lib.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_MPU6050.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Adafruit_NeoPixel pixels(5, WS2812, NEO_GRB + NEO_KHZ800);
Adafruit_MPU6050 mpu;
bool mpuOk = false;

// ---------- Stavy programu ----------
// MENU je hlavní menu, za ním jsou aplikace ve STEJNÉM pořadí jako v NAZVY[]
enum Stav { MENU, TEP, VODOVAHA, SVETLA, REAKCE };
const char *NAZVY[] = { "Tep", "Vodováha", "Světla", "Reakce" };
const int POCET_APLIKACI = sizeof(NAZVY) / sizeof(NAZVY[0]);

Stav stav = MENU;     // co právě běží
int vybrano = 0;      // označená položka menu (0 = první)

// ---------- Tlačítka: stisk, krátký stisk a dlouhý stisk ----------
struct Tlacitko {
  uint8_t pin;
  bool drzeno;                  // je právě stisknuté
  bool dlouheHotovo;            // dlouhý stisk už byl ohlášen
  unsigned long zmena;          // čas poslední změny (stisku nebo puštění)
  bool stisk, kratky, dlouhy;   // události z tohoto průchodu loop()
};
Tlacitko btn1, btn2, boot;      // globální proměnné začínají vynulované

// Přečte tlačítko a nastaví jeho události stisk / kratky / dlouhy
void aktualizuj(Tlacitko &t) {
  t.stisk = t.kratky = t.dlouhy = false;
  bool dole = digitalRead(t.pin) == LOW;
  unsigned long ted = millis();
  if (dole != t.drzeno && ted - t.zmena > 30) {   // změna, ne zákmit (30 ms)
    t.drzeno = dole;
    t.zmena = ted;
    if (dole) t.dlouheHotovo = false;
    t.stisk = dole;                                // právě stisknuto
    t.kratky = !dole && !t.dlouheHotovo;           // puštěno dřív než za 0,7 s
  }
  t.dlouhy = t.drzeno && !t.dlouheHotovo && ted - t.zmena >= 700;   // drženo 0,7 s
  if (t.dlouhy) t.dlouheHotovo = true;
}

// ---------- Dotyková ploška (lekce 9) ----------
float dotykKlid = 120;          // hodnota bez prstu, změří se při startu
bool dotykDrzen = false;        // prst je na plošce
bool dotykStisk = false;        // prst se právě přiložil

void kalibrujDotyk() {
  touchSetCycles(0x4000, 0x0800);
  touchRead(FinTouch);
  delay(50);
  float soucet = 0;
  for (int i = 0; i < 16; i++) { soucet += touchRead(FinTouch); delay(10); }
  dotykKlid = soucet / 16;
}

void aktualizujDotyk() {
  float hodnota = touchRead(FinTouch);
  dotykStisk = false;
  if (!dotykDrzen && hodnota < dotykKlid * 0.88) {        // o 12 % méně = prst
    dotykDrzen = true;
    dotykStisk = true;
  } else if (dotykDrzen && hodnota > dotykKlid * 0.93) {  // hystereze
    dotykDrzen = false;
  } else if (!dotykDrzen) {
    dotykKlid += (hodnota - dotykKlid) * 0.01;            // pomalu dolaď klid
  }
}

// ---------- Pomocníci ----------
unsigned long konecVibrace = 0, posledniSnimek = 0;

void zavibruj(int ms) {
  digitalWrite(Vibrator, HIGH);
  konecVibrace = millis() + ms;
}

// true asi 25× za sekundu – jen tehdy aplikace kreslí
bool novySnimek() {
  if (millis() - posledniSnimek < 40) return false;
  posledniSnimek = millis();
  return true;
}

void nadpis(const char *text) {             // malý tučný nadpis vlevo nahoře
  u8g2.setFont(u8g2_font_helvB08_te);
  u8g2.drawUTF8(0, 9, text);
  u8g2.setFont(u8g2_font_6x12_te);
}

void naStred(const char *text, int y) {
  u8g2.drawUTF8((128 - u8g2.getUTF8Width(text)) / 2, y, text);
}

// ---------- Aplikace 1: Tep (lekce 15) ----------
int grafPPG[128];               // posledních 128 vzorků PPG
int grafPozice = 0;             // sem přijde další vzorek

void appTep() {
  if (!novySnimek()) return;
  int tep = ppg.tep();
  grafPPG[grafPozice] = ppg.signal();
  grafPozice = (grafPozice + 1) % 128;
  int nejmene = grafPPG[0], nejvic = grafPPG[0];      // rozsah grafu
  for (int i = 1; i < 128; i++) { nejmene = min(nejmene, grafPPG[i]); nejvic = max(nejvic, grafPPG[i]); }
  int rozsah = max(nejvic - nejmene, 50);

  u8g2.clearBuffer();
  nadpis("Tep");
  if (tep > 0) {
    u8g2.setFont(u8g2_font_logisoso20_tn);
    u8g2.setCursor(40, 32);
    u8g2.print(tep);
    u8g2.setFont(u8g2_font_6x12_te);
    u8g2.drawUTF8(90, 32, "/min");
  } else if (dotykDrzen) {
    naStred("Měřím...", 26);
  } else {
    naStred("Polož prst na senzor", 26);
  }
  for (int i = 1; i < 128; i++) {         // graf, nejstarší vzorek vlevo
    int a = grafPPG[(grafPozice + i - 1) % 128], b = grafPPG[(grafPozice + i) % 128];
    u8g2.drawLine(i - 1, 63 - (a - nejmene) * 24 / rozsah, i, 63 - (b - nejmene) * 24 / rozsah);
  }
  u8g2.sendBuffer();

  // LED svítí červeně podle pulzní vlny – s každým tepem se rozzáří
  int jas = dotykDrzen ? (grafPPG[(grafPozice + 127) % 128] - nejmene) * 255 / rozsah : 0;
  pixels.fill(pixels.Color(jas, 0, 0));
  pixels.show();
}

// ---------- Aplikace 2: Vodováha (lekce 13) ----------
bool bylaRovne = false;

void appVodovaha() {
  if (!novySnimek()) return;
  float nx = 0, ny = 0;
  if (mpuOk) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    float x = a.acceleration.x, y = a.acceleration.y, z = a.acceleration.z;
    osyDesky(x, y, z);
    nx = naklonX(x, y, z);
    ny = naklonY(x, y, z);
  }
  bool rovne = fabs(nx) < 2 && fabs(ny) < 2;
  if (rovne && !bylaRovne) { tone(PiezoBuzz, 1760, 60); zavibruj(100); }   // právě se srovnala
  bylaRovne = rovne;

  // kulička se kutálí na nižší stranu, nejdál 26 px od středu
  float dx = nx * 2, dy = ny * 2;
  float vzdalenost = sqrt(dx * dx + dy * dy);
  if (vzdalenost > 26) { dx = dx * 26 / vzdalenost; dy = dy * 26 / vzdalenost; }
  u8g2.clearBuffer();
  u8g2.drawCircle(64, 32, 31);             // okraj
  u8g2.drawCircle(64, 32, 6);              // střed
  u8g2.drawDisc(64 + (int)round(dx), 32 + (int)round(dy), 4);
  if (!mpuOk) u8g2.drawUTF8(0, 10, "Chybí MPU6050");
  else if (rovne) u8g2.drawUTF8(0, 10, "Rovně!");
  u8g2.sendBuffer();

  pixels.clear();                          // zelená = rovně, jinak červená na nižší straně
  if (rovne) pixels.fill(pixels.Color(0, 150, 0));
  else pixels.setPixelColor(constrain(2 + (int)(nx / 5), 0, 4), pixels.Color(150, 0, 0));
  pixels.show();
}

// ---------- Aplikace 3: Světla (lekce 7) ----------
const char *EFEKTY[] = { "Duha", "Policie", "Dýchání" };
int efekt = 0;

void appSvetla() {
  if (btn2.stisk) efekt = (efekt + 1) % 3;       // BTN2 = další efekt
  if (!novySnimek()) return;
  unsigned long t = millis();
  for (int i = 0; i < 5; i++) {
    uint32_t barva = 0;
    if (efekt == 0) {                            // duha běží po LED
      barva = pixels.gamma32(pixels.ColorHSV((uint16_t)(t * 20 + i * 13107)));
    } else if (efekt == 1) {                     // policie: červená vlevo, modrá vpravo
      bool cervena = (t / 200) % 2;              // střídá se po 200 ms
      if (i < 2 && cervena) barva = pixels.Color(255, 0, 0);
      if (i > 2 && !cervena) barva = pixels.Color(0, 0, 255);
    } else {                                     // dýchání: 6 dechů za minutu
      float jas = (1 - cos(t * 2 * PI / 10000.0)) / 2;
      barva = pixels.Color(0, 120 * jas, 255 * jas);
    }
    pixels.setPixelColor(i, barva);
  }
  pixels.show();

  u8g2.clearBuffer();
  nadpis("Světla");
  u8g2.setFont(u8g2_font_helvB14_te);
  naStred(EFEKTY[efekt], 38);
  u8g2.setFont(u8g2_font_6x12_te);
  naStred("BTN2 = další efekt", 60);
  u8g2.sendBuffer();
}

// ---------- Aplikace 4: Reakce (nová mini hra) ----------
// Až LED zezelenají, co nejrychleji se dotkni plošky (nebo stiskni BTN2).
enum Faze { CEKEJ, TED, VYSLEDEK };
Faze faze = CEKEJ;
unsigned long fazeOd = 0, cekani = 0;
long vysledekMs = 0, nejlepsiMs = 0;      // vysledekMs = -1: moc brzy

// Displej kreslíme jen při změně fáze, aby nezdržoval měření času
void kresliReakci() {
  u8g2.clearBuffer();
  nadpis("Reakce");
  if (faze == CEKEJ) {
    naStred("Až LED zezelenají,", 30);
    naStred("dotkni se plošky", 44);
    naStred("nebo stiskni BTN2.", 58);
  } else if (faze == TED) {
    u8g2.setFont(u8g2_font_helvB14_te);
    naStred("TEĎ!", 42);
  } else {
    u8g2.setFont(u8g2_font_helvB14_te);
    String text = vysledekMs < 0 ? String("Moc brzy!") : String(vysledekMs) + " ms";
    naStred(text.c_str(), 34);
    u8g2.setFont(u8g2_font_6x12_te);
    text = "Nejlepší: " + String(nejlepsiMs) + " ms";
    if (nejlepsiMs > 0) naStred(text.c_str(), 48);
    naStred("Znovu: dotyk / BTN2", 62);
  }
  u8g2.sendBuffer();
}

void reakceZacni() {
  faze = CEKEJ;
  fazeOd = millis();
  cekani = random(2000, 5000);             // náhodně 2 až 5 s
  kresliReakci();
}

void appReakce(bool akce) {
  if (faze == CEKEJ && akce) {             // dřív, než se rozsvítilo
    vysledekMs = -1;
    faze = VYSLEDEK;
    tone(PiezoBuzz, 200, 300);
    kresliReakci();
  } else if (faze == CEKEJ && millis() - fazeOd >= cekani) {
    pixels.fill(pixels.Color(0, 255, 0));  // teď!
    pixels.show();
    tone(PiezoBuzz, 1760, 100);
    faze = TED;
    fazeOd = millis();
    kresliReakci();
  } else if (faze == TED && akce) {
    vysledekMs = millis() - fazeOd;        // reakční doba
    if (nejlepsiMs == 0 || vysledekMs < nejlepsiMs) nejlepsiMs = vysledekMs;
    pixels.clear();
    pixels.show();
    zavibruj(80);
    faze = VYSLEDEK;
    kresliReakci();
  } else if (faze == VYSLEDEK && akce) {   // další pokus
    reakceZacni();
  }
}

// ---------- Menu ----------
// Přepne do jiného stavu a uklidí po předchozí aplikaci
void prepni(Stav novy) {
  stav = novy;
  pixels.clear();
  pixels.show();
  digitalWrite(Vibrator, LOW);
  ppg.svetlo(novy == TEP ? PPG_CERVENA : PPG_VYP);   // PPG svítí jen v aplikaci Tep
  posledniSnimek = 0;                                // nakresli hned
  if (novy == TEP) for (int i = 0; i < 128; i++) grafPPG[i] = ppg.signal();   // čistý graf
  if (novy == REAKCE) reakceZacni();
}

void menu(bool vyber) {
  if (btn2.stisk) vybrano = (vybrano + 1) % POCET_APLIKACI;                    // dolů
  if (btn1.kratky) vybrano = (vybrano + POCET_APLIKACI - 1) % POCET_APLIKACI;  // nahoru
  if (btn2.stisk || btn1.kratky) tone(PiezoBuzz, 2000, 10);                     // cvak
  if (vyber) {                                       // spusť aplikaci
    zavibruj(80);
    prepni((Stav)(vybrano + 1));                     // +1: MENU je v enum první
    return;
  }
  if (!novySnimek()) return;

  u8g2.clearBuffer();
  u8g2.drawBox(0, 0, 128, 12);                       // horní lišta
  u8g2.setDrawColor(0);                              // kresli "černě"
  u8g2.setFont(u8g2_font_helvB08_te);
  u8g2.drawUTF8(3, 9, "Moje demo");
  String poradi = String(vybrano + 1) + "/" + String(POCET_APLIKACI);
  u8g2.drawUTF8(125 - u8g2.getUTF8Width(poradi.c_str()), 9, poradi.c_str());
  u8g2.setDrawColor(1);
  int prvni = max(0, vybrano - 3);                   // víc než 4 položky: seznam se posune
  for (int i = 0; i < 4 && prvni + i < POCET_APLIKACI; i++) {
    int y = 14 + i * 12;
    if (prvni + i == vybrano) {
      u8g2.drawRBox(0, y, 128, 12, 3);               // označená položka
      u8g2.setDrawColor(0);
    }
    u8g2.drawUTF8(8, y + 9, NAZVY[prvni + i]);
    u8g2.setDrawColor(1);
  }
  u8g2.sendBuffer();

  pixels.clear();                                    // LED ukazuje, kde v menu jsi
  pixels.setPixelColor(vybrano % 5, pixels.Color(0, 0, 120));
  pixels.show();
}

// ---------- Hlavní program ----------
void setup() {
  btn1.pin = BTN1; btn2.pin = BTN2; boot.pin = BOOT;   // který pin patří kterému tlačítku
  pinMode(BTN1, INPUT);
  pinMode(BTN2, INPUT);
  pinMode(BOOT, INPUT_PULLUP);
  pinMode(Vibrator, OUTPUT);
  u8g2.begin();
  u8g2.enableUTF8Print();
  pixels.begin();
  pixels.setBrightness(40);
  mpuOk = mpu.begin();
  kalibrujDotyk();                       // při startu nesahej na plošku
  prepni(MENU);
}

void loop() {
  aktualizuj(btn1); aktualizuj(btn2); aktualizuj(boot);
  aktualizujDotyk();
  bool vyber = boot.stisk || dotykStisk;             // "OK" = dotyk plošky nebo BOOT

  if (stav != MENU && btn1.dlouhy) {                 // podržený BTN1 = zpět do menu
    zavibruj(80);
    prepni(MENU);
  }

  switch (stav) {
    case MENU:     menu(vyber);                     break;
    case TEP:      appTep();                        break;
    case VODOVAHA: appVodovaha();                   break;
    case SVETLA:   appSvetla();                     break;
    case REAKCE:   appReakce(vyber || btn2.stisk);  break;
  }

  if (millis() >= konecVibrace) digitalWrite(Vibrator, LOW);
}
