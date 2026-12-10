#include "core/powerSave.h"
#include "hal/bright/bright.h"
#include "hal/device.h"
#include "hal/inputs/buttons.h"
#include <Arduino.h>
#include <interface.h>

/* Aether Board Mini: ESP32-S3 Super Mini N4R2
 * TFT ST7789: MOSI 12, SCLK 13, CS 3, DC 4, RST 11, BL 2
 * Buttons (active-low): UP 10, DOWN 8, SELECT 9
 * IR: TX 7, RX 6
 */

#define SEL_BTN 9
#define DW_BTN 8
#define UP_BTN 10

static DeviceButtons buttonsCfg() {
    return DeviceButtons{UP_BTN, DW_BTN, SEL_BTN};
}

void _setup_gpio() {
    bruceConfigPins.rotation = 1;
    bruceConfigPins.irTx = 7;
    bruceConfigPins.irRx = 6;
    bruceConfigPins.rfTx = -1;
    bruceConfigPins.rfRx = -1;

    // Initialize the TFT control pins before display initialization.
    pinMode(TFT_CS, OUTPUT);
    digitalWrite(TFT_CS, HIGH);
    pinMode(TFT_MOSI, OUTPUT);
    digitalWrite(TFT_MOSI, HIGH);
    pinMode(TFT_SCLK, OUTPUT);
    pinMode(TFT_RST, OUTPUT);
    pinMode(TFT_DC, OUTPUT);
    digitalWrite(TFT_DC, HIGH);

    // Three-button navigation is handled by Bruce's HAL.
    hal_buttons_init(buttonsCfg(), 3);
}

void _post_setup_gpio() {
    // Initialize backlight control after the display is initialized.
    hal_bright_attach(TFT_BL);
    hal_bright_set(TFT_BL, 100);
}

void _setBrightness(uint8_t brightval) {
    hal_bright_set(TFT_BL, brightval);
}

void InputHandler(void) {
    hal_buttons_poll_3(buttonsCfg());
}

void powerOff() {}

void checkReboot() {}
