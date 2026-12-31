#include "led_blink.h"

static uint8_t s_ledPin = DEFAULT_LED_PIN;
static bool s_ledState = false;
static unsigned long s_lastToggleMs = 0;

void ledInit(uint8_t pin) {
  s_ledPin = pin;
  s_ledState = true;
  s_lastToggleMs = millis();

  pinMode(s_ledPin, OUTPUT);
  digitalWrite(s_ledPin, HIGH); // Bắt đầu ở trạng thái bật LED
}

void ledBlink(unsigned long intervalMs) {
  unsigned long now = millis();
  if (now - s_lastToggleMs >= intervalMs) {
    s_lastToggleMs = now;
    s_ledState = !s_ledState;
    digitalWrite(s_ledPin, s_ledState ? HIGH : LOW);
  }
}
