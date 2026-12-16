#!/usr/bin/env python3
"""Vytvoří Biotelemetrie_Obnova/wifi_secrets.h ze seznamu sítí.

Seznam se čte z proměnné prostředí OBNOVA_WIFI (na GitHubu je to secret),
jedna síť na řádek ve tvaru  NAZEV;HESLO  (síť bez hesla: jen NAZEV).

    OBNOVA_WIFI=$'MV;heslo\\nSkola;heslo2' python3 tools/wifi_secrets.py > Biotelemetrie_Obnova/wifi_secrets.h
"""
import os


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


site = []
for radek in os.environ.get("OBNOVA_WIFI", "").splitlines():
    radek = radek.strip()
    if not radek or radek.startswith("#"):
        continue
    nazev, _, heslo = radek.partition(";")
    site.append((nazev.strip(), heslo))

print("// Vygenerováno tools/wifi_secrets.py – NENAHRÁVAT do gitu")
if site:
    print("#define OBNOVA_WIFI_LIST " + ", ".join("{%s, %s}" % (c_str(n), c_str(h)) for n, h in site))
