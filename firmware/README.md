# T-SIM7000G bring-up firmware

Test LTE, GPS, BLE, and CANbus independently before wiring everything together.
Sketch: [iot_test/iot_test.ino](iot_test/iot_test.ino)

## 1. Arduino IDE setup (one-time)

1. **Board package**: File > Preferences > "Additional Boards Manager URLs" ->
   add `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`.
   Then Tools > Board > Boards Manager > install **esp32 by Espressif Systems**.
   (Confirmed not yet installed on this machine.)
2. **Board selection**: Tools > Board > ESP32 Arduino > **ESP32 Dev Module**.
   Flash Size 4MB, Partition Scheme "Default", PSRAM disabled.
3. **Libraries** (Library Manager, not yet installed on this machine):
   - `TinyGSM` (Volodymyr Shymanskyy)
   - `PubSubClient` (Nick O'Leary)
   - ESP32 BLE support comes bundled with the esp32 board package - no install needed.
4. Copy [iot_test/secrets.example.h](iot_test/secrets.example.h) to
   `iot_test/secrets.h` and fill in your APN / broker. `secrets.h` should
   never be committed - add it to `.gitignore`.

## 2. Power and antennas - do this before every power-up

- **Connect the LTE antenna before powering on.** Keying up the modem's
  transmitter with no antenna attached can damage the power amplifier. This
  is the one step most likely to cause real hardware damage - never skip it.
- Connect the GPS antenna too (not damage-critical, but you'll get no fix
  without it, and an unterminated GNSS input picks up more noise).
- Power from USB capable of **2A**, or a LiPo battery on the board's JST
  connector. The modem draws current spikes during transmit that a weak
  USB port/hub can't supply - symptoms are random resets or the modem
  failing to register, not damage, but it wastes debugging time.
- Don't hot-swap the SIM card while powered.

## 3. What the firmware tests, and what's required for each

| Subsystem | Needs wiring? | What it proves |
|---|---|---|
| LED heartbeat | No | Onboard LED blinks 3x at boot, then heartbeats once a second forever. Simplest possible "did this actually flash" check |
| BLE | No | Advertises as your `DEVICE_ID`; once a client connects, notifies `heartbeat <n>` every 2s - confirm with nRF Connect / LightBlue on your phone |
| CAN/TWAI | **Yes - one jumper wire, `CAN_TX_PIN` to `CAN_RX_PIN`** (see section 4) | ESP32's CAN controller sends+receives, logged to Serial |
| LTE + MQTT | SIM + antenna + APN + broker | Publishes `{"lat":...,"lon":...,"uptime_s":...}` to `<DEVICE_ID>/location` every `LOCATION_INTERVAL_MS` (`config.h` - bump this up before real deployment) |
| GNSS | Antenna, clear sky, few minutes on cold start | Real lat/lon reported in the location payload once fixed |
| Arbitrary CAN command | LTE + MQTT working | Publish `0x123,DE,AD,BE,EF` to `<DEVICE_ID>/cmd/can` -> device sends that CAN frame; publishes `ON`/`OFF` to `<DEVICE_ID>/led/state` (retained) if that command targets `CAN_ID_LED_CMD` |

## 3a. Testing GPS -> MQTT without waiting outdoors

`locationStageEnabled` is on by default, and the firmware publishes to
`<DEVICE_ID>/location` every `LOCATION_INTERVAL_MS` **regardless of fix
status** - so you don't need a real fix to confirm the pipeline works.

1. Flash and power up indoors. Watch Serial for
   `[MQTT] -> <id>/location: {"lat":0.000000,"lon":0.000000,"uptime_s":...}`
   every `LOCATION_INTERVAL_MS` - this alone proves modem, GPRS, and MQTT
   publish are all working, even with no fix yet.
2. From a machine that can reach your broker:
   `mosquitto_sub -h <broker> -t '<DEVICE_ID>/#' -v` - confirm the retained
   `status online` message, then the repeating `location` messages.
3. Take the board outside with a clear sky view. After a few minutes
   (cold start), `lat`/`lon` become real coordinates instead of `0.000000` -
   both in Serial and in the `mosquitto_sub` output.

**Diagnosing a fix that never arrives**: if you've waited 10+ minutes
outside with no fix, use [gps_test/gps_test.ino](gps_test/gps_test.ino) -
a standalone sketch that needs no SIM card or LTE network attach (GNSS is
independent hardware on the SIM7000G chip; `iot_test.ino` just happens to
gate GPS behind a successful cellular connection). It prints satellites
seen/used every 2s: **0 sats the whole time** points at the antenna (wrong
u.FL connector - there are two, one for LTE and one for GPS - or not fully
seated); **a nonzero, growing count with no fix yet** just needs more time
or a clearer sky view.

**Known gotcha - GPS antenna power switch**: this board revision gates GPS
antenna power through the SIM7000's own GPIO4 (a module-internal pin -
*not* the ESP32's GPIO4/`MODEM_PWRKEY_PIN`). Without sending
`AT+SGPIO=0,4,1,1` first, the antenna gets zero power and sees zero
satellites no matter how well it's connected - `modem.enableGPS()` alone
only powers the GNSS receiver engine, not the antenna feed. Both
`modem_gps.cpp`'s `gnssInit()` and `gps_test.ino` already send this before
enabling GPS, so you shouldn't need to think about it - noted here in case
you ever see 0 satellites again after ruling out the antenna itself.

Watch Tools > Serial Monitor at 115200 baud - every step logs `[MODEM]`,
`[GNSS]`, `[MQTT]`, `[BLE]`, `[CAN]`, or `[LED]` prefixed status.

## 4. Testing CANbus with no transceiver yet

`config.h` has `CAN_LOOPBACK_TEST 1`. This puts the ESP32's TWAI controller
in `NO_ACK` mode and marks test frames "self", which skips waiting for
another node's ACK bit. **This alone is not enough for a send to succeed** -
the TWAI peripheral still has to see its own transmitted bits reflected back
on the RX pin to win bit arbitration. With `CAN_TX_PIN`/`CAN_RX_PIN` floating
and nothing connected, every send times out (`ESP_ERR_TIMEOUT`).

**You need one jumper wire from `CAN_TX_PIN` to `CAN_RX_PIN` (GPIO21 to
GPIO22) for this test to work at all** - it's not optional. Once that's in
place it validates the driver, your frame-building code, and the receive
path - everything except the actual electrical bus and the SN65HVD230
transceiver.

This is intentionally staged so wiring in the transceiver later is a
one-line change, not a rewrite:

1. **Now**: `CAN_LOOPBACK_TEST=1` + the TX-to-RX jumper. Validates firmware logic.
2. **When SN65HVD230 + jumpers arrive**: wire it up (section 5 below), set
   `CAN_LOOPBACK_TEST=0`, and confirm bitrate (`TWAI_TIMING_CONFIG_500KBITS()`
   in `can_bus.cpp`) matches whatever's on the other end of the bus.

**Triggering a CAN send without a physical button**: type `b` + Enter in
Serial Monitor (`serialButtonSimulatePress()`), or use the BLE characteristic
(nRF Connect / LightBlue). Both toggle an on/off state and send it as
`CAN_ID_LED_CMD` (0x200) - Serial logs `[MAIN] serial 'b' command -> CAN LED
ON/OFF` or `[MAIN] BLE command -> CAN LED ON/OFF`, followed by `[CAN] sent
id=0x200 ...`. With `CAN_LOOPBACK_TEST=1` and the TX-to-RX jumper this proves
the firmware path alone; wired to a real bus (section 5) and a second board
running `../can_receiver_test/`, that board's external LED visibly toggles
on each trigger.

## 5. Wiring the SN65HVD230 (for later, once you have jumpers)

- `VCC` -> ESP32 **3.3V** (this transceiver is 3.3V-logic; do not substitute
  a 5V transceiver like MCP2551 directly - it can push 5V into the ESP32's
  CAN_RX GPIO and damage it).
- `GND` -> ESP32 GND, and **common with every other node's GND** on the bus.
  Mismatched/missing ground reference is the most common cause of CAN bus
  errors and is worth double-checking before troubleshooting anything else.
- `D` (driver in) -> `CAN_TX_PIN`
- `R` (receiver out) -> `CAN_RX_PIN`
- `CANH`/`CANL` -> the bus. Add a 120Ω termination resistor across
  CANH/CANL only at the two physical ends of the bus (not at every node).
- **Do not connect to a live vehicle or machine CANbus until fully bench-
  tested** (this firmware talking to a second dev board, or a USB-CAN
  adapter) with the exact frames you intend to send. An untested arbitrary
  CAN frame hitting a real ECU network can trigger unintended actuation.

## 6. Rollback

Nothing here modifies existing project files - it's a new, isolated sketch.
If a flash goes wrong, just re-flash from Arduino IDE; there's no bootloader
or partition change involved.

## Note on this git repo

`git rev-parse --show-toplevel` for this working directory resolves to your
home directory (`/Users/karenweng`), not `iot/`. That means a `git add -A`
here would stage everything under your home folder, not just this project.
Worth fixing (e.g. `git init` inside `iot/` as its own repo) before any git
operations - happy to do that if you'd like, but didn't do it unprompted
since it changes repo structure.
