# ESP32 TFT Display Test

## Objective

Establish SPI communication between the ESP32-WROOM-32 and a 1.8-inch 128×160 TFT display.

## Hardware

- ESP32-WROOM-32
- 1.8-inch SPI TFT display
- ST7735 display driver

## Libraries

- Adafruit GFX Library
- Adafruit ST7735 and ST7789 Library
- Adafruit BusIO

## Pin Configuration

The firmware uses the following GPIO assignments:

- CS: GPIO15
- RESET: GPIO4
- DC: GPIO2
- MOSI: GPIO23
- SCK: GPIO18

See [`../../hardware/pinout.md`](../../hardware/pinout.md) for the complete wiring table.

## Test Results

- [x] ESP32 initialization
- [x] SPI initialization
- [x] TFT initialization
- [x] Text rendering
- [x] RGB colour rendering

**Result:** Initial TFT hardware and firmware test successful.

## Firmware

`tft_test.ino` contains the Arduino sketch used for the initial display validation.
