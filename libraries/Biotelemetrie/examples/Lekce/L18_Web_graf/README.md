# Lekce 18 – Živá data v prohlížeči

> **Motivace:** Kardiolog dnes nemusí sedět vedle pacienta. Pacient s implantovaným
> kardiostimulátorem nebo s náplastí na EKG posílá data přes internet a lékař vidí křivku jeho srdce
> v prohlížeči, klidně přes půl republiky. Tomu se říká **telemedicína**. Dnes postavíš její malou
> verzi: pulzní vlnu z prstu uvidíš jako živý graf v mobilu a z mobilu rozsvítíš LED na desce.

| | |
|---|---|
| **Naučíš se** | formát JSON, JavaScript `fetch()`, kreslení na `<canvas>`, parametry v adrese (`?r=255`), surový text `R"rawliteral(...)rawliteral"` |
| **Na desce použiješ** | WiFi, PPG senzor (tep a pulzní vlna), akcelerometr MPU6050, 5 RGB LED, displej |
| **Čas** | 90 minut |
| **Hotový program** | `L18_Web_graf.ino` (Arduino IDE: *Soubor → Příklady → Biotelemetrie → Lekce → L18_Web_graf*) |

## Jak to funguje
V lekci 17 se celá stránka každé 2 s načetla znovu. Pro graf je to moc pomalé a obrazovka bliká.
Teď to rozdělíme:
1. Prohlížeč si **jednou** stáhne stránku `/` (HTML, vzhled a program v JavaScriptu).
2. JavaScript pak každých 200 ms stáhne z adresy `/data` **jen čísla** a překreslí graf.

**JSON** je domluvený tvar, ve kterém si programy posílají data. Vypadá takhle:
```json
{"tep":72,"prst":1,"x":3.5,"y":-1.2,"ppg":[1510,1523,1540]}
```
Každá hodnota má jméno v uvozovkách a za dvojtečkou číslo. V hranatých závorkách je **pole**
(seznam čísel). JavaScript z toho jedním příkazem udělá objekt: `data.tep` je pak 72.

**JavaScript** je programovací jazyk, který běží v prohlížeči. Je podobný C++:
- `let body = [];` – proměnná (tady prázdné pole), `const` je proměnná, která se nemění,
- `await fetch('/data')` – pošle desce požadavek a počká na odpověď (`async` funkce umí čekat),
- `document.getElementById('tep').textContent = 72;` – přepíše text v prvku stránky s `id="tep"`,
- `setTimeout(nactiData, 200);` – zavolej funkci znovu za 200 ms (jako `millis()` časovač).

**`<canvas>`** je plátno na kreslení, podobné displeji z lekce 11: `moveTo(x, y)` přesune pero,
`lineTo(x, y)` vede čáru, `stroke()` ji nakreslí.

**Proč posílat víc vzorků naráz?** Pulzní vlna se mění rychle. Kdyby deska poslala jen jedno číslo
každých 200 ms, graf by měl 5 bodů za sekundu a tvar pulzu by se ztratil. Deska proto měří každých
20 ms (50× za sekundu), vzorky si ukládá do pole a při dotazu pošle všechny najednou.

**Surový text.** Celá stránka je v programu jako jeden dlouhý text. V obyčejném `"..."` by se
každá uvozovka musela psát jako `\"` a text by nesměl mít víc řádků. Zápis
`R"rawliteral( ... )rawliteral"` bere vše mezi závorkami doslova. Slovo `rawliteral` je jen
značka konce – stačí, že se uvnitř stránky nevyskytuje.

**Parametry v adrese.** Adresa `/led?r=255&g=0&b=0` nese tři hodnoty. Na desce je přečteš přes
`server.arg("r")` – dostaneš text `"255"` a `.toInt()` z něj udělá číslo.

Stránka nic nestahuje z internetu (žádné knihovny z webu). Vlastní síť desky totiž internet nemá.

## Krok za krokem
Začni programem z lekce 17: funkce `spustWifi()` a `server.handleClient()` v `loop()` zůstávají.

### Krok 1 – Data ve formátu JSON
Přidej funkci, která pošle tep a náklon jako JSON, a zaregistruj ji v `setup()`:
```cpp
void posliData() {
  String json = "{";
  json += "\"tep\":" + String(ppg.tep());
  json += ",\"x\":" + String(nx, 1);
  json += ",\"y\":" + String(ny, 1);
  json += "}";
  server.send(200, "application/json", json);
}

// v setup():
  server.on("/data", posliData);
```
V C++ textu se uvozovka píše `\"`. Otevři v prohlížeči `http://192.168.4.1/data` (nebo IP desky).
Uvidíš holá data, třeba `{"tep":0,"x":2.0,"y":-1.5}`. Nakloň desku a stránku obnov – čísla se změní.

### Krok 2 – Stránka, která si data stahuje sama
Stránku ulož do surového textu a pošli ji na adrese `/`:
```cpp
const char STRANKA[] = R"rawliteral(
<!DOCTYPE html>
<html lang="cs"><head><meta charset="utf-8"></head>
<body>
<h1>Živá data z desky</h1>
<p>Tep: <span id="tep">–</span> /min</p>
<script>
async function nactiData() {
  const odpoved = await fetch('/data');
  const data = await odpoved.json();
  document.getElementById('tep').textContent = data.tep;
  setTimeout(nactiData, 200);      // za 200 ms znovu
}
nactiData();
</script>
</body></html>
)rawliteral";

void stranka() {
  server.send(200, "text/html; charset=utf-8", STRANKA);
}
```
Otevři `http://192.168.4.1`. Polož prst na senzor – tep se na stránce objeví sám, bez obnovování.

> **Tip:** Když stránka nedělá, co má, stiskni v prohlížeči na počítači **F12** a otevři záložku
> *Console*. JavaScript tam vypisuje chyby i s číslem řádku.

### Krok 3 – Sbírej vzorky pulzní vlny
Deska si každých 20 ms uloží jeden vzorek PPG do pole. Při dotazu `/data` je všechny pošle
a pole vyprázdní:
```cpp
const int MAX_VZORKU = 50;
int noveVzorky[MAX_VZORKU];
int pocetNovych = 0;

// v loop(), každých 20 ms:
  if (pocetNovych < MAX_VZORKU) {
    noveVzorky[pocetNovych] = ppg.signal();
    pocetNovych++;
  }

// v posliData(), před uzavřením JSON:
  json += ",\"ppg\":[";
  for (int i = 0; i < pocetNovych; i++) {
    if (i > 0) json += ",";
    json += String(noveVzorky[i]);
  }
  json += "]";
  pocetNovych = 0;
```
Na adrese `/data` teď uvidíš pole s asi deseti čísly. Když se nikdo nedívá, pole se naplní
a další vzorky se zahodí – paměť nepřeteče.

### Krok 4 – Nakresli graf
Do stránky přidej plátno `<canvas id="graf" width="600" height="200"></canvas>`. V JavaScriptu
přidávej nové vzorky na konec pole `body` a nech jen posledních 300 (6 sekund):
```js
body = body.concat(data.ppg);
if (body.length > BODU) body = body.slice(-BODU);
```
Funkce `kresliGraf()` najde nejmenší a největší hodnotu a graf podle nich roztáhne na celou výšku
plátna (automatické měřítko):
```js
const y = platno.height - 10 - (body[i] - min) / (max - min) * (platno.height - 20);
if (i == 0) g.moveTo(x, y); else g.lineTo(x, y);
```
Polož prst na senzor a počkej pár sekund, než se signál ustálí. Uvidíš pulzní vlnu: strmý náběh
při stahu srdce a pomalejší pokles.

### Krok 5 – Ovládej LED z prohlížeče
Na desce přidej odpověď na adresu `/led`:
```cpp
void nastavLed() {
  ledR = server.arg("r").toInt();       // text z adresy -> číslo
  ledG = server.arg("g").toInt();
  ledB = server.arg("b").toInt();
  ledR = constrain(ledR, 0, 255);       // jen 0–255
  ledG = constrain(ledG, 0, 255);
  ledB = constrain(ledB, 0, 255);
  pixels.fill(pixels.Color(ledR, ledG, ledB));   // všech 5 LED stejnou barvou
  pixels.show();
  server.send(200, "text/plain", "OK");
}
// v setup():  server.on("/led", nastavLed);
```
Na stránce stačí tlačítko, které pošle požadavek:
```html
<button onclick="led(255, 0, 0)">Červená</button>
<script>
function led(r, g, b) {
  fetch('/led?r=' + r + '&g=' + g + '&b=' + b);
}
</script>
```
`constrain` hlídá, aby z prohlížeče nepřišla nesmyslná hodnota. Jas LED nech nízko
(`pixels.setBrightness(30)`): WiFi si bere hodně proudu, a kdyby k tomu naplno svítily LED,
deska by se mohla restartovat. Celý program, i s výběrem libovolné barvy, je v `L18_Web_graf.ino`.

## Úkoly
1. ★ Přidej tlačítko „Žlutá“ a „Bílá“. Zkus změnit barvu čáry grafu (`g.strokeStyle`).
2. ★ Na displej desky přidej, kolik vzorků poslala deska v poslední odpovědi.
3. ★★ Nakresli do stejného plátna druhou čáru pro náklon X (posílej ho taky jako pole vzorků).
4. ★★ Přidej na stránku tlačítko „Pípni“, které na adrese `/pip` spustí `tone(PiezoBuzz, 880, 200)`.
5. ★★★ Otevři stránku ve dvou oknech naráz. Proč je graf v obou trhaný? Vymysli opravu:
   deska bude vzorky číslovat a každé okno si vezme jen ty, které ještě nemá.

## AI jako pomocník
Teď píšeš ve třech jazycích naráz: C++ v desce, HTML a JavaScript ve stránce. AI ti vysvětlí
neznámou funkci (`fetch`, `await`, `canvas`) a pomůže hledat chybu, když stránka nic neukazuje.
Ale **každý řádek, který nahraješ, musíš umět vysvětlit** – i ten v JavaScriptu. Úkoly zkus
nejdřív sám. A pamatuj, že AI se v JavaScriptu plete stejně sebejistě jako v C++.

**Nech si vysvětlit – a pak to ověř na desce.** Vlož do AI [popis desky pro AI](../../../extras/PRO_AI.md)
a zeptej se na princip, ne na hotový program:
> „Proč si stránka stahuje data přes `fetch('/data')` každých 200 ms, místo aby se celá obnovovala
> jako v lekci 17? A proč deska v jedné odpovědi posílá víc vzorků najednou?“

Vysvětlení si ověř pokusem: otevři stránku na počítači, stiskni **F12** a v záložce *Network*
(*Síť*) sleduj dotazy na `/data`. Jak často chodí? Kolik čísel je v poli `ppg` v jedné odpovědi?
Pak stránku zavři, chvíli počkej a otevři rovnou adresu `/data` desky – kolik vzorků je tam teď?
Sedí to s tím, co AI tvrdila?

**Kontroluj, co AI napíše.** Když ti AI napíše kód k této lekci, zkontroluj:
- že stránka nic nestahuje z internetu (knihovny na grafy, písma) – na vlastní síti desky internet
  není a stránka zůstane prázdná,
- že JSON je platný: názvy v uvozovkách (v C++ `\"`) a čárky jen **mezi** hodnotami – jedna čárka
  navíc a `odpoved.json()` skončí chybou,
- že zápis do pole hlídá jeho velikost (`pocetNovych < MAX_VZORKU`), jinak program přepíše cizí
  paměť,
- že hodnoty z adresy (`server.arg`) ořízne pomocí `constrain` – z prohlížeče může přijít cokoli.

**Najdi chybu.** AI dostala zadání „každých 20 ms ulož vzorek PPG a na adrese `/data` pošli tep
a všechny nové vzorky jako JSON“. Tady je jen část jejího programu – zbytek (WiFi, server, stránka
s grafem a `loop()`, který volá `zmer()` každých 20 ms) je stejný jako v lekci. Stránka se načte,
ale tep ani graf se neobjeví. Než rozbalíš řešení, zkus říct proč – a co bys změnil.
```cpp
const int MAX_VZORKU = 50;                // místo na 1 s vzorků
int noveVzorky[MAX_VZORKU];
int pocetNovych = 0;

// volá se z loop() každých 20 ms
void zmer() {
  noveVzorky[pocetNovych] = ppg.signal();
  pocetNovych++;
}

// "/data" -> tep a nové vzorky jako JSON
void posliData() {
  String json = "{\"tep\":" + String(ppg.tep()) + ",\"ppg\":[";
  for (int i = 0; i < pocetNovych; i++) {
    json += String(noveVzorky[i]) + ",";
  }
  json += "]}";
  pocetNovych = 0;
  server.send(200, "application/json", json);
}
```
<details><summary>Řešení</summary>

Chyby jsou dvě:
1. Za každým číslem je čárka, i za posledním: `"ppg":[1510,1523,]`. To není platný JSON,
   `odpoved.json()` skončí chybou a stránka nic neukáže (v konzoli F12 uvidíš `SyntaxError`).
   Hotová stránka z lekce by hlásila „Spojení s deskou přerušeno…“, i když WiFi funguje – ani
   chybové hlášce se nedá věřit naslepo. Čárka patří jen **mezi** čísla:
```cpp
    if (i > 0) json += ",";
    json += String(noveVzorky[i]);
```
2. `zmer()` zapisuje do pole bez kontroly. Když stránka není otevřená, nikdo vzorky neodebírá
   a `pocetNovych` přeroste 50 – program pak zapisuje **za konec pole**, do paměti jiných
   proměnných. Deska se začne chovat divně nebo se restartuje. Oprava:
```cpp
  if (pocetNovych < MAX_VZORKU) {         // plné pole = nikdo se nedívá, vzorek zahoď
    noveVzorky[pocetNovych] = ppg.signal();
    pocetNovych++;
  }
```
AI chybu dělá, protože JSON skládaný po kouscích „vypadá“ správně a vyzkoušet ho nemůže. Ty ano:
otevři adresu `/data` v prohlížeči a podívej se, co deska opravdu posílá.
</details>

**Porovnej.** Až sám vyřešíš úkol 4 (tlačítko „Pípni“), nech si od AI napsat její verzi. Co je
jinak? Která je čitelnější? Pošle AI prohlížeči odpověď (`server.send`) jako `nastavLed()`?
A nepoužila v obsluze `/pip` `delay()`?

## Co dál
← [Lekce 17 – WiFi a web](../L17_WiFi/README.md)

→ [Lekce 19 – Hra](../L19_Hra/README.md): z displeje, akcelerometru, LED a vibrací poskládáš
vlastní hru Lovec srdíček.
