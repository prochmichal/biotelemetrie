// biotel_flash.cpp – tabulka oddílů, výběr spouštěné aplikace, kontrola obnovy
#include "biotel_flash.h"
#include <string.h>
#include <stdlib.h>
#include <esp_flash.h>
#include <esp_image_format.h>
#include <esp_rom_crc.h>
#include <esp_heap_caps.h>
#include <esp_rom_sys.h>

namespace biotel {

// Tabulka oddílů vygenerovaná z extras/partitions.csv (gen_esp32part.py),
// 5 položek + MD5; zbytek do 0xC00 je 0xFF.
static const uint8_t kPtable[0xC0] = {
  0xAA, 0x50, 0x01, 0x02, 0x00, 0x90, 0x00, 0x00, 0x00, 0x50, 0x00, 0x00, 0x6E, 0x76, 0x73, 0x00,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0xAA, 0x50, 0x01, 0x00, 0x00, 0xE0, 0x00, 0x00, 0x00, 0x20, 0x00, 0x00, 0x6F, 0x74, 0x61, 0x64,
  0x61, 0x74, 0x61, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0xAA, 0x50, 0x00, 0x10, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x28, 0x00, 0x61, 0x70, 0x70, 0x30,
  0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0xAA, 0x50, 0x00, 0x11, 0x00, 0x00, 0x29, 0x00, 0x00, 0x00, 0x16, 0x00, 0x6F, 0x62, 0x6E, 0x6F,
  0x76, 0x61, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0xAA, 0x50, 0x01, 0x03, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0x01, 0x00, 0x63, 0x6F, 0x72, 0x65,
  0x64, 0x75, 0x6D, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
  0xEB, 0xEB, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
  0xCA, 0xDC, 0x7E, 0xE6, 0x29, 0x43, 0x2D, 0x90, 0x82, 0x3D, 0x82, 0x72, 0x16, 0x66, 0x2E, 0x67,
};
static const size_t kPtableFull = 0xC00;

// Značka záchranného firmwaru "BIOTEL-OBNOVA-IMG-v1", tady XOR 0x5A, aby ji
// neobsahoval každý studentský program (jinak by se dal splést s obnovou).
static const uint8_t kMarkerX[20] = {
  0x18, 0x13, 0x15, 0x0E, 0x1F, 0x16, 0x77, 0x15, 0x18, 0x14,
  0x15, 0x0C, 0x1B, 0x77, 0x13, 0x17, 0x1D, 0x77, 0x2C, 0x6B,
};

bool imageValid(uint32_t addr, uint32_t size, uint32_t *imageLen) {
  esp_partition_pos_t pos = {addr, size};
  esp_image_metadata_t md;
  memset(&md, 0, sizeof md);
  if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &md) != ESP_OK) return false;
  if (imageLen) *imageLen = md.image_len;
  return true;
}

static bool findMarker(uint32_t addr, uint32_t len) {
  const size_t M = sizeof kMarkerX, CH = 2048;
  uint8_t marker[sizeof kMarkerX];
  for (size_t i = 0; i < M; i++) marker[i] = kMarkerX[i] ^ 0x5A;
  uint8_t *buf = (uint8_t *)heap_caps_malloc(CH + M, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buf) return false;
  size_t keep = 0;
  bool found = false;
  for (uint32_t off = 0; off < len && !found;) {
    size_t n = (len - off < CH) ? (len - off) : CH;
    if (esp_flash_read(NULL, buf + keep, addr + off, n) != ESP_OK) break;
    size_t total = keep + n;
    for (size_t i = 0; i + M <= total; i++) {
      if (buf[i] == marker[0] && memcmp(buf + i, marker, M) == 0) {
        found = true;
        break;
      }
    }
    keep = (total < M - 1) ? total : (M - 1);
    memmove(buf, buf + total - keep, keep);
    off += n;
  }
  free(buf);
  return found;
}

bool obnovaValid() {
  uint32_t len = 0;
  if (!imageValid(BIOTEL_OBNOVA_ADDR, BIOTEL_OBNOVA_SIZE, &len)) return false;
  return findMarker(BIOTEL_OBNOVA_ADDR, len);
}

bool ptableMatches() {
  uint8_t cur[sizeof kPtable + 32];
  if (esp_flash_read(NULL, cur, BIOTEL_PTABLE_ADDR, sizeof cur) != ESP_OK) return false;
  if (memcmp(cur, kPtable, sizeof kPtable) != 0) return false;
  for (size_t i = sizeof kPtable; i < sizeof cur; i++)
    if (cur[i] != 0xFF) return false;
  return true;
}

esp_err_t writePtable() {
  uint8_t *buf = (uint8_t *)heap_caps_malloc(kPtableFull, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buf) return ESP_ERR_NO_MEM;
  memset(buf, 0xFF, kPtableFull);
  memcpy(buf, kPtable, sizeof kPtable);

  // Arduino jádro má zápis do oblasti tabulky oddílů zakázaný (abort).
  // Kopie popisovače flash bez kontroly chráněných oblastí to obejde;
  // zakázání cache a ostatní zámky zůstávají stejné jako u výchozího čipu.
  esp_flash_t chip = *esp_flash_default_chip;
  esp_flash_os_functions_t os = *chip.os_func;
  os.region_protected = NULL;
  chip.os_func = &os;

  esp_err_t e = ESP_FAIL;
  for (int attempt = 0; attempt < 3 && e != ESP_OK; attempt++) {
    e = esp_flash_erase_region(&chip, BIOTEL_PTABLE_ADDR, 0x1000);
    if (e == ESP_OK) e = esp_flash_write(&chip, buf, BIOTEL_PTABLE_ADDR, kPtableFull);
    if (e == ESP_OK && !ptableMatches()) e = ESP_ERR_INVALID_CRC;
  }
  free(buf);
  return e;
}

esp_err_t selectSlot(int slot) {
  // Položka otadata (esp_ota_select_entry_t): seq, label[20], state, crc.
  // Bootloader spustí ota_((seq-1) % 2); state 0xFFFFFFFF = bez rollbacku
  // (stejně jako boot_app0.bin, který zapisuje Arduino IDE).
  struct __attribute__((packed)) {
    uint32_t seq;
    uint8_t label[20];
    uint32_t state;
    uint32_t crc;
  } e;
  e.seq = (uint32_t)slot + 1;
  memset(e.label, 0xFF, sizeof e.label);
  e.state = 0xFFFFFFFF;
  e.crc = esp_rom_crc32_le(UINT32_MAX, (const uint8_t *)&e.seq, sizeof e.seq);
  esp_err_t r = esp_flash_erase_region(NULL, BIOTEL_OTADATA_ADDR, 0x2000);
  if (r == ESP_OK) r = esp_flash_write(NULL, &e, BIOTEL_OTADATA_ADDR, sizeof e);
  return r;
}

bool prepareObnova() {
  if (!obnovaValid()) return false;
  if (!ptableMatches()) {
    esp_err_t e = writePtable();
    esp_rom_printf("[Biotelemetrie] tabulka oddilu prepsana: %s\n", e == ESP_OK ? "OK" : "CHYBA");
    if (e != ESP_OK) return false;
  }
  esp_err_t e = selectSlot(1);
  esp_rom_printf("[Biotelemetrie] vyber obnovy: %s\n", e == ESP_OK ? "OK" : "CHYBA");
  return e == ESP_OK;
}

}  // namespace biotel
