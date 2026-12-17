
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

// ESP32 GPIO assignments matching the wiring diagram
#define TFT_CS    15
#define TFT_RST   4
#define TFT_DC    2

#define TFT_SCLK  18
#define TFT_MOSI  23

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

void setup() {

  Serial.begin(115200);
  Serial.println("Starting Spotify Bag Charm TFT...");

  // Initialize SPI
  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);

  // Initialize ST7735 display
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);

  // Clear screen
  tft.fillScreen(ST77XX_BLACK);

  // Project title
  tft.setTextSize(2);
  tft.setTextColor(ST77XX_CYAN);
  tft.setCursor(8, 12);
  tft.println("SPOTIFY");

  tft.setCursor(8, 35);
  tft.println("BAG CHARM");

  // Divider
  tft.drawLine(5, 62, 154, 62, ST77XX_WHITE);

  // Status text
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(8, 75);
  tft.println("ESP32 CONNECTED");

  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(8, 92);
  tft.println("DISPLAY TEST OK!");

  // RGB colour test
  tft.fillRect(8, 108, 35, 14, ST77XX_RED);
  tft.fillRect(48, 108, 35, 14, ST77XX_GREEN);
  tft.fillRect(88, 108, 35, 14, ST77XX_BLUE);

  Serial.println("TFT initialization complete!");
}

void loop() {
}
