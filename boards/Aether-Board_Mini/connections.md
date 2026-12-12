# Aether Board Mini — hardware map

## Target hardware
- MCU: ESP32-S3 Super Mini
- SPI flash: 4MB
- PSRAM: 2MB, QSPI
- Display: ST7789, 172 × 320 pixels, SPI
- Orientation in Bruce: landscape (ROTATION=1; 320 × 172 logical)

## GPIO assignment

| Function | GPIO |
|---|---:|
| TFT MOSI | 12 |
| TFT SCLK | 13 |
| TFT CS | 3 |
| TFT DC | 4 |
| TFT RST | 11 |
| TFT Backlight (active HIGH) | 2 |
| IR TX | 7 |
| IR RX | 6 |
| Button Prev (active LOW) | 10 |
| Button Next (active LOW) | 8 |
| Button Select (active LOW) | 9 |
| UART0 RX (optional GPS) | 44 |
| UART0 TX (optional GPS) | 43 |

## Display geometry
TFT_eSPI's ST7789 driver enables CGRAM offset handling for a 172 × 320 panel.
With ROTATION=1, the driver applies the corresponding 34-pixel row offset for landscape
orientation. Do not add a second manual offset.

## Flash layout
The 4MB flash map ends at 0x400000. The 2MB PSRAM is separate and is configured as
QSPI (qio_qspi); it does not enlarge the flash partition address space.

The factory application partition is 0x3E0000 bytes (3.875 MiB). LittleFS is limited
to 0x10000 bytes (64 KiB) to reserve nearly all available flash for the firmware image.
This layout does not provide an OTA A/B update slot; update firmware over USB/serial
unless the partition map is redesigned with two smaller application slots.

GPIO43/44 are UART0 pins. With USB CDC enabled for Serial, they remain available for an
optional external UART/GPS device.
