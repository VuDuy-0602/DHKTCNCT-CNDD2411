/**
 * ============================================================================
 * @file    led_blink.cpp
 * @brief   Cai dat module dieu khien LED nhap nhay (non-blocking)
 * @board   ESP32 DOIT DevKit V1
 * ============================================================================
 */
#include "led_blink.h"

static uint8_t s_led_pin = LED_PIN;
static bool s_led_state = false;
static unsigned long s_last_toggle_ms = 0;

void led_init(uint8_t pin) {
  s_led_pin = pin;
  s_led_state = false;
  s_last_toggle_ms = millis();
  pinMode(s_led_pin, OUTPUT);
  digitalWrite(s_led_pin, LOW);
}

void led_update(unsigned long interval_ms) {
  unsigned long now = millis();
  if (now - s_last_toggle_ms >= interval_ms) {
    s_last_toggle_ms = now;
    s_led_state = !s_led_state;
    digitalWrite(s_led_pin, s_led_state ? HIGH : LOW);
  }
}
