# Hardware Pin Mapping

## Hardware Configuration

| Parameter | Specification |
|---|---|
| Microcontroller | ESP32-WROOM-32 |
| Display | 1.8-inch SPI TFT |
| Resolution | 128 × 160 pixels |
| Display Driver | ST7735 |
| Logic Voltage | 3.3V |
| Communication Interface | SPI |

## TFT–ESP32 Pin Mapping

| TFT Signal | ESP32 Board Pin | GPIO |
|---|---|---:|
| VCC | 3V3 | 3.3V |
| GND | GND | GND |
| CS | D15 | 15 |
| RESET | D4 | 4 |
| A0 / DC | D2 | 2 |
| SDA / MOSI | D23 | 23 |
| SCL / SCK | D18 | 18 |
| LED | 3V3 | 3.3V |

## SPI Configuration

| Signal | GPIO |
|---|---:|
| CS | 15 |
| MOSI | 23 |
| SCK | 18 |
| DC | 2 |
| RESET | 4 |

MISO is not required for the current display configuration.

## Power Configuration

- ESP32 powered through USB-C.
- TFT supply and backlight powered from the ESP32 3.3V rail.
- Independent battery supply and power management are pending.

## Hardware Notes

- GPIO2 and GPIO15 are ESP32 strapping pins.
- TFT microSD interface is unused.
- Display operation verified through text rendering and RGB colour tests.

## Validation Status

**SPI TFT initialization and graphical output successfully verified.**
