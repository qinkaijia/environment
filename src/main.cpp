#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ArduinoJson.h>

const char* ssid = "ningkai";
const char* password = "0502080317";

// ========== 后端地址（根据实际电脑IP修改）==========
const char* serverUrl = "http://192.168.43.5:5000/api/data";
const char* thresholdUrl = "http://192.168.43.5:5000/api/threshold";

String serialBuffer;

struct {
    float temp = 0;
    float hum = 0;
    int dist = -1;
    int motion = 0;
    int fan = 0;
    int alarm = 0;
    int tt = 35;
    int ht = 80;
    int dt = 10;
    int fm = 0;
    int fs = 0;
} sensor;

unsigned long lastPostTime = 0;

void parseSerialJson(const String& line) {
    Serial.print("[RAW] ");
    Serial.println(line);
    if (line.length() > 512) return;

    StaticJsonDocument<384> doc;
    DeserializationError err = deserializeJson(doc, line);
    if (err) {
        Serial.print("[JSON ERR] ");
        Serial.println(err.c_str());
        return;
    }

    sensor.temp   = doc["t"]  | sensor.temp;
    sensor.hum    = doc["h"]  | sensor.hum;
    sensor.dist   = doc["d"]  | sensor.dist;
    sensor.motion = doc["m"]  | sensor.motion;
    sensor.fan    = doc["f"]  | sensor.fan;
    sensor.alarm  = doc["a"]  | sensor.alarm;
    sensor.tt     = doc["tt"] | sensor.tt;
    sensor.ht     = doc["ht"] | sensor.ht;
    sensor.dt     = doc["dt"] | sensor.dt;
    sensor.fm     = doc["fm"] | sensor.fm;
    sensor.fs     = doc["fs"] | sensor.fs;
}

void sendData() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[HTTP] WiFi 未连接");
        return;
    }

    WiFiClient client;
    HTTPClient http;
    http.setTimeout(3000);

    StaticJsonDocument<384> doc;
    doc["t"]  = sensor.temp;
    doc["h"]  = sensor.hum;
    doc["d"]  = sensor.dist;
    doc["m"]  = sensor.motion;
    doc["f"]  = sensor.fan;
    doc["a"]  = sensor.alarm;
    doc["tt"] = sensor.tt;
    doc["ht"] = sensor.ht;
    doc["dt"] = sensor.dt;
    doc["fm"] = sensor.fm;
    doc["fs"] = sensor.fs;

    char jsonBuf[384];
    serializeJson(doc, jsonBuf, sizeof(jsonBuf));

    Serial.print("[HTTP] POST -> ");
    Serial.print(serverUrl);
    Serial.print(" | 数据: ");
    Serial.println(jsonBuf);

    http.begin(client, serverUrl);
    http.addHeader("Content-Type", "application/json");
    int code = http.POST(jsonBuf);

    Serial.print("[HTTP] 响应码: ");
    Serial.println(code);

    if (code == 200) {
        String resp = http.getString();
        Serial.print("[HTTP] 响应: ");
        Serial.println(resp);
    }

    http.end();
}

void fetchAndSendThreshold() {
    if (WiFi.status() != WL_CONNECTED) return;

    WiFiClient client;
    HTTPClient http;
    http.setTimeout(2000);

    http.begin(client, thresholdUrl);
    int code = http.GET();

    if (code == 200) {
        String resp = http.getString();
        StaticJsonDocument<384> thrDoc;
        DeserializationError err = deserializeJson(thrDoc, resp);
        if (!err) {
            StaticJsonDocument<384> cmdDoc;
            cmdDoc["cmd"] = "set";
            if (thrDoc.containsKey("t"))  cmdDoc["t"]  = thrDoc["t"];
            if (thrDoc.containsKey("h"))  cmdDoc["h"]  = thrDoc["h"];
            if (thrDoc.containsKey("d"))  cmdDoc["d"]  = thrDoc["d"];
            if (thrDoc.containsKey("fm")) cmdDoc["fm"] = thrDoc["fm"];
            if (thrDoc.containsKey("fs")) cmdDoc["fs"] = thrDoc["fs"];

            char buf[384];
            serializeJson(cmdDoc, buf, sizeof(buf));
            Serial.print("[UART TX] ");
            Serial.println(buf);
            Serial.print(buf);
            Serial.print("\r\n");
        } else {
            Serial.print("[THR ERR] ");
            Serial.println(err.c_str());
        }
    }

    http.end();
}

void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("\n[ESP8266] 环境监测数据转发器启动");

    WiFi.begin(ssid, password);
    Serial.print("[WiFi] 连接中");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();
    Serial.print("[WiFi] 已连接，IP: ");
    Serial.println(WiFi.localIP());
    Serial.print("[HTTP] 目标后端: ");
    Serial.println(serverUrl);
}

void loop() {
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n') {
            parseSerialJson(serialBuffer);
            serialBuffer = "";
        } else if (c != '\r' && serialBuffer.length() < 512) {
            serialBuffer += c;
        }
    }

    unsigned long now = millis();
    if (now - lastPostTime >= 1000) {
        lastPostTime = now;
        sendData();
        fetchAndSendThreshold();
    }
}
