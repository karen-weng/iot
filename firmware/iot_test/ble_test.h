#pragma once

// Starts advertising as a BLE peripheral (see it in nRF Connect / LightBlue
// on your phone).
void bleTestInit(const char *deviceName);

// Prints connection state changes. Call from loop().
void bleTestPoll();

// True while a BLE central is connected. Used to gate the onboard LED
// heartbeat so it only blinks when there's an actual connection to show.
bool bleTestIsConnected();

// A phone can write a single byte to the command characteristic to control
// the LED on the far side of the CAN bus: non-zero (or ASCII '1') = on,
// zero (or ASCII '0') = off. Returns true once per new write (edge
// triggered) and reports the requested state via *ledOn - forward it onto
// the CAN bus from loop(). Call every iteration.
bool bleTestPollLedCommand(bool &ledOn);
