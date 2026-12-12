#include "BW16.h"
#include <core/configPins.h>
#include <globals.h>

// ---------------------------------------------------------------------------
// Protokol firmware Bruce BW16 (bukan CLI, bukan AT).
//   TX : "BRUCE:<CMD>[,<arg>]"
//   RX : "BRUCE_RESP:<...>"
// Balasan AP: "BRUCE_RESP:AP:idx|SSID|BSSID|ch|sec|rssi"
// ---------------------------------------------------------------------------
static constexpr uint32_t BW16_BAUD = 115200;
static constexpr size_t BW16_LINE_MAX = 200;
static constexpr size_t BW16_MAX_RESULTS = 128;

static HardwareSerial bw16Serial(0);
static bool pinsReleased = false;

// Rilis pin RX UART dari bus lain (SPI/SD) supaya tidak bentrok
static void bw16ReleasePins() {
    pinsReleased = false;
    if (bruceConfigPins.uart_bus.rx == GPIO_NUM_NC) return;

    if (bruceConfigPins.CC1101_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
        bruceConfigPins.NRF24_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
#if !defined(LITE_VERSION)
        bruceConfigPins.W5500_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
        bruceConfigPins.LoRa_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
#endif
        bruceConfigPins.SDCARD_bus.checkConflict(bruceConfigPins.uart_bus.rx)) {

        pinMode(bruceConfigPins.uart_bus.rx, INPUT);
        pinsReleased = true;
    }
}

static void bw16RestorePins() {
    if (!pinsReleased) return;

    if (bruceConfigPins.CC1101_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
        bruceConfigPins.NRF24_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
#if !defined(LITE_VERSION)
        bruceConfigPins.W5500_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
        bruceConfigPins.LoRa_bus.checkConflict(bruceConfigPins.uart_bus.rx) ||
#endif
        bruceConfigPins.SDCARD_bus.checkConflict(bruceConfigPins.uart_bus.rx)) {

        pinMode(bruceConfigPins.uart_bus.rx, OUTPUT);

        if (bruceConfigPins.uart_bus.rx == bruceConfigPins.CC1101_bus.cs ||
            bruceConfigPins.uart_bus.rx == bruceConfigPins.NRF24_bus.cs ||
#if !defined(LITE_VERSION)
            bruceConfigPins.uart_bus.rx == bruceConfigPins.W5500_bus.cs ||
#endif
            bruceConfigPins.uart_bus.rx == bruceConfigPins.SDCARD_bus.cs) {
            digitalWrite(bruceConfigPins.uart_bus.rx, HIGH);
        } else {
            digitalWrite(bruceConfigPins.uart_bus.rx, LOW);
        }
    }

    pinsReleased = false;
}

void BW16::begin() {
    results.clear();
    rxBuffer = "";
    lastMessage = "";
    connected = false;
    scanning = false;
    scanStarted = 0;
    scanTimeout = 15000;

    if (bruceConfigPins.uart_bus.rx == GPIO_NUM_NC || bruceConfigPins.uart_bus.tx == GPIO_NUM_NC) {
        lastMessage = "UART pins not set";
        log_e("BW16 UART pins not configured!");
        return;
    }

    bw16ReleasePins();

    bw16Serial.begin(BW16_BAUD, SERIAL_8N1, bruceConfigPins.uart_bus.rx, bruceConfigPins.uart_bus.tx);
    bw16Serial.setTimeout(50);
    delay(200);

    connected = true;
    getStatus();
}

void BW16::end() {
    if (connected) {
        send("DEAUTH_STOP_ALL");
        delay(50);
    }
    bw16Serial.end();
    bw16RestorePins();

    connected = false;
    scanning = false;
    results.clear();
    rxBuffer = "";
}

void BW16::loop() {
    if (!connected) return;

    while (bw16Serial.available()) {
        char c = (char)bw16Serial.read();
        if (c == '\n') {
            if (rxBuffer.length()) handleLine(rxBuffer);
            rxBuffer = "";
            continue;
        }
        if (c == '\r') continue;

        if (rxBuffer.length() < BW16_LINE_MAX) rxBuffer += c;
        else rxBuffer = "";  // baris kepanjangan, buang
    }

    if (scanning && millis() - scanStarted > scanTimeout) scanning = false;
}

bool BW16::isConnected() { return connected; }

bool BW16::isScanning() { return scanning; }

void BW16::send(const String &cmd) {
    if (!connected) return;

    String fullCmd = "BRUCE:" + cmd;
    bw16Serial.println(fullCmd);
    log_d("BW16 TX: %s", fullCmd.c_str());
}

void BW16::getStatus() { send("GET_STATUS"); }

void BW16::scan(uint32_t timeoutMs) {
    if (!connected) return;

    results.clear();
    rxBuffer = "";
    scanning = true;
    scanStarted = millis();
    scanTimeout = timeoutMs ? timeoutMs + 10000 : 15000;

    send("SCAN," + String(timeoutMs));
}

void BW16::selectSSID(int index) { send("SELECT_SSID," + String(index)); }

void BW16::deauthStart(int index) { send("DEAUTH_START," + String(index)); }

void BW16::deauthStop(int index) { send("DEAUTH_STOP," + String(index)); }

// Firmware lama tidak punya perintah start-all. Kalau "deauth all" tidak
// bereaksi, panggil deauthStart() per indeks dari menu.
void BW16::deauthAll() { send("DEAUTH_START_ALL"); }

void BW16::deauthStopAll() { send("DEAUTH_STOP_ALL"); }

void BW16::handleLine(const String &line) {
    String l = line;
    l.trim();
    if (!l.length()) return;

    if (!l.startsWith("BRUCE_RESP:")) return;
    String resp = l.substring(11);
    if (!resp.length()) return;

    if (resp.startsWith("AP:")) {
        // AP:index|SSID|BSSID|Channel|Security|RSSI
        String data = resp.substring(3);

        int p1 = data.indexOf('|');
        int p2 = data.indexOf('|', p1 + 1);
        int p3 = data.indexOf('|', p2 + 1);
        int p4 = data.indexOf('|', p3 + 1);
        int p5 = data.indexOf('|', p4 + 1);

        if (p1 > 0 && p2 > p1 && p3 > p2 && p4 > p3 && p5 > p4 && results.size() < BW16_MAX_RESULTS) {
            BW16ScanResult r;
            r.index = data.substring(0, p1).toInt();
            r.ssid = data.substring(p1 + 1, p2);
            r.bssid = data.substring(p2 + 1, p3);
            r.channel = data.substring(p3 + 1, p4).toInt();
            r.security = data.substring(p4 + 1, p5).toInt();
            r.rssi = data.substring(p5 + 1).toInt();
            results.push_back(r);
        }
        return;
    }

    if (resp.startsWith("SCAN_COMPLETE") || resp.startsWith("SCAN_SUCCESS") ||
        resp.startsWith("SCAN_FAILED")) {
        scanning = false;
        lastMessage = resp;
        return;
    }

    if (resp.startsWith("SCAN_RESULT:COUNT=")) {
        if (resp.substring(18).toInt() == 0) scanning = false;
        return;
    }

    // Status / pesan lain dari modul
    lastMessage = resp;
    log_d("BW16 RX: %s", resp.c_str());
}
