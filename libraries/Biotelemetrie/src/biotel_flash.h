// biotel_flash.h – rozložení flash desky Biotelemetrie a práce s ním
// (používá hlídač tlačítka BOOT i záchranný firmware Biotelemetrie_Obnova)
#pragma once
#include <stdint.h>
#include <esp_err.h>

// Musí odpovídat extras/partitions.csv
#define BIOTEL_PTABLE_ADDR   0x8000
#define BIOTEL_OTADATA_ADDR  0xE000
#define BIOTEL_APP0_ADDR     0x10000    // demo nebo studentský program
#define BIOTEL_APP0_SIZE     0x280000
#define BIOTEL_OBNOVA_ADDR   0x290000   // záchranný firmware
#define BIOTEL_OBNOVA_SIZE   0x160000

namespace biotel {
// Platný obraz aplikace (hlavička, kontrolní součty, SHA-256) na dané adrese?
bool imageValid(uint32_t addr, uint32_t size, uint32_t *imageLen = nullptr);
// Je v oddílu obnova platný záchranný firmware (obraz + značka)?
bool obnovaValid();
// Odpovídá tabulka oddílů na 0x8000 rozložení Biotelemetrie?
bool ptableMatches();
// Zapíše tabulku oddílů Biotelemetrie (s kontrolou zpětným čtením)
esp_err_t writePtable();
// Nastaví, co bootloader spustí: 0 = app0 (demo/student), 1 = obnova
esp_err_t selectSlot(int slot);
// Ověří obnovu, případně opraví tabulku a vybere obnovu. Bez restartu.
bool prepareObnova();
}  // namespace biotel
