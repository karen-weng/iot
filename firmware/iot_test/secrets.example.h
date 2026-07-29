#pragma once
// Copy this file to secrets.h and fill in real values.
// secrets.h is gitignored - never commit real credentials.

#define DEVICE_ID        "sim7000-test-01"   // must be unique per device

#define GPRS_APN         "your-carrier-apn"  // ask your SIM provider
#define GPRS_USER        ""
#define GPRS_PASS        ""

// Public test broker for smoke-testing only (test.mosquitto.org / broker.hivemq.com).
// Switch to your own broker before doing anything real - public brokers are
// unauthenticated and world-readable/writable.
#define MQTT_BROKER      "test.mosquitto.org"
#define MQTT_PORT        1883
#define MQTT_USER        ""
#define MQTT_PASS        ""
