// Vzor: zkopíruj jako wifi_secrets.h (ten se do gitu NEnahrává) a doplň sítě,
// ke kterým se obnova zkusí připojit. Dá se jich zadat libovolný počet.
// Na GitHubu se wifi_secrets.h vytvoří při buildu ze secretu OBNOVA_WIFI
// (jedna síť na řádek: NAZEV;HESLO) - viz tools/wifi_secrets.py.
// Bez sítí napevno se WiFi nastaví mobilem (deska vytvoří vlastní WiFi).
#define OBNOVA_WIFI_LIST {"domaci-sit", "heslo"}, {"skolni-sit", "heslo2"}
