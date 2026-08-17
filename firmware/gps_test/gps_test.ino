// Standalone GPS/GNSS-only test - TEMPORARY DIAGNOSTIC, not part of the main
// firmware. Isolates the GNSS receiver from everything else: no SIM card,
// no LTE network attach, no GPRS, no MQTT required. This matters because in
// ../iot_test/iot_test.ino, GPS is only enabled *after* the LTE/GPRS
// connection succeeds - so a cellular problem on a test board would block
// you from ever reaching the GPS test. This sketch removes that dependency:
// it only brings the modem chip up far enough to talk AT commands, then
// goes straight to enabling and polling GNSS.
//
// Pins match ../iot_test/config.h - keep in sync if you change them there.
#define MODEM_UART_BAUD   115200
#define MODEM_RX_PIN      26   // ESP32 RX2 <- SIM7000G TXD
#define MODEM_TX_PIN      27   // ESP32 TX2 -> SIM7000G RXD
#define MODEM_PWRKEY_PIN  4

#define TINY_GSM_MODEM_SIM7000
#define TINY_GSM_RX_BUFFER 1024
#include <TinyGsmClient.h>

HardwareSerial SerialAT(1);
TinyGsm modem(SerialAT);

static unsigned long lastPollMs = 0;
#define GNSS_POLL_INTERVAL_MS 2000UL

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== GPS/GNSS standalone test (no SIM/LTE needed) ===");

  // Same power-on sequence as ../iot_test/modem_gps.cpp: pulse PWRKEY LOW
  // briefly, release HIGH, then wait for the modem to finish booting before
  // talking to it over SerialAT.
  pinMode(MODEM_PWRKEY_PIN, OUTPUT);
  digitalWrite(MODEM_PWRKEY_PIN, HIGH);
  delay(100);
  digitalWrite(MODEM_PWRKEY_PIN, LOW);
  delay(1000);
  digitalWrite(MODEM_PWRKEY_PIN, HIGH);
  Serial.println("[MODEM] waiting 8s for modem boot...");
  delay(8000);

  SerialAT.begin(MODEM_UART_BAUD, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);

  Serial.println("[MODEM] initializing (AT comms only - no network wait)...");
  if (!modem.init()) {
    Serial.println("[MODEM] init FAILED - modem isn't responding to AT commands at all. "
                    "Check power supply (2A) and that the board is booted - this fails "
                    "before GPS is even involved.");
    return;
  }
  Serial.print("[MODEM] info: ");
  Serial.println(modem.getModemInfo());

  // This board revision switches GPS antenna power through the SIM7000's own
  // GPIO4 (a module-internal pin, unrelated to the ESP32's GPIO4/PWRKEY) -
  // without this, the antenna gets no power and sees zero satellites no
  // matter how well it's connected. modem.enableGPS() alone does NOT do
  // this - it only powers the GNSS receiver engine (AT+CGNSPWR=1), which is
  // a separate switch from antenna power.
  Serial.println("[GNSS] powering GPS antenna (AT+SGPIO=0,4,1,1)...");
  modem.sendAT("+SGPIO=0,4,1,1");
  if (modem.waitResponse(10000L) != 1) {
    Serial.println("[GNSS] +SGPIO antenna-power command didn't return OK - continuing anyway, "
                    "but this may be why no satellites are seen.");
  }

  Serial.println("[GNSS] enabling receiver...");
  if (!modem.enableGPS()) {
    Serial.println("[GNSS] enableGPS() FAILED - receiver never turned on. "
                    "This points at the modem/firmware, not the antenna - try power-cycling "
                    "and re-flashing.");
    return;
  }
  Serial.println("[GNSS] receiver enabled OK - polling for a fix every 2s. "
                  "Watch 'sats seen' below: 0 the whole time points at the antenna "
                  "(wrong connector, not seated, or bad cable); a nonzero count that "
                  "never reaches a fix just needs more time/clearer sky.");
}

void loop() {
  if (millis() - lastPollMs < GNSS_POLL_INTERVAL_MS) return;
  lastPollMs = millis();

  float lat = 0, lon = 0, speed = 0, alt = 0, accuracy = 0;
  int vsat = 0, usat = 0, year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
  bool haveFix = modem.getGPS(&lat, &lon, &speed, &alt, &vsat, &usat, &accuracy,
                               &year, &month, &day, &hour, &minute, &second);

  if (haveFix) {
    Serial.printf("[GNSS] FIX lat=%.6f lon=%.6f alt=%.1fm sats seen=%d used=%d accuracy=%.1fm\n",
                  lat, lon, alt, vsat, usat, accuracy);
  } else {
    Serial.printf("[GNSS] no fix yet - sats seen=%d used=%d (uptime %lus)\n",
                  vsat, usat, millis() / 1000);
  }
}
