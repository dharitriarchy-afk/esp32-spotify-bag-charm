# esp32-spotify-bag-charm
Building a compact ESP32-based IoT device integrating SPI TFT interfacing, wireless connectivity, embedded firmware, and Spotify Web API integration for real-time music visualisation and interactive features.

## System Components

| Component | Role | Purpose |
|---|---|---|
| ESP32-WROOM-32 | Microcontroller | Executes firmware, manages peripherals and provides Wi-Fi connectivity. |
| 1.8-inch SPI TFT (128 × 160) | Display interface | Renders playback information, album artwork, statistics and graphical elements. |
| ST7735 | Display controller | Handles display operations and graphical data transfer to the TFT panel. |
| SPI | Communication protocol | Provides high-speed serial communication between the ESP32 and display controller. |
| Spotify Web API | Data interface | Provides access to supported playback information and listening data through authenticated API requests. |
| LiPo battery and charging circuit | Power subsystem | Planned portable power solution for standalone operation. |

## Technology Stack

| Domain | Technology |
|---|---|
| Embedded firmware | C++ / Arduino framework |
| Microcontroller | ESP32-WROOM-32 |
| Display communication | SPI |
| Graphics libraries | Adafruit GFX, Adafruit ST7735 |
| Wireless connectivity | ESP32 Wi-Fi |
| Music data | Spotify Web API |
| Backend | Planned |
| Hardware development | Breadboard prototyping, PCB design (planned) |
