# ESP32-S3 智能家居主控端

基于 **ESP32-S3-N16R8 + ST7735 TFT + LVGL** 的 MQTT 智能家居控制面板，配合两个 ESP8266 子设备（继电器风扇 + 舵机灯光）实现多端联动控制。

---

## 目录

- [项目概述](#项目概述)
- [成品演示](#成品演示)
- [系统架构](#系统架构)
- [硬件清单](#硬件清单)
- [接线图](#接线图)
- [软件依赖](#软件依赖)
- [项目结构](#项目结构)
- [快速开始](#快速开始)
- [GUI 界面说明](#gui-界面说明)
- [MQTT 通信协议](#mqtt-通信协议)
- [子设备说明](#子设备说明)
- [常见问题](#常见问题)

---

## 项目概述

本项目实现了一个三设备联动的智能家居演示系统：

| 设备 | 芯片 | 功能 |
|------|------|------|
| **主控端** | ESP32-S3-N16R8 | LVGL GUI 显示、按键控制、MQTT 中枢 |
| **子设备 1** | ESP8266（ESP-01S）| 继电器控制风扇 + DHT11 温湿度上报 |
| **子设备 2** | ESP8266（ESP-01S）| 舵机控制灯光开关 |

## 成品演示

<img src="docs/成品演示.gif" alt="成品演示" width="100%">

**核心特性：**

- 实时温湿度显示（DHT11，每 5 秒更新）
- 双设备独立开关控制（物理按键 + 支持 Web 端同步）
- 多客户端状态实时同步（主控 UI 跟随 Web 页面操作自动更新）
- MQTT Retain 消息，掉电重连后立即恢复最新状态
- 深色 UI 主题，LVGL 符号图标，128×160 竖屏优化布局

---

## 系统架构

```
┌─────────────────────────────────────────────────────────┐
│                    MQTT Broker                          │
│               broker.emqx.io : 1883                    │
└──────────┬───────────────────────────┬──────────────────┘
           │                           │
    PUB/SUB │                           │ PUB/SUB
           │                           │
┌──────────▼──────────┐    ┌───────────▼──────────┐
│   ESP32-S3 主控端   │    │  ESP8266 子设备 x2   │
│                     │    │                      │
│  ┌───────────────┐  │    │  relay_esp：         │
│  │  ST7735 TFT   │  │    │  • 继电器（风扇）     │
│  │  128×160 LVGL │  │    │  • DHT11 温湿度      │
│  └───────────────┘  │    │                      │
│                     │    │  servo_esp：         │
│  物理按键 x2         │    │  • 舵机（灯光开关）  │
│  GPIO1：切换焦点     │    │                      │
│  GPIO2：开/关控制   │    └──────────────────────┘
└─────────────────────┘
           │
     Web 浏览器
   （mqtt.html 页面，
    可与主控同步状态）
```

---

## 硬件清单

| 序号 | 名称 | 规格 / 型号 | 数量 |
|------|------|-------------|------|
| 1 | ESP32-S3 开发板 | ESP32-S3-N16R8（16MB Flash + 8MB OPI PSRAM）| 1 |
| 2 | TFT 液晶屏 | 1.8" ST7735 128×160 SPI | 1 |
| 3 | ESP8266 模块 | ESP-01S | 2 |
| 4 | 继电器模块 | 5V 单路继电器（低电平触发）| 1 |
| 5 | 舵机 | SG90 或兼容 | 1 |
| 6 | DHT11 温湿度传感器 | 模块板（含上拉电阻）| 1 |
| 7 | 按键 | 6×6mm 轻触按键 | 2 |
| 8 | 杜邦线 | — | 若干 |

---

## 接线图

### 主控端（ESP32-S3 ↔ ST7735）

| ST7735 引脚 | ESP32-S3 GPIO | 说明 |
|-------------|---------------|------|
| SDA / MOSI  | GPIO **47** | SPI 数据 |
| SCL / SCLK  | GPIO **21** | SPI 时钟 |
| CS          | GPIO **41** | 片选 |
| DC / RS     | GPIO **40** | 数据/命令 |
| RST         | GPIO **45** | 复位 |
| BL / LED    | GPIO **42** | 背光（HIGH=亮）|
| VCC         | 3.3V | — |
| GND         | GND | — |

### 主控端（ESP32-S3 ↔ 按键）

| 按键 | ESP32-S3 GPIO | 功能 |
|------|---------------|------|
| 按键 1 | GPIO **1** | 切换焦点（灯光 ↔ 风扇）|
| 按键 2 | GPIO **2** | 开/关当前选中设备 |

> 两个按键另一端均接 **GND**，代码已启用内部上拉，无需外接电阻。

### 子设备 1 — relay_esp（继电器 + DHT11）

| 信号 | ESP-01S GPIO | 说明 |
|------|--------------|------|
| 继电器控制 | GPIO **0** | HIGH=风扇开 |
| DHT11 DATA | GPIO **2** | 温湿度数据线 |

> ESP-01S 仅引出 GPIO0 和 GPIO2，GPIO2 启动时需保持高电平，DHT11 模块板自带上拉，不冲突。

### 子设备 2 — servo_esp（舵机）

| 信号 | ESP-01S GPIO | 说明 |
|------|--------------|------|
| 舵机信号线 | GPIO **2** | PWM 控制角度 |

---

## 软件依赖

### 主控端（PlatformIO）

| 库 | 版本 | 用途 |
|----|------|------|
| [bodmer/TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) | ^2.5.43 | ST7735 显示驱动 |
| [lvgl/lvgl](https://github.com/lvgl/lvgl) | ^8.3.11 | GUI 框架 |
| [knolleary/PubSubClient](https://github.com/knolleary/pubsubclient) | ^2.8 | MQTT 客户端 |
| [adafruit/DHT sensor library](https://github.com/adafruit/DHT-sensor-library) | ^1.4.6 | DHT11（备用）|

所有依赖在 `platformio.ini` 中声明，执行 `pio run` 自动安装。

### 子设备（Arduino IDE）

在 Arduino IDE 的库管理器中搜索安装：

- `PubSubClient` by Nick O'Leary
- `DHT sensor library` by Adafruit（仅 relay_esp 需要）
- `Adafruit Unified Sensor` by Adafruit（DHT 依赖）

---

## 项目结构

```
LVGL_ESP32S3_ST7735/
├── platformio.ini              # PlatformIO 项目配置（板型、库、编译标志）
├── src/
│   └── main.cpp                # 主控端主程序（LVGL GUI + MQTT + 按键）
├── include/
│   └── lv_conf.h               # LVGL 8.x 功能裁剪配置
├── .pio/libdeps/esp32-s3-n16r8/TFT_eSPI/
│   └── User_Setup.h            # TFT_eSPI 引脚与驱动配置（含 USE_HSPI_PORT）
├── esp8266/
│   ├── relay_esp/
│   │   └── relay_esp.ino       # 子设备1：继电器风扇 + DHT11 温湿度上报
│   ├── relay_html/
│   │   └── mqtt.html           # 子设备1 Web 控制页面
│   ├── servo_esp/
│   │   └── servo_esp.ino       # 子设备2：舵机控制灯光
│   └── servo_html/
│       └── mqtt.html           # 子设备2 Web 控制页面
├── lib/                        # 本地私有库（暂空）
└── test/                       # 单元测试（暂空）
```

> **注意**：TFT_eSPI 的 `User_Setup.h` 存放在 PlatformIO 的库缓存目录（`.pio/libdeps/`）下，
> 而不是项目 `src/` 或 `include/` 中。`include/` 目录仅用于 LVGL 的 `lv_conf.h`。
> 运行 `pio run` 首次下载库后该文件方可访问。

---

## 快速开始

### 1. 克隆 / 下载项目

```bash
git clone <your-repo-url>
cd LVGL_ESP32S3_ST7735
```

### 2. 修改 WiFi 与 MQTT 配置

编辑 [src/main.cpp](src/main.cpp) 顶部：

```cpp
#define WIFI_SSID     "你的WiFi名称"
#define WIFI_PASSWORD "你的WiFi密码"
#define MQTT_SERVER   "broker.emqx.io"   // 可替换为自建 broker
#define MQTT_PORT     1883
```

同样修改两个 ESP8266 子设备文件中的对应字段：

- [esp8266/relay_esp/relay_esp.ino](esp8266/relay_esp/relay_esp.ino)
- [esp8266/servo_esp/servo_esp.ino](esp8266/servo_esp/servo_esp.ino)

### 3. 烧录主控端（ESP32-S3）

在 VS Code + PlatformIO 中：

```bash
# 编译
pio run

# 编译并上传
pio run --target upload

# 串口监视器（115200 波特率）
pio device monitor
```

> **首次烧录提示**：若 ESP32-S3 未被识别，按住 **BOOT** 键再插入 USB，进入下载模式后松开。

### 4. 烧录子设备（ESP8266）

在 Arduino IDE 中：

1. 板型选择：`Generic ESP8266 Module` 或 `AI-Thinker ESP-01S`
2. Flash Size：`1MB (FS: none, OTA: ~502KB)`
3. 波特率：`115200`
4. 按住 ESP-01S 的 GPIO0（BOOT）接 GND，按下 RST 进入下载模式
5. 分别烧录 `relay_esp.ino` 和 `servo_esp.ino`

### 5. 验证运行

- 主控端 LCD 屏启动后显示 `WiFi... → MQTT... → Online`
- 温湿度区域在 MQTT 连接后立即从 `--.-` 更新为实际数值（Retain 消息）
- 按 **按键1** 在灯光/风扇之间切换焦点（青色边框指示）
- 按 **按键2** 切换当前设备的开/关状态
- 用 Web 页面（`mqtt.html`）操作时，主控 UI 同步更新状态

---

## GUI 界面说明

```
┌──────────────────────────┐
│ 🔋 Online          (灰)  │  ← 状态栏：WiFi/MQTT 状态
├──────────────────────────┤
│ 💧  26.3°C        (橙)   │  ← 温度（LV_SYMBOL_TINT）
│                          │
│ 💧  58.0%         (蓝)   │  ← 湿度（LV_SYMBOL_TINT）
├────────────┬─────────────┤
│  ⏻ LIGHT  │ ↻  FAN      │
│  [青色边框]│             │  ← 青色边框 = 当前焦点
│    ON      │   OFF       │  ← 绿=ON，红=OFF
└────────────┴─────────────┘
         128 × 160 px
```

| 颜色 | 含义 |
|------|------|
| 青色边框 | 当前焦点（按键2 控制此设备）|
| 图标黄色 | 灯光已开 |
| 图标蓝色 | 风扇已开 |
| 图标灰色 | 设备已关 |
| 文字绿色 | ON 状态 |
| 文字红色 | OFF 状态 |

---

## MQTT 通信协议

| 主题 | 方向 | 发布者 | Payload | 说明 |
|------|------|--------|---------|------|
| `syj_connect_esp01s_fan_topic` | 双向 | 主控 / Web | `"1"` / `"0"` | 风扇开/关 |
| `syj_connect_esp01s_light_topic` | 双向 | 主控 / Web | `"180"` / `"0"` | 灯光开(180°)/关(0°) |
| `syj_connect_esp01s_dht_topic` | 上行 | relay_esp | `"T:25.5,H:65.3"` | 温湿度，**Retain=true** |

> **Retain 机制**：relay_esp 发布温湿度时启用 Retain，broker 保存最近一条消息。主控或 Web 端订阅后立即获取最新数值，无需等待下次推送。

---

## 子设备说明

### relay_esp — 继电器风扇 + DHT11

- 订阅 `syj_connect_esp01s_fan_topic`，收到 `"1"` 开继电器，`"0"` 关
- 每 **5 秒** 读取 DHT11，发布温湿度至 `syj_connect_esp01s_dht_topic`（Retain）
- GPIO0 控制继电器，GPIO2 接 DHT11 数据线
- WiFi 断线时自动重连（SDK 级别 + 15s 超时重启兜底）
- MQTT 断线后非阻塞定时重连（每 5s 一次），不影响 DHT 正常上报

### servo_esp — 舵机灯光

- 订阅 `syj_connect_esp01s_light_topic`
- 收到角度值控制舵机：`"180"` → 开灯位；`"0"` → 关灯位
- 动作后 1 秒自动回到初始位（90°），避免持续堵转（非阻塞定时，不干扰 MQTT 心跳）
- WiFi 断线时自动重连（SDK 级别 + 15s 超时重启兜底）
- MQTT 断线后非阻塞定时重连（每 5s 一次）

---

## 常见问题

**Q：PSRAM 初始化失败，触发了 StoreProhibited 异常（向非法地址 0x00000010 写入）**

ESP32-S3 默认使用 VSPI 接口，需改用 HSPI。在 `.pio/libdeps/esp32-s3-n16r8/TFT_eSPI/User_Setup.h` 中确认已定义：
```cpp
#define USE_HSPI_PORT
```

**Q：TFT 屏幕颜色偏红/偏蓝？**

修改 `.pio/libdeps/esp32-s3-n16r8/TFT_eSPI/User_Setup.h`，将 `ST7735_BLACKTAB` 改为 `ST7735_REDTAB` 或 `ST7735_GREENTAB` 后重新烧录。

**Q：屏幕有显示但内容全白/全花屏？**

SPI 速度过高，修改 `.pio/libdeps/esp32-s3-n16r8/TFT_eSPI/User_Setup.h` 中的 `SPI_FREQUENCY`，从 `27000000` 降至 `20000000` 或 `15000000`。

**Q：MQTT 连接失败（状态码 -2 / -4）？**

- 确认 WiFi 已连接（串口会打印 IP 地址）
- 公共 broker `broker.emqx.io` 有时不稳定，可换用 `test.mosquitto.org` 或自建 Mosquitto

**Q：Web 页面操作后主控 UI 没更新？**

主控订阅了三个主题（DHT + LIGHT + FAN），确认 MQTT 状态栏显示 `Online`。若处于 `MQTT...` 状态说明 broker 连接中，等待重连即可。

**Q：ESP-01S 无法进入烧录模式？**

GPIO0 需要在上电时保持低电平。接线：GPIO0 → GND（通过按键），按住按键同时给模块上电，再松开按键开始烧录。

**Q：DHT11 读取失败（read failed）？**

- 确认数据线接在 GPIO2（而非 GPIO5 等不存在的引脚）
- 检查模块板是否已有上拉电阻；若使用裸传感器，需在 DATA 和 VCC 之间外接 4.7kΩ 电阻

---

## License

MIT License — 仅供学习与演示使用。
