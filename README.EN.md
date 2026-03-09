# ESP32-S3 Smart Home Controller

A MQTT-based smart home control panel built on **ESP32-S3-N16R8 + ST7735 TFT + LVGL**, coordinating two ESP8266 sub-devices (relay fan + servo light) for multi-device linked control.

---

## Table of Contents

- [Overview](#overview)
- [System Architecture](#system-architecture)
- [Hardware List](#hardware-list)
- [Wiring](#wiring)
- [Software Dependencies](#software-dependencies)
- [Project Structure](#project-structure)
- [Quick Start](#quick-start)
- [GUI Layout](#gui-layout)
- [MQTT Protocol](#mqtt-protocol)
- [Sub-device Details](#sub-device-details)
- [FAQ](#faq)

---

## Overview

This project implements a 3-device linked smart home demo:

| Device | Chip | Function |
|--------|------|----------|
| **Main Controller** | ESP32-S3-N16R8 | LVGL GUI display, button control, MQTT hub |
| **Sub-device 1** | ESP8266 (ESP-01S) | Relay for fan control + DHT11 temperature/humidity reporting |
| **Sub-device 2** | ESP8266 (ESP-01S) | Servo for light switching |

**Key Features:**

- Real-time temperature & humidity display (DHT11, updated every 5 s)
- Independent on/off control for two devices (physical buttons + Web page sync)
- Multi-client state synchronization (main controller UI auto-updates when Web page operates)
- MQTT Retain messages — state restored immediately after power-cycle and reconnect
- Dark UI theme, LVGL symbol icons, optimized 128×160 portrait layout
- ESP8266 sub-devices support automatic WiFi & MQTT reconnection (non-blocking)

---

## System Architecture

```
┌─────────────────────────────────────────────────────────┐
│                    MQTT Broker                          │
│               broker.emqx.io : 1883                    │
└──────────┬───────────────────────────┬──────────────────┘
           │                           │
    PUB/SUB │                           │ PUB/SUB
           │                           │
┌──────────▼──────────┐    ┌───────────▼──────────┐
│  ESP32-S3 Controller│    │  ESP8266 Sub-devices  │
│                     │    │                       │
│  ┌───────────────┐  │    │  relay_esp:           │
│  │  ST7735 TFT   │  │    │  • Relay (fan)        │
│  │  128×160 LVGL │  │    │  • DHT11 temp/humi    │
│  └───────────────┘  │    │                       │
│                     │    │  servo_esp:           │
│  Button x2          │    │  • Servo (light)      │
│  GPIO1: switch focus│    │                       │
│  GPIO2: on/off ctrl │    └───────────────────────┘
└─────────────────────┘
           │
     Web Browser
   (mqtt.html page,
    syncs with controller)
```

---

## Hardware List

| # | Item | Spec / Model | Qty |
|---|------|--------------|-----|
| 1 | ESP32-S3 Dev Board | ESP32-S3-N16R8 (16 MB Flash + 8 MB OPI PSRAM) | 1 |
| 2 | TFT LCD | 1.8" ST7735 128×160 SPI | 1 |
| 3 | ESP8266 Module | ESP-01S | 2 |
| 4 | Relay Module | 5 V single-channel relay (active low) | 1 |
| 5 | Servo | SG90 or compatible | 1 |
| 6 | DHT11 Sensor | Module with pull-up resistor | 1 |
| 7 | Push Button | 6×6 mm tactile switch | 2 |
| 8 | Jumper Wires | — | Several |

---

## Wiring

### Main Controller (ESP32-S3 ↔ ST7735)

| ST7735 Pin | ESP32-S3 GPIO | Description |
|------------|---------------|-------------|
| SDA / MOSI | GPIO **47** | SPI data |
| SCL / SCLK | GPIO **21** | SPI clock |
| CS         | GPIO **41** | Chip select |
| DC / RS    | GPIO **40** | Data/Command |
| RST        | GPIO **45** | Reset |
| BL / LED   | GPIO **42** | Backlight (HIGH = on) |
| VCC        | 3.3 V | — |
| GND        | GND | — |

### Main Controller (ESP32-S3 ↔ Buttons)

| Button | ESP32-S3 GPIO | Function |
|--------|---------------|----------|
| Button 1 | GPIO **1** | Switch focus (LIGHT ↔ FAN) |
| Button 2 | GPIO **2** | Toggle selected device on/off |

> Both buttons connect the other end to **GND**. Internal pull-ups are enabled in firmware; no external resistors needed.

### Sub-device 1 — relay_esp (Relay + DHT11)

| Signal | ESP-01S GPIO | Description |
|--------|--------------|-------------|
| Relay control | GPIO **0** | HIGH = fan on |
| DHT11 DATA    | GPIO **2** | Temperature/humidity data |

> ESP-01S exposes only GPIO0 and GPIO2. GPIO2 must be HIGH at boot; the DHT11 module board has a built-in pull-up, so there is no conflict.

### Sub-device 2 — servo_esp (Servo)

| Signal | ESP-01S GPIO | Description |
|--------|--------------|-------------|
| Servo signal | GPIO **2** | PWM angle control |

---

## Software Dependencies

### Main Controller (PlatformIO)

| Library | Version | Purpose |
|---------|---------|---------|
| [bodmer/TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) | ^2.5.43 | ST7735 display driver |
| [lvgl/lvgl](https://github.com/lvgl/lvgl) | ^8.3.11 | GUI framework |
| [knolleary/PubSubClient](https://github.com/knolleary/pubsubclient) | ^2.8 | MQTT client |
| [adafruit/DHT sensor library](https://github.com/adafruit/DHT-sensor-library) | ^1.4.6 | DHT11 (standby) |

All dependencies are declared in `platformio.ini` and installed automatically on `pio run`.

### Sub-devices (Arduino IDE)

Install via Arduino IDE Library Manager:

- `PubSubClient` by Nick O'Leary
- `DHT sensor library` by Adafruit (relay_esp only)
- `Adafruit Unified Sensor` by Adafruit (DHT dependency)

---

## Project Structure

```
LVGL_ESP32S3_ST7735/
├── platformio.ini              # PlatformIO project config (board, libs, build flags)
├── src/
│   └── main.cpp                # Main controller firmware (LVGL GUI + MQTT + buttons)
├── include/
│   └── lv_conf.h               # LVGL 8.x feature configuration
├── .pio/libdeps/esp32-s3-n16r8/TFT_eSPI/
│   └── User_Setup.h            # TFT_eSPI pin & driver config (includes USE_HSPI_PORT)
├── esp8266/
│   ├── relay_esp/
│   │   └── relay_esp.ino       # Sub-device 1: relay fan + DHT11 temp/humi reporting
│   ├── relay_html/
│   │   └── mqtt.html           # Sub-device 1 Web control page
│   ├── servo_esp/
│   │   └── servo_esp.ino       # Sub-device 2: servo light control
│   └── servo_html/
│       └── mqtt.html           # Sub-device 2 Web control page
├── lib/                        # Local private libraries (currently empty)
└── test/                       # Unit tests (currently empty)
```

> **Note:** TFT_eSPI's `User_Setup.h` lives in the PlatformIO library cache (`.pio/libdeps/`),
> not in the project `src/` or `include/` directories. `include/` is solely for LVGL's `lv_conf.h`.
> The file becomes available after the first `pio run` downloads the library.

---

## Quick Start

### 1. Clone / Download

```bash
git clone <your-repo-url>
cd LVGL_ESP32S3_ST7735
```

### 2. Configure WiFi & MQTT

Edit the top of [src/main.cpp](src/main.cpp):

```cpp
#define WIFI_SSID     "YourWiFiSSID"
#define WIFI_PASSWORD "YourWiFiPassword"
#define MQTT_SERVER   "broker.emqx.io"   // replace with your own broker if needed
#define MQTT_PORT     1883
```

Apply the same changes to the two ESP8266 sub-device files:

- [esp8266/relay_esp/relay_esp.ino](esp8266/relay_esp/relay_esp.ino)
- [esp8266/servo_esp/servo_esp.ino](esp8266/servo_esp/servo_esp.ino)

### 3. Flash Main Controller (ESP32-S3)

In VS Code + PlatformIO:

```bash
# Build
pio run

# Build & Upload
pio run --target upload

# Serial monitor (115200 baud)
pio device monitor
```

> **First-time flash tip:** If the ESP32-S3 is not detected, hold the **BOOT** button while inserting USB, then release after entering download mode.

### 4. Flash Sub-devices (ESP8266)

In Arduino IDE:

1. Board: `Generic ESP8266 Module` or `AI-Thinker ESP-01S`
2. Flash Size: `1MB (FS: none, OTA: ~502KB)`
3. Baud Rate: `115200`
4. Hold GPIO0 to GND, press RST to enter download mode
5. Upload `relay_esp.ino` and `servo_esp.ino` separately

### 5. Verify

- The LCD shows `WiFi... → MQTT... → Online` on startup
- Temperature/humidity updates immediately after MQTT connects (Retain message)
- Press **Button 1** to switch focus between light and fan (cyan border indicator)
- Press **Button 2** to toggle the selected device on/off
- Operating the Web page (`mqtt.html`) syncs the controller UI in real time

---

## GUI Layout

```
┌──────────────────────────┐
│ 🔋 Online          (gray)│  ← Status bar: WiFi/MQTT status
├──────────────────────────┤
│ 💧  26.3°C       (orange)│  ← Temperature (LV_SYMBOL_TINT)
│                          │
│ 💧  58.0%         (blue) │  ← Humidity (LV_SYMBOL_TINT)
├────────────┬─────────────┤
│ ⏻  LIGHT  │ ↻  FAN      │
│ [cyan bdr] │             │  ← Cyan border = current focus
│    ON      │   OFF       │  ← Green = ON, Red = OFF
└────────────┴─────────────┘
         128 × 160 px
```

| Color | Meaning |
|-------|---------|
| Cyan border | Current focus (Button 2 controls this device) |
| Yellow icon | Light is ON |
| Blue icon | Fan is ON |
| Gray icon | Device is OFF |
| Green text | ON state |
| Red text | OFF state |

---

## MQTT Protocol

| Topic | Direction | Publisher | Payload | Note |
|-------|-----------|-----------|---------|------|
| `syj_connect_esp01s_fan_topic` | Bidirectional | Controller / Web | `"1"` / `"0"` | Fan on/off |
| `syj_connect_esp01s_light_topic` | Bidirectional | Controller / Web | `"180"` / `"0"` | Light on (180°) / off (0°) |
| `syj_connect_esp01s_dht_topic` | Upstream | relay_esp | `"T:25.5,H:65.3"` | Temp/humi, **Retain=true** |

> **Retain mechanism:** relay_esp publishes temperature/humidity with Retain enabled. The broker stores the latest message so the controller or Web page receives the current value immediately upon subscribing, without waiting for the next publish cycle.

---

## Sub-device Details

### relay_esp — Relay Fan + DHT11

- Subscribes to `syj_connect_esp01s_fan_topic`; `"1"` opens relay, `"0"` closes it
- Reads DHT11 every **5 seconds** and publishes to `syj_connect_esp01s_dht_topic` (Retain)
- GPIO0 controls the relay; GPIO2 is the DHT11 data line
- Auto-reconnects WiFi (SDK-level + 15 s watchdog restart)
- Non-blocking MQTT reconnect (retries every 5 s, does not block DHT publishing)

### servo_esp — Servo Light

- Subscribes to `syj_connect_esp01s_light_topic`
- Angle value controls the servo: `"180"` → light-on position; `"0"` → light-off position
- Returns to neutral (90°) 1 second after each action to prevent continuous stall (non-blocking timer, does not interrupt MQTT keepalive)
- Auto-reconnects WiFi (SDK-level + 15 s watchdog restart)
- Non-blocking MQTT reconnect (retries every 5 s)

---

## FAQ

**Q: PSRAM initialization fails with StoreProhibited exception (write to illegal address 0x00000010)**

ESP32-S3 defaults to the VSPI interface; switching to HSPI fixes it. Confirm that the following line is **uncommented** in `.pio/libdeps/esp32-s3-n16r8/TFT_eSPI/User_Setup.h`:
```cpp
#define USE_HSPI_PORT
```

**Q: TFT screen colors are shifted (too red / too blue)?**

Edit `.pio/libdeps/esp32-s3-n16r8/TFT_eSPI/User_Setup.h`, change `ST7735_BLACKTAB` to `ST7735_REDTAB` or `ST7735_GREENTAB`, then re-flash.

**Q: Screen shows content but it's all white / garbled?**

SPI clock is too high. In `.pio/libdeps/esp32-s3-n16r8/TFT_eSPI/User_Setup.h`, reduce `SPI_FREQUENCY` from `27000000` to `20000000` or `15000000`.

**Q: MQTT connection fails (state code -2 / -4)?**

- Confirm WiFi is connected (serial monitor prints the IP address)
- The public broker `broker.emqx.io` is occasionally unstable; try `test.mosquitto.org` or a self-hosted Mosquitto instance

**Q: Changing the Web page doesn't update the controller UI?**

The controller subscribes to all three topics (DHT + LIGHT + FAN). Verify the status bar shows `Online`. If it shows `MQTT...` the broker connection is still being established — wait for automatic reconnect.

**Q: ESP-01S won't enter flash mode?**

GPIO0 must be held LOW during power-on. Wiring: GPIO0 → GND (via a button). Hold the button while powering the module, then release it to begin flashing.

**Q: DHT11 always reports read failure?**

- Confirm the data wire is on GPIO2 (not another non-existent pin)
- Check whether the module board already has a pull-up resistor; for bare sensors, add a 4.7 kΩ resistor between DATA and VCC

---

## License

MIT License — for learning and demonstration purposes only.
