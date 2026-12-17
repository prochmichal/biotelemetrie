// =====================================================================
//  biotel_wifi.cpp – školní WiFi pro studenty: heslo, sit, pripojWifi()
//  Heslo není v kódu: čte se z paměti desky (NVS, oddíl "biotel_obn"), kam ho
//  při hromadném nahrání uložil tools/nahraj_desky.py (příkaz obnovy !wifi+=).
//  Stejné úložiště používá obnova: názvy sítí s0..s5, hesla p0..p5.
// =====================================================================
#include "Biotelemetrie.h"
#include <Preferences.h>
#include <WiFi.h>

static String s_sit, s_heslo;
static bool s_nacteno = false;

static void nacti() {
  if (s_nacteno) return;
  s_nacteno = true;
  Preferences p;
  if (!p.begin("biotel_obn", true)) return;          // deska nemá nic uložené
  int vyber = -1;
  for (int i = 0; i < 6; i++) {
    String s = p.getString(("s" + String(i)).c_str(), "");
    if (!s.length()) continue;
    if (vyber < 0) vyber = i;                         // jinak první uložená síť
    s.toLowerCase();
    if (s.indexOf("tuonet") >= 0) { vyber = i; break; }   // školní síť má přednost
  }
  if (vyber >= 0) {
    s_sit = p.getString(("s" + String(vyber)).c_str(), "");
    s_heslo = p.getString(("p" + String(vyber)).c_str(), "");
  }
  p.end();
}

const BiotelText heslo(1);
const BiotelText sit(0);
BiotelText::operator const char *() const { nacti(); return co_ ? s_heslo.c_str() : s_sit.c_str(); }
size_t BiotelText::length() const { nacti(); return co_ ? s_heslo.length() : s_sit.length(); }

bool pripojWifi(uint32_t casMs) {
  nacti();
  if (!s_sit.length()) return false;
  WiFi.mode(WIFI_STA);
  // název sítě porovnat bez ohledu na velikost písmen a připojit se pod tím, který síť vysílá
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n; i++) if (WiFi.SSID(i).equalsIgnoreCase(s_sit)) { s_sit = WiFi.SSID(i); break; }
  WiFi.scanDelete();
  WiFi.begin(s_sit.c_str(), s_heslo.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < casMs) delay(100);
  return WiFi.status() == WL_CONNECTED;
}
