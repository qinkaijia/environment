# 环境监测系统（ESP8266 + 自建后端 + 前端）

ESP8266 通过串口接收 STM32 传感器数据，每 1 秒通过 HTTP POST 转发到后端服务器。后端负责数据存储和实时推送，前端提供可视化仪表盘。

## 架构

```
STM32 --UART--> ESP8266 --WiFi/HTTP POST--> Python后端 --SocketIO--> 浏览器
```

| 组件 | 职责 |
|------|------|
| ESP8266 | 串口读取 STM32 JSON，每 1 秒 HTTP POST 发送到后端 |
| Python后端 | Flask + SQLite + SocketIO，接收/存储/推送数据 |
| 前端 | 实时仪表盘 + ECharts 历史曲线 + 阈值设置 |

## 硬件连接

| ESP8266 | STM32 | 说明 |
|---------|-------|------|
| TX (GPIO1) | PA10 (USART1_RX) | ESP8266 发 -> STM32 收 |
| RX (GPIO3) | PA9  (USART1_TX) | STM32 发 -> ESP8266 收 |
| GND | GND | 共地 |
| VCC | 3.3V | **严禁接 5V** |

串口参数：**115200 / 8N1**

## 项目结构

```
.
├── backend/                # Python 后端（可移出 ESP 工程独立运行）
│   ├── app.py              # Flask 主程序 + SocketIO
│   ├── database.py         # SQLite 数据库操作
│   ├── requirements.txt    # Python 依赖
│   └── templates/
│       └── index.html      # 前端仪表盘（ECharts + SocketIO）
├── src/
│   └── main.cpp            # ESP8266 HTTP POST 客户端
├── platformio.ini          # PlatformIO 配置
├── Pin.md                  # 引脚使用记录
└── README.md               # 本文件
```

## 环境准备

### ESP8266 端

- [PlatformIO IDE](https://platformio.org/install/ide?install=vscode) (VS Code 插件)
- 开发板：**NodeMCU 1.0 (ESP-12E Module)**

### 后端端

- Python 3.8+
- pip

## 快速开始

### 第一步：配置后端地址

打开 `src/main.cpp`，修改为你的电脑 IP（后端和 ESP 需在同一 WiFi）：

```cpp
const char* serverUrl = "http://192.168.43.1:5000/api/data";
```

> 电脑 IP 可通过 `ipconfig`（Windows）或 `ifconfig`（Mac/Linux）查看。

### 第二步：上传 ESP8266 固件

```bash
pio run --target upload
```

### 第三步：启动后端

```bash
cd backend
pip install -r requirements.txt
python app.py
```

后端启动后会监听 `0.0.0.0:5000`，并自动创建 `sensor.db` 数据库文件。

### 第四步：打开浏览器

在同一 WiFi 下的设备访问：

```
http://你的电脑IP:5000
```

例如：`http://192.168.43.1:5000`

## 前端功能

- **实时数据卡片**：温度、湿度、距离、人体检测、风扇转速、报警状态
- **ECharts 历史曲线**：最近 60 条数据的温度/湿度/距离趋势图
- **报警动画**：报警时卡片红色脉冲闪烁
- **阈值设置面板**：可设置温度/湿度/距离阈值（点击保存后由后端暂存）
- **SocketIO 实时推送**：数据到达浏览器立即更新，无需刷新

## 通信协议

### STM32 -> ESP8266（每秒发送一次）

```json
{"t":25.5,"h":65.0,"d":45,"m":1,"f":50,"a":1}
```

| 字段 | 含义 | 说明 |
|------|------|------|
| `t` | 温度 (°C) | float |
| `h` | 湿度 (%) | float |
| `d` | 距离 (cm) | int，-1 表示测距失败 |
| `m` | 人体检测 | int，0=无，1=有 |
| `f` | 风扇转速 | int，0~100 |
| `a` | 报警状态 | int，0=正常，1=报警 |

### ESP8266 -> 后端（HTTP POST）

请求体同上，每秒发送一次到 `/api/data`。

### 后端 API

| 路由 | 方法 | 功能 |
|------|------|------|
| `/` | GET | 返回前端仪表盘页面 |
| `/api/data` | POST | 接收传感器数据 |
| `/api/latest` | GET | 返回最新一条数据 |
| `/api/history` | GET | 返回历史数据，`?limit=100` |
| `/api/threshold` | GET/POST | 获取/设置阈值 |

## 常见问题

| 问题 | 排查方法 |
|------|---------|
| 网页打不开 | 确认浏览器设备与后端电脑在同一 WiFi；检查防火墙是否拦截 5000 端口 |
| ESP HTTP 报错 | 检查 `src/main.cpp` 中的 `serverUrl` IP 是否正确；确认后端已启动 |
| 数据不更新 | 检查 TX/RX 接线；确认 STM32 已上电并每秒发送 JSON；查看 ESP 串口 `[RAW]` 输出 |
| 前端无实时更新 | 检查浏览器控制台是否有 SocketIO 连接错误；刷新页面重试 |
| 图表不显示 | 确认网络可访问 `cdn.jsdelivr.net`（加载 ECharts）；如无法访问可下载到 `backend/static/` 本地引用 |

## 依赖

### ESP8266
- [ArduinoJson](https://arduinojson.org/) — JSON 解析/生成

### Python 后端
- Flask — Web 框架
- Flask-SocketIO — WebSocket 实时推送
- Flask-CORS — 跨域支持
- eventlet — SocketIO 异步后端

### 前端
- [ECharts](https://echarts.apache.org/) — 数据可视化图表（CDN 引入）
- [Socket.IO Client](https://socket.io/) — 实时通信（CDN 引入）
