/*----------------------- 舵机控灯光 -----------------------*/
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <Servo.h>

/*------------------------ 网络配置 ------------------------*/
const char* ssid       = "Xiaomi 13";
const char* password   = "010908777";
const char* mqttServer = "broker.emqx.io";
const int   mqttPort   = 1883;

/*------------------------ MQTT 主题 ------------------------*/
const char* TOPIC_LIGHT_SUB = "syj_connect_esp01s_light_topic";  // 订阅：灯光控制命令

/*------------------------ 舵机配置 ------------------------*/
const int SERVO_PIN     = 2;   // 舵机信号引脚（GPIO2）
const int INITIAL_ANGLE = 90;  // 初始/归位角度（90°）
const unsigned long RETURN_DELAY_MS = 1000;  // 动作后回初始角度的等待时间 (ms)

/*------------------------ 全局变量 ------------------------*/
WiFiClient    wifiClient;
PubSubClient  mqttClient(wifiClient);
Servo         myservo;

unsigned long actionTime          = 0;
bool          shouldReturnToInit  = false;
unsigned long lastMqttRetry       = 0;
const unsigned long MQTT_RETRY_MS = 5000;

/* 函数前置声明 */
void connectWifi();
void connectMQTTServer();
void subscribeTopic();
void receiveCallback(char* topic, byte* payload, unsigned int length);

/*------------------------ 初始化 ------------------------*/
void setup() {
  Serial.begin(115200);

  myservo.attach(SERVO_PIN);
  myservo.write(INITIAL_ANGLE);  // 上电归位到 90°

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);   // 开启 SDK 级别自动重连
  connectWifi();

  mqttClient.setServer(mqttServer, mqttPort);
  mqttClient.setCallback(receiveCallback);
  mqttClient.setBufferSize(64);

  connectMQTTServer();
}

/*------------------------ 主循环 ------------------------*/
void loop() {
  /* WiFi 掉线兜底重连 */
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

  /* 非阻塞定时回初始角度（避免舵机持续堵转）*/
  if (shouldReturnToInit && (millis() - actionTime >= RETURN_DELAY_MS)) {
    myservo.write(INITIAL_ANGLE);
    shouldReturnToInit = false;
    Serial.println("[Servo] Returned to initial angle (90°)");
  }
}

/*------------------------ MQTT 消息接收回调 ------------------------*/
void receiveCallback(char* topic, byte* payload, unsigned int length) {
  if (length == 0) return;

  // 将 payload 转为字符串并解析角度值
  char buf[8] = {0};
  int  copyLen = (length < sizeof(buf) - 1) ? length : sizeof(buf) - 1;
  memcpy(buf, payload, copyLen);
  int angle = constrain(atoi(buf), 0, 180);

  Serial.printf("[MQTT RX] %s => %s  -> Servo angle: %d°\n", topic, buf, angle);

  myservo.write(angle);
  shouldReturnToInit = true;
  actionTime = millis();
}

/*------------------------ 连接 MQTT 服务器 ------------------------*/
void connectMQTTServer() {
  String clientId = "syj_servo_" + WiFi.macAddress();
  if (mqttClient.connect(clientId.c_str())) {
    Serial.println("[MQTT] Connected.");
    subscribeTopic();
  } else {
    Serial.printf("[MQTT] Connect failed, state=%d\n", mqttClient.state());
    // 不做阻塞 delay，由 loop() 时间戳控制重试
  }
}

/*------------------------ 订阅主题 ------------------------*/
void subscribeTopic() {
  if (mqttClient.subscribe(TOPIC_LIGHT_SUB)) {
    Serial.printf("[MQTT] Subscribed: %s\n", TOPIC_LIGHT_SUB);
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
      Serial.println("\n[WiFi] Timeout! Restarting...");
      ESP.restart();
    }
    delay(500);
    Serial.print(".");
  }
  Serial.printf("\n[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
}
