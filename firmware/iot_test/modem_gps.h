#pragma once
#include <Arduino.h>

// Powers on the SIM7000G, brings up the LTE UART, waits for network
// registration and opens a GPRS/PDP context. Returns true on success.
bool modemInit();

// Turns on the modem's built-in GNSS receiver (shares the same UART/AT
// interface as the cellular side - there is no separate GPS wire on this
// module, the GNSS silicon is inside the SIM7000G chip itself).
bool gnssInit();

// Polls for a GNSS fix. Returns true if a valid fix was obtained.
bool gnssGetFix(float &lat, float &lon);

// Connects/reconnects to the MQTT broker over the LTE link. Safe to call
// repeatedly; only does work if not already connected.
bool mqttEnsureConnected();

// Publishes {"lat":..,"lon":..,"uptime_s":..} to <DEVICE_ID>/location.
// haveFix is no longer included in the payload; lat/lon just read 0.0 until
// a real fix arrives.
void mqttPublishLocation(bool haveFix, float lat, float lon);

// Must be called frequently from loop() to process incoming MQTT messages
// (this is what delivers arbitrary CAN commands from the broker).
void mqttLoop();

// Publishes "ON"/"OFF" (retained) to <DEVICE_ID>/led/state - the last state
// this device commanded over CAN. The receiver board has no MQTT connection
// of its own, so this is a best-effort report of what was sent, not a
// confirmed readback of the physical LED. Call right after every
// canSendCommand(CAN_ID_LED_CMD, ...).
void mqttPublishLedState(bool ledOn);
