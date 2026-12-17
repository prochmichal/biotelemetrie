# Lekce 17 – WiFi a web

> **Motivace:** Monitor u nemocničního lůžka neukazuje tep jen u pacienta. Hodnoty posílá po síti
> na sesternu, takže sestra vidí všechny pacienty naráz. Chytré hodinky zase posílají tep do mobilu.
> Přenosu naměřených dat na dálku se říká **telemetrie** – a podle ní se jmenuje i tvoje deska.
> Dnes z ní uděláš malý webový server: tep a náklon desky uvidíš v prohlížeči v mobilu.

| | |
|---|---|
| **Naučíš se** | připojit se ke školní WiFi (`pripojWifi()`), vytvořit vlastní síť (`WiFi.softAP`), IP adresa, webový server `WebServer`, stránka v HTML |
| **Na desce použiješ** | WiFi v čipu ESP32, displej, PPG senzor (tep), akcelerometr MPU6050, tlačítko `BTN1` |
| **Čas** | 60 minut |
| **Hotový program** | `L17_WiFi.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L17_WiFi*) |

## Jak to funguje
**WiFi** umí ESP32 používat dvěma způsoby:
- **Připojit se k síti**, stejně jako mobil. Funkce `pripojWifi()` z knihovny desky se připojí ke
  školní WiFi. Heslo je uložené v paměti desky, nemusíš ho znát. Nikdy ho nevypisuj na displej ani
  do Sériového monitoru. Školní router pak desce přidělí **IP adresu**, třeba `10.0.12.34`.
- **Vytvořit vlastní síť** (přístupový bod, anglicky *access point*). Deska sama vysílá WiFi
  `Biotelemetrie-XXXX` a ty se k ní připojíš mobilem. Funguje to všude, i doma.
  Deska má v ní vždy adresu `192.168.4.1`. Konec názvu `XXXX` je z **MAC adresy** čipu.
  MAC adresa je výrobní číslo síťového čipu, každá deska ji má jinou. Ve třídě se tak sítě nepletou.

**Web** funguje jako otázka a odpověď. Prohlížeč pošle desce **požadavek** („dej mi stránku `/`“)
a deska odpoví textem stránky v jazyce **HTML**. Na desce to zařídí knihovna `WebServer`:

| Kód | Co dělá |
|---|---|
| `WebServer server(80);` | vytvoří server; 80 je číslo portu, na kterém prohlížeč hledá `http://` |
| `server.on("/", stranka);` | když prohlížeč chce adresu `/`, zavolá se funkce `stranka()` |
| `server.send(200, "text/html; charset=utf-8", html);` | odpověď: 200 = OK, druh obsahu a samotný text |
| `server.handleClient();` | vyřídí čekající požadavky – musí běžet v `loop()` pořád dokola |

Protože `handleClient()` musí běžet stále, nesmí být v `loop()` dlouhý `delay()`. Čas hlídáme přes
`millis()` jako v lekci 2.

**HTML** je text se značkami: `<h1>Nadpis</h1>`, `<b>tučně</b>`, `<p>odstavec</p>`. Řádek
`<meta charset='utf-8'>` zajistí správnou češtinu. Řádek `<meta http-equiv='refresh' content='2'>`
řekne prohlížeči, ať stránku každé 2 sekundy načte znovu. Tak uvidíš stále čerstvé hodnoty.
Stránku skládáme jako `String` po kouscích: `html += "...";`. V HTML píšeme apostrofy `'`
místo uvozovek, protože uvozovky `"` ohraničují text v C++.

## Krok za krokem

### Krok 1 – Připoj se ke školní WiFi
```cpp
#include <Biotelemetrie.h>
#include <WiFi.h>

void setup() {
  Serial.begin(115200);
  if (pripojWifi(10000)) {            // zkoušej nejdéle 10 s
    Serial.print("Moje IP adresa: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("Školní WiFi nenalezena.");
  }
}

void loop() {
}
```
Nahraj a otevři Sériový monitor (115200). Ve škole uvidíš IP adresu desky. Doma, nebo když deska
heslo uložené nemá, se vypíše „Školní WiFi nenalezena“. To vyřešíme v dalším kroku.

### Krok 2 – Když školní WiFi není, vytvoř vlastní síť
Do větve `else` přidej:
```cpp
WiFi.disconnect(true);                 // přestaň zkoušet školní síť
uint64_t mac = ESP.getEfuseMac();      // MAC adresa čipu (6 bajtů v jednom čísle)
char nazev[32];
sprintf(nazev, "Biotelemetrie-%02X%02X", (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
WiFi.mode(WIFI_AP);                    // deska bude přístupový bod
WiFi.softAP(nazev);                    // otevřená síť bez hesla
Serial.println(nazev);
Serial.println(WiFi.softAPIP());       // 192.168.4.1
```
`mac >> 32` posune číslo o 4 bajty, takže zbydou poslední dva bajty MAC adresy. `sprintf` je zapíše
do textu jako šestnáctková čísla (`%02X` = dvě číslice 0–9, A–F).
Na mobilu otevři seznam WiFi sítí a připoj se k síti se jménem ze Sériového monitoru.

> **Tip:** Mobil může hlásit „Síť nemá přístup k internetu“. Zvol *Zůstat připojen*. Když stránka
> pořád nejde otevřít, vypni na chvíli mobilní data – mobil pak nehledá desku na internetu.

### Krok 3 – První webová stránka
```cpp
#include <WebServer.h>

WebServer server(80);

void stranka() {
  server.send(200, "text/html; charset=utf-8", "<h1>Ahoj z desky!</h1>");
}

// na konec setup():
  server.on("/", stranka);
  server.begin();

void loop() {
  server.handleClient();
}
```
Do adresního řádku prohlížeče napiš `http://` a IP adresu desky, třeba `http://192.168.4.1`.
Uvidíš nadpis, který poslala deska. Mobil nebo počítač musí být ve stejné síti jako deska.

### Krok 4 – Živé hodnoty na stránce
Funkce `stranka()` teď poskládá celou stránku i s naměřenými hodnotami:
```cpp
void stranka() {
  pocetNavstev++;
  int tep = ppg.tep();
  String html = "<!DOCTYPE html><html lang='cs'><head>";
  html += "<meta charset='utf-8'>";
  html += "<meta http-equiv='refresh' content='2'>";   // obnovit za 2 s
  html += "</head><body><h1>Moje deska Biotelemetrie</h1>";
  html += "<p>Tep: <b>" + String(tep) + "</b> /min</p>";
  html += "<p>Deska běží: <b>" + casBehu() + "</b></p>";
  html += "</body></html>";
  server.send(200, "text/html; charset=utf-8", html);
}
```
Do `setup()` přidej `ppg.tep();` – tím se spustí měření tepu na pozadí. Polož prst na senzor
vpravo dole a sleduj, jak se tep po pár sekundách objeví v prohlížeči. Funkce `casBehu()` převede
`millis()` na minuty a sekundy. Náklon přidáš stejně: v `loop()` ho každých 100 ms změř
(jako v lekci 12) a do stránky vlož `String((int)round(nx))`.

### Krok 5 – Adresa na displeji
Bez počítače nevíš, jakou adresu deska dostala. Proto ji ukážeme na displeji, spolu se jménem sítě
a hodnotami. Funkce `kresliDisplej()` se volá 2× za sekundu:
```cpp
if (millis() - posledniKresleni >= 500) {
  posledniKresleni = millis();
  kresliDisplej();
}
```
Ještě jedna vychytávka: když při zapnutí desky držíš **BTN1**, deska školní WiFi přeskočí a hned
vytvoří vlastní síť. Hodí se, když se ve škole k desce přes školní síť nedostaneš
(některé sítě zařízení mezi sebou oddělují).
```cpp
if (digitalRead(BTN1) == HIGH && pripojWifi(10000)) {
```
Když je BTN1 stisknuté (`LOW`), první podmínka neplatí a `pripojWifi()` se vůbec nezavolá.
Celý program je v `L17_WiFi.ino`. Řádek „Návštěv stránky“ na displeji roste s každým obnovením.

## Úkoly
1. ★ Přidej na stránku další hodnotu, třeba stav tlačítka BTN2 („stisknuto“ / „puštěno“).
2. ★ Dej vlastní síti heslo: `WiFi.softAP(nazev, "tajne123");` (aspoň 8 znaků). Proměnnou pro něj
   nepojmenuj `heslo` – to jméno už používá knihovna desky.
3. ★★ Přidej druhou stránku `/info` s tvým jménem a popisem desky. Na hlavní stránku dej odkaz
   `<a href='/info'>O desce</a>`.
4. ★★ Jméno místo IP adresy: `#include <ESPmDNS.h>` a za připojení `MDNS.begin("biotel-jana");`.
   Stránka pak půjde otevřít i jako `http://biotel-jana.local`. Každá deska potřebuje jiné jméno
   a ne každý mobil a síť to umí.
5. ★★★ Obarvi tep na stránce: 50–100 /min zeleně, jinak oranžově (`<b style='color:green'>`).

## AI jako pomocník
Programy jsou teď delší a AI ti s nimi umí dobře pomoct: zkontroluje, jak je program rozdělený
do funkcí, vysvětlí neznámou funkci z knihovny (`WiFi`, `WebServer`) nebo najde chybu. Pravidlo ale
platí dál: **každý řádek, který nahraješ do desky, musíš umět vysvětlit**. Úkoly zkus nejdřív sám
a AI ber jako kolegu, který se občas sebejistě splete.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Co přesně dělá `server.handleClient()` a proč se musí volat v `loop()` pořád dokola? Co se stane,
> když bude v `loop()` `delay(3000)`?“

Vysvětlení si ověř pokusem: přidej do `loop()` hotového programu `delay(3000);` a v prohlížeči
stránku několikrát obnov. Jak rychle se načítá? Co dělá displej? Sedí to s tím, co AI tvrdila?
(Pak `delay` zase smaž.)

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že nikde nevypisuje heslo ke školní WiFi (`heslo`) – ani „pro kontrolu“ do Sériového monitoru,
  ani na displej nebo stránku – a že se připojuje přes `pripojWifi()`, ne s vymyšleným názvem sítě
  a heslem,
- že v `loop()` volá `server.handleClient()` a nemá tam dlouhý `delay()` – čas hlídá `millis()`,
- že stránka má `<meta charset='utf-8'>` a odpověď `text/html; charset=utf-8`, jinak se čeština
  rozsype,
- že na vlastní síti desky (`WiFi.softAP`) stránka nic nestahuje z internetu – ta síť internet nemá.

**Najdi chybu.** Tenhle kód napsala AI na zadání „vlastní WiFi síť desky a česká stránka, která
ukazuje, kolikrát bylo stisknuto BTN2, a sama se každou sekundu obnovuje“. Nahraje se, ale nedělá,
co má. Než rozbalíš řešení, zkus říct proč – a co bys změnil.
```cpp
#include <Biotelemetrie.h>
#include <WiFi.h>
#include <WebServer.h>

WebServer server(80);
int pocet = 0;                            // kolikrát bylo stisknuto BTN2

void stranka() {
  String html = "<html><head><meta http-equiv='refresh' content='1'></head><body>";
  html += "<h1>Počet stisků BTN2: " + String(pocet) + "</h1>";
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void setup() {
  Serial.begin(115200);
  pinMode(BTN2, INPUT);
  WiFi.softAP("Biotelemetrie-Jana");      // vlastní síť desky
  Serial.println(WiFi.softAPIP());        // 192.168.4.1
  server.on("/", stranka);
  server.begin();
}

void loop() {
  server.handleClient();
  if (digitalRead(BTN2) == LOW) {         // stisk
    pocet++;
    delay(1000);                          // ošetření zákmitů
  }
}
```
<details><summary>Řešení</summary>

Chyby jsou dvě:
1. `delay(1000)` v `loop()`: celou sekundu po stisku deska neobsluhuje prohlížeč, takže se stránka
   načítá pomalu, nebo vůbec. A ošetření zákmitů to není: když tlačítko držíš, přičte se jednička
   každou sekundu a rychlé stisky se ztratí. Počítej jen nový stisk jako v lekci 3, bez `delay()`:
```cpp
bool btn2Minule = false;                  // nad setup()
unsigned long zmenaBtn2 = 0;
...
  bool btn2 = digitalRead(BTN2) == LOW;
  if (btn2 != btn2Minule && millis() - zmenaBtn2 >= 50) {   // změna, ne zákmit
    zmenaBtn2 = millis();
    btn2Minule = btn2;
    if (btn2) pocet++;                    // právě stisknuto
  }
```
2. Stránka neříká, v jakém kódování je: chybí `<meta charset='utf-8'>` a `server.send` posílá jen
   `"text/html"`. Prohlížeč pak může „Počet stisků“ ukázat jako rozsypané znaky. Oprava:
   `server.send(200, "text/html; charset=utf-8", html);` a do `<head>` `<meta charset='utf-8'>`.

AI dává `delay()` na zákmity ze zvyku z jednoduchých příkladů a zapomíná, že vedle běží server.
Kódování často neřeší, protože anglický text bez háčků se nerozsype nikdy.
</details>

## Co dál
← [Lekce 16 – EKG a EMG](../L16_EKG_EMG/README.md)

→ [Lekce 18 – Živá data v prohlížeči](../L18_Web_graf/README.md): stránka se nebude celá obnovovat,
data si stáhne JavaScript a nakreslí z nich živý graf pulzu.
