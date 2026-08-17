#include "led_button_test.h"
#include "config.h"
#include <Arduino.h>

static bool s_ledOn = false;
static bool s_wasConnected = false;
static unsigned long s_lastToggleMs = 0;

void ledTestInit() {
  pinMode(BOARD_LED_PIN, OUTPUT);
  for (uint8_t i = 0; i < 3; i++) {
    digitalWrite(BOARD_LED_PIN, HIGH);
    delay(150);
    digitalWrite(BOARD_LED_PIN, LOW);
    delay(150);
  }
  Serial.println("[LED] boot blink done - now BLE-connection heartbeat only");
}

void ledTestPoll(bool connected) {
  if (!connected) {
    if (s_wasConnected) {
      digitalWrite(BOARD_LED_PIN, LOW);
      s_ledOn = false;
    }
    s_wasConnected = false;
    return;
  }
  s_wasConnected = true;

  if (millis() - s_lastToggleMs > 500UL) {
    s_lastToggleMs = millis();
    s_ledOn = !s_ledOn;
    digitalWrite(BOARD_LED_PIN, s_ledOn ? HIGH : LOW);
  }
}

static bool s_serialButtonState = false;      // toggles each simulated press
static volatile bool s_serialButtonPending = false;

void serialButtonSimulatePress() {
  s_serialButtonPending = true;
  Serial.println("[BUTTON] simulated press (Serial 'b' command)");
}

bool serialButtonPollLedCommand(bool &ledOn) {
  if (!s_serialButtonPending) return false;
  s_serialButtonPending = false;
  s_serialButtonState = !s_serialButtonState;
  ledOn = s_serialButtonState;
  return true;
}
