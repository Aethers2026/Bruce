#include "BW16.h"
#include <core/configPins.h>
#include <globals.h>

// ---------------------------------------------------------------------------
// Blok protokol. Ganti HANYA blok ini kalau modul memakai firmware lain.
//
// Default di bawah = tesa-klebeband/RTL8720dn-Deauther (port CLI ESP32-Deauther).
// Untuk Vampire Deauther (AT+), pakai:
//   STATUS  "AT"
//   SCAN    "AT+SCAN"
//   STOP    "AT+STOP"
//   ATTACK  "AT+DEAUTHIDX="   (butuh indeks, lihat deauthStart)
//   SELECT  ""                (tidak dipakai, select menyatu dengan attack)
//   LIST    "AT+LIST"
// ---------------------------------------------------------------------------
#define BW16_CMD_STATUS "help"
#define BW16_CMD_SCAN "scan"
#define BW16_CMD_STOP "stop"
#define BW16_CMD_ATTACK "attack -t deauth"
#define BW16_CMD_SELECT "select -a "
#define BW16_BAUD 115200
#define BW16_LINE_MAX 160

void BW16::begin() {
    results.clear();
    rxBuffer = "";
    lastMessage = "";
    connected = false;
    scanning = false;

    if (bruceConfigPins.uart_bus.rx == GPIO_NUM_NC || bruceConfigPins.uart_bus.tx == GPIO_NUM_NC) {
        lastMessage = "UART pins not set";
        return;
    }

    Serial1.begin(BW16_BAUD, SERIAL_8N1, bruceConfigPins.uart_bus.rx, bruceConfigPins.uart_bus.tx);
    Serial1.setTimeout(50);
    delay(200);

    connected = true;
    send(BW16_CMD_STATUS);
}

void BW16::end() {
    if (connected) {
        send(BW16_CMD_STOP);
        delay(50);
    }
    Serial1.end();
    connected = false;
    scanning = false;
    results.clear();
}

void BW16::getStatus() { send(BW16_CMD_STATUS); }

bool BW16::isConnected() { return connected; }
bool BW16::isScanning() { return scanning; }

void BW16::scan(uint32_t timeoutMs) {
    if (!connected) return;
    results.clear();
    rxBuffer = "";
    scanning = true;
    scanStarted = millis();
    scanTimeout = timeoutMs ? timeoutMs + 10000 : 15000;
    send(BW16_CMD_SCAN);
}

void BW16::selectSSID(int index) {
    if (!connected) return;
    send(String(BW16_CMD_SELECT) + String(index));
}

void BW16::deauthStart(int index) {
    if (!connected) return;
    selectSSID(index);
    delay(50);
    send(BW16_CMD_ATTACK);
}

void BW16::deauthStop(int) {
    if (!connected) return;
    send(BW16_CMD_STOP);
}

void BW16::deauthAll() {
    if (!connected) return;
    send(BW16_CMD_ATTACK);
}

void BW16::deauthStopAll() {
    if (!connected) return;
    send(BW16_CMD_STOP);
}

void BW16::send(const String &cmd) {
    if (!connected) return;
    Serial1.print(cmd);
    Serial1.print("\r\n");
    Serial1.flush();
}

void BW16::loop() {
    if (!connected) return;

    int budget = 64;
    while (Serial1.available() && budget-- > 0) {
        char c = (char)Serial1.read();
        if (c == '\r') continue;
        if (c == '\n') {
            if (rxBuffer.length()) {
                handleLine(rxBuffer);
                rxBuffer = "";
            }
            continue;
        }
        if (rxBuffer.length() < BW16_LINE_MAX) rxBuffer += c;
        else rxBuffer = "";
    }

    if (scanning && millis() - scanStarted > scanTimeout) scanning = false;
}

void BW16::handleLine(const String &rawLine) {
    String line = rawLine;
    line.trim();
    if (!line.length()) return;

    if (line.indexOf("done") >= 0 || line.indexOf("finished") >= 0) scanning = false;

    if (line.startsWith(">") || line.startsWith("#") || line.startsWith("[")) return;

    // Baris bergaya "0: NamaSSID" memulai entri baru.
    int colon = line.indexOf(':');
    bool isEntry = false;
    if (colon > 0 && colon <= 4) {
        bool numeric = true;
        for (int i = 0; i < colon; i++) {
            if (!isDigit(line[i])) {
                numeric = false;
                break;
            }
        }
        if (numeric) {
            BW16ScanResult r;
            r.index = line.substring(0, colon).toInt();
            r.ssid = line.substring(colon + 1);
            r.ssid.trim();
            results.push_back(r);
            isEntry = true;
        }
    }

    if (!isEntry && results.empty()) {
        lastMessage = line;
        return;
    }
    if (results.empty()) return;

    // Metadata menyusul di baris berikutnya; tempelkan ke entri terakhir.
    BW16ScanResult &r = results.back();

    int ch = line.indexOf("ch:");
    if (ch >= 0) r.channel = line.substring(ch + 3).toInt();

    int rssi = line.indexOf("rssi:");
    if (rssi >= 0) r.rssi = line.substring(rssi + 5).toInt();

    int bssid = line.indexOf("bssid:");
    if (bssid >= 0) {
        r.bssid = line.substring(bssid + 6);
        r.bssid.trim();
    }

    int sec = line.indexOf("sec:");
    if (sec >= 0) r.security = line.substring(sec + 4).toInt();
}
