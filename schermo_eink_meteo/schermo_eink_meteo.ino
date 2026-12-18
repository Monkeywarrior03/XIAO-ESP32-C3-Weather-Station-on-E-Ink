#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <time.h>
#include <GxEPD2_3C.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include "property.h"

// Pin display E-Paper su ESP32 DevKit
// #define EPD_CS   5
// #define EPD_DC   17
// #define EPD_RST  16
// #define EPD_BUSY 4

// Pin display E-Paper su Seeed Studio XIAO ESP32-C3
#define EPD_CS D1
#define EPD_DC D2
#define EPD_RST D3
#define EPD_BUSY D4
#define PIN_BAT D0

GxEPD2_3C<GxEPD2_154_Z90c, GxEPD2_154_Z90c::HEIGHT> display(
  GxEPD2_154_Z90c(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));



// Formato "dd/MM/yy hh:mm" -> 14 caratteri + terminatore '\0'
RTC_DATA_ATTR char lastUpdateTime[18] = "--/--/-- --:--";

struct WeatherData {
  bool ok = false;
  float tempC = 0.0;
  float humidity = 0.0;
  float windKmh = 0.0;
  int code = 0;
};

int leggiPercentualeBatteria() {
  // uint32_t sommaMv = 0;
  // for (int i = 0; i < 16; i++) {
  //   sommaMv += analogReadMilliVolts(PIN_BAT);
  //   delay(2);
  // }
  // // Media in Volt moltiplicata per 2 (per via del partitore 1:1)
  // float volt = (sommaMv / 16.0) * 2.0 / 1000.0;

  // // Mappatura approssimativa LiPo: 3.30V = 0%, 4.20V = 100%
  // int percentuale = (int)((volt - 3.30) / (4.20 - 3.30) * 100.0);
  // return constrain(percentuale, 0, 100);
  return 20;
}

// Disegna icona batteria in (x, y) con percentuale 0..100
void drawBatteryIcon(int x, int y, int percent) {
  const int w = 18;
  const int h = 10;
  const int capW = 2;
  const int capH = 4;

  uint16_t color = (percent <= 20) ? GxEPD_RED : GxEPD_BLACK;

  display.drawRect(x, y, w, h, color);
  display.fillRect(x + w, y + (h - capH) / 2, capW, capH, color);

  int innerW = (w - 4) * constrain(percent, 0, 100) / 100;
  if (innerW > 0) {
    display.fillRect(x + 2, y + 2, innerW, h - 4, color);
  }
}

void updateLocalTime() {
  // Fuso orario Europa Centrale (CET/CEST) con ora legale automatica
  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.nist.gov", "0.pool.ntp.org");

  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 15000)) {
    strftime(lastUpdateTime, sizeof(lastUpdateTime), "%d/%m/%y %H:%M", &timeinfo);
    Serial.print("Ora aggiornamento: ");
    Serial.println(lastUpdateTime);
  } else {
    Serial.println("Impossibile sincronizzare l'ora NTP");
  }
}

bool fetchWeather(WeatherData& out) {
  Serial.print("Connessione Wi-Fi a ");
  Serial.print(ssid);
  Serial.println("...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 20000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.print("Wi-Fi fallito, status: ");
    Serial.println(WiFi.status());
    return false;
  }

  Serial.print("Wi-Fi connesso! IP: ");
  Serial.println(WiFi.localIP());

  updateLocalTime();

  String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(LAT, 6) + "&longitude=" + String(LON, 6) + "\x26"
                                                                                                                      "current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m"
               + "&timezone=auto";

  Serial.print("URL: ");
  Serial.println(url);

  WiFiClientSecure client;
  client.setInsecure();

  HTTPClient http;
  http.setTimeout(10000);
  if (!http.begin(client, url)) {
    Serial.println("Errore http.begin()");
    WiFi.disconnect(true);
    return false;
  }
  http.setUserAgent("Mozilla/5.0");

  int httpCode = http.GET();
  Serial.print("HTTP code: ");
  Serial.println(httpCode);

  if (httpCode != HTTP_CODE_OK) {
    Serial.print("Errore HTTP: ");
    Serial.println(http.errorToString(httpCode));
    http.end();
    WiFi.disconnect(true);
    return false;
  }

  String payload = http.getString();
  http.end();
  WiFi.disconnect(true);

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    Serial.print("Errore JSON: ");
    Serial.println(err.c_str());
    return false;
  }

  JsonObject current = doc["current"];
  if (current.isNull()) {
    Serial.println("Oggetto JSON 'current' mancante");
    return false;
  }

  out.tempC = current["temperature_2m"] | 0.0f;
  out.humidity = current["relative_humidity_2m"] | 0.0f;
  out.windKmh = current["wind_speed_10m"] | 0.0f;
  out.code = current["weather_code"] | 0;
  out.ok = true;

  Serial.println("Dati meteo ricevuti correttamente!");
  return true;
}

// Disegna il simbolo meteo centrato in (cx, cy)
void drawWeatherIcon(int code, int cx, int cy) {
  // Sole (codice 0)
  if (code == 0) {
    display.fillCircle(cx, cy, 10, GxEPD_RED);
    for (int i = 0; i < 8; i++) {
      float angle = i * 0.785398f;
      int x1 = cx + (int)(cos(angle) * 13);
      int y1 = cy + (int)(sin(angle) * 13);
      int x2 = cx + (int)(cos(angle) * 18);
      int y2 = cy + (int)(sin(angle) * 18);
      display.drawLine(x1, y1, x2, y2, GxEPD_RED);
    }
    return;
  }

  // Parzialmente nuvoloso (codici 1-2): sole + nuvola
  if (code <= 2) {
    display.fillCircle(cx + 8, cy - 6, 7, GxEPD_RED);
    display.fillCircle(cx - 8, cy + 4, 8, GxEPD_BLACK);
    display.fillCircle(cx + 1, cy + 1, 10, GxEPD_BLACK);
    display.fillCircle(cx + 9, cy + 5, 7, GxEPD_BLACK);
    display.fillRect(cx - 8, cy + 4, 17, 8, GxEPD_BLACK);
    return;
  }

  // Nebbia (codici 45, 48): linee orizzontali
  if (code == 45 || code == 48) {
    for (int y = cy - 10; y <= cy + 10; y += 6) {
      display.drawLine(cx - 15, y, cx + 15, y, GxEPD_BLACK);
      display.drawLine(cx - 15, y + 1, cx + 15, y + 1, GxEPD_BLACK);
    }
    return;
  }

  // Nuvola base per coperto / pioggia / neve / temporale
  int cloudY = cy - 4;
  display.fillCircle(cx - 8, cloudY + 3, 7, GxEPD_BLACK);
  display.fillCircle(cx, cloudY, 9, GxEPD_BLACK);
  display.fillCircle(cx + 8, cloudY + 3, 6, GxEPD_BLACK);
  display.fillRect(cx - 8, cloudY + 3, 16, 7, GxEPD_BLACK);

  // Pioggia o rovesci (codici 51-67, 80-82)
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) {
    for (int x = cx - 7; x <= cx + 7; x += 7) {
      display.drawLine(x, cloudY + 13, x - 3, cloudY + 20, GxEPD_RED);
      display.drawLine(x + 1, cloudY + 13, x - 2, cloudY + 20, GxEPD_RED);
    }
    return;
  }

  // Neve (codici 71-77)
  if (code >= 71 && code <= 77) {
    for (int x = cx - 7; x <= cx + 7; x += 7) {
      display.fillCircle(x, cloudY + 17, 2, GxEPD_RED);
    }
    return;
  }

  // Temporale (codici >= 95): fulmine rosso
  if (code >= 95) {
    display.fillTriangle(cx + 2, cloudY + 10, cx - 4, cloudY + 18, cx + 1, cloudY + 18, GxEPD_RED);
    display.fillTriangle(cx + 4, cloudY + 17, cx - 2, cloudY + 26, cx + 5, cloudY + 18, GxEPD_RED);
  }
}

void drawWeatherScreen(const WeatherData& w) {
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);

    int bat = leggiPercentualeBatteria();

    // 1. Intestazione citta' e linea divisoria
    display.setFont(&FreeSansBold9pt7b);
    display.setTextColor(GxEPD_RED);
    display.setCursor(10, 22);
    display.print(cityName);
    display.drawLine(10, 30, 190, 30, GxEPD_RED);

    if (!w.ok) {
      display.setTextColor(GxEPD_BLACK);
      display.setCursor(10, 72);
      display.print("Internet Error :(");
    } else {
      // 2. Temperatura a sinistra + simbolo meteo a destra
      display.setFont(&FreeSansBold18pt7b);
      display.setTextColor(GxEPD_BLACK);
      display.setCursor(8, 68);
      display.print(w.tempC, 1);
      display.print(" C");
      display.setFont(&FreeSansBold9pt7b);

      drawWeatherIcon(w.code, 178, 56);

      // 3. Umidita' e vento ben distanziate
      display.setFont(&FreeSansBold9pt7b);
      display.setCursor(10, 105);
      display.print("Humidity: ");
      display.print((int)w.humidity);
      display.print("%");

      display.setCursor(10, 140);
      display.print("Wind: ");
      display.print(w.windKmh, 1);
      display.print(" km/h");
    }

    // 4. Linea separatrice e ultimo aggiornamento leggibile senza troncamenti
    display.drawLine(10, 164, 190, 164, GxEPD_BLACK);
    display.setFont(NULL);
    display.setTextSize(1);
    display.setTextColor(GxEPD_RED);
    display.setCursor(10, 173);
    display.print("Updated: ");
    display.print(lastUpdateTime);
    drawBatteryIcon(10, 187, bat);
    display.setCursor(34, 188);
    display.print(bat);
    display.print("%");
  } while (display.nextPage());

  display.hibernate();
}

void setup() {
  WiFi.begin(ssid, password);
  Serial.begin(9600);
  delay(500);
  display.init(9600);
  display.setRotation(1);

  WeatherData data;
  fetchWeather(data);
  drawWeatherScreen(data);

  Serial.println("Fine disegno, avvio deep sleep...");
  Serial.flush();
  esp_sleep_enable_timer_wakeup(REFRESH_INTERVAL_US);
  esp_deep_sleep_start();
}

void loop() {
}