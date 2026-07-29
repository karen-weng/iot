// AT command passthrough - TEMPORARY DIAGNOSTIC ONLY, not part of the main
// firmware. Bypasses TinyGSM entirely so you can manually send AT commands
// to the SIM7000G and watch raw responses. Answers one question: does the
// modem respond over UART at all, and under what power-on conditions?
//
// Setup: Serial Monitor at 115200 baud, line ending set to
// "Both NL & CR" (Arduino IDE dropdown, bottom-right of Serial Monitor).
// Then type "AT" and press Enter - a responding modem replies "OK".
//
// Pins match ../iot_test/config.h - keep in sync if you change them there.
#define MODEM_UART_BAUD   115200
#define MODEM_RX_PIN      26   // ESP32 RX <- SIM7000G TXD
#define MODEM_TX_PIN      27   // ESP32 TX -> SIM7000G RXD
#define MODEM_PWRKEY_PIN  4

// Matches ../iot_test/secrets.h GPRS_APN - keep in sync if you change it there.
// Only needed once AT+CEREG?/AT+CREG? show registered; opening a PDP context
// before that just fails on its own.
#define GPRS_APN          "iot.1nce.net"

HardwareSerial SerialAT(1);

void powerToggle() {
  pinMode(MODEM_PWRKEY_PIN, OUTPUT);
  Serial.println("[PWR] pulsing PWRKEY LOW for 1200ms...");
  digitalWrite(MODEM_PWRKEY_PIN, HIGH);
  delay(100);
  digitalWrite(MODEM_PWRKEY_PIN, LOW);
  delay(1200);
  digitalWrite(MODEM_PWRKEY_PIN, HIGH);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== Modem AT passthrough (diagnostic only) ===");
  Serial.println("Type 'p' + Enter any time to re-pulse PWRKEY.");
  Serial.println("Type 'a' + Enter to send AT+CGDCONT with the APN below (only useful once registered).");
  Serial.println("Otherwise type raw AT commands, e.g. 'AT' or 'ATI'.");

  powerToggle();
  SerialAT.begin(MODEM_UART_BAUD, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);
  Serial.println("[PWR] waiting 8s for modem boot...");
  delay(8000);
  Serial.println("Ready - try typing AT now.");
}

void loop() {
  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    if (line == "p") {
      powerToggle();
      Serial.println("[PWR] pulsed, waiting 8s...");
      delay(8000);
      Serial.println("Ready again.");
    } else if (line == "a") {
      String cmd = "AT+CGDCONT=1,\"IP\",\"" GPRS_APN "\"";
      SerialAT.print(cmd);
      SerialAT.print("\r\n");
      Serial.printf("-> %s\n", cmd.c_str());
    } else if (line.length() > 0) {
      SerialAT.print(line);
      SerialAT.print("\r\n");
      Serial.printf("-> %s\n", line.c_str());
    }
  }
  while (SerialAT.available()) {
    Serial.write(SerialAT.read());
  }
}
