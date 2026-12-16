#!/usr/bin/env python3
"""Sestaví soubory pro vydání a pro webovou obnovu desky Biotelemetrie.

Použití:
    sestav_obrazy.py <build_demo> <build_obnova> <výstup> <verze>

<build_demo>, <build_obnova> = složky z `arduino-cli compile --build-path ...`

Výstup:
    biotelemetrie_demo.bin        demo (stahuje ho záchranný firmware přes WiFi)
    version.txt                   verze dema
    biotelemetrie_obnova.bin      záchranný firmware (oddíl "obnova", 0x290000)
    biotelemetrie_cela_deska.bin  celá flash od adresy 0x0 (esptool write_flash 0x0 ...)
    web/firmware/*, web/manifest.json   díly pro webovou obnovu (ESP Web Tools)
"""
import glob
import json
import os
import shutil
import struct
import sys
import zlib

BOOTLOADER = 0x1000
PTABLE = 0x8000
OTADATA = 0xE000
APP0, APP0_SIZE = 0x10000, 0x280000
OBNOVA, OBNOVA_SIZE = 0x290000, 0x160000
MARKER = b"BIOTEL-OBNOVA-IMG-v1"


def chyba(msg):
    sys.exit("CHYBA: " + msg)


def soubor(slozka, pripona):
    nalez = [p for p in glob.glob(os.path.join(slozka, "*" + pripona)) if not p.endswith(".merged.bin")]
    if len(nalez) != 1:
        chyba(f"v {slozka} čekám právě jeden soubor *{pripona}, našel jsem {nalez}")
    return open(nalez[0], "rb").read()


def otadata(slot):
    """Výběr spouštěné aplikace (stejný formát jako boot_app0.bin z Arduino IDE)."""
    seq = slot + 1
    crc = zlib.crc32(struct.pack("<I", seq), 0xFFFFFFFF)
    e = struct.pack("<I", seq) + b"\xff" * 20 + struct.pack("<II", 0xFFFFFFFF, crc)
    return e + b"\xff" * (0x2000 - len(e))


def zkontroluj_tabulku(ptable):
    oddily = {}
    for i in range(0, len(ptable), 32):
        e = ptable[i:i + 32]
        if e[:2] != b"\xaa\x50":
            break
        typ, podtyp, adr, vel = struct.unpack("<BBII", e[2:12])
        oddily[e[12:28].rstrip(b"\x00").decode()] = (typ, podtyp, adr, vel)
    if oddily.get("app0") != (0, 0x10, APP0, APP0_SIZE) or oddily.get("obnova") != (0, 0x11, OBNOVA, OBNOVA_SIZE):
        chyba(f"tabulka oddílů neodpovídá rozložení Biotelemetrie: {oddily}")


def main():
    if len(sys.argv) != 5:
        chyba(__doc__)
    b_demo, b_obnova, out, verze = sys.argv[1:]
    verze = verze.lstrip("v") or "?"

    demo = soubor(b_demo, ".ino.bin")
    obnova = soubor(b_obnova, ".ino.bin")
    bootloader = soubor(b_obnova, ".ino.bootloader.bin")
    ptable = soubor(b_obnova, ".ino.partitions.bin")

    zkontroluj_tabulku(ptable)
    if demo[0] != 0xE9 or obnova[0] != 0xE9:
        chyba("demo nebo obnova není obraz aplikace ESP32")
    if len(demo) > APP0_SIZE:
        chyba(f"demo má {len(demo)} B, do app0 se vejde jen {APP0_SIZE} B")
    if len(obnova) > OBNOVA_SIZE:
        chyba(f"obnova má {len(obnova)} B, oddíl má jen {OBNOVA_SIZE} B")
    if MARKER not in obnova:
        chyba("v obnově chybí značka BIOTEL-OBNOVA-IMG-v1")
    if MARKER in demo:
        chyba("demo obsahuje značku obnovy - hlídač by ho považoval za záchranný firmware")

    web_fw = os.path.join(out, "web", "firmware")
    os.makedirs(web_fw, exist_ok=True)
    open(os.path.join(out, "biotelemetrie_demo.bin"), "wb").write(demo)
    open(os.path.join(out, "biotelemetrie_obnova.bin"), "wb").write(obnova)
    open(os.path.join(out, "version.txt"), "w").write(verze + "\n")

    dily = [
        ("bootloader.bin", BOOTLOADER, bootloader),
        ("partitions.bin", PTABLE, ptable),
        ("otadata.bin", OTADATA, otadata(0)),
        ("demo.bin", APP0, demo),
        ("obnova.bin", OBNOVA, obnova),
    ]
    cela = bytearray(b"\xff" * (OBNOVA + len(obnova)))
    for nazev, adr, data in dily:
        open(os.path.join(web_fw, nazev), "wb").write(data)
        cela[adr:adr + len(data)] = data
    open(os.path.join(out, "biotelemetrie_cela_deska.bin"), "wb").write(cela)

    manifest = {
        "name": "Biotelemetrie – demo a záchranný firmware",
        "version": verze,
        "new_install_prompt_erase": True,
        "builds": [{
            "chipFamily": "ESP32",
            "parts": [{"path": "firmware/" + n, "offset": a} for n, a, _ in dily],
        }],
    }
    json.dump(manifest, open(os.path.join(out, "web", "manifest.json"), "w"), ensure_ascii=False, indent=2)

    web_zdroj = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "web")
    for f in os.listdir(web_zdroj):
        shutil.copy(os.path.join(web_zdroj, f), os.path.join(out, "web", f))

    print(f"demo {len(demo)} B ({100 * len(demo) // APP0_SIZE} % app0), "
          f"obnova {len(obnova)} B ({100 * len(obnova) // OBNOVA_SIZE} % oddílu), verze {verze}")


if __name__ == "__main__":
    main()
