// Spotify Bag Charm - DIRECT MODE (no laptop, no Flask)
// ESP32-WROOM-32 + 1.8" ST7735 (128x160)
//
// The ESP32 talks to Spotify over HTTPS by itself (outbound only), exactly like
// the reference projects. Works on any Wi-Fi/hotspot that has internet.
//
// Libraries: Adafruit GFX, Adafruit ST7735 and ST7789, Adafruit BusIO, ArduinoJson v7.
// Generate config.h with:  python spotify_auth.py make-config   (in the backend folder)

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>

#include "config.h"   // WIFI_SSID, WIFI_PASSWORD, SPOTIFY_CLIENT_ID, SPOTIFY_REFRESH_TOKEN

// ---------- Confirmed wiring (do not change) ----------
#define TFT_CS    15
#define TFT_RST   4
#define TFT_DC    2
#define TFT_SCLK  18
#define TFT_MOSI  23

Adafruit_ST7735 tft(TFT_CS, TFT_DC, TFT_RST);

// ---------- Timing ----------
const unsigned long POLL_INTERVAL_MS     = 4000;
const unsigned long WIFI_RETRY_MS        = 10000;
const unsigned long WIFI_BOOT_TIMEOUT_MS = 20000;
const uint16_t      CONNECT_TIMEOUT_MS   = 8000;
const uint16_t      HTTP_TIMEOUT_MS      = 10000;

// ---------- Colours ----------
const uint16_t C_BG     = ST77XX_BLACK;
const uint16_t C_TRACK  = ST77XX_WHITE;
const uint16_t C_ARTIST = ST77XX_CYAN;
const uint16_t C_ALBUM  = 0x8410;
const uint16_t C_OK     = ST77XX_GREEN;
const uint16_t C_WARN   = ST77XX_YELLOW;
const uint16_t C_ERR    = ST77XX_RED;
const uint16_t C_BAR    = 0x07E0;

// ---------- Layout (rotation 1 => 160 x 128) ----------
const int SCREEN_W = 160;
const int HEADER_Y = 0,   HEADER_H = 14;
const int TRACK_Y  = 20,  TRACK_H  = 34;
const int ARTIST_Y = 60,  ARTIST_H = 10;
const int ALBUM_Y  = 74,  ALBUM_H  = 10;
const int BAR_Y    = 98,  BAR_H    = 6;
const int FOOT_Y   = 116, FOOT_H   = 10;

// ---------- State ----------
struct NowPlaying {
  String status = "";          // playing | paused | idle
  String track, artist, album;
  uint32_t progressMs = 0, durationMs = 0;
};

WiFiClientSecure secureClient;
Preferences prefs;

String refreshToken;
String accessToken;
unsigned long tokenDeadline = 0;     // millis() at which the access token must be renewed
bool haveAccessToken = false;

NowPlaying shown, cur;
unsigned long lastPoll = 0, lastWifiTry = 0, lastDataAt = 0, lastBarDraw = 0;
unsigned long pollDelayMs = POLL_INTERVAL_MS;
int failCount = 0;
String shownFooter = "";
int shownBarW = -1;
bool wifiDrawnOk = true;

// ---------- Text cleanup: UTF-8 -> ASCII (TFT built-in font is ASCII only) ----------
String asciiClean(const char *s) {
  static const char LATIN1[] =
    "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTs"
    "aaaaaaaceeeeiiiidnooooo/ouuuuyty";   // maps U+00C0..U+00FF
  String out;
  if (!s) return out;
  const uint8_t *p = (const uint8_t *)s;
  while (*p) {
    uint8_t c = *p;
    if (c < 0x80) { out += (char)c; p++; }
    else if (c == 0xC3 && p[1] >= 0x80 && p[1] <= 0xBF) { out += LATIN1[p[1] - 0x80]; p += 2; }
    else if (c == 0xE2 && p[1] == 0x80) {                 // common punctuation
      uint8_t d = p[2];
      if (d == 0x93 || d == 0x94) out += '-';
      else if (d == 0x98 || d == 0x99) out += '\'';
      else if (d == 0x9C || d == 0x9D) out += '"';
      p += (d ? 3 : 2);
    }
    else {                                                // skip any other multi-byte char
      p++;
      while ((*p & 0xC0) == 0x80) p++;
    }
  }
  String t = out; t.trim();
  if (t.length() == 0 && s[0]) return "?";
  return t;
}

// ---------- Drawing helpers ----------
String fit(const String &s, size_t maxChars) {
  if (s.length() <= maxChars) return s;
  if (maxChars < 3) return s.substring(0, maxChars);
  return s.substring(0, maxChars - 2) + "..";
}

void clearRegion(int y, int h) { tft.fillRect(0, y, SCREEN_W, h, C_BG); }

void drawHeader(const String &status) {
  clearRegion(HEADER_Y, HEADER_H);
  uint16_t col = C_WARN;
  String label = "NO DATA";
  if (status == "playing")     { col = C_OK;    label = "PLAYING"; }
  else if (status == "paused") { col = C_WARN;  label = "PAUSED"; }
  else if (status == "idle")   { col = C_ALBUM; label = "NOTHING PLAYING"; }
  tft.setTextSize(1);
  tft.setTextColor(col);
  tft.setCursor(4, 3);
  tft.print(label);
  tft.fillCircle(SCREEN_W - 8, 6, 3, WiFi.status() == WL_CONNECTED ? C_OK : C_ERR);
}

void drawTrack(const String &t) {
  clearRegion(TRACK_Y, TRACK_H);
  tft.setTextSize(2);
  tft.setTextColor(C_TRACK);
  const size_t perLine = 13;
  String l1 = t.substring(0, min(t.length(), perLine));
  String rest = t.length() > perLine ? t.substring(perLine) : "";
  int sp = t.lastIndexOf(' ', perLine);
  if (t.length() > perLine && sp > 6) {
    l1 = t.substring(0, sp);
    rest = t.substring(sp + 1);
  }
  tft.setCursor(2, TRACK_Y);
  tft.print(l1);
  if (rest.length()) {
    tft.setCursor(2, TRACK_Y + 17);
    tft.print(fit(rest, perLine));
  }
}

void drawLine(int y, int h, const String &s, uint16_t col) {
  clearRegion(y, h);
  tft.setTextSize(1);
  tft.setTextColor(col);
  tft.setCursor(2, y);
  tft.print(fit(s, 26));
}

void drawBar(uint32_t progress, uint32_t duration) {
  int w = 0;
  if (duration > 0) w = (int)((uint64_t)min(progress, duration) * (SCREEN_W - 4) / duration);
  if (w == shownBarW) return;
  shownBarW = w;
  tft.drawRect(1, BAR_Y - 1, SCREEN_W - 2, BAR_H + 2, C_ALBUM);
  tft.fillRect(2, BAR_Y, SCREEN_W - 4, BAR_H, C_BG);
  if (w > 0) tft.fillRect(2, BAR_Y, w, BAR_H, C_BAR);
}

void drawFooter(const String &msg, uint16_t col) {
  if (msg == shownFooter) return;
  shownFooter = msg;
  clearRegion(FOOT_Y, FOOT_H);
  tft.setTextSize(1);
  tft.setTextColor(col);
  tft.setCursor(2, FOOT_Y);
  tft.print(fit(msg, 26));
}

void drawAll(const NowPlaying &np) {
  bool wifiOk = WiFi.status() == WL_CONNECTED;
  if (np.status != shown.status || wifiOk != wifiDrawnOk) {
    drawHeader(np.status);
    wifiDrawnOk = wifiOk;
  }
  if (np.track != shown.track)   drawTrack(np.track);
  if (np.artist != shown.artist) drawLine(ARTIST_Y, ARTIST_H, np.artist, C_ARTIST);
  if (np.album != shown.album)   drawLine(ALBUM_Y, ALBUM_H, np.album, C_ALBUM);
  shown = np;
}

void showMessageScreen(const char *l1, const char *l2 = "", uint16_t col = C_WARN) {
  tft.fillScreen(C_BG);
  tft.setTextSize(1);
  tft.setTextColor(col);
  tft.setCursor(4, 40);
  tft.print(l1);
  tft.setCursor(4, 54);
  tft.print(l2);
  shown = NowPlaying();
  shownFooter = "";
  shownBarW = -1;
}

// ---------- Refresh token storage (Spotify may rotate it) ----------
void loadRefreshToken() {
  prefs.begin("charm", false);
  String seed  = prefs.getString("seed", "");
  String saved = prefs.getString("rt", "");
  if (seed == SPOTIFY_REFRESH_TOKEN && saved.length() > 0) {
    refreshToken = saved;                     // use the newest rotated token
  } else {                                    // fresh config.h -> start from it
    refreshToken = SPOTIFY_REFRESH_TOKEN;
    prefs.putString("seed", SPOTIFY_REFRESH_TOKEN);
    prefs.putString("rt", refreshToken);
  }
  prefs.end();
}

void saveRefreshToken() {
  prefs.begin("charm", false);
  prefs.putString("rt", refreshToken);
  prefs.end();
}

// ---------- Networking ----------
String httpErr(int code) {
  char buf[100] = "";
  int tlsErr = secureClient.lastError(buf, sizeof(buf));
  String s = String("HTTP ") + code + " " + HTTPClient::errorToString(code);
  if (tlsErr) s += String(" TLS:") + buf;
  return s;
}

bool connectWiFi(unsigned long timeoutMs) {
  Serial.printf("Connecting to Wi-Fi \"%s\"...\n", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("WiFi connected! IP=%s GW=%s DNS=%s RSSI=%d\n",
                  WiFi.localIP().toString().c_str(),
                  WiFi.gatewayIP().toString().c_str(),
                  WiFi.dnsIP().toString().c_str(), WiFi.RSSI());
    return true;
  }
  Serial.printf("WiFi FAILED (status=%d)\n", (int)WiFi.status());
  return false;
}

bool refreshAccessToken(String &err) {
  Serial.println("[token] refreshing access token...");
  secureClient.stop();
  HTTPClient http;
  http.setConnectTimeout(CONNECT_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  http.useHTTP10(true);
  if (!http.begin(secureClient, "https://accounts.spotify.com/api/token")) {
    err = "token: begin failed";
    return false;
  }
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  String body = String("grant_type=refresh_token&refresh_token=") + refreshToken +
                "&client_id=" + SPOTIFY_CLIENT_ID;
  int code = http.POST(body);

  if (code <= 0) {
    err = "token " + httpErr(code);
    http.end();
    return false;
  }

  JsonDocument doc;
  DeserializationError je = deserializeJson(doc, http.getStream());
  http.end();

  if (code != 200) {
    String e = doc["error"] | "";
    if (e == "invalid_grant") err = "Token rejected: run login+make-config";
    else err = String("token HTTP ") + code + " " + e;
    Serial.printf("[token] failed: %s\n", err.c_str());
    return false;
  }
  if (je) { err = String("token JSON: ") + je.c_str(); return false; }

  accessToken = doc["access_token"] | "";
  if (accessToken.length() == 0) { err = "token: no access_token"; return false; }
  int expiresIn = doc["expires_in"] | 3600;
  tokenDeadline = millis() + (unsigned long)(expiresIn > 120 ? expiresIn - 120 : 30) * 1000UL;
  haveAccessToken = true;

  const char *newRt = doc["refresh_token"] | "";
  if (newRt[0] && refreshToken != newRt) {
    refreshToken = newRt;
    saveRefreshToken();
    Serial.println("[token] refresh token rotated and saved");
  }
  Serial.printf("[token] OK, valid for ~%d s\n", expiresIn);
  return true;
}

bool tokenValid() {
  return haveAccessToken && (long)(millis() - tokenDeadline) < 0;
}

// Returns true when `out` holds a valid state (playing/paused/idle).
bool fetchNowPlaying(NowPlaying &out, String &err) {
  if (!tokenValid()) {
    if (!refreshAccessToken(err)) return false;
  }

  secureClient.stop();
  HTTPClient http;
  http.setConnectTimeout(CONNECT_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  const char *keep[] = {"Retry-After"};
  http.collectHeaders(keep, 1);

  if (!http.begin(secureClient,
        "https://api.spotify.com/v1/me/player/currently-playing?additional_types=episode")) {
    err = "api: begin failed";
    return false;
  }
  http.addHeader("Authorization", String("Bearer ") + accessToken);
  int code = http.GET();

  if (code <= 0) {
    err = httpErr(code);
    Serial.printf("[api] %s | heap=%u\n", err.c_str(), ESP.getFreeHeap());
    http.end();
    return false;
  }
  if (code == 204) { http.end(); out = NowPlaying(); out.status = "idle"; return true; }
  if (code == 401) {
    http.end();
    haveAccessToken = false;                  // renew on next poll
    pollDelayMs = 500;
    err = "token expired, renewing";
    return false;
  }
  if (code == 429) {
    int wait = http.header("Retry-After").toInt();
    if (wait < 1) wait = 5;
    http.end();
    pollDelayMs = (unsigned long)wait * 1000UL + 500;
    err = String("rate limited ") + wait + "s";
    return false;
  }
  if (code != 200) {
    http.end();
    err = String("Spotify HTTP ") + code;
    return false;
  }

  JsonDocument filter;
  filter["is_playing"] = true;
  filter["progress_ms"] = true;
  filter["item"]["name"] = true;
  filter["item"]["type"] = true;
  filter["item"]["duration_ms"] = true;
  filter["item"]["artists"][0]["name"] = true;
  filter["item"]["album"]["name"] = true;
  filter["item"]["show"]["name"] = true;
  filter["item"]["show"]["publisher"] = true;

  // Download the complete body first (handles chunked / split TLS reads), then parse.
  String body = http.getString();
  http.end();
  if (body.length() == 0) {
    err = "empty reply from Spotify";
    Serial.printf("[api] empty body | heap=%u\n", ESP.getFreeHeap());
    return false;
  }

  JsonDocument doc;
  DeserializationError je = deserializeJson(doc, body,
                                            DeserializationOption::Filter(filter));
  if (je) {
    err = String("JSON: ") + je.c_str();
    Serial.printf("[api] %s | len=%u heap=%u | start: %.60s\n", err.c_str(),
                  (unsigned)body.length(), ESP.getFreeHeap(), body.c_str());
    return false;
  }

  out = NowPlaying();
  JsonObject item = doc["item"];
  if (item.isNull()) { out.status = "idle"; return true; }   // ads / private session

  out.status     = (doc["is_playing"] | false) ? "playing" : "paused";
  out.progressMs = doc["progress_ms"] | 0;
  out.durationMs = item["duration_ms"] | 0;
  out.track      = asciiClean(item["name"] | "");

  String type = item["type"] | "track";
  if (type == "episode") {
    out.artist = asciiClean(item["show"]["publisher"] | "");
    out.album  = asciiClean(item["show"]["name"] | "");
  } else {
    String artists;
    for (JsonObject a : item["artists"].as<JsonArray>()) {
      if (artists.length()) artists += ", ";
      artists += (const char *)(a["name"] | "");
    }
    out.artist = asciiClean(artists.c_str());
    out.album  = asciiClean(item["album"]["name"] | "");
  }
  return true;
}

// ---------- Arduino entry points ----------
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== Spotify Bag Charm (direct mode) ===");

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tft.fillScreen(C_BG);

  secureClient.setInsecure();                 // skip certificate pinning (same as reference projects)
  secureClient.setTimeout(HTTP_TIMEOUT_MS / 1000);
  loadRefreshToken();

  showMessageScreen("Connecting Wi-Fi...", WIFI_SSID, C_WARN);
  if (connectWiFi(WIFI_BOOT_TIMEOUT_MS)) {
    showMessageScreen("Wi-Fi connected", WiFi.localIP().toString().c_str(), C_OK);
    delay(600);
    showMessageScreen("Contacting Spotify...", "", C_WARN);
  } else {
    showMessageScreen("Wi-Fi failed", "will keep retrying", C_ERR);
  }
  lastPoll = millis() - POLL_INTERVAL_MS;
}

void loop() {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    if (now - lastWifiTry >= WIFI_RETRY_MS) {
      lastWifiTry = now;
      Serial.println("Wi-Fi lost, reconnecting...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    drawFooter("Wi-Fi disconnected", C_ERR);
    delay(200);
    return;
  }

  if (now - lastPoll >= pollDelayMs) {
    lastPoll = now;
    pollDelayMs = POLL_INTERVAL_MS;
    NowPlaying np;
    String err;
    if (fetchNowPlaying(np, err)) {
      failCount = 0;
      cur = np;
      lastDataAt = millis();
      Serial.printf("[%s] %s | %s | %s\n", np.status.c_str(), np.track.c_str(),
                    np.artist.c_str(), np.album.c_str());
      if (np.status == "idle") {
        cur.track = "Nothing playing"; cur.artist = ""; cur.album = "";
        drawAll(cur);
        shownBarW = -1; drawBar(0, 0);
      } else {
        drawAll(cur);
        drawBar(cur.progressMs, cur.durationMs);
      }
      drawFooter("", C_OK);
    } else {
      failCount++;
      Serial.printf("Poll failed (%d in a row): %s\n", failCount, err.c_str());
      drawFooter(err, C_ERR);
    }
  }

  if (cur.status == "playing" && cur.durationMs > 0 && now - lastBarDraw >= 1000) {
    lastBarDraw = now;
    drawBar(cur.progressMs + (now - lastDataAt), cur.durationMs);
  }

  delay(20);
}