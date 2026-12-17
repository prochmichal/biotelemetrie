#!/usr/bin/env python3
"""Nahraje do připojené desky Biotelemetrie celé vydání (demo + záchranný firmware)
a uloží do ní heslo k WiFi, které patří právě její MAC adrese (např. TUONET-IoT s IPSK).

Použití (spouštěj vždy s JEDNOU připojenou deskou):
    python3 tools/nahraj_desky.py               nahraje desku na USB
    python3 tools/nahraj_desky.py --kontrola    jen ukáže, co se načetlo ze seznamu hesel
    python3 tools/nahraj_desky.py --seznam      vypíše už nahrané desky

Seznam hesel (výchozí nahravani/tuonet-iot.txt, v gitu se ignoruje):
    jeden řádek na desku: MAC a za ní heslo, oddělené tabulátorem, středníkem nebo čárkou,
    např. 40:91:51:9b:1b:6c;heslo   – funguje i tabulka zkopírovaná z innet.vsb.cz
    (bere se první údaj za MAC, který není IP adresa).
Hesla skript nikdy nevypisuje.

Postup pro jednu desku:
  1. najde jediný sériový port a přečte MAC desky,
  2. stáhne (jednou) nejnovější biotelemetrie_cela_deska.bin z GitHubu,
  3. zapíše celou flash od 0x0 (smaže i staré nastavení v NVS),
  4. má-li deska heslo: spustí se rovnou obnova, skript jí pošle `!wifi+=SÍŤ;HESLO`
     a `!zpet`, takže se deska vrátí do dema,
  5. ověří, že demo naběhlo, a zapíše desku do nahravani/nahrane_desky.csv.
"""
import argparse
import datetime
import glob
import os
import re
import subprocess
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("CHYBA: chybí pyserial (pip3 install pyserial)")

KOREN = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SLOZKA = os.path.join(KOREN, "nahravani")
URL = "https://github.com/prochmichal/biotelemetrie/releases/latest/download/"
OTADATA = 0xE000
MAC_RE = re.compile(r"(?<![0-9A-Fa-f])((?:[0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}|(?:[0-9A-Fa-f]{4}\.){2}[0-9A-Fa-f]{4})(?![0-9A-Fa-f])")
IP_RE = re.compile(r"^(\d{1,3}(\.\d{1,3}){3}|[0-9A-Fa-f:]*:[0-9A-Fa-f:]+)(/\d+)?$")


def mac_norm(s):
    h = re.sub(r"[^0-9A-Fa-f]", "", s).lower()
    return ":".join(h[i:i + 2] for i in range(0, 12, 2))


def nacti_hesla(cesta):
    """{mac: heslo} ze souboru.

    Řádek s tabulátory (tabulka zkopírovaná z webu): heslo = první sloupec za MAC,
    který není IP ani MAC. Jinak tvar `MAC;heslo` (nebo MAC, čárka/mezera, heslo):
    heslo je celý zbytek řádku, smí tedy obsahovat i středník.
    """
    hesla = {}
    if not os.path.exists(cesta):
        return hesla
    for radek in open(cesta, encoding="utf-8-sig"):
        radek = radek.rstrip("\r\n")
        if "\t" in radek:
            pole = [p.strip() for p in radek.split("\t")]
            for i, p in enumerate(pole):
                if MAC_RE.fullmatch(p):
                    for q in pole[i + 1:]:
                        if q and not IP_RE.match(q) and not MAC_RE.fullmatch(q):
                            hesla[mac_norm(p)] = q
                            break
                    break
        else:
            m = MAC_RE.match(radek.strip())
            if m:
                zbytek = radek.strip()[m.end():]
                heslo = re.sub(r"^\s*[;,]?\s*", "", zbytek, count=1).strip()
                if heslo:
                    hesla[mac_norm(m.group(1))] = heslo
    return hesla


def esptool():
    kandidati = sorted(glob.glob(os.path.expanduser("~/Library/Arduino15/packages/esp32/tools/esptool_py/*/esptool")))
    kandidati += sorted(glob.glob(os.path.expanduser("~/.arduino15/packages/esp32/tools/esptool_py/*/esptool")))
    if kandidati:
        return [kandidati[-1]]
    for jmeno in ("esptool", "esptool.py"):
        if subprocess.run(["which", jmeno], capture_output=True).returncode == 0:
            return [jmeno]
    sys.exit("CHYBA: nenašel jsem esptool (nainstaluj jádro ESP32 v Arduino IDE)")


def najdi_port(zadany):
    if zadany:
        return zadany
    vzory = ["/dev/cu.usbserial*", "/dev/cu.SLAB_USBtoUART*", "/dev/cu.wchusbserial*", "/dev/cu.usbmodem*", "/dev/ttyUSB*"]
    porty = sorted({p for v in vzory for p in glob.glob(v)})
    if not porty:
        sys.exit("CHYBA: není připojená žádná deska (žádný sériový port)")
    if len(porty) > 1:
        sys.exit("CHYBA: připojeno víc zařízení – nech na USB jen jednu desku:\n  " + "\n  ".join(porty))
    return porty[0]


def port_volny(port):
    r = subprocess.run(["lsof", port], capture_output=True, text=True)
    if r.stdout.strip():
        sys.exit(f"CHYBA: port {port} používá jiný program:\n{r.stdout}")


def precti_mac(et, port):
    r = subprocess.run(et + ["--port", port, "read_mac"], capture_output=True, text=True)
    m = re.search(r"MAC:\s*([0-9a-fA-F:]{17})", r.stdout)
    if not m or "ESP32" not in r.stdout:
        sys.exit("CHYBA: deska neodpovídá (není to ESP32, nebo je špatný kabel/port)\n" + r.stdout[-600:])
    return m.group(1).lower()


def obraz(vynutit):
    os.makedirs(SLOZKA, exist_ok=True)
    verze = subprocess.run(["curl", "-fsSL", URL + "version.txt"], capture_output=True, text=True).stdout.strip()
    if not verze:
        sys.exit("CHYBA: nepodařilo se zjistit poslední vydání na GitHubu")
    cesta = os.path.join(SLOZKA, f"biotelemetrie_cela_deska_{verze}.bin")
    if vynutit or not os.path.exists(cesta):
        print(f"Stahuji vydání {verze} z GitHubu...")
        if subprocess.run(["curl", "-fsSL", "-o", cesta + ".tmp", URL + "biotelemetrie_cela_deska.bin"]).returncode:
            sys.exit("CHYBA: stažení obrazu se nepovedlo")
        os.replace(cesta + ".tmp", cesta)
    data = open(cesta, "rb").read()
    if len(data) < 0x290000 or data[0x1000] != 0xE9 or b"BIOTEL-OBNOVA-IMG-v1" not in data[0x290000:]:
        sys.exit(f"CHYBA: {cesta} není platný obraz celé desky – smaž ho a spusť znovu")
    return verze, cesta, data


def otadata(slot):
    import struct, zlib
    seq = slot + 1
    crc = zlib.crc32(struct.pack("<I", seq), 0xFFFFFFFF)
    e = struct.pack("<I", seq) + b"\xff" * 20 + struct.pack("<II", 0xFFFFFFFF, crc)
    return e + b"\xff" * (0x2000 - len(e))


class Linka:
    def __init__(self, port):
        self.s = serial.Serial()
        self.s.port, self.s.baudrate, self.s.timeout = port, 115200, 0.05
        self.s.dtr = self.s.rts = False   # DTR drží BOOT (IO0), RTS reset – oboje pustit
        self.s.open()
        self.buf = b""
        self.log = []

    def cekej(self, vzor, limit):
        konec = time.time() + limit
        while time.time() < konec:
            self.buf += self.s.read(512)
            while b"\n" in self.buf:
                l, self.buf = self.buf.split(b"\n", 1)
                t = l.decode("utf-8", "replace").strip()
                if not t or "IO0=" in t or t.startswith("#FB"):
                    continue
                self.log.append(t)
                m = re.search(vzor, t)
                if m:
                    return m
        return None

    def posli(self, text):
        self.s.write(text.encode() + b"\n")
        self.s.flush()

    def zavri(self):
        self.s.close()


def zapis(mac, verze, wifi, vysledek):
    os.makedirs(SLOZKA, exist_ok=True)
    cesta = os.path.join(SLOZKA, "nahrane_desky.csv")
    nova = not os.path.exists(cesta)
    with open(cesta, "a", encoding="utf-8") as f:
        if nova:
            f.write("cas;mac;vydani;wifi;vysledek\n")
        f.write(f"{datetime.datetime.now():%Y-%m-%d %H:%M:%S};{mac};{verze};{wifi};{vysledek}\n")


def seznam():
    cesta = os.path.join(SLOZKA, "nahrane_desky.csv")
    if not os.path.exists(cesta):
        print("Zatím není nahraná žádná deska.")
        return
    radky = open(cesta, encoding="utf-8").read().splitlines()[1:]
    posledni = {}
    for r in radky:
        posledni[r.split(";")[1]] = r
    print(open(cesta, encoding="utf-8").read().splitlines()[0])
    for r in posledni.values():
        print(r)
    ok = sum(1 for r in posledni.values() if r.endswith(";OK"))
    print(f"\nRůzných desek: {len(posledni)}, v pořádku: {ok}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--hesla", default=os.path.join(SLOZKA, "tuonet-iot.txt"), help="seznam MAC + heslo")
    ap.add_argument("--sit", default="tuonet-iot", help="název WiFi (velikost písmen nevadí)")
    ap.add_argument("--port", help="sériový port (jinak se najde sám)")
    ap.add_argument("--kontrola", action="store_true", help="jen vypíše načtené MAC a délky hesel")
    ap.add_argument("--seznam", action="store_true", help="vypíše nahrané desky")
    ap.add_argument("--znovu-stahnout", action="store_true", help="stáhne obraz z GitHubu znovu")
    a = ap.parse_args()

    if a.seznam:
        return seznam()
    hesla = nacti_hesla(a.hesla)
    if a.kontrola:
        print(f"{a.hesla}: {len(hesla)} desek s heslem")
        for mac, h in sorted(hesla.items()):
            print(f"  {mac}  heslo {len(h)} znaků")
        return
    if ";" in a.sit:
        sys.exit("CHYBA: název sítě nesmí obsahovat středník")

    et = esptool()
    port = najdi_port(a.port)
    port_volny(port)
    verze, cesta, data = obraz(a.znovu_stahnout)
    print(f"Port {port}, čtu MAC...")
    mac = precti_mac(et, port)
    heslo = hesla.get(mac)
    print(f"Deska {mac}: " + (f"heslo k {a.sit} nalezeno ({len(heslo)} znaků)" if heslo else
                              f"heslo k {a.sit} NENÍ v seznamu {os.path.basename(a.hesla)} – nahraji bez něj"))

    zapisovat = cesta
    if heslo:   # spustit rovnou obnovu (otadata -> ota_1), ať jí jde poslat heslo
        zapisovat = os.path.join(SLOZKA, "_obraz_se_startem_obnovy.bin")
        open(zapisovat, "wb").write(data[:OTADATA] + otadata(1) + data[OTADATA + 0x2000:])

    print(f"Nahrávám vydání {verze} (celá flash, asi 40 s)...")
    try:
        for baud in ("921600", "460800"):
            r = subprocess.run(et + ["--chip", "esp32", "--port", port, "--baud", baud, "write_flash", "-z", "0x0", zapisovat],
                               capture_output=True, text=True)
            if r.returncode == 0:
                break
            print(f"  nahrání při {baud} Bd selhalo, zkouším pomaleji...")
    finally:
        if zapisovat != cesta and os.path.exists(zapisovat):
            os.remove(zapisovat)
    if r.returncode:
        zapis(mac, verze, "ano" if heslo else "ne", "CHYBA nahrani")
        sys.exit("CHYBA: nahrání se nepovedlo\n" + (r.stdout + r.stderr)[-800:])

    li = Linka(port)
    vysledek = "OK"
    try:
        if heslo:
            if not li.cekej(r"#OBN Biotelemetrie obnova", 10):
                li.posli("!info")
                if not li.cekej(r"#OBN obnova v", 3):
                    vysledek = "CHYBA obnova nenabehla"
            if vysledek == "OK":
                li.posli(f"!wifi+={a.sit};{heslo}")
                if not li.cekej(r"#OBN pridana sit", 4):
                    vysledek = "CHYBA heslo neulozeno"
                li.posli("!zpet")
        if vysledek == "OK":
            m = li.cekej(r"#Biotelemetrie FW (\S+)", 20)
            vysledek = "OK" if m else "CHYBA demo nenabehlo"
            if m:
                print(f"Demo {m.group(1)} běží.")
    finally:
        li.zavri()

    zapis(mac, verze, "ano" if heslo else "ne", vysledek)
    if vysledek != "OK":
        print("Poslední výpis desky:\n  " + "\n  ".join(li.log[-12:]))
        sys.exit(f"CHYBA: {vysledek}")
    print(f"HOTOVO: deska {mac}, vydání {verze}, WiFi {a.sit}: {'heslo uloženo' if heslo else 'bez hesla'}.")


if __name__ == "__main__":
    main()
