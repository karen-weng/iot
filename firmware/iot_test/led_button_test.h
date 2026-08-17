#pragma once

// Simplest possible "did this actually flash" check: onboard LED blinks a
// few times at boot. No wiring, no button, no antennas, no SIM - if you
// don't see this, the upload didn't take, not something further down the
// chain.
void ledTestInit();

// Call from loop(). Toggles the LED once a second only while `connected`
// is true (pass bleTestIsConnected()) - stays off otherwise, so the LED
// doubles as a "BLE client attached" indicator instead of blinking forever.
void ledTestPoll(bool connected);

// Serial-only "button" - no physical GPIO involved. Call from iot_test.ino
// when 'b' + Enter is read from Serial Monitor.
void serialButtonSimulatePress();

// Toggles a remembered on/off state and reports it, same pattern as
// bleTestPollLedCommand() so it plugs into the same CAN-send call site.
// Returns true once per serialButtonSimulatePress() call, with the new
// state in *ledOn. Call every iteration.
bool serialButtonPollLedCommand(bool &ledOn);
