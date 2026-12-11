#include <Arduino.h>

namespace {
constexpr unsigned long kBlinkMs = 500;
const uint8_t kLeds[] = {LED_RED, LED_GREEN, LED_BLUE};
}

void setup() {
  for (uint8_t led : kLeds) {
    // The Sense board's RGB LEDs are active low.
    digitalWrite(led, HIGH);
    pinMode(led, OUTPUT);
  }
}

void loop() {
  /*
  for (uint8_t led : kLeds) {
    digitalWrite(led, LOW);
    delay(kBlinkMs);
    digitalWrite(led, HIGH);
    delay(kBlinkMs);
  }
  */
}
