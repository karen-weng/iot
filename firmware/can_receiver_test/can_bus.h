#pragma once
#include <Arduino.h>

// Brings up the ESP32's built-in TWAI (CAN) controller.
// Returns true on success.
bool canBusInit();

// Sends an arbitrary CAN frame: 11-bit standard ID, up to 8 data bytes.
// When CAN_LOOPBACK_TEST is 1 (config.h), the frame is self-received
// internally and never touches CAN_TX_PIN/CAN_RX_PIN electrically -
// safe to call with nothing wired up.
bool canSendCommand(uint32_t id, const uint8_t *data, uint8_t len);

// Pulls one received frame (non-blocking) if one is queued: logs it and
// fills id/data/len, returning true. Returns false if nothing was
// available. Call repeatedly to drain multiple queued frames, and inspect
// id/data yourself if you need to react to specific commands.
bool canBusReceiveOne(uint32_t &id, uint8_t data[8], uint8_t &len);

// Checks for TWAI bus-off state and recovers if needed. Call once per loop().
void canBusCheckRecovery();

// Convenience: drains all queued frames via canBusReceiveOne() purely for
// logging, then calls canBusCheckRecovery(). Use this if you don't need to
// inspect frame contents yourself. Call this from loop().
void canBusPoll();
