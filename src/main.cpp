#include <Arduino.h>
#include "led_blink.h"

void setup() {
  ledInit(LED_BUILTIN);
}

void loop() {
  ledBlink(1000);
}
