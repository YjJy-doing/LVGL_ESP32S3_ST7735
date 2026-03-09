/*----------------------- 继电器控风扇 + DHT11 温湿度上报 -----------------------*/
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

/*------------------------ DHT11 配置 ------------------------*/
#define DHTPIN  2         // DHT11 数据引脚（GPIO2，ESP-01S 仅引出 GPIO0/GPIO2）
#define DHTTYPE DHT11

DHT dht(DHTPIN, DHTTYPE);

/*------------------------ 网络配置 ------------------------*/
const char* ssid       = "Xiaomi 13";
const char* password   = "010908777";
const char* mqttServer = "broker.emqx.io";
const int   mqttPort   = 1883;

/*------------------------ MQTT 主题 ------------------------*/
const char* TOPIC_FAN_SUB = "syj_connect_esp01s_fan_topic";   // 订阅：风扇开关命令
const char* TOPIC_DHT_PUB = "syj_connect_esp01s_dht_topic";   // 发布：温湿度数据（Retain）

/*------------------------ 引脚 ------------------------*/
const int GPIO_RELAY = 0;   // 继电器控制引脚（GPIO0）

/*------------------------ 全局变量 ------------------------*/
WiFiClient    wifiClient;
PubSubClient  mqttClient(wifiClient);

unsigned long lastDHTPublish  = 0;
unsigned long lastMqttRetry   = 0;
const unsigned long DHT_INTERVAL  = 5000;   // DHT 上报间隔 (ms)
const unsigned long MQTT_RETRY_MS = 5000;   // MQTT 重连间隔 (ms)

/* 函数前置声明 */
void connectWifi();
void connectMQTTServer();
void subscribeTopic();
void publishDHTData();
void receiveCallback(char* topic, byte* payload, unsigned int length);

/*------------------------ 初始化 ------------------------*/
void setup() {
  // 继电器引脚尽早拉低，防止 GPIO0 上拉导致上电误触发
  pinMode(GPIO_RELAY, OUTPUT);
  digitalWrite(GPIO_RELAY, LOW);

  Serial.begin(115200);
  dht.begin();

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);   // 开启 ESP8266 SDK 级别的自动重连
  connectWifi();

  mqttClient.setServer(mqttServer, mqttPort);
  mqttClient.setCallback(receiveCallback);
  mqttClient.setBufferSize(128);

  connectMQTTServer();

  // DHT11 上电稳定延时（上电后 1~2s 才能给出有效读数）
  Serial.println("[DHT11] Waiting for sensor to stabilize...");
  delay(2000);
  Serial.println("[DHT11] Ready.");
}

/*------------------------ 主循环 ------------------------*/
void loop() {
  /* WiFi 掉线时主动重连（SDK 自动重连失败的兜底）*/
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WiFi] Disconnected, reconnecting...");
    connectWifi();
    return;
  }

  /* MQTT 保活 / 非阻塞重连 */
  if (mqttClient.connected()) {
    mqttClient.loop();
  } else {
    unsigned long now = millis();
    if (now - lastMqttRetry >= MQTT_RETRY_MS) {
      lastMqttRetry = now;
      Serial.println("[MQTT] Reconnecting...");
      connectMQTTServer();
    }
  }

  /* DHT 定时上报 */
  unsigned long now = millis();
  if (now - lastDHTPublish >= DHT_INTERVAL) {
    lastDHTPublish = now;
    publishDHTData();
  }
}

/*------------------------ 发布温湿度数据 ------------------------*/
void publishDHTData() {
  float humidity    = dht.readHumidity();
  float temperature = dht.readTemperature();

  if (isnan(humidity) || isnan(temperature)) {
    Serial.println("[DHT11] Read failed, skipping publish.");
    return;
  }

  // 消息格式："T:25.5,H:65.3"，主控端按此协议解析
  char payload[32];
  snprintf(payload, sizeof(payload), "T:%.1f,H:%.1f", temperature, humidity);

  // retain=true：broker 保留最新一条，主控重连后立即获取当前值
  if (mqttClient.publish(TOPIC_DHT_PUB, payload, true)) {
    Serial.printf("[DHT11] Published: %s\n", payload);
  } else {
    Serial.println("[DHT11] Publish failed.");
  }
}

/*------------------------ MQTT 消息接收回调 ------------------------*/
void receiveCallback(char* topic, byte* payload, unsigned int length) {
  if (length == 0) return;  // 防止空 payload 越界

  Serial.printf("[MQTT RX] %s => %.*s\n", topic, (int)length, (char*)payload);

  // payload[0]=='1' → 风扇开，其他值 → 风扇关
  if ((char)payload[0] == '1') {
    digitalWrite(GPIO_RELAY, HIGH);
    Serial.println("[FAN] ON");
  } else {
    digitalWrite(GPIO_RELAY, LOW);
    Serial.println("[FAN] OFF");
  }
}

/*------------------------ 连接 MQTT 服务器 ------------------------*/
void connectMQTTServer() {
  String clientId = "syj_relay_" + WiFi.macAddress();
  if (mqttClient.connect(clientId.c_str())) {
    Serial.println("[MQTT] Connected.");
    subscribeTopic();
  } else {
    Serial.printf("[MQTT] Connect failed, state=%d\n", mqttClient.state());
    // 不再做阻塞 delay，由 loop() 里的时间戳控制重试
  }
}

/*------------------------ 订阅主题 ------------------------*/
void subscribeTopic() {
  if (mqttClient.subscribe(TOPIC_FAN_SUB)) {
    Serial.printf("[MQTT] Subscribed: %s\n", TOPIC_FAN_SUB);
  } else {
    Serial.println("[MQTT] Subscribe failed.");
  }
}

/*------------------------ 连接 WiFi（阻塞直到成功）------------------------*/
void connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.begin(ssid, password);
  Serial.print("[WiFi] Connecting");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > 15000) {
      // 超时后重启，避免永久卡死
      Serial.println("\n[WiFi] Timeout! Restarting...");
      ESP.restart();
    }
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
}