/**
 * ============================================================================
 * @file    led_blink.h
 * @brief   Khai bao module dieu khien LED nhap nhay (non-blocking)
 * @board   ESP32 DOIT DevKit V1
 * ============================================================================
 */
#ifndef LED_BLINK_H
#define LED_BLINK_H

#include <Arduino.h>

#ifndef LED_PIN
#define LED_PIN 2 // LED onboard tren ESP32 DOIT DevKit V1
#endif

/**
 * @brief Khoi tao chan LED
 * @param pin Chan GPIO noi voi LED (mac dinh: LED_PIN)
 */
void led_init(uint8_t pin = LED_PIN);

/**
 * @brief Cap nhat trang thai LED nhap nhay khong chan luong (dung millis)
 * @param interval_ms Chu ky dao trang thai (ms), mac dinh 500ms
 */
void led_update(unsigned long interval_ms = 500);

#endif // LED_BLINK_H
