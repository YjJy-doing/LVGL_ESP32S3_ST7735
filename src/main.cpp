/**
 * =============================================================
 *  主控端 — ESP32-S3-N16R8  +  ST7735 128x160 TFT
 *  功能：
 *    - LVGL GUI 显示实时温湿度（来自继电器子设备的 DHT11）
 *    - 下半屏两图标：灯光（LV_SYMBOL_CHARGE）/ 风扇（LV_SYMBOL_LOOP）
 *    - 按键1（GPIO1）：在灯光和风扇之间切换焦点
 *    - 按键2（GPIO2）：对当前选中设备执行开/关切换
 *    - 通过 MQTT 发布控制命令到子设备
 *
 *  屏幕布局（128 x 160 竖屏）：
 *  ┌────────────────────────┐
 *  │ 状态栏   h=16          │ WiFi/MQTT 连接状态
 *  │ 温度     h=38          │ 大字体显示
 *  │ 湿度     h=38          │ 大字体显示
 *  │ 分割线   h=4           │
 *  ├───────────┬────────────┤
 *  │ LIGHT     │ FAN        │ 各 64x64
 *  │ ⚡图标    │ ↺图标      │
 *  │ ON/OFF   │ ON/OFF    │
 *  └───────────┴────────────┘
 * =============================================================
 */

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <TFT_eSPI.h>
#include <lvgl.h>

/* ============================================================
   用户配置区（按实际环境修改）
   ============================================================ */
#define WIFI_SSID     "Xiaomi 13"
#define WIFI_PASSWORD "010908777"
#define MQTT_SERVER   "broker.emqx.io"
#define MQTT_PORT     1883

/* MQTT 主题 */
#define TOPIC_FAN_CTRL   "syj_connect_esp01s_fan_topic"    // → 继电器（风扇）
#define TOPIC_LIGHT_CTRL "syj_connect_esp01s_light_topic"  // → 舵机（灯光）
#define TOPIC_DHT_DATA   "syj_connect_esp01s_dht_topic"    // ← 继电器（温湿度上报）

/* 物理按键引脚（内部上拉，低电平触发）*/
#define BTN_SWITCH  1   // 切换焦点：灯光 ↔ 风扇
#define BTN_CONTROL 2   // 控制：开 / 关

/* 按键消抖时间 (ms) */
#define DEBOUNCE_MS 200

/* ============================================================
   全局对象
   ============================================================ */

/* --- TFT & LVGL --- */
TFT_eSPI tft = TFT_eSPI();

static lv_disp_draw_buf_t draw_buf;
static lv_color_t         lvgl_buf1[128 * 20];  // ~5 KB 单缓冲
static lv_disp_drv_t      disp_drv;

/* --- MQTT / WiFi --- */
WiFiClient     wifiClient;
PubSubClient   mqttClient(wifiClient);

/* --- 状态变量 --- */
float    g_temperature   = 0.0f;
float    g_humidity      = 0.0f;
bool     g_lightState    = false;  // false=关，true=开
bool     g_fanState      = false;
int      g_selected      = 0;      // 0=灯光焦点，1=风扇焦点
bool     g_mqttConnected = false;
bool     g_wifiConnected = false;

/* --- 按键去抖时间戳 --- */
unsigned long g_lastSwitchPress  = 0;
unsigned long g_lastControlPress = 0;

/* --- DHT 显示控制 --- */
static uint8_t       g_dhtCount    = 0;  // 接收计数，首条跳过
static unsigned long g_lastDhtTime = 0;  // 最近一次有效数据时间戳 (ms)

/* ============================================================
   LVGL UI 对象句柄
   ============================================================ */
static lv_obj_t *lbl_status;       // 顶部状态栏

static lv_obj_t *lbl_temp;         // 温度
static lv_obj_t *lbl_humi;         // 湿度

/* 灯光面板 */
static lv_obj_t *panel_light;
static lv_obj_t *lbl_light_icon;
static lv_obj_t *lbl_light_name;
static lv_obj_t *lbl_light_state;

/* 风扇面板 */
static lv_obj_t *panel_fan;
static lv_obj_t *lbl_fan_icon;
static lv_obj_t *lbl_fan_name;
static lv_obj_t *lbl_fan_state;

/* ============================================================
   LVGL 显示驱动回调
   ============================================================ */

/**
 * 将 LVGL 渲染缓冲推送到 TFT
 * lv_conf.h: LV_COLOR_16_SWAP=1 已做字节序处理，
 * TFT_eSPI pushColors 第三参 false（不再 swap）
 */
static void my_disp_flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p) {
    uint32_t w = area->x2 - area->x1 + 1;
    uint32_t h = area->y2 - area->y1 + 1;
    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t *)&color_p->full, w * h, false);
    tft.endWrite();
    lv_disp_flush_ready(drv);
}

/* ============================================================
   UI 更新辅助函数
   ============================================================ */

/** 更新面板焦点边框颜色 */
static void update_panel_select_style() {
    lv_obj_set_style_border_color(panel_light,
        (g_selected == 0) ? lv_color_hex(0x00FFCC) : lv_color_hex(0x333333), 0);
    lv_obj_set_style_border_color(panel_fan,
        (g_selected == 1) ? lv_color_hex(0x00FFCC) : lv_color_hex(0x333333), 0);
}

/** 更新设备图标和 ON/OFF 标签 */
static void update_device_state_ui() {
    /* 灯光 */
    lv_label_set_text(lbl_light_state, g_lightState ? "ON" : "OFF");
    lv_obj_set_style_text_color(lbl_light_icon,
        g_lightState ? lv_color_hex(0xFFDD00) : lv_color_hex(0x444444), 0);
    lv_obj_set_style_text_color(lbl_light_state,
        g_lightState ? lv_color_hex(0x00FF88) : lv_color_hex(0xFF4444), 0);

    /* 风扇 */
    lv_label_set_text(lbl_fan_state, g_fanState ? "ON" : "OFF");
    lv_obj_set_style_text_color(lbl_fan_icon,
        g_fanState ? lv_color_hex(0x44BBFF) : lv_color_hex(0x444444), 0);
    lv_obj_set_style_text_color(lbl_fan_state,
        g_fanState ? lv_color_hex(0x00FF88) : lv_color_hex(0xFF4444), 0);
}

/** 更新状态栏文字 */
static void update_status_label() {
    if (!g_wifiConnected) {
        lv_label_set_text(lbl_status, LV_SYMBOL_WIFI " WiFi...");
    } else if (!g_mqttConnected) {
        lv_label_set_text(lbl_status, LV_SYMBOL_WIFI " MQTT...");
    } else {
        lv_label_set_text(lbl_status, LV_SYMBOL_WIFI " Online");
    }
}

/** 更新温湿度标签（MQTT 回调后调用）*/
static void update_sensor_labels() {
    char buf[36];
    // LV_SYMBOL_TINT = 水滴图标，橙色用于温度，蓝色用于湿度
    // °C 的 UTF-8 编码：\xC2\xB0
    snprintf(buf, sizeof(buf), LV_SYMBOL_TINT "  %.1f\xC2\xB0""C", g_temperature);
    lv_label_set_text(lbl_temp, buf);
    snprintf(buf, sizeof(buf), LV_SYMBOL_TINT "  %.1f%%", g_humidity);
    lv_label_set_text(lbl_humi, buf);
}

/* ============================================================
   GUI 创建
   ============================================================ */
static void gui_create() {
    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x080808), 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    /* ---- 状态栏（y=0, h=14）---- */
    lbl_status = lv_label_create(scr);
    lv_obj_set_pos(lbl_status, 2, 1);
    lv_obj_set_width(lbl_status, 124);
    lv_label_set_long_mode(lbl_status, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_font(lbl_status, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_status, lv_color_hex(0x777777), 0);
    lv_label_set_text(lbl_status, LV_SYMBOL_WIFI " Init...");

    /* 状态栏分割线 */
    lv_obj_t *line_top = lv_obj_create(scr);
    lv_obj_set_size(line_top, 128, 1);
    lv_obj_set_pos(line_top, 0, 14);
    lv_obj_set_style_bg_color(line_top, lv_color_hex(0x222222), 0);
    lv_obj_set_style_border_width(line_top, 0, 0);
    lv_obj_clear_flag(line_top, LV_OBJ_FLAG_SCROLLABLE);

    /* ---- 温度标签（y=16）---- */
    lbl_temp = lv_label_create(scr);
    lv_obj_set_pos(lbl_temp, 4, 18);
    lv_obj_set_style_text_font(lbl_temp, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl_temp, lv_color_hex(0xFF6600), 0);
    lv_label_set_text(lbl_temp, LV_SYMBOL_TINT "  --.-\xC2\xB0""C");

    /* ---- 湿度标签（y=54）---- */
    lbl_humi = lv_label_create(scr);
    lv_obj_set_pos(lbl_humi, 4, 54);
    lv_obj_set_style_text_font(lbl_humi, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl_humi, lv_color_hex(0x22AAFF), 0);
    lv_label_set_text(lbl_humi, LV_SYMBOL_TINT "  --.-%");

    /* ---- 上下半屏分割线（y=92）---- */
    lv_obj_t *divider = lv_obj_create(scr);
    lv_obj_set_size(divider, 128, 3);
    lv_obj_set_pos(divider, 0, 93);
    lv_obj_set_style_bg_color(divider, lv_color_hex(0x1A3A3A), 0);
    lv_obj_set_style_border_width(divider, 0, 0);
    lv_obj_clear_flag(divider, LV_OBJ_FLAG_SCROLLABLE);

    /* ================================================
       灯光面板（左，x=1 y=97 w=62 h=62）
       ================================================ */
    panel_light = lv_obj_create(scr);
    lv_obj_set_size(panel_light, 62, 62);
    lv_obj_set_pos(panel_light, 1, 97);
    lv_obj_set_style_bg_color(panel_light, lv_color_hex(0x111111), 0);
    lv_obj_set_style_border_width(panel_light, 2, 0);
    lv_obj_set_style_border_color(panel_light, lv_color_hex(0x00FFCC), 0); // 默认选中
    lv_obj_set_style_radius(panel_light, 6, 0);
    lv_obj_set_style_pad_all(panel_light, 0, 0);
    lv_obj_clear_flag(panel_light, LV_OBJ_FLAG_SCROLLABLE);

    lbl_light_icon = lv_label_create(panel_light);
    lv_obj_set_style_text_font(lbl_light_icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl_light_icon, lv_color_hex(0x444444), 0);
    lv_label_set_text(lbl_light_icon, LV_SYMBOL_POWER);  // 电源键图标 = 灯的开/关
    lv_obj_align(lbl_light_icon, LV_ALIGN_TOP_MID, 0, 4);

    lbl_light_name = lv_label_create(panel_light);
    lv_obj_set_style_text_font(lbl_light_name, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_light_name, lv_color_hex(0xAAAAAA), 0);
    lv_label_set_text(lbl_light_name, "LIGHT");
    lv_obj_align(lbl_light_name, LV_ALIGN_CENTER, 0, 5);

    lbl_light_state = lv_label_create(panel_light);
    lv_obj_set_style_text_font(lbl_light_state, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_light_state, lv_color_hex(0xFF3333), 0);
    lv_label_set_text(lbl_light_state, "OFF");
    lv_obj_align(lbl_light_state, LV_ALIGN_BOTTOM_MID, 0, -3);

    /* ================================================
       风扇面板（右，x=65 y=97 w=62 h=62）
       ================================================ */
    panel_fan = lv_obj_create(scr);
    lv_obj_set_size(panel_fan, 62, 62);
    lv_obj_set_pos(panel_fan, 65, 97);
    lv_obj_set_style_bg_color(panel_fan, lv_color_hex(0x111111), 0);
    lv_obj_set_style_border_width(panel_fan, 2, 0);
    lv_obj_set_style_border_color(panel_fan, lv_color_hex(0x333333), 0); // 未选中
    lv_obj_set_style_radius(panel_fan, 6, 0);
    lv_obj_set_style_pad_all(panel_fan, 0, 0);
    lv_obj_clear_flag(panel_fan, LV_OBJ_FLAG_SCROLLABLE);

    lbl_fan_icon = lv_label_create(panel_fan);
    lv_obj_set_style_text_font(lbl_fan_icon, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(lbl_fan_icon, lv_color_hex(0x444444), 0);
    lv_label_set_text(lbl_fan_icon, LV_SYMBOL_REFRESH);  // 循环箭头图标 = 风扇旋转
    lv_obj_align(lbl_fan_icon, LV_ALIGN_TOP_MID, 0, 4);

    lbl_fan_name = lv_label_create(panel_fan);
    lv_obj_set_style_text_font(lbl_fan_name, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl_fan_name, lv_color_hex(0xAAAAAA), 0);
    lv_label_set_text(lbl_fan_name, "FAN");
    lv_obj_align(lbl_fan_name, LV_ALIGN_CENTER, 0, 5);

    lbl_fan_state = lv_label_create(panel_fan);
    lv_obj_set_style_text_font(lbl_fan_state, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(lbl_fan_state, lv_color_hex(0xFF3333), 0);
    lv_label_set_text(lbl_fan_state, "OFF");
    lv_obj_align(lbl_fan_state, LV_ALIGN_BOTTOM_MID, 0, -3);

    /* 两面板中间垂直分割线 */
    lv_obj_t *vdiv = lv_obj_create(scr);
    lv_obj_set_size(vdiv, 1, 64);
    lv_obj_set_pos(vdiv, 63, 96);
    lv_obj_set_style_bg_color(vdiv, lv_color_hex(0x222222), 0);
    lv_obj_set_style_border_width(vdiv, 0, 0);
    lv_obj_clear_flag(vdiv, LV_OBJ_FLAG_SCROLLABLE);
}

/* ============================================================
   MQTT
   ============================================================ */

/** 消息接收回调 */
void mqttCallback(char *topic, byte *payload, unsigned int length) {
    String topicStr = String(topic);
    String msg;
    for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
    Serial.printf("[MQTT RX] %s  =>  %s\n", topic, msg.c_str());

    if (topicStr == TOPIC_DHT_DATA) {
        // 解析温湿度格式：T:25.5,H:65.3
        int tPos = msg.indexOf("T:");
        int hPos = msg.indexOf(",H:");
        if (tPos >= 0 && hPos > tPos) {
            g_temperature = msg.substring(tPos + 2, hPos).toFloat();
            g_humidity    = msg.substring(hPos + 3).toFloat();
            g_dhtCount++;
            g_lastDhtTime = millis();
            if (g_dhtCount >= 2) {
                update_sensor_labels();
            }
            Serial.printf("[DHT] #%u Temp=%.1f  Humi=%.1f %s\n",
                g_dhtCount, g_temperature, g_humidity,
                (g_dhtCount < 2) ? "(skip)" : "");
        }
    } else if (topicStr == TOPIC_LIGHT_CTRL) {
        // 同步灯光状态（其他客户端如 HTML 页面发布的命令）
        // servo: 180=开，0=关
        int angle = msg.toInt();
        bool newState = (angle >= 90);  // 90以上视为开
        if (newState != g_lightState) {
            g_lightState = newState;
            update_device_state_ui();
            Serial.printf("[SYNC] Light -> %s (angle=%d)\n", g_lightState ? "ON" : "OFF", angle);
        }
    } else if (topicStr == TOPIC_FAN_CTRL) {
        // 同步风扇状态（其他客户端发布的命令）
        // relay: 1=开，0=关
        bool newState = (msg == "1");
        if (newState != g_fanState) {
            g_fanState = newState;
            update_device_state_ui();
            Serial.printf("[SYNC] Fan -> %s\n", g_fanState ? "ON" : "OFF");
        }
    }
}

/** 连接 MQTT 服务器并订阅 */
void connectMQTT() {
    String clientId = "ESP32S3_Ctrl_" + WiFi.macAddress();
    if (mqttClient.connect(clientId.c_str())) {
        Serial.println("[MQTT] Connected.");
        g_mqttConnected = true;
        // 订阅温湿度数据
        mqttClient.subscribe(TOPIC_DHT_DATA);
        // 订阅控制主题，实现状态实时同步（其他客户端操作后主控 UI 跟着更新）
        mqttClient.subscribe(TOPIC_LIGHT_CTRL);
        mqttClient.subscribe(TOPIC_FAN_CTRL);
        Serial.println("[MQTT] Subscribed: DHT + LIGHT + FAN topics");
    } else {
        g_mqttConnected = false;
        Serial.printf("[MQTT] Failed, rc=%d\n", mqttClient.state());
    }
    update_status_label();
}

/** 发布风扇命令 */
void publishFan(bool on) {
    const char* val = on ? "1" : "0";
    if (mqttClient.publish(TOPIC_FAN_CTRL, val)) {
        Serial.printf("[MQTT TX] Fan -> %s\n", val);
    } else {
        Serial.println("[MQTT TX] Fan publish FAILED (disconnected?)");
    }
}

/** 发布灯光命令（舵机：180=开，0=关，与 HTML 控制页面协议一致）*/
void publishLight(bool on) {
    const char* val = on ? "180" : "0";
    if (mqttClient.publish(TOPIC_LIGHT_CTRL, val)) {
        Serial.printf("[MQTT TX] Light -> %s\n", val);
    } else {
        Serial.println("[MQTT TX] Light publish FAILED (disconnected?)");
    }
}

/* ============================================================
   按键处理（轮询 + 去抖）
   ============================================================ */
void handleButtons() {
    unsigned long now = millis();

    /* BTN_SWITCH：焦点切换 */
    if (digitalRead(BTN_SWITCH) == LOW && (now - g_lastSwitchPress > DEBOUNCE_MS)) {
        g_lastSwitchPress = now;
        g_selected ^= 1;
        update_panel_select_style();
        Serial.printf("[BTN] Select -> %s\n", g_selected == 0 ? "LIGHT" : "FAN");
    }

    /* BTN_CONTROL：开/关切换 */
    if (digitalRead(BTN_CONTROL) == LOW && (now - g_lastControlPress > DEBOUNCE_MS)) {
        g_lastControlPress = now;
        if (g_selected == 0) {
            g_lightState = !g_lightState;
            publishLight(g_lightState);
            Serial.printf("[BTN] Light -> %s\n", g_lightState ? "ON" : "OFF");
        } else {
            g_fanState = !g_fanState;
            publishFan(g_fanState);
            Serial.printf("[BTN] Fan -> %s\n", g_fanState ? "ON" : "OFF");
        }
        update_device_state_ui();
    }
}

/* ============================================================
   Setup & Loop
   ============================================================ */

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println("\n===== ESP32-S3 主控端启动 =====");

    /* 背光 */
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);

    /* 按键引脚 */
    pinMode(BTN_SWITCH,  INPUT_PULLUP);
    pinMode(BTN_CONTROL, INPUT_PULLUP);

    /* TFT 初始化 */
    tft.begin();
    tft.setRotation(0);
    tft.fillScreen(TFT_BLACK);
    Serial.println("[TFT] OK");

    /* LVGL 初始化 */
    lv_init();
    /* LVGL Tick — lv_conf.h 中 LV_TICK_CUSTOM=1，LVGL 直接通过
       LV_TICK_CUSTOM_SYS_TIME_EXPR (millis()) 获取时间，
       无需额外硬件定时器调用 lv_tick_inc()。 */

    lv_disp_draw_buf_init(&draw_buf, lvgl_buf1, NULL, 128 * 20);
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res  = 128;
    disp_drv.ver_res  = 160;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);
    Serial.println("[LVGL] OK");

    /* 创建 GUI */
    gui_create();
    update_device_state_ui();
    update_status_label();

    /* WiFi */
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    Serial.printf("[WiFi] Connecting to %s ...\n", WIFI_SSID);

    /* MQTT */
    mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
    mqttClient.setCallback(mqttCallback);
    mqttClient.setBufferSize(256);

    Serial.println("[Setup] Done.");
}

void loop() {
    /* LVGL 任务处理（render + 动画）*/
    lv_task_handler();

    /* DHT 超时检测（6 s 无新数据 → 恢复占位符，重置计数）*/
    if (g_lastDhtTime > 0 && (millis() - g_lastDhtTime) > 6000UL) {
        g_lastDhtTime = 0;
        g_dhtCount    = 0;
        lv_label_set_text(lbl_temp, LV_SYMBOL_TINT "  --.-\xC2\xB0""C");
        lv_label_set_text(lbl_humi, LV_SYMBOL_TINT "  --.-%");
        Serial.println("[DHT] Timeout — display reset");
    }

    /* WiFi 状态变化检测 */
    bool wifiNow = (WiFi.status() == WL_CONNECTED);
    if (wifiNow != g_wifiConnected) {
        g_wifiConnected = wifiNow;
        if (g_wifiConnected) {
            Serial.printf("[WiFi] Connected! IP=%s\n", WiFi.localIP().toString().c_str());
        } else {
            Serial.println("[WiFi] Lost.");
            g_mqttConnected = false;
        }
        update_status_label();
    }

    /* MQTT 保活 / 重连（每 5s 尝试一次）*/
    if (g_wifiConnected) {
        if (mqttClient.connected()) {
            mqttClient.loop();
            if (!g_mqttConnected) {
                g_mqttConnected = true;
                update_status_label();
            }
        } else {
            g_mqttConnected = false;
            static unsigned long lastRetry = 0;
            if (millis() - lastRetry > 5000) {
                lastRetry = millis();
                Serial.println("[MQTT] Reconnecting...");
                connectMQTT();
            }
        }
    }

    /* 按键处理 */
    handleButtons();

    delay(5);  // 短暂 yield，防止 WDT
}