/*
 * ==========================================================================
 *  BOARD : Aether Board Mini
 *  MCU   : ESP32-S3 Super Mini (N4R2 — 4MB flash / 2MB PSRAM)
 *  TFT   : ST7789 172x320 SPI, offset kolom 34px, landscape via ROTATION=1
 *  Input : Prev GPIO10 / Select GPIO9 / Next GPIO8 (active LOW, pull-up)
 *  IR    : TX GPIO7, RX GPIO6
 *  Tanpa : CC1101, NRF24, PN532/RFID, Ethernet, baterai
 * ==========================================================================
 *  Referensi pola: boards/ESP32-C5-tft/interface.cpp
 * ==========================================================================
 */

#include "core/display.h"
#include "core/mykeyboard.h"
#include "core/powerSave.h"

/* ------------------------- Display (ST7789) ------------------------------ */
#define TFT_MOSI 12
#define TFT_SCLK 13
#define TFT_CS   3
#define TFT_DC   4
#define TFT_RST  11
#define TFT_BL   2

/* ------------------------------- IR ------------------------------------- */
#define IR_TX_PIN 7
#define IR_RX_PIN 6

/* ----------------------------- Tombol ----------------------------------- */
#define PIN_PREV   10
#define PIN_SELECT 9
#define PIN_NEXT   8

/* Alias pin untuk check() / InputHandler() */
#define Prev_PIN      PIN_PREV
#define PrevPress_PIN PIN_PREV
#define UpPress_PIN   PIN_PREV
#define Next_PIN      PIN_NEXT
#define NextPress_PIN PIN_NEXT
#define DownPress_PIN PIN_NEXT
#define Sel_PIN       PIN_SELECT
#define SelPress_PIN  PIN_SELECT
#define EscPress_PIN  PIN_SELECT

/* --------------------- UART0 (Serial / GPS opsional) -------------------- */
#define PIN_UART_RX 44
#define PIN_UART_TX 43

/* ======================================================================== */
void setup_gpio() {
    /* Backlight: nyalakan paling awal supaya panel tidak sempat "nyala putih" */
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);

    /* Tombol: active LOW */
    pinMode(PIN_PREV, INPUT_PULLUP);
    pinMode(PIN_SELECT, INPUT_PULLUP);
    pinMode(PIN_NEXT, INPUT_PULLUP);

    /* IR */
    pinMode(IR_TX_PIN, OUTPUT);
    digitalWrite(IR_TX_PIN, LOW);
    pinMode(IR_RX_PIN, INPUT);

    /* Tidak ada modul eksternal -> seluruh pin bus dimatikan (-1).
     * Bila nama field berbeda di upstream Anda, hapus saja blok ini;
     * default -1 sudah cukup untuk mematikan modul. */
    bruceConfigPins.CC1101_bus.cs = -1;
    bruceConfigPins.CC1101_bus.sck = -1;
    bruceConfigPins.CC1101_bus.mosi = -1;
    bruceConfigPins.CC1101_bus.miso = -1;
    bruceConfigPins.NRF24_bus.cs = -1;
    bruceConfigPins.NRF24_bus.sck = -1;
    bruceConfigPins.NRF24_bus.mosi = -1;
    bruceConfigPins.NRF24_bus.miso = -1;
    bruceConfigPins.rfid = -1;
    bruceConfigPins.i2c_sda = -1;
    bruceConfigPins.i2c_scl = -1;

    /* Tidak ada pembagi tegangan baterai -> ikon baterai tidak digambar */
    bruceConfigPins.battery.adc_pin = -1;
    bruceConfigPins.battery.adc_ratio = 0;

    /* GPS opsional di UART0:
     * Serial1.begin(9600, SERIAL_8N1, PIN_UART_RX, PIN_UART_TX); */
}

/* ======================================================================== */
void InputHandler() {
    if (check(Prev) && check(Next)) check(SelPress); // Prev+Next = Enter
    if (check(Sel)) check(EscPress);                 // tahan lama = Select
    if (check(Prev)) check(UpPress);
    if (check(Next)) check(DownPress);
}
