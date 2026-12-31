#ifndef LED_BLINK_H
#define LED_BLINK_H

#include <Arduino.h>

// Nếu dùng LED rời nối qua điện trở (ví dụ chân số 8), đổi giá trị này thành 8
constexpr uint8_t DEFAULT_LED_PIN = LED_BUILTIN;
constexpr unsigned long DEFAULT_BLINK_INTERVAL_MS = 1000;

void ledInit(uint8_t pin = DEFAULT_LED_PIN);
void ledBlink(unsigned long intervalMs = DEFAULT_BLINK_INTERVAL_MS);

#endif // LED_BLINK_H
