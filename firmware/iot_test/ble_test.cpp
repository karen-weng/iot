#include "ble_test.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

#define SERVICE_UUID            "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define CMD_CHARACTERISTIC_UUID "beb5483e-36e1-4688-b7f5-ea07361b26a9"

static bool s_connected = false;
static bool s_wasConnected = false;

static volatile bool s_cmdPending = false;
static volatile bool s_cmdLedOn = false;

class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { s_connected = true; }
  void onDisconnect(BLEServer *server) override {
    s_connected = false;
    server->getAdvertising()->start();  // resume advertising after disconnect
  }
};

class CommandCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    String v = c->getValue();
    if (v.length() == 0) return;
    s_cmdLedOn = (v[0] != 0 && v[0] != '0');
    s_cmdPending = true;
  }
};

void bleTestInit(const char *deviceName) {
  BLEDevice::init(deviceName);
  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());

  BLEService *service = server->createService(SERVICE_UUID);

  BLECharacteristic *cmdCharacteristic = service->createCharacteristic(
      CMD_CHARACTERISTIC_UUID, BLECharacteristic::PROPERTY_WRITE);
  cmdCharacteristic->setCallbacks(new CommandCallbacks());

  service->start();

  server->getAdvertising()->start();
  Serial.printf("[BLE] advertising as \"%s\"\n", deviceName);
}

bool bleTestIsConnected() { return s_connected; }

bool bleTestPollLedCommand(bool &ledOn) {
  if (!s_cmdPending) return false;
  ledOn = s_cmdLedOn;
  s_cmdPending = false;
  return true;
}

void bleTestPoll() {
  if (s_connected != s_wasConnected) {
    Serial.printf("[BLE] %s\n", s_connected ? "client connected" : "client disconnected");
    s_wasConnected = s_connected;
  }
}
