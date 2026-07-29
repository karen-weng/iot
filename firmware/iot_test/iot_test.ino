// T-SIM7000G bring-up / smoke test firmware.
//
// Exercises each subsystem independently so you can tell what's working:
//   - LTE + GNSS + MQTT (needs antennas + SIM + APN + broker)
//   - BLE advertising (needs nothing external)
//   - CAN/TWAI self-test (needs nothing external - see config.h CAN_LOOPBACK_TEST)
//
// Before flashing: copy secrets.example.h -> secrets.h and fill in your
// APN/broker details. See ../README.md for full setup + safety notes.

#include "config.h"
#include "secrets.h"
#include "modem_gps.h"
#include "ble_test.h"
#include "can_bus.h"
#include "led_button_test.h"

static bool modemReady = false;
static bool mqttStageEnabled = true;       // Stage 2: flip once Stage 1 confirms LTE registration
static bool locationStageEnabled = false;  // Stage 3: flip once Stage 2 confirms MQTT "online" publish
static unsigned long lastLocationMs = 0;

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== IoT device bring-up test ===");

  ledTestInit();                // no external wiring needed (onboard LED only)
  canBusInit();                 // no external wiring needed (self-test mode)
  bleTestInit(DEVICE_ID);       // no external wiring needed

  // Staged rollout - see ../README.md and the LTE bring-up plan. Powering on
  // the modem draws current spikes that need a 2A-capable supply (or the
  // LiPo battery) and an attached LTE antenna.
  modemReady = modemInit();
  if (modemReady && locationStageEnabled) {
    gnssInit();
  }
}

void loop() {
  bleTestPoll();
  ledTestPoll(bleTestIsConnected());
  canBusPoll();

  bool ledOn;
  if (bleTestPollLedCommand(ledOn)) {
    uint8_t data[1] = {(uint8_t)(ledOn ? 1 : 0)};
    canSendCommand(CAN_ID_LED_CMD, data, sizeof(data));
    Serial.printf("[MAIN] BLE command -> CAN LED %s\n", ledOn ? "ON" : "OFF");
    }

  if (modemReady && mqttStageEnabled) {
    mqttEnsureConnected();
    mqttLoop();

    if (locationStageEnabled &&
        (millis() - lastLocationMs > LOCATION_INTERVAL_MS || lastLocationMs == 0)) {
      lastLocationMs = millis();
      float lat = 0, lon = 0;
      bool haveFix = gnssGetFix(lat, lon);
      if (!haveFix) {
        Serial.println("[GNSS] no fix yet (needs clear sky view + a few minutes on cold start)");
      }
      mqttPublishLocation(haveFix, lat, lon);
    }
  }
}
