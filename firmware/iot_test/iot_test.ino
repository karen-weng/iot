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
static bool mqttStageEnabled = true;      // Stage 2: flip once Stage 1 confirms LTE registration
static bool locationStageEnabled = true;  // Stage 3: publishes every LOCATION_INTERVAL_MS regardless
                                           // of fix status, so MQTT plumbing is provable indoors
                                           // ("fix":false) before a real GNSS fix outdoors.
static unsigned long lastLocationMs = 0;

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== IoT device bring-up test ===");

  ledTestInit();                // no external wiring needed (onboard LED only)
  canBusInit();                 // no external wiring needed (self-test mode)
  bleTestInit(b);       // no external wiring needed

  // Staged rollout - see ../README.md and the LTE bring-up plan. Powering on
  // the modem draws current spikes that need a 2A-capable supply (or the
  // LiPo battery) and an attached LTE antenna.
  modemReady = modemInit();
  if (modemReady && locationStageEnabled) {
    if (gnssInit()) {
      Serial.println("[GNSS] receiver enabled OK - waiting for satellite fix");
    } else {
      Serial.println("[GNSS] enableGPS() FAILED - receiver never turned on, fix will never arrive. Check antenna connector / try re-flashing.");
    }
  }
}

void loop() {
  bleTestPoll();
  ledTestPoll(bleTestIsConnected());
  canBusPoll();

  // Serial-only "button" for testing without a physical pushbutton - no
  // GPIO involved. Type 'b' + Enter in Serial Monitor.
  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'b' || c == 'B') {
      serialButtonSimulatePress();
    }
  }

  bool ledOn;
  if (bleTestPollLedCommand(ledOn)) {
    uint8_t data[1] = {(uint8_t)(ledOn ? 1 : 0)};
    canSendCommand(CAN_ID_LED_CMD, data, sizeof(data));
    Serial.printf("[MAIN] BLE command -> CAN LED %s\n", ledOn ? "ON" : "OFF");
    if (modemReady && mqttStageEnabled) mqttPublishLedState(ledOn);
    }
  if (serialButtonPollLedCommand(ledOn)) {
    uint8_t data[1] = {(uint8_t)(ledOn ? 1 : 0)};
    canSendCommand(CAN_ID_LED_CMD, data, sizeof(data));
    Serial.printf("[MAIN] serial 'b' command -> CAN LED %s\n", ledOn ? "ON" : "OFF");
    if (modemReady && mqttStageEnabled) mqttPublishLedState(ledOn);
  }

  if (modemReady && mqttStageEnabled) {
    mqttEnsureConnected();
    mqttLoop();

    if (locationStageEnabled &&
        (millis() - lastLocationMs > LOCATION_INTERVAL_MS || lastLocationMs == 0)) {
      lastLocationMs = millis();
      float lat = 0, lon = 0;
      bool haveFix = gnssGetFix(lat, lon);
      mqttPublishLocation(haveFix, lat, lon);
    }
  }
}
