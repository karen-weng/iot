#include "can_bus.h"
#include "config.h"
#include "driver/twai.h"
#include <cstring>

// NO_ACK mode lets a single, unconnected TWAI controller transmit without
// waiting for another node to ACK the frame - this is what makes a
// no-wiring test possible. Switch to NORMAL once a real bus is wired,
// otherwise every frame you send on a real bus will be missing your own
// ACK-less behavior (fine on a real bus, since other nodes ACK it).
static const twai_mode_t kMode = CAN_LOOPBACK_TEST ? TWAI_MODE_NO_ACK : TWAI_MODE_NORMAL;

bool canBusInit() {
  twai_general_config_t g_config =
      TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, kMode);
  // 500kbit/s is a common default - MUST match whatever bus you eventually
  // connect to (check the other node's datasheet / vehicle spec first).
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

  if (twai_driver_install(&g_config, &t_config, &f_config) != ESP_OK) {
    Serial.println("[CAN] driver install failed");
    return false;
  }
  if (twai_start() != ESP_OK) {
    Serial.println("[CAN] start failed");
    return false;
  }
  Serial.printf("[CAN] TWAI up (mode=%s, tx=%d, rx=%d)\n",
                CAN_LOOPBACK_TEST ? "NO_ACK/self-test" : "NORMAL",
                CAN_TX_PIN, CAN_RX_PIN);
  return true;
}

bool canSendCommand(uint32_t id, const uint8_t *data, uint8_t len) {
  if (len > 8) len = 8;
  twai_message_t msg = {};
  msg.identifier = id;
  msg.data_length_code = len;
  memcpy(msg.data, data, len);
  msg.extd = 0;             // 11-bit standard ID
#if CAN_LOOPBACK_TEST
  msg.self = 1;             // deliver into our own RX queue, no wiring needed
#endif

  esp_err_t err = twai_transmit(&msg, pdMS_TO_TICKS(1000));
  if (err != ESP_OK) {
    Serial.printf("[CAN] send failed (0x%x): %s\n", (unsigned)id, esp_err_to_name(err));
    return false;
  }
  Serial.printf("[CAN] sent id=0x%03X len=%d data=", (unsigned)id, len);
  for (uint8_t i = 0; i < len; i++) Serial.printf("%02X ", data[i]);
  Serial.println();
  return true;
}

bool canBusReceiveOne(uint32_t &id, uint8_t data[8], uint8_t &len) {
  twai_message_t msg;
  if (twai_receive(&msg, 0) != ESP_OK) return false;

  id = msg.identifier;
  len = msg.data_length_code;
  memcpy(data, msg.data, len);

  Serial.printf("[CAN] recv id=0x%03X len=%d data=", (unsigned)id, len);
  for (uint8_t i = 0; i < len; i++) Serial.printf("%02X ", data[i]);
  Serial.println();
  return true;
}

void canBusCheckRecovery() {
  twai_status_info_t status;
  if (twai_get_status_info(&status) != ESP_OK) return;

  if (status.state == TWAI_STATE_BUS_OFF) {
    Serial.println("[CAN] bus-off! recovering (check wiring/bitrate once transceiver is connected)");
    twai_initiate_recovery();
  } else if (status.state == TWAI_STATE_STOPPED) {
    // ESP-IDF's bus-off recovery ends in STOPPED, not back to RUNNING -
    // twai_start() must be called again explicitly, otherwise every
    // twai_transmit() after a recovery fails forever with
    // ESP_ERR_INVALID_STATE even though the bus itself is fine again.
    Serial.println("[CAN] driver stopped (post-recovery) - restarting");
    twai_start();
  }
}

void canBusPoll() {
  uint32_t id;
  uint8_t data[8];
  uint8_t len;
  while (canBusReceiveOne(id, data, len)) {}
  canBusCheckRecovery();
}
