// CAN/TWAI receiver test - flash this to the second, plain ESP32 (not the
// T-SIM7000G). Wired to the T-SIM7000G over a real CAN bus (SN65HVD230
// transceiver on each end - see ../README.md section 5), it just logs
// every frame it receives, so you can confirm the T-SIM7000G's periodic
// test frame (see ../iot_test/iot_test.ino) actually crosses the physical
// bus instead of only self-looping back.

#include "config.h"
#include "can_bus.h"

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== CAN receiver test (node #2) ===");
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  canBusInit();
}

void loop() {
  uint32_t id;
  uint8_t data[8];
  uint8_t len;
  while (canBusReceiveOne(id, data, len)) {
    if (id == CAN_ID_LED_CMD && len >= 1) {
      digitalWrite(LED_PIN, data[0] ? HIGH : LOW);
      Serial.printf("[CAN] LED command -> %s\n", data[0] ? "ON" : "OFF");
    }
  }
  canBusCheckRecovery();
}
