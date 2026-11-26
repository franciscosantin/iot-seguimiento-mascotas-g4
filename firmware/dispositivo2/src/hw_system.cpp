// Implementacion REAL para el ESP32. NUNCA se compilo todavia con el toolchain real
// (ver README). Soporta arduino-esp32 2.x (ESP-IDF 4.4, el de platformio.ini) y 3.x
// (ESP-IDF 5, el de Wokwi web): esp_task_wdt_init cambio de firma. Solo la 3.x se vio
// compilar (Wokwi); esp_reset_reason y RTC_NOINIT_ATTR siguen sin probarse en hardware.
#include <Arduino.h>
#include <esp_attr.h>
#include <esp_system.h>
#include <esp_task_wdt.h>

#include "config.h"
#include "hw_system.h"

namespace ob {
namespace {

// Memoria RTC sin inicializar: conserva su valor en un reinicio por software o por
// watchdog, y queda con basura tras un corte de energia (boot_update lo detecta con `magic`).
RTC_NOINIT_ATTR BootRecord g_rtc_record;

ResetCause map_reset(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return ResetCause::PowerOn;
    case ESP_RST_SW: return ResetCause::Software;
    case ESP_RST_TASK_WDT:
    case ESP_RST_INT_WDT:
    case ESP_RST_WDT: return ResetCause::Watchdog;
    case ESP_RST_PANIC: return ResetCause::Panic;
    case ESP_RST_BROWNOUT: return ResetCause::Brownout;
    default: return ResetCause::Other;
  }
}

class HwSystem : public ISystem {
 public:
  void begin() {
    // Si el loop() deja de alimentar al watchdog, la placa se reinicia sola.
    // El resultado de init se ignora: el watchdog ya puede estar iniciado por el sistema.
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    esp_task_wdt_config_t cfg;
    cfg.timeout_ms = static_cast<uint32_t>(WATCHDOG_TIMEOUT_S) * 1000u;
    cfg.idle_core_mask = (1u << ESP.getChipCores()) - 1u;  // como en 2.x: tambien vigila las tareas idle
    cfg.trigger_panic = true;
    // El core de Arduino 3.x ya lo inicia: en ese caso se reconfigura con nuestro timeout.
    if (esp_task_wdt_init(&cfg) == ESP_ERR_INVALID_STATE) esp_task_wdt_reconfigure(&cfg);
#else
    esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true);
#endif
    esp_task_wdt_add(nullptr);  // la tarea actual (loopTask)
  }
  void feed_watchdog() override { esp_task_wdt_reset(); }
  uint32_t free_heap_bytes() override { return ESP.getFreeHeap(); }
  void restart(RestartReason why) override {
    g_rtc_record.last_reason = static_cast<uint8_t>(why);
    esp_restart();
  }
  void heartbeat(uint32_t uptime_s) override { g_rtc_record.last_uptime_s = uptime_s; }
};

HwSystem g_system;
bool g_started = false;
ResetCause g_cause = ResetCause::Other;
BootRecord g_record;

void start_once() {
  if (g_started) return;
  g_started = true;
  g_cause = map_reset(esp_reset_reason());
  g_record = boot_update(g_rtc_record, g_cause);  // copia local: lo que se imprime no cambia con los latidos
  g_rtc_record = g_record;
  g_system.begin();
}

}  // namespace

ISystem* hw_system() { start_once(); return &g_system; }
BootRecord hw_boot_record() { start_once(); return g_record; }
ResetCause hw_reset_cause() { start_once(); return g_cause; }

}  // namespace ob
