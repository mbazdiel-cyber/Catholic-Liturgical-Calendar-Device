# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this project is

An ESP32-based hardware device that fetches today's liturgical event from the Liturgical Calendar API and displays it on a 128x64 SSD1306 OLED. The repo contains the Arduino firmware plus the Fritzing schematic/breadboard files for the hardware.

## Repository layout

- `CatholicLiturgicalCalendarBot/CatholicLiturgicalCalendarBot.ino` — the entire firmware (single sketch, no separate headers)
- `litCalElectronics/` — Fritzing source (`liturgicalCalendarDevice.fzz`) and exported `Schematic.png` / `Breadboard.png`

## Build / flash

This is an Arduino sketch targeting **ESP32**. Build with the Arduino IDE or `arduino-cli`:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32 CatholicLiturgicalCalendarBot
arduino-cli upload  --fqbn esp32:esp32:esp32 -p <PORT> CatholicLiturgicalCalendarBot
```

Required libraries: `WiFi`, `HTTPClient`, `Wire` (bundled with ESP32 core), `WiFiManager` (tzapu), `Adafruit GFX Library`, `Adafruit SSD1306`.

**First-boot setup flow:** the device has no compiled-in WiFi credentials. On first boot (or whenever stored credentials fail), it opens a captive portal AP named `LitCalDevice-setup`. The user joins that AP from a phone, the captive portal pops up, they pick their home network and enter the password. Credentials persist in NVS for subsequent boots. The portal times out after 180 s; if no credentials are entered, the OLED shows "WiFi setup failed" and the device must be power-cycled.

Hardware wiring: OLED on I²C — `SDA = GPIO 21`, `SCL = GPIO 22`, address `0x3C`. See `litCalElectronics/Schematic.png`.

There is no test framework — verification is done by flashing to hardware and reading the serial monitor at 115200 baud.

## Architecture notes worth knowing before editing

**The JSON is parsed by string scanning, not a JSON library.** The full-year API response is too large for the ESP32 to hold in RAM, so `fetchAndDisplayFeast()` streams the HTTP body byte-by-byte over a rolling 500-char buffer, watches for the `"date":"<today>"` marker, then captures from the preceding `{` to the matching `}`. After capture it extracts `"name":"..."` by `indexOf`. If you change the API response shape or add fields, this scanner is fragile — re-check the buffer-trim logic (`buffer.length() > 500`) so the target key can't be split across the trim boundary.

**Today's date drives the lookup.** `getTodayLitcalFormat()` calls `configTime(0, 0, "pool.ntp.org", ...)` (UTC, no offset) and formats as `YYYY-MM-DDT00:00:00+00:00` to match the API's `year_type=CIVIL` date keys. Changing the locale, year_type, or timezone will break the match.

**Text rendering has two transforms applied in order:** `decodeUnicode()` converts `\uXXXX` escapes from the JSON into single bytes, then `normalizeOLED()` strips Italian accents (à è é ì ò ù) because Adafruit_GFX's default font can't render them. If the API locale is changed away from `it`, the normalization table needs to be updated or replaced.

**Runs once, then halts.** `setup()` fetches and renders; `loop()` is empty. There is no refresh, no retry, and no sleep — the device must be power-cycled to re-fetch.

## Known rough edges (don't "fix" without discussing)

- The unicode decoder only handles single-codepoint `\uXXXX` (no surrogate pairs) — fine for Italian, would need extension for other locales.
- API URL is pinned to `https://litcal.johnromanodorazio.com/api/v5/calendar`. The v5 path is intentional.
