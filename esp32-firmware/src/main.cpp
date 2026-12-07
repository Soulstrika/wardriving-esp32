#include <Arduino.h>
#include <WiFi.h>
#include <NimBLEDevice.h>

#define SERVICE_UUID        "ward0001-0000-1000-8000-00805f9b34fb"
#define SCAN_CHAR_UUID      "ward0002-0000-1000-8000-00805f9b34fb"
#define CONTROL_CHAR_UUID   "ward0003-0000-1000-8000-00805f9b34fb"
#define STATUS_CHAR_UUID    "ward0004-0000-1000-8000-00805f9b34fb"

#define SCAN_INTERVAL_MS    5000
#define DEVICE_NAME         "WardriverESP32"

NimBLEServer *pServer = nullptr;
NimBLECharacteristic *pScanChar = nullptr;
NimBLECharacteristic *pStatusChar = nullptr;
bool clientConnected = false;
bool scanning = false;
unsigned long lastScan = 0;
uint32_t totalAPs = 0;

class ServerCB : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer *s) override {
        clientConnected = true;
        Serial.println("Client connected");
    }
    void onDisconnect(NimBLEServer *s) override {
        clientConnected = false;
        scanning = false;
        Serial.println("Client disconnected");
        NimBLEDevice::startAdvertising();
    }
};

class ControlCB : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic *c) override {
        std::string val = c->getValue();
        if (val.length() > 0) {
            if (val[0] == 0x01) {
                scanning = true;
                totalAPs = 0;
                Serial.println("Scanning started");
            } else if (val[0] == 0x00) {
                scanning = false;
                Serial.println("Scanning stopped");
            }
        }
    }
};

uint8_t encType(wifi_auth_mode_t auth) {
    switch (auth) {
        case WIFI_AUTH_OPEN:            return 0;
        case WIFI_AUTH_WEP:             return 1;
        case WIFI_AUTH_WPA_PSK:         return 2;
        case WIFI_AUTH_WPA2_PSK:        return 3;
        case WIFI_AUTH_WPA_WPA2_PSK:    return 4;
        case WIFI_AUTH_WPA3_PSK:        return 5;
        default:                        return 6;
    }
}

void sendStatus(const char *msg) {
    if (pStatusChar && clientConnected) {
        pStatusChar->setValue((const uint8_t *)msg, strlen(msg));
        pStatusChar->notify();
    }
}

void doScan() {
    sendStatus("scanning");
    Serial.println("WiFi scan start...");

    int n = WiFi.scanNetworks(false, true, false, 300);
    Serial.printf("Found %d networks\n", n);

    for (int i = 0; i < n && clientConnected; i++) {
        uint8_t buf[44];
        buf[0] = 0x01;

        uint8_t *bssid = WiFi.BSSID(i);
        memcpy(&buf[1], bssid, 6);

        buf[7] = (uint8_t)(int8_t)WiFi.RSSI(i);
        buf[8] = (uint8_t)WiFi.channel(i);
        buf[9] = encType(WiFi.encryptionType(i));

        String ssid = WiFi.SSID(i);
        uint8_t ssidLen = min((int)ssid.length(), 32);
        buf[10] = ssidLen;
        memcpy(&buf[11], ssid.c_str(), ssidLen);

        pScanChar->setValue(buf, 11 + ssidLen);
        pScanChar->notify();
        delay(30);
    }

    uint8_t done[5];
    done[0] = 0x02;
    uint32_t count = (uint32_t)n;
    memcpy(&done[1], &count, 4);
    pScanChar->setValue(done, 5);
    pScanChar->notify();

    totalAPs += n;
    WiFi.scanDelete();
    sendStatus("idle");

    Serial.printf("Scan done, %d APs this round, %u total\n", n, totalAPs);
}

void setup() {
    Serial.begin(115200);
    Serial.println("Wardriver ESP32 starting...");

    WiFi.mode(WIFI_STA);
    WiFi.disconnect();

    NimBLEDevice::init(DEVICE_NAME);
    NimBLEDevice::setMTU(256);

    pServer = NimBLEDevice::createServer();
    pServer->setCallbacks(new ServerCB());

    NimBLEService *pService = pServer->createService(SERVICE_UUID);

    pScanChar = pService->createCharacteristic(
        SCAN_CHAR_UUID,
        NIMBLE_PROPERTY::NOTIFY
    );

    NimBLECharacteristic *pControlChar = pService->createCharacteristic(
        CONTROL_CHAR_UUID,
        NIMBLE_PROPERTY::WRITE
    );
    pControlChar->setCallbacks(new ControlCB());

    pStatusChar = pService->createCharacteristic(
        STATUS_CHAR_UUID,
        NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ
    );

    pService->start();

    NimBLEAdvertising *pAdv = NimBLEDevice::getAdvertising();
    pAdv->addServiceUUID(SERVICE_UUID);
    pAdv->setScanResponse(true);
    pAdv->start();

    Serial.println("BLE advertising as " DEVICE_NAME);
}

void loop() {
    if (clientConnected && scanning && millis() - lastScan > SCAN_INTERVAL_MS) {
        lastScan = millis();
        doScan();
    }
    delay(100);
}
