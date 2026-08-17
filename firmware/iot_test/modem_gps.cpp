#include "modem_gps.h"
#include "config.h"
#include "secrets.h"
#include "can_bus.h"

#define TINY_GSM_MODEM_SIM7000
#define TINY_GSM_RX_BUFFER 1024
#include <TinyGsmClient.h>
#include <PubSubClient.h>

HardwareSerial SerialAT(1);
TinyGsm modem(SerialAT);
TinyGsmClient gsmClient(modem);
PubSubClient mqtt(gsmClient);

static String topicLocation, topicStatus, topicCanCmd, topicLedState;

// Parses "0x123,DE,AD,BE,EF" -> id=0x123, data={0xDE,0xAD,0xBE,0xEF}.
// Deliberately simple text format instead of JSON to avoid an extra
// library dependency for this test firmware.
static void onMqttMessage(char *topic, byte *payload, unsigned int length) {
  String msg;
  msg.reserve(length);
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  Serial.printf("[MQTT] <- %s: %s\n", topic, msg.c_str());

  if (String(topic) != topicCanCmd) return;

  int comma = msg.indexOf(',');
  if (comma < 0) {
    Serial.println("[MQTT] bad CAN cmd format, expected id,byte,byte,...");
    return;
  }
  uint32_t id = strtoul(msg.substring(0, comma).c_str(), nullptr, 0);
  uint8_t data[8];
  uint8_t len = 0;
  int start = comma + 1;
  while (start < (int)msg.length() && len < 8) {
    int next = msg.indexOf(',', start);
    if (next < 0) next = msg.length();
    data[len++] = (uint8_t)strtoul(msg.substring(start, next).c_str(), nullptr, 16);
    start = next + 1;
  }
  canSendCommand(id, data, len);
  if (id == CAN_ID_LED_CMD && len >= 1) mqttPublishLedState(data[0] != 0);
}

bool modemInit() {
  // PWRKEY is pulse-triggered: pull LOW briefly to turn the modem on, then
  // release HIGH and hold idle there while it boots. Leaving the pin held
  // LOW here (as a previous version of this code did) risks re-triggering
  // PWRKEY and powering the modem back off before SerialAT ever talks to it.
  pinMode(MODEM_PWRKEY_PIN, OUTPUT);
  digitalWrite(MODEM_PWRKEY_PIN, HIGH);
  delay(100);
  digitalWrite(MODEM_PWRKEY_PIN, LOW);
  delay(1000);
  digitalWrite(MODEM_PWRKEY_PIN, HIGH);
  // 3s wasn't long enough on this board for the modem to start answering AT
  // commands (confirmed via ../modem_at_passthrough/ - that test needed ~8s
  // before "AT" got an "OK" back). restart()'s internal check gives up much
  // faster than that, so we must not call it before the modem is ready.
  delay(8000);

  SerialAT.begin(MODEM_UART_BAUD, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);

  // Using init() rather than restart(): we already power-cycled the modem
  // via the PWRKEY pin above, so there's no need to also make it do its own
  // internal software reboot (which is what restart() additionally triggers
  // via AT+CFUN=1,1, and which was timing out separately from plain AT
  // responsiveness - confirmed working via ../modem_at_passthrough/).
  Serial.println("[MODEM] initializing...");
  if (!modem.init()) {
    Serial.println("[MODEM] init failed - check antenna is attached and power supply can source 2A peaks");
    return false;
  }
  Serial.print("[MODEM] info: ");
  Serial.println(modem.getModemInfo());

  Serial.println("[MODEM] waiting for network...");
  if (!modem.waitForNetwork(60000L)) {
    Serial.println("[MODEM] no network - check SIM, APN, and antenna");
    return false;
  }
  Serial.println("[MODEM] network OK, opening GPRS...");
  if (!modem.gprsConnect(GPRS_APN, GPRS_USER, GPRS_PASS)) {
    Serial.println("[MODEM] GPRS connect failed - check APN");
    return false;
  }
  Serial.println("[MODEM] GPRS connected");

  topicLocation = String(DEVICE_ID) + TOPIC_LOCATION_SUFFIX;
  topicStatus = String(DEVICE_ID) + TOPIC_STATUS_SUFFIX;
  topicCanCmd = String(DEVICE_ID) + TOPIC_CAN_CMD_SUFFIX;
  topicLedState = String(DEVICE_ID) + TOPIC_LED_STATE_SUFFIX;

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
  mqtt.setBufferSize(256);  // default 128 is tight once topic+JSON payload combine
  return true;
}

bool gnssInit() {
  // This board revision switches GPS antenna power through the SIM7000's own
  // GPIO4 (a module-internal pin, unrelated to the ESP32's GPIO4/PWRKEY) -
  // without this, the antenna gets no power and sees zero satellites no
  // matter how well it's connected. modem.enableGPS() alone does NOT do
  // this - it only powers the GNSS receiver engine (AT+CGNSPWR=1), which is
  // a separate switch from antenna power. Confirmed via ../gps_test/ after
  // two boards + two antenna sets both showed 0 satellites with this step
  // missing.
  Serial.println("[GNSS] powering GPS antenna (AT+SGPIO=0,4,1,1)...");
  modem.sendAT("+SGPIO=0,4,1,1");
  if (modem.waitResponse(10000L) != 1) {
    Serial.println("[GNSS] +SGPIO antenna-power command didn't return OK - continuing anyway");
  }

  Serial.println("[GNSS] powering on receiver...");
  return modem.enableGPS();
}

bool gnssGetFix(float &lat, float &lon) {
  float speed = 0, alt = 0, accuracy = 0;
  int vsat = 0, usat = 0, year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  return modem.getGPS(&lat, &lon, &speed, &alt, &vsat, &usat, &accuracy,
                       &year, &month, &day, &hour, &minute, &second);
}

bool mqttEnsureConnected() {
  if (mqtt.connected()) return true;
  Serial.print("[MQTT] connecting...");
  if (mqtt.connect(DEVICE_ID, MQTT_USER, MQTT_PASS)) {
    Serial.println(" connected");
    mqtt.publish(topicStatus.c_str(), "online", true);
    mqtt.subscribe(topicCanCmd.c_str());
    return true;
  }
  Serial.printf(" failed (state=%d)\n", mqtt.state());
  return false;
}

void mqttPublishLocation(bool haveFix, float lat, float lon) {
  (void)haveFix;  // no longer included in the payload - lat/lon read 0.0 until a real fix arrives
  char payload[96];
  snprintf(payload, sizeof(payload), "{\"lat\":%.6f,\"lon\":%.6f,\"uptime_s\":%lu}",
           lat, lon, millis() / 1000);
  mqtt.publish(topicLocation.c_str(), payload);
  Serial.printf("[MQTT] -> %s: %s\n", topicLocation.c_str(), payload);
}

void mqttPublishLedState(bool ledOn) {
  mqtt.publish(topicLedState.c_str(), ledOn ? "ON" : "OFF", true);
  Serial.printf("[MQTT] -> %s: %s\n", topicLedState.c_str(), ledOn ? "ON" : "OFF");
}

void mqttLoop() { mqtt.loop(); }
