#ifndef __BW16_H__
#define __BW16_H__

#include <Arduino.h>
#include <vector>

struct BW16ScanResult {
    int index = 0;
    String ssid;
    String bssid;
    int channel = 0;
    int rssi = 0;
    int security = 0;
};

class BW16 {
public:
    void begin();
    void end();
    void loop();
    void getStatus();

    bool isConnected();
    bool isScanning();
    void scan(uint32_t timeoutMs);

    const std::vector<BW16ScanResult> &getResults() { return results; }
    const String &getLastMessage() { return lastMessage; }

    void selectSSID(int index);
    void deauthStart(int index);
    void deauthStop(int index);
    void deauthAll();
    void deauthStopAll();

private:
    std::vector<BW16ScanResult> results;
    String lastMessage;
    String rxBuffer;
    bool connected = false;
    bool scanning = false;
    uint32_t scanStarted = 0;
    uint32_t scanTimeout = 0;

    void send(const String &cmd);
    void handleLine(const String &line);
};

#endif
