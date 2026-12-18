\# XIAO ESP32-C3 E-Paper Weather Station



A low-power weather station built with a \*\*Seeed Studio XIAO ESP32-C3\*\* and a \*\*1.54" 3-Color E-Paper display\*\* (black/white/red, `GxEPD2\_154\_Z90c`). It fetches live weather data from \[Open-Meteo](https://open-meteo.com/), syncs the local time via NTP, and enters \*deep sleep\* between updates.



\## Features



\- Periodic weather updates (default: every 10 minutes via `esp\_deep\_sleep\_start()`).

\- Displayed data: temperature, relative humidity, wind speed, and custom-drawn weather icons (clear, cloudy, fog, rain, snow, thunderstorm).

\- Local date/time sync for Central European Time (`CET`/`CEST`), preserving the last update timestamp in `RTC\_DATA\_ATTR`.

\- Battery indicator with a low-battery red warning threshold (ADC reading currently stubbed for testing/calibration).



\## Hardware \& Pinout



| Component | Pin / Interface |

| :--- | :--- |

| MCU | Seeed Studio XIAO ESP32-C3 |

| Display | 1.54" 3-Color E-Paper (`GxEPD2\_154\_Z90c`) |

| `EPD\_CS` | `D1` |

| `EPD\_DC` | `D2` |

| `EPD\_RST` | `D3` |

| `EPD\_BUSY` | `D4` |

| Battery voltage divider (`PIN\_BAT`) | `D0` |



\## Project Structure



```text

.

├── weather\_station.ino   # Main sketch (Wi-Fi, Open-Meteo, NTP, rendering, deep sleep)

├── config.h              # Wi-Fi credentials, city, coordinates, refresh interval (do not commit)

├── config.example.h      # Configuration template to commit to Git

└── README.md

