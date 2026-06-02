# ESP8266 环境监测网关 — 开发方案

本文档供你在 **新建 PlatformIO 工程** 时参考实现。STM32 侧已完成改造，每秒通过串口发送一次 JSON 数据，ESP8266 只需接收并转发到网络。

---

## 一、功能定位

ESP8266 作为**网络网关**，职责单一明确：

1. 通过串口接收 STM32 发来的传感器 JSON 数据
2. 连接 WiFi 热点
3. 提供 Web 仪表盘（HTTP）+ 实时推送（WebSocket）
4. 可选：接收网页下发的阈值修改指令，通过串口回传给 STM32

STM32 不再处理任何 AT 指令或 HTTP 协议，只负责**发送 JSON**。

---

## 二、硬件连接

| ESP8266 | STM32 | 说明 |
|---------|-------|------|
| TX | PA10 (USART1_RX) | ESP8266 发 → STM32 收 |
| RX | PA9 (USART1_TX) | STM32 发 → ESP8266 收 |
| GND | GND | 共地 |
| VCC | 3.3V | **严禁 5V** |
| EN | 3.3V | 使能 |
| GPIO0 | 3.3V | 正常启动模式（烧录时接 GND） |

**波特率**：115200，8N1

> ESP-01S 烧录时需要 USB 转 TTL 转接板，GPIO0 接 GND 进入烧录模式；NodeMCU / D1 Mini 自带 USB，直接插线烧录。

---

## 三、通信协议

STM32 每 **1 秒** 自动发送一次 JSON，以 `\r\n` 结尾：

```json
{"t":25.5,"h":65.0,"d":45,"m":1,"f":50,"a":1}
```

| 字段 | 类型 | 说明 | 示例 |
|------|------|------|------|
| `t` | float | 温度 (°C) | 25.5 |
| `h` | float | 湿度 (%) | 65.0 |
| `d` | int | 距离 (cm)，-1 表示测距失败 | 45 |
| `m` | int | PIR 人体检测 (0=无, 1=有) | 1 |
| `f` | int | 风扇转速 (0~100) | 50 |
| `a` | int | 报警状态 (0=正常, 1=报警) | 1 |

**回传协议**（可选，网页修改阈值时）：

ESP8266 可通过串口向 STM32 发送阈值修改指令：

```json
{"cmd":"set","t":30,"h":80,"d":10}
```

STM32 侧已预留接收处理接口，如需实现需双方约定。

---

## 四、ESP8266 固件功能模块

### 4.1 WiFi 连接

STA 模式，上电自动连接指定热点：

```cpp
WiFi.begin("ningkai", "0502080317");
```

连接成功后串口输出 IP 地址，方便调试。

### 4.2 Web 服务器 (AsyncWebServer)

端口 80，注册以下路由：

| 路由 | 方法 | 功能 |
|------|------|------|
| `/` | GET | 返回仪表盘 HTML 页面 |
| `/api/status` | GET | 返回当前传感器 JSON |

HTML 页面**直接内嵌在代码中**（字符串常量），无需 SPIFFS，兼容 ESP-01S 1MB。

### 4.3 WebSocket 实时推送

路径：`ws://<ESP_IP>/ws`

- 浏览器连接 WebSocket 后，ESP8266 **收到 STM32 新数据时立即广播**
- 无需浏览器轮询，数据更新延迟 < 100ms
- 支持多客户端同时连接

### 4.4 串口数据接收

在 `loop()` 中持续读取 `Serial`：

```cpp
while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
        // 解析 JSON 行
        deserializeJson(doc, buffer);
        // 更新内部状态
        // 触发 WebSocket 广播
    } else {
        buffer += c;
    }
}
```

使用 `ArduinoJson` 库解析 JSON。

---

## 五、前端网页设计

### 5.1 布局

响应式卡片布局，适配手机竖屏：

```
┌─────────────────┐
│  环境监测终端    │
├─────────────────┤
│  温度   湿度    │
│  25.5°C  65.0%  │
├─────────────────┤
│     距离        │
│     45 cm       │
├─────────────────┤
│  人体  │  风扇   │
│  检测到 │  50%   │
├─────────────────┤
│    [报警中]     │
└─────────────────┘
```

### 5.2 样式要点

- 深色背景（`#1a1a2e`），卡片白色/灰色，OLED 风格
- 大字体数值（32px+），小字体标签（14px）
- 报警时卡片边框变红 + 闪烁动画
- 风扇转速用进度条可视化

### 5.3 WebSocket 客户端代码片段

```javascript
const ws = new WebSocket('ws://' + location.host + '/ws');
ws.onmessage = (event) => {
    const data = JSON.parse(event.data);
    document.getElementById('temp').textContent = data.t + '°C';
    document.getElementById('hum').textContent = data.h + '%';
    // ... 更新其他元素
};
```

---

## 六、PlatformIO 工程配置

### 6.1 目录结构

```
esp8266_monitor/          ← 新建文件夹（与 STM32 工程同级或独立）
├── platformio.ini        # 平台配置
├── src/
│   └── main.cpp          # 主程序
└── README.md             # 本文件
```

### 6.2 platformio.ini

```ini
[env:nodemcuv2]
platform = espressif8266
board = nodemcuv2
framework = arduino
lib_deps =
    bblanchon/ArduinoJson @ ^6.21.0
    me-no-dev/ESPAsyncTCP @ ^1.2.2
    me-no-dev/ESPAsyncWebServer @ ^1.2.3
monitor_speed = 115200
```

**ESP-01S (1MB) 用户**改为：
```ini
board = esp01_1m
```

### 6.3 依赖库安装

PlatformIO 会自动下载 `lib_deps` 中列出的库，无需手动操作。

---

## 七、核心代码框架（main.cpp）

```cpp
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESPAsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>

const char* ssid = "ningkai";
const char* password = "0502080317";

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
String serialBuffer;

struct {
    float temp = 0;
    float hum = 0;
    int dist = -1;
    int motion = 0;
    int fan = 0;
    int alarm = 0;
} sensor;

// ========== HTML 页面（内嵌字符串）==========
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>环境监测终端</title>
<style>
body { margin:0; padding:20px; background:#1a1a2e; font-family:sans-serif; color:#fff; }
.card { background:#16213e; border-radius:12px; padding:20px; margin:10px 0; }
.label { color:#aaa; font-size:14px; }
.value { font-size:36px; font-weight:bold; }
.alarm { border:2px solid #ff4444; animation:pulse 1s infinite; }
@keyframes pulse { 0%,100%{opacity:1;} 50%{opacity:0.5;} }
</style>
</head>
<body>
<h2>环境监测终端</h2>
<div class="card" id="card-temp">
  <div class="label">温度</div>
  <div class="value" id="temp">--</div>
</div>
<div class="card" id="card-hum">
  <div class="label">湿度</div>
  <div class="value" id="hum">--</div>
</div>
<div class="card" id="card-dist">
  <div class="label">距离</div>
  <div class="value" id="dist">--</div>
</div>
<div class="card">
  <div class="label">人体检测</div>
  <div class="value" id="motion">--</div>
</div>
<div class="card">
  <div class="label">风扇转速</div>
  <div class="value" id="fan">--</div>
</div>
<script>
const ws = new WebSocket('ws://' + location.host + '/ws');
ws.onmessage = (e) => {
  const d = JSON.parse(e.data);
  document.getElementById('temp').textContent = d.t + '°C';
  document.getElementById('hum').textContent = d.h + '%';
  document.getElementById('dist').textContent = (d.d >= 0 ? d.d + 'cm' : 'ERR');
  document.getElementById('motion').textContent = d.m ? '检测到' : '无';
  document.getElementById('fan').textContent = d.f + '%';
  document.getElementById('card-temp').classList.toggle('alarm', d.a);
};
</script>
</body>
</html>
)rawliteral";

// ========== WebSocket 广播 ==========
void notifyClients() {
    StaticJsonDocument<256> doc;
    doc["t"] = sensor.temp;
    doc["h"] = sensor.hum;
    doc["d"] = sensor.dist;
    doc["m"] = sensor.motion;
    doc["f"] = sensor.fan;
    doc["a"] = sensor.alarm;
    String msg;
    serializeJson(doc, msg);
    ws.textAll(msg);
}

void onWsEvent(AsyncWebSocket* srv, AsyncWebSocketClient* client,
               AwsEventType type, void* arg, uint8_t* data, size_t len) {
    // 可扩展：处理客户端发送的阈值修改指令
}

// ========== 串口 JSON 解析 ==========
void parseSerialJson(const String& line) {
    StaticJsonDocument<256> doc;
    DeserializationError err = deserializeJson(doc, line);
    if (err) return;
    sensor.temp   = doc["t"] | 0.0f;
    sensor.hum    = doc["h"] | 0.0f;
    sensor.dist   = doc["d"] | -1;
    sensor.motion = doc["m"] | 0;
    sensor.fan    = doc["f"] | 0;
    sensor.alarm  = doc["a"] | 0;
    notifyClients();
}

// ========== Setup ==========
void setup() {
    Serial.begin(115200);
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
    }
    Serial.println(WiFi.localIP());  // 调试输出 IP

    ws.onEvent(onWsEvent);
    server.addHandler(&ws);

    server.on("/", HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send(200, "text/html", INDEX_HTML);
    });

    server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* req) {
        StaticJsonDocument<256> doc;
        doc["t"] = sensor.temp;
        doc["h"] = sensor.hum;
        doc["d"] = sensor.dist;
        doc["m"] = sensor.motion;
        doc["f"] = sensor.fan;
        doc["a"] = sensor.alarm;
        String resp;
        serializeJson(doc, resp);
        req->send(200, "application/json", resp);
    });

    server.begin();
}

// ========== Loop ==========
void loop() {
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n') {
            parseSerialJson(serialBuffer);
            serialBuffer = "";
        } else if (c != '\r') {
            serialBuffer += c;
        }
    }
    ws.cleanupClients();
}
```

---

## 八、开发步骤

1. **新建 PlatformIO 工程**
   - VS Code → PlatformIO Home → New Project
   - Name: `esp8266_monitor`
   - Board: `NodeMCU 1.0` 或 `Espressif ESP8266 ESP-01`
   - Framework: `Arduino`

2. **安装依赖**
   - 在 `platformio.ini` 中添加 `lib_deps`
   - 保存后 PlatformIO 自动下载

3. **复制代码**
   - 将上方 `main.cpp` 框架复制到 `src/main.cpp`
   - 修改 WiFi SSID/密码

4. **编译烧录**
   - Build → Upload
   - 打开 Serial Monitor 查看 IP 地址

5. **连接 STM32**
   - ESP8266 TX/RX 接 STM32 PA10/PA9
   - 共地
   - 上电后浏览器访问 Serial Monitor 中显示的 IP

---

## 九、调试技巧

| 问题 | 排查方法 |
|------|---------|
| 网页打不开 | 确认手机/电脑与 ESP8266 连在同一 WiFi；Serial Monitor 查看 IP |
| 数据不更新 | 检查串口接线；确认 STM32 每秒发送 JSON；Serial Monitor 查看收到的原始数据 |
| WebSocket 连接失败 | 检查防火墙；确认浏览器支持 WebSocket；尝试刷新页面 |
| JSON 解析失败 | 在 `parseSerialJson` 中加串口打印，查看原始字符串 |
| ESP8266 频繁重启 | 确认供电充足（3.3V ≥ 500mA）；检查代码是否有空指针/数组越界 |

---

## 十、扩展建议

1. **阈值远程修改**：网页添加滑块，通过 WebSocket 发送 `{"cmd":"set","t":35}` 给 ESP8266，ESP8266 转发给 STM32
2. **历史曲线**：ESP8266 本地缓存最近 1 小时数据，网页用 Chart.js 绘制曲线
3. **MQTT 上报**：增加 MQTT 客户端，将数据上报到阿里云/腾讯云/ThingsBoard
4. **AP 模式配网**：首次使用无 WiFi 密码时，ESP8266 开启 AP，手机连上后通过网页配网
