#pragma once

// --- CAN (TWAI) pins on this ESP32 -----------------------------------------
// Wired to an SN65HVD230 transceiver - see ../README.md section 5 for wiring
// (VCC->3.3V, GND->GND common with the other node, D->CAN_TX_PIN,
// R->CAN_RX_PIN, CANH/CANL to the bus with a 120 ohm termination resistor
// at each physical end).
//
// Forbidden on ESP32: GPIO6-11 (internal flash - never touch).
// Input-only (can't be CAN_TX): GPIO34-39.
#define CAN_TX_PIN        GPIO_NUM_21
#define CAN_RX_PIN        GPIO_NUM_22

// Real bus (SN65HVD230 wired on both ends), not self-loopback.
#define CAN_LOOPBACK_TEST 0

// Must match ../iot_test/config.h - the CAN ID used for the BLE-triggered
// LED command.
#define CAN_ID_LED_CMD 0x200

// External LED wired to this ESP32: anode -> 330ohm-1k resistor -> this
// pin, cathode -> GND. Using a discrete LED instead of the onboard one
// since not every board exposes GPIO2 to a visible LED.
#define LED_PIN 4
