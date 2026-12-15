#include "BW16Menu.h"
#include <core/display.h>
#include <core/mykeyboard.h>
#include <core/utils.h>

void BW16Menu::drawIcon(float scale) {
    clearIconArea();
    int x = iconCenterX;
    int y = iconCenterY;

    tft.setTextSize(scale * 7.0);
    tft.setTextColor(bruceConfig.priColor);
    tft.drawCentreString("5G", x, y - (15 * scale), 1);

}

static bool bw16_tick(void *ptr, bool) {
    if (ptr) {
        BW16Menu *menu = (BW16Menu *)ptr;
        menu->runLoop();
    }
    return false;
}

void BW16Menu::optionsMenu() {
    bw16.begin();
    bw16.getStatus();

    while (1) {
        options.clear();
        options = {
            {"Scan Networks", [this]() { scanNetworks(); }, false, bw16_tick, this},
            {"Show AP List", [this]() { showAPList(); }, false, bw16_tick, this},
            {"Deauth All",
             [this]() {
                 bw16.deauthAll();
                 long start = millis();
                 while (millis() - start < 1000) {
                     bw16.loop();
                     delay(10);
                 }
                 displaySuccess("Deauth All Sent");
             },
             false,
             bw16_tick,
             this},
            {"Stop All Deauths",
             [this]() {
                 bw16.deauthStopAll();
                 displaySuccess("Stopped All!");
                 delay(1000);
             },
             false,
             bw16_tick,
             this},
            {"Main Menu", []() { returnToMenu = true; }},
        };

        String status = "Status: ";
        if (bw16.isConnected()) status += "Ready";
        else status += "Checking...";

        status += " | APs: " + String(bw16.getResults().size());

        if (bw16.getLastMessage().length() > 0) { status += "\n" + bw16.getLastMessage(); }

        int ret = loopOptions(options, MENU_TYPE_REGULAR, status.c_str());

        if (returnToMenu) break;
        if (ret == -1) break;
    }

    bw16.end();
}

void BW16Menu::scanNetworks() {
    drawMainBorderWithTitle("Scanning...");
    tft.drawCentreString("Scanning...", tftWidth / 2, tftHeight / 2 - 20, 1);

    bw16.scan(5000);

    long start = millis();
    bool completed = false;

    tft.setTextColor(bruceConfig.secColor, bruceConfig.bgColor);
    tft.drawCentreString("SEL / BACK: MAIN MENU", tftWidth / 2, tftHeight - 18, 1);

    while (millis() - start < 6000) {
        bw16.loop();

        float progress = (millis() - start) / 5000.0;
        if (progress > 1.0) progress = 1.0;

        int barWidth = tftWidth - 40;
        int barX = 20;
        int barY = tftHeight / 2 + 20;

        tft.drawRect(barX, barY, barWidth, 10, bruceConfig.priColor);
        tft.fillRect(barX + 2, barY + 2, (barWidth - 4) * progress, 6, bruceConfig.secColor);

        if (!bw16.isScanning() && (millis() - start > 500)) {
            completed = true;
            break;
        }

        if (check(EscPress) || check(SelPress)) {
            returnToMenu = true;
            completed = false;
            break;
        }

        delay(10);
    }

    if (returnToMenu) return;

    if (completed) {
        long extraWait = millis();
        while (millis() - extraWait < 500) {
            bw16.loop();
            delay(10);
        }
        showAPList();
    } else if (!returnToMenu) {
        displayError("Scan Timeout");
        delay(1000);
    }
}

void BW16Menu::showAPList() {
    auto results = bw16.getResults();
    while (1) {
        options.clear();
        if (results.empty()) {
            options.push_back({"No APs Found", []() {}, false, nullptr, nullptr, false, false});
        }
        for (const auto &res : results) {
            String label = res.ssid;
            if (label.length() == 0) label = "<hidden>";
            label += " (" + String(res.rssi) + ")";

            options.push_back({label, [this, res]() { showActionMenu(res.index); }, false, bw16_tick, this});
        }
        options.push_back({"Main Menu", []() { returnToMenu = true; }});

        int ret = loopOptions(options, MENU_TYPE_REGULAR, "Select AP");
        if (returnToMenu || ret == -1) break;
    }
}

void BW16Menu::showActionMenu(int index) {
    auto results = bw16.getResults();
    BW16ScanResult target;
    bool found = false;
    for (const auto &res : results) {
        if (res.index == index) {
            target = res;
            found = true;
            break;
        }
    }

    if (!found) return;

    while (1) {
        options.clear();
        options = {
            {"Deauth Start",
             [this, index]() {
                 bw16.deauthStart(index);
                 displaySuccess("Deauth Started");
                 delay(500);
             },
             false,
             bw16_tick,
             this},

            {"Deauth Stop",
             [this, index]() {
                 bw16.deauthStop(index);
                 displaySuccess("Deauth Stopped");
                 delay(500);
             },
             false,
             bw16_tick,
             this},

            {"Select SSID",
             [this, index]() {
                 bw16.selectSSID(index);
                 displaySuccess("SSID Selected");
                 delay(500);
             },
             false,
             bw16_tick,
             this},
            {"Main Menu", []() { returnToMenu = true; }}};

        String info =
            "Ch:" + String(target.channel) + " " + target.bssid + "\nSec:" + String(target.security) +
            " RSSI:" + String(target.rssi);

        int ret = loopOptions(options, MENU_TYPE_REGULAR, info.c_str());
        if (returnToMenu || ret == -1) break;
    }
}
