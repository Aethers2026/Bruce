/*
 * Aether Board Mini
 * MCU: ESP32-S3 Super Mini, 4MB flash + 2MB QSPI PSRAM
 * Display: ST7789 172x320 SPI (portrait panel, ROTATION=1 landscape)
 * Buttons: Prev=GPIO10, Next=GPIO8, Select=GPIO9 (active LOW)
 * IR: TX=GPIO7, RX=GPIO6
 */
#include <Arduino.h>
#include <interface.h>

#include "core/powerSave.h"
#include "hal/bright/bright.h"
#include "hal/device.h"
#include "hal/inputs/buttons.h"

#define PIN_PREV   10
#define PIN_NEXT    8
#define PIN_SELECT  9
#define PIN_IR_TX   7
#define PIN_IR_RX   6
#define PIN_UART_RX 44
#define PIN_UART_TX 43

static DeviceButtons buttonsCfg() {
    DeviceButtons cfg;
    cfg.btn1 = PIN_PREV;
    cfg.btn2 = PIN_NEXT;
    cfg.btn3 = PIN_SELECT;
    cfg.pullup = true;
    cfg.activeHigh = false;
    return cfg;
}

/* Runs before display/filesystem initialization. */
void _setup_gpio() {
    bruceConfigPins.rotation = 1;

    bruceConfigPins.irTx = PIN_IR_TX;
    bruceConfigPins.irRx = PIN_IR_RX;
    bruceConfigPins.rfTx = -1;
    bruceConfigPins.rfRx = -1;

    // This board has no external SPI modules or I2C peripherals installed.
    bruceConfigPins.CC1101_bus = {(gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1};
    bruceConfigPins.NRF24_bus = {(gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1};
    bruceConfigPins.PN532_bus = {(gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1};
    bruceConfigPins.ST25R_bus = {(gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1};
    bruceConfigPins.outer_bus = {(gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1, (gpio_num_t)-1};
    bruceConfigPins.sys_i2c = {(gpio_num_t)-1, (gpio_num_t)-1};
    bruceConfigPins.i2c_bus = {(gpio_num_t)-1, (gpio_num_t)-1};

    // microSD shares the TFT SPI bus; GPIO14 is the SD MISO line and GPIO5 is SD CS.
    bruceConfigPins.SDCARD_bus = {(gpio_num_t)13, (gpio_num_t)14, (gpio_num_t)12, (gpio_num_t)5};

    // USB CDC carries Bruce Serial; UART0 remains available for an optional GPS.
    bruceConfigPins.uart_bus = {(gpio_num_t)PIN_UART_RX, (gpio_num_t)PIN_UART_TX};
    bruceConfigPins.gps_bus = {(gpio_num_t)PIN_UART_RX, (gpio_num_t)PIN_UART_TX};

    hal_buttons_init(buttonsCfg(), 3);
}

/* Runs after TFT initialization; PWM brightness must be attached here. */
void _post_setup_gpio() {
    hal_bright_attach(TFT_BL);
    hal_bright_set(TFT_BL, 100);
}

void _setBrightness(uint8_t brightval) {
    hal_bright_set(TFT_BL, brightval);
}

void InputHandler() {
    hal_buttons_poll_3(buttonsCfg());
}
