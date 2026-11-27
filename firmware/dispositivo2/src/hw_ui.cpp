// Implementacion REAL de la UI para el ESP32. NUNCA se compilo todavia con el
// toolchain real (ver README): las llamadas a Adafruit_SSD1306, Wire y ledc* estan
// escritas segun arduino-esp32 2.x (el que fija platformio.ini) y hay que validarlas.
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Arduino.h>
#include <Wire.h>

#include "config.h"
#include "hw_ui.h"

namespace ob {
namespace {

// ---- OLED SSD1306 128x64 por I2C ----
// El OLED es OPCIONAL (consigna): si no esta conectado, la unidad sigue
// funcionando igual. Antes de cada dibujo se comprueba que conteste en el bus, y
// si volvio a aparecer se reinicializa (Recuperacion).
class OledDisplay : public IDisplay {
 public:
  OledDisplay() : oled_(OLED_WIDTH, OLED_HEIGHT, &Wire, -1), started_(false) {}

  void begin() {
    Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
    Wire.setTimeOut(20);  // ms: un bus trabado no puede frenar el loop() mas que esto
  }

  void draw(const UiScreen& s) override {
    if (!present()) {
      started_ = false;  // se reinicializa cuando vuelva
      return;
    }
    if (!started_) {
      started_ = oled_.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR);
      if (!started_) return;
    }
    oled_.clearDisplay();
    oled_.setTextSize(1);
    oled_.setTextColor(SSD1306_WHITE);
    for (uint8_t row = 0; row < kUiLines; ++row) {
      oled_.setCursor(0, row * 10);
      oled_.print(s.line[row]);
    }
    oled_.display();
  }

 private:
  bool present() {
    Wire.beginTransmission(OLED_I2C_ADDR);
    return Wire.endTransmission() == 0;
  }
  Adafruit_SSD1306 oled_;
  bool started_;
};

class PinLed : public ILed {
 public:
  void begin() {
    pinMode(UI_LED_PIN, OUTPUT);
    digitalWrite(UI_LED_PIN, LOW);
  }
  void set(bool on) override { digitalWrite(UI_LED_PIN, on ? HIGH : LOW); }
};

// Buzzer pasivo: se maneja con una onda cuadrada (LEDC). Con una frecuencia 0 queda en silencio.
class PwmBuzzer : public IBuzzer {
 public:
  void begin() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    // arduino-esp32 3.x: LEDC se maneja por pin (sin canal).
    ledcAttach(UI_BUZZER_PIN, UI_BUZZER_FREQ_HZ, 8);
    ledcWriteTone(UI_BUZZER_PIN, 0);
#else
    ledcSetup(UI_BUZZER_LEDC_CHANNEL, UI_BUZZER_FREQ_HZ, 8);
    ledcAttachPin(UI_BUZZER_PIN, UI_BUZZER_LEDC_CHANNEL);
    ledcWriteTone(UI_BUZZER_LEDC_CHANNEL, 0);
#endif
  }
  void set(bool on) override {
    const uint32_t f = on ? UI_BUZZER_FREQ_HZ : 0;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWriteTone(UI_BUZZER_PIN, f);
#else
    ledcWriteTone(UI_BUZZER_LEDC_CHANNEL, f);
#endif
  }
};

OledDisplay g_display;
PinLed g_led;
PwmBuzzer g_buzzer;
bool g_started = false;

void start_once() {
  if (g_started) return;
  g_started = true;
  g_display.begin();
  g_led.begin();
  g_buzzer.begin();
}

}  // namespace

IDisplay* hw_display() { start_once(); return &g_display; }
ILed* hw_led() { start_once(); return &g_led; }
IBuzzer* hw_buzzer() { start_once(); return &g_buzzer; }

}  // namespace ob
