#pragma once

// ---------------------------------------------------------------------------
// Board: LilyGO T-SIM7000G (ESP32 + SIM7000G modem, UART-connected)
//
// !! VERIFY BEFORE FLASHING !!
// T-SIM7000G has multiple hardware revisions with DIFFERENT pin mappings.
// The values below match the most common revision (silkscreen "T-SIM7000G").
// Cross-check against the pinout diagram / schematic for YOUR board
// (LilyGO-T-SIM7000G GitHub repo has per-revision schematics) before use.
// Using the wrong PWRKEY/POWER pin just fails to power the modem on -
// it will not damage anything, but it will waste your time debugging.
// ---------------------------------------------------------------------------

// --- Modem UART (shared by AT commands for both LTE and GNSS) ---
#define MODEM_UART_BAUD   115200
#define MODEM_RX_PIN      26   // ESP32 RX2 <- SIM7000G TXD (confirmed via AT passthrough test - AT got OK with 26/27, not 27/26)
#define MODEM_TX_PIN      27   // ESP32 TX2 -> SIM7000G RXD (confirmed via AT passthrough test - AT got OK with 26/27, not 27/26)
#define MODEM_PWRKEY_PIN  4
#define MODEM_DTR_PIN     25   // not used for this test, kept for reference

// --- Onboard peripherals to avoid stepping on ---
#define BOARD_SD_MISO     2
#define BOARD_SD_MOSI     15
#define BOARD_SD_SCLK     14
#define BOARD_SD_CS       13
#define BOARD_LED_PIN     12
#define BOARD_BAT_ADC     35

// --- CAN (TWAI) test pins -------------------------------------------------
// These are NOT wired to anything yet (no transceiver connected). Pick two
// free GPIOs that are NOT in the forbidden list below, and NOT one of the
// board pins above. GPIO21/22 (the I2C/Grove header) are used here as a
// common default - CONFIRM they are free on your revision before wiring the
// SN65HVD230 later (some revisions use them for an onboard RTC).
//
// Forbidden on ESP32: GPIO6-11 (internal flash - never touch).
// Input-only (can't be CAN_TX): GPIO34-39.
#define CAN_TX_PIN        GPIO_NUM_21
#define CAN_RX_PIN        GPIO_NUM_22

// Set to 1 while you have no transceiver wired: uses the TWAI controller's
// internal self-reception, so frames are "sent" and "received" purely
// inside the ESP32 with nothing connected to CAN_TX/CAN_RX.
// Set to 0 once SN65HVD230 is wired and you want frames to actually go
// out on CAN_TX/CAN_RX to a real bus.
//
// 0 here: SN65HVD230 wired to a second ESP32 over a real bus (see
// ../can_receiver_test/). Make sure the old TX-to-RX loopback jumper is
// removed before testing - it'll short the transceiver's D/R lines
// together otherwise.
#define CAN_LOOPBACK_TEST 0

// CAN ID used for the BLE-triggered LED command (see iot_test.ino /
// ../can_receiver_test/can_receiver_test.ino) - must match on both boards.
#define CAN_ID_LED_CMD 0x200

// --- Timing ---
// Bump this up (e.g. 5 * 60000UL) before any real deployment - publishing
// this often burns cellular data and will get you rate-limited/blocked on a
// public test broker.
#define LOCATION_INTERVAL_MS      3000UL
#define GNSS_FIX_TIMEOUT_MS       120000UL

// --- MQTT topics (device ID is appended in secrets.h / setup) ---
#define TOPIC_LOCATION_SUFFIX   "/location"
#define TOPIC_STATUS_SUFFIX     "/status"
#define TOPIC_CAN_CMD_SUFFIX    "/cmd/can"   // subscribe: send arbitrary CAN frame
#define TOPIC_LED_STATE_SUFFIX  "/led/state" // publish (retained): "ON"/"OFF" last commanded LED state
