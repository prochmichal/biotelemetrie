// biotel_hlidac.cpp – hlídač tlačítka BOOT: podržení 10 s => přepnutí do obnovy
//
// Spouští se sám (bez volání ze sketche): konstruktor zaregistruje idle hook
// FreeRTOS a ten po startu plánovače vytvoří malou úlohu na jádru 0.
#include "Biotelemetrie.h"
#include "biotel_flash.h"
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_rom_sys.h>
#include <esp_freertos_hooks.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <soc/gpio_reg.h>
#include <soc/io_mux_reg.h>
#include <soc/rtc_io_reg.h>

#define HOLD_MS  10000   // jak dlouho držet BOOT
#define ARM_MS     500   // BOOT musí být nejdřív aspoň takhle dlouho uvolněné

namespace {

volatile bool s_taskStarted = false;

uint32_t nowMs() { return (uint32_t)(esp_timer_get_time() / 1000); }

// Přečte BOOT (IO0). Vrátí false, když IO0 studentský program používá jinak
// (výstup, pull-down, RTC/dotyk, periferie) – pak hlídač nereaguje.
bool readBoot(bool *pressed) {
#if CONFIG_IDF_TARGET_ESP32
  if (REG_READ(GPIO_ENABLE_REG) & BIT(0)) return false;  // IO0 je výstup
  uint32_t mux = REG_READ(IO_MUX_GPIO0_REG);
  uint32_t sel = (mux >> MCU_SEL_S) & MCU_SEL_V;
  if (sel != 0 && sel != 2) return false;  // IO0 přepnutý na periferii (CLK_OUT1, EMAC)
  uint32_t rtc = REG_READ(RTC_IO_TOUCH_PAD1_REG);
  if (rtc & RTC_IO_TOUCH_PAD1_MUX_SEL) return false;  // IO0 v RTC režimu (dotyk T1 apod.)
  if (rtc & RTC_IO_TOUCH_PAD1_RDE) return false;      // pull-down => není to tlačítko BOOT
  if (!(mux & FUN_IE)) gpio_input_enable(GPIO_NUM_0);
  if (!(rtc & RTC_IO_TOUCH_PAD1_RUE)) gpio_pullup_en(GPIO_NUM_0);
  *pressed = (REG_READ(GPIO_IN_REG) & BIT(0)) == 0;
  return true;
#else
  (void)pressed;
  return false;
#endif
}

// Krátké zavibrování motorkem (IO2) – "můžeš pustit".
// PWM 1 kHz / 50 % místo plného sepnutí: menší proudový náraz při rozběhu
// motorku (plné sepnutí jednou vypadalo na podpětí a reset desky).
void buzz(int count, int onMs) {
  gpio_reset_pin(GPIO_NUM_2);
  gpio_set_direction(GPIO_NUM_2, GPIO_MODE_OUTPUT);
  for (int i = 0; i < count; i++) {
    for (int ms = 0; ms < onMs; ms++) {
      gpio_set_level(GPIO_NUM_2, 1);
      esp_rom_delay_us(500);
      gpio_set_level(GPIO_NUM_2, 0);
      esp_rom_delay_us(500);
    }
    vTaskDelay(pdMS_TO_TICKS(150));
  }
}

// ESP32 při restartu čte IO0: s drženým BOOT by skončil v režimu stahování.
// Proto se restartuje až po puštění tlačítka (nejdéle po 60 s).
void restartPoPusteni() {
  uint32_t t0 = nowMs();
  bool pressed = true;
  while (nowMs() - t0 < 60000) {
    if (!readBoot(&pressed) || !pressed) break;
    vTaskDelay(pdMS_TO_TICKS(20));
  }
  vTaskDelay(pdMS_TO_TICKS(150));
  esp_restart();
}

void watchTask(void *) {
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (run && run->address == BIOTEL_OBNOVA_ADDR) vTaskDelete(NULL);  // běžíme přímo v obnově

  bool armed = false, wasUp = false, wasDown = false;
  uint32_t upSince = 0, downSince = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(20));
    bool pressed = false;
    if (!readBoot(&pressed)) {
      armed = wasUp = wasDown = false;
      continue;
    }
    uint32_t t = nowMs();
    if (!pressed) {
      wasDown = false;
      if (!wasUp) { wasUp = true; upSince = t; }
      if (t - upSince >= ARM_MS) armed = true;
      continue;
    }
    wasUp = false;
    if (!armed) continue;
    if (!wasDown) { wasDown = true; downSince = t; }
    if (t - downSince < HOLD_MS) continue;

    armed = false;
    esp_rom_printf("\n[Biotelemetrie] BOOT drzeno 10 s -> prepinam do obnovy\n");
    if (biotel::prepareObnova()) {
      esp_rom_printf("[Biotelemetrie] pust BOOT, restartuji do obnovy\n");
      buzz(1, 250);
      restartPoPusteni();
    }
    esp_rom_printf("[Biotelemetrie] zachranny firmware na desce neni - pouzij webovou obnovu\n");
    buzz(3, 200);   // 3 zřetelné pulzy (motorek i modrá LED na IO2): obnova v desce chybí
  }
}

bool idleHook() {
  if (!s_taskStarted) {
    s_taskStarted = true;
    xTaskCreatePinnedToCore(watchTask, "biotel_boot", 4096, NULL, 2, NULL, 0);
  }
  return true;
}

__attribute__((constructor)) void registerHook() {
  esp_register_freertos_idle_hook_for_cpu(idleHook, 0);
}

}  // namespace

namespace Biotelemetrie {
bool spustObnovu() {
  if (!biotel::prepareObnova()) return false;
  restartPoPusteni();
  return true;
}
bool obnovaDostupna() { return biotel::obnovaValid(); }
}  // namespace Biotelemetrie
