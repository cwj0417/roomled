#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <HttpServer.h>
#include "Settings.h"
#include "Countdown.h"
#include "Display.h"
#include "EnvHistory.h"
#include "EnvSensor.h"
#include "GamePage.h"
#include "GameServer.h"
#include "PresenceSensor.h"
#include "TimeService.h"
#include "WebPage.h"

#ifndef ROOMLED_VERSION
#define ROOMLED_VERSION "dev"
#endif

// 极简 HTTP 服务：端口 80，单客户端轮询。
//   GET  /               设置页
//   GET  /game           游戏选择 / 手柄页
//   GET  /api/settings   读取配置
//   POST /api/settings   修改配置（支持部分字段）
//   GET  /api/status     运行状态 / 当前时间 / 游戏状态
//   GET  /api/env        环境传感器读数与诊断信息
//   GET  /api/env/history 环境历史曲线（每小时最高/最低，?hours=24|168|720）
//   POST /mcp            MCP 服务（JSON-RPC 2.0，工具 get_env：温度/湿度/气压）
//   POST /api/countdown  开始 / 取消倒计时
//   POST /api/screen-test 屏幕坏点测试（next 换色 / stop 退出）
//   POST /api/screen     手动开 / 关屏（{"on":true|false}）
//   POST /api/time       用 epoch 秒校准时间
//   POST /api/wifi       保存 WiFi 并重启
//   POST /api/restart    重启
class WebService {
 public:
  void begin(Settings* settings, Display* display, TimeService* timeService,
             EnvSensor* env = nullptr, PresenceSensor* presence = nullptr,
             CountdownTimer* countdown = nullptr, GameServer* game = nullptr,
             EnvHistory* history = nullptr) {
    settings_ = settings;
    display_ = display;
    timeService_ = timeService;
    env_ = env;
    presence_ = presence;
    countdown_ = countdown;
    game_ = game;
    history_ = history;
    if (game_) {
      server_.onWebSocket(
          [this](WiFiClient& client, const String& path, const String& key) {
            return game_->adopt(client, path, key);
          });
    }
    if (!started_) {
      server_.begin();
      started_ = true;
      Serial.println("[web] settings page ready on port 80");
    }
  }

  void handle() {
    if (!started_) return;

    HttpRequest request;
    WiFiClient client;
    if (!server_.next(request, client)) return;

    route(client, request);
    client.stop();
  }

 private:
  void route(WiFiClient& client, const HttpRequest& request) {
    if (request.method == "GET" && request.path == "/") {
      HttpApiServer::sendHtml(client, WEB_PAGE);
    } else if (request.method == "GET" && request.path == "/game") {
      HttpApiServer::sendHtml(client, GAME_PAGE);
    } else if (request.method == "GET" && request.path == "/api/settings") {
      HttpApiServer::sendJson(client, 200, settingsJson());
    } else if (request.method == "POST" && request.path == "/api/settings") {
      if (applySettings(request.body)) {
        HttpApiServer::sendJson(client, 200, "{\"ok\":true}");
      } else {
        HttpApiServer::sendJson(client, 400, "{\"ok\":false,\"error\":\"invalid json\"}");
      }
    } else if (request.method == "GET" && request.path == "/api/status") {
      HttpApiServer::sendJson(client, 200, statusJson());
    } else if (request.method == "GET" && request.path == "/api/env") {
      HttpApiServer::sendJson(client, 200, envJson());
    } else if (request.method == "GET" && request.path == "/api/env/history") {
      HttpApiServer::sendJson(client, 200, historyJson(request.query));
    } else if (request.method == "POST" && request.path == "/api/env/history") {
      handleHistoryFlush(client);
    } else if (request.method == "POST" && request.path == "/mcp") {
      handleMcp(client, request.body);
    } else if (request.path == "/mcp") {
      // Streamable HTTP 的 SSE 回推通道没有实现，这里只接受 POST
      HttpApiServer::sendJson(
          client, 405,
          "{\"jsonrpc\":\"2.0\",\"id\":null,\"error\":{\"code\":-32000,"
          "\"message\":\"method not allowed, use POST\"}}");
    } else if (request.method == "POST" && request.path == "/api/countdown") {
      handleCountdown(client, request.body);
    } else if (request.method == "POST" && request.path == "/api/screen-test") {
      handleScreenTest(client, request.body);
    } else if (request.method == "POST" && request.path == "/api/screen") {
      handleScreen(client, request.body);
    } else if (request.method == "POST" && request.path == "/api/time") {
      handleSetTime(client, request.body);
    } else if (request.method == "POST" && request.path == "/api/wifi") {
      handleSetWifi(client, request.body);
    } else if (request.method == "POST" && request.path == "/api/restart") {
      HttpApiServer::sendJson(client, 200, "{\"ok\":true}");
      client.flush();
      delay(250);
      ESP.restart();
    } else {
      HttpApiServer::sendJson(client, 404, "{\"ok\":false,\"error\":\"not found\"}");
    }
  }

  String settingsJson() {
    StaticJsonDocument<1536> doc;
    const SettingsData& d = settings_->data();
    doc["brightness"] = d.brightness;
    doc["rotation"] = d.rotation;
    doc["theme"] = d.theme;
    doc["randomTheme"] = d.randomTheme;
    doc["presenceEnabled"] = d.presenceEnabled;
    doc["sleepReminderEnabled"] = d.sleepReminderEnabled;
    doc["sleepStartMinute"] = d.sleepStartMinute;
    doc["sleepEndMinute"] = d.sleepEndMinute;
    doc["sleepForceOffMinute"] = d.sleepForceOffMinute;
    doc["countdownMinutes"] = d.countdownMinutes;
    doc["moveDebounceMs"] = d.moveDebounceMs;
    doc["wakeAlarmEnabled"] = d.wakeAlarmEnabled;
    doc["alarmDebounceMs"] = d.alarmDebounceMs;
    doc["alarmBrightness"] = d.alarmBrightness;
    doc["alarmWindowMinutes"] = d.alarmWindowMinutes;
    doc["wakeBrightness"] = d.wakeBrightness;
    doc["use24h"] = d.use24h;
    doc["timeZone"] = d.timeZone;
    doc["ntpServer"] = d.ntpServer;
    doc["swapBlueGreen"] = d.swapBlueGreen;
    doc["swapBlueRed"] = d.swapBlueRed;
    doc["driver"] = d.driver;
    doc["i2sSpeed"] = d.i2sSpeed;
    doc["minRefreshRate"] = d.minRefreshRate;
    doc["ePin"] = d.ePin;
    doc["wifiSsid"] = d.wifiSsid;

    JsonArray schedule = doc.createNestedArray("schedule");
    for (uint8_t i = 0; i < d.brightnessSlotCount; i++) {
      JsonObject slot = schedule.createNestedObject();
      const uint16_t minute = d.brightnessSlots[i].minute;
      char time[6];
      time[0] = static_cast<char>('0' + (minute / 60) / 10);
      time[1] = static_cast<char>('0' + (minute / 60) % 10);
      time[2] = ':';
      time[3] = static_cast<char>('0' + (minute % 60) / 10);
      time[4] = static_cast<char>('0' + (minute % 60) % 10);
      time[5] = '\0';
      slot["time"] = time;
      slot["brightness"] = d.brightnessSlots[i].brightness;
    }

    String payload;
    serializeJson(doc, payload);
    return payload;
  }

  String statusJson() {
    StaticJsonDocument<768> doc;
    doc["fw"] = ROOMLED_VERSION;
    doc["uptime"] = millis() / 1000;
    doc["heap"] = ESP.getFreeHeap();
    doc["heapMin"] = ESP.getMinFreeHeap();
    // 1=上电 3=软重启 4=panic 5=中断看门狗 6=任务看门狗 9=掉电
    doc["reset"] = static_cast<int>(esp_reset_reason());
    // 最近 8 次启动的复位原因（旧→新）。设备失联后重新上电也能回溯上一轮是不是崩了
    {
      Preferences prefs;
      if (prefs.begin("bootlog", true)) {
        const uint8_t head = prefs.getUChar("head", 0);
        String boots;
        for (uint8_t i = 0; i < 8; i++) {
          char key[6];
          snprintf(key, sizeof(key), "r%u",
                   static_cast<unsigned>((head + i) & 7));
          if (boots.length()) boots += ',';
          boots += static_cast<int>(prefs.getUChar(key, 0));
        }
        prefs.end();
        doc["boots"] = boots;
      }
    }

    if (WiFi.getMode() == WIFI_AP) {
      doc["mode"] = "ap";
      doc["ssid"] = "";
      doc["ip"] = WiFi.softAPIP().toString();
      doc["rssi"] = 0;
    } else if (WiFi.status() == WL_CONNECTED) {
      doc["mode"] = "sta";
      doc["ssid"] = WiFi.SSID();
      doc["ip"] = WiFi.localIP().toString();
      doc["rssi"] = WiFi.RSSI();
    } else {
      doc["mode"] = "connecting";
      doc["ssid"] = "";
      doc["ip"] = "-";
      doc["rssi"] = 0;
    }

    doc["time"] = timeService_ ? timeService_->nowString() : "--";
    doc["synced"] = timeService_ ? timeService_->synced() : false;
    if (countdown_) {
      doc["countdownActive"] = countdown_->running();
      doc["countdownFlashing"] = countdown_->flashing();
      doc["countdownRemaining"] = countdown_->remainingSeconds(millis());
    }

    // 游戏状态：配置页的「游戏 / 加入游戏 / 人数已满」按钮据此切换
    doc["gameActive"] = game_ && game_->playing();
    doc["gamePlayers"] = game_ ? game_->playerCount() : 0;
    doc["gameMaxPlayers"] = game_ ? game_->maxPlayers() : 0;

    // 坏点测试状态：网页刷新后按钮文案据此恢复
    doc["panelTest"] = display_ && display_->panelTestActive();
    doc["panelTestColor"] = display_ ? display_->panelTestColor() : 0;
    // 网页「开关屏」按钮状态：screenOff = 用户手动关屏中
    doc["screenOff"] = display_ && display_->manualOff();
    doc["screenPowered"] = display_ && display_->powered();
    // screenContent：通电且有画面 = 开屏；通电但无内容 = 正在关屏
    doc["screenContent"] = display_ && display_->contentOn();
    // 距离自动断电的剩余秒数，0 = 没有待执行的断电
    doc["screenOffIn"] = display_ ? display_->offCountdown() : 0;

    String payload;
    serializeJson(doc, payload);
    return payload;
  }

  // 传感器诊断：没有实体读数时用来判断是 AHT20 还是 BMP280 掉线
  String envJson() {
    StaticJsonDocument<1536> doc;
    if (!env_) {
      doc["ok"] = false;
      doc["error"] = "sensor not attached";
    } else {
      const EnvReading& e = env_->data();
      doc["ok"] = true;
      doc["valid"] = e.valid;
      doc["t"] = roundf(e.temperature * 10.0f) / 10.0f;
      doc["h"] = roundf(e.humidity);
      doc["p"] = roundf(e.pressure);
      doc["ahtOk"] = env_->ahtOk();
      doc["bmpOk"] = env_->bmpOk();
      doc["ahtRaw"] = env_->ahtRawOk();
      doc["bmpRaw"] = env_->bmpRawOk();
      doc["bmpAddr"] = env_->bmpAddr();
      doc["bmpId"] = env_->bmpId();
      doc["ahtStatus"] = env_->lastAhtStatus();
      doc["okReads"] = env_->okReads();
      doc["ahtTriggerErrs"] = env_->ahtTriggerErrs();
      doc["ahtReadErrs"] = env_->ahtReadErrs();
      doc["ahtInitErrs"] = env_->ahtInitErrs();
      doc["bmpReadErrs"] = env_->bmpReadErrs();
      doc["bmpErrStep"] = env_->bmpErrStep();
      JsonArray raw = doc.createNestedArray("bmpRawBytes");
      for (uint8_t i = 0; i < 6; i++) raw.add(env_->bmpRaw()[i]);
    }
    if (presence_) {
      doc["presenceAlive"] = presence_->alive();
      doc["present"] = presence_->present();
      doc["moving"] = presence_->moving();
      doc["stationary"] = presence_->stationary();
      doc["moveDist"] = presence_->movingDistance();
      doc["stillDist"] = presence_->stillDistance();
    }
    if (history_) {
      doc["histMounted"] = history_->mounted();
      doc["histSize"] = history_->fileSize();
      doc["histHour"] = history_->currentHour();
      doc["histFlags"] = history_->currentFlags();
      doc["histDirty"] = history_->pending();
      doc["histFails"] = history_->writeFails();
      doc["histWrites"] = history_->writeCount();
      doc["histFlushAge"] = history_->flushAge();
      doc["histReadHour"] = history_->readbackHour();
      doc["histReadFlags"] = history_->readbackFlags();
    }
    String payload;
    serializeJson(doc, payload);
    return payload;
  }

  // 曲线数据：hours 为时间范围，bucket 为聚合粒度（1=每小时，24=每天，720=每 30 天）
  String historyJson(const String& query) {
    uint32_t hours = 24;
    const int key = query.indexOf("hours=");
    if (key >= 0) {
      hours = static_cast<uint32_t>(
          constrain(query.substring(key + 6).toInt(), 1,
                    static_cast<int>(EnvHistory::CAPACITY)));
    }
    uint16_t bucket = 1;
    const int bkey = query.indexOf("bucket=");
    if (bkey >= 0) {
      bucket = static_cast<uint16_t>(
          constrain(query.substring(bkey + 7).toInt(), 1, 8760));
    }
    const uint32_t nowHour = timeService_ ? timeService_->localHourId() : 0;
    if (!history_) {
      return "{\"now\":0,\"cap\":0,\"hours\":0,\"bucket\":1,\"recs\":[]}";
    }
    return history_->json(hours, bucket, nowHour);
  }

  // 诊断：立即写当前小时并读回
  void handleHistoryFlush(WiFiClient& client) {
    if (!history_) {
      HttpApiServer::sendJson(client, 409, "{\"ok\":false}");
      return;
    }
    const bool ok = history_->flushNow();
    String payload = "{\"ok\":";
    payload += ok ? "true" : "false";
    payload += ",\"hour\":";
    payload += static_cast<unsigned>(history_->currentHour());
    payload += ",\"flags\":";
    payload += static_cast<unsigned>(history_->currentFlags());
    payload += ",\"readHour\":";
    payload += static_cast<unsigned>(history_->readbackHour());
    payload += ",\"readFlags\":";
    payload += static_cast<unsigned>(history_->readbackFlags());
    payload += '}';
    HttpApiServer::sendJson(client, 200, payload);
  }

  // ---------- MCP ----------
  // 最小实现：无状态 Streamable HTTP，只支持 POST（不发 Mcp-Session-Id、不维持 SSE）。
  // 够用即可：initialize / ping / tools/list / tools/call 四个方法，工具只有 get_env。
  void handleMcp(WiFiClient& client, const String& body) {
    StaticJsonDocument<768> req;
    if (deserializeJson(req, body) != DeserializationError::Ok) {
      HttpApiServer::sendJson(client, 200,
                              mcpError(req["id"], -32700, "parse error"));
      return;
    }

    const String method = req["method"] | "";
    JsonVariant id = req["id"];
    // 批量请求（JSON 数组）没有实现，明确报错好过让对端等一个空响应
    if (req.is<JsonArray>()) {
      HttpApiServer::sendJson(
          client, 200, mcpError(req["id"], -32600, "batch not supported"));
      return;
    }
    // 通知（notifications/initialized 等没有 id）按规范回 202 空体
    if (id.isNull()) {
      sendAccepted(client);
      return;
    }

    if (method == "initialize") {
      // 原样回客户端的协议版本：本服务只用到 tools，版本差异不影响行为
      const String version = req["params"]["protocolVersion"] | "2025-06-18";
      String result = "{\"protocolVersion\":\"";
      result += version;
      result +=
          "\",\"capabilities\":{\"tools\":{}},\"serverInfo\":{\"name\":"
          "\"roomled\",\"version\":\"";
      result += ROOMLED_VERSION;
      result += "\"}}";
      HttpApiServer::sendJson(client, 200, mcpResult(id, result));
    } else if (method == "ping") {
      HttpApiServer::sendJson(client, 200, mcpResult(id, "{}"));
    } else if (method == "tools/list") {
      static const char* const kTools =
          "{\"tools\":[{\"name\":\"get_env\",\"description\":\"读取 roomled "
          "所在房间的实时环境数据：温度（°C）、湿度（%）、气压（hPa）。传感"
          "器为 AHT20 + BMP280，约 2 秒刷新一次。\",\"inputSchema\":{\"type\":"
          "\"object\",\"properties\":{},\"additionalProperties\":false}}]}";
      HttpApiServer::sendJson(client, 200, mcpResult(id, kTools));
    } else if (method == "tools/call") {
      handleMcpToolCall(client, req["params"], id);
    } else {
      HttpApiServer::sendJson(client, 200,
                              mcpError(id, -32601, "method not found"));
    }
  }

  void handleMcpToolCall(WiFiClient& client, JsonVariant params,
                         JsonVariant id) {
    const String name = params["name"] | "";
    if (name != "get_env") {
      HttpApiServer::sendJson(client, 200, mcpError(id, -32602, "unknown tool"));
      return;
    }
    if (!env_) {
      HttpApiServer::sendJson(client, 200,
                              mcpResult(id, mcpText("传感器未接入", true)));
      return;
    }

    const EnvReading& e = env_->data();
    const float t = roundf(e.temperature * 10.0f) / 10.0f;
    const float h = roundf(e.humidity);
    const float p = roundf(e.pressure);
    const String stamp =
        timeService_ && timeService_->synced() ? timeService_->nowString()
                                               : String("--");

    // 文本给模型看，structuredContent 给按字段取值用；换行在 JSON 里必须转义
    char text[192];
    snprintf(text, sizeof(text),
             "%s温度 %.1f °C\\n湿度 %.0f %%\\n气压 %.0f hPa\\n更新时间 %s",
             e.valid ? "" : "（读数暂不可用）\\n", t, h, p, stamp.c_str());

    char fields[128];
    snprintf(fields, sizeof(fields),
             "{\"temperature\":%.1f,\"humidity\":%.0f,\"pressure\":%.0f,"
             "\"valid\":%s,\"updatedAt\":\"%s\"}",
             t, h, p, e.valid ? "true" : "false", stamp.c_str());

    String result = "{\"content\":[{\"type\":\"text\",\"text\":\"";
    result += text;
    result += "\"}],\"structuredContent\":";
    result += fields;
    result += ",\"isError\":";
    result += e.valid ? "false" : "true";
    result += '}';
    HttpApiServer::sendJson(client, 200, mcpResult(id, result));
  }

  static String mcpResult(JsonVariant id, const String& result) {
    String out = "{\"jsonrpc\":\"2.0\",\"id\":";
    if (id.isNull()) {
      out += "null";
    } else {
      serializeJson(id, out);
    }
    out += ",\"result\":";
    out += result;
    out += '}';
    return out;
  }

  static String mcpError(JsonVariant id, int code, const char* message) {
    String out = "{\"jsonrpc\":\"2.0\",\"id\":";
    if (id.isNull()) {
      out += "null";
    } else {
      serializeJson(id, out);
    }
    out += ",\"error\":{\"code\":";
    out += code;
    out += ",\"message\":\"";
    out += message;
    out += "\"}}";
    return out;
  }

  // tools/call 的错误也按规范放进 result，而不是 JSON-RPC error
  static String mcpText(const char* text, bool isError) {
    String out = "{\"content\":[{\"type\":\"text\",\"text\":\"";
    out += text;
    out += "\"}],\"isError\":";
    out += isError ? "true" : "false";
    out += '}';
    return out;
  }

  static void sendAccepted(WiFiClient& client) {
    client.print(
        "HTTP/1.1 202 Accepted\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
  }

  bool applySettings(const String& body) {
    StaticJsonDocument<1024> doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) return false;

    SettingsData& d = settings_->data();
    bool timeChanged = false;

    if (doc.containsKey("brightness")) {
      d.brightness = static_cast<uint8_t>(
          constrain(doc["brightness"].as<int>(), 0, MAX_BRIGHTNESS));
    }
    if (doc.containsKey("rotation")) {
      const int rotation = doc["rotation"].as<int>();
      if (rotation == 0 || rotation == 90 || rotation == 180 || rotation == 270) {
        d.rotation = static_cast<uint8_t>(rotation);
      }
    }
    if (doc.containsKey("theme")) {
      d.theme = static_cast<uint8_t>(
          constrain(doc["theme"].as<int>(), 0, ROOM_THEME_COUNT - 1));
    }
    if (doc.containsKey("randomTheme")) {
      const bool enabled = doc["randomTheme"].as<bool>();
      // 从关闭切到开启时立刻换一个主题；随保存设置提交时不打断已选主题
      if (enabled && !d.randomTheme && !doc.containsKey("theme")) {
        d.theme = randomOtherTheme(d.theme);
      }
      d.randomTheme = enabled;
    }
    if (doc.containsKey("presenceEnabled")) {
      d.presenceEnabled = doc["presenceEnabled"].as<bool>();
    }
    if (doc.containsKey("sleepReminderEnabled")) {
      d.sleepReminderEnabled = doc["sleepReminderEnabled"].as<bool>();
    }
    if (doc.containsKey("sleepStartMinute")) {
      d.sleepStartMinute = static_cast<uint16_t>(
          constrain(doc["sleepStartMinute"].as<int>(), 0, 1439));
    }
    if (doc.containsKey("sleepEndMinute")) {
      d.sleepEndMinute = static_cast<uint16_t>(
          constrain(doc["sleepEndMinute"].as<int>(), 0, 1439));
    }
    if (doc.containsKey("sleepForceOffMinute")) {
      d.sleepForceOffMinute = static_cast<uint16_t>(
          constrain(doc["sleepForceOffMinute"].as<int>(), 0, 1439));
    }
    if (doc.containsKey("countdownMinutes")) {
      d.countdownMinutes = static_cast<uint16_t>(
          constrain(doc["countdownMinutes"].as<int>(), 1, 1440));
    }
    if (doc.containsKey("moveDebounceMs")) {
      d.moveDebounceMs = static_cast<uint16_t>(
          constrain(doc["moveDebounceMs"].as<int>(), 0, 5000));
    }
    if (doc.containsKey("wakeAlarmEnabled")) {
      d.wakeAlarmEnabled = doc["wakeAlarmEnabled"].as<bool>();
    }
    if (doc.containsKey("alarmDebounceMs")) {
      d.alarmDebounceMs = static_cast<uint16_t>(
          constrain(doc["alarmDebounceMs"].as<int>(), 0, 10000));
    }
    if (doc.containsKey("alarmBrightness")) {
      d.alarmBrightness = static_cast<uint8_t>(
          constrain(doc["alarmBrightness"].as<int>(), 0, MAX_BRIGHTNESS));
    }
    if (doc.containsKey("alarmWindowMinutes")) {
      d.alarmWindowMinutes = static_cast<uint8_t>(
          constrain(doc["alarmWindowMinutes"].as<int>(), 1, 60));
    }
    if (doc.containsKey("wakeBrightness")) {
      // 与其它亮度入口一致，硬上限 MAX_BRIGHTNESS（120≈5W）
      d.wakeBrightness = static_cast<uint8_t>(
          constrain(doc["wakeBrightness"].as<int>(), 0, MAX_BRIGHTNESS));
    }
    if (doc.containsKey("swapBlueGreen")) {
      d.swapBlueGreen = doc["swapBlueGreen"].as<bool>();
    }
    if (doc.containsKey("swapBlueRed")) {
      d.swapBlueRed = doc["swapBlueRed"].as<bool>();
    }
    if (doc.containsKey("driver")) {
      d.driver = static_cast<uint8_t>(constrain(doc["driver"].as<int>(), 0, 6));
    }
    if (doc.containsKey("i2sSpeed")) {
      const uint32_t speed = doc["i2sSpeed"].as<uint32_t>();
      if (speed == 8000000 || speed == 16000000 || speed == 20000000) {
        d.i2sSpeed = speed;
      }
    }
    if (doc.containsKey("minRefreshRate")) {
      d.minRefreshRate = static_cast<uint16_t>(
          constrain(doc["minRefreshRate"].as<int>(), 30, 255));
    }
    if (doc.containsKey("ePin")) {
      d.ePin = static_cast<uint8_t>(constrain(doc["ePin"].as<int>(), 0, 39));
    }
    if (doc.containsKey("timeZone")) {
      String zone = doc["timeZone"].as<String>();
      zone.trim();
      if (zone.length()) {
        d.timeZone = zone;
        timeChanged = true;
      }
    }
    if (doc.containsKey("ntpServer")) {
      String server = doc["ntpServer"].as<String>();
      server.trim();
      if (server.length()) {
        d.ntpServer = server;
        timeChanged = true;
      }
    }
    if (doc.containsKey("use24h")) {
      d.use24h = doc["use24h"].as<bool>();
    }
    if (doc.containsKey("schedule")) {
      JsonArray schedule = doc["schedule"].as<JsonArray>();
      uint8_t count = 0;
      for (JsonVariant item : schedule) {
        if (count >= MAX_BRIGHTNESS_SLOTS) break;
        const String time = item["time"].as<String>();
        const int colon = time.indexOf(':');
        if (colon <= 0) continue;
        const int hour = time.substring(0, colon).toInt();
        const int minute = time.substring(colon + 1).toInt();
        if (hour < 0 || hour > 23 || minute < 0 || minute > 59) continue;
        const int level = constrain(item["brightness"].as<int>(), 0, MAX_BRIGHTNESS);
        d.brightnessSlots[count++] = {
            static_cast<uint16_t>(hour * 60 + minute),
            static_cast<uint8_t>(level)};
      }
      d.brightnessSlotCount = count;
    }

    settings_->save();
    if (display_) {
      display_->setTheme(d.theme);
      display_->setBrightness(d.brightness);
      display_->setRotation(d.rotation);
    }
    if (timeChanged && timeService_) {
      timeService_->applySettings(d);
    }
    return true;
  }

  // 手动倒计时：start 带 minutes，stop 直接取消（爆闪阶段也可取消）
  void handleCountdown(WiFiClient& client, const String& body) {
    StaticJsonDocument<128> doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) {
      HttpApiServer::sendJson(client, 400, "{\"ok\":false,\"error\":\"invalid json\"}");
      return;
    }

    const String action = doc["action"] | "";
    if (action == "start") {
      const uint16_t minutes = static_cast<uint16_t>(
          constrain(doc["minutes"].as<int>(), 1, 1440));
      settings_->data().countdownMinutes = minutes;
      settings_->save();
      if (countdown_) countdown_->start(minutes, millis());
    } else if (action == "stop") {
      if (countdown_) countdown_->stop();
    } else {
      HttpApiServer::sendJson(
          client, 400, "{\"ok\":false,\"error\":\"unknown action\"}");
      return;
    }
    HttpApiServer::sendJson(client, 200, "{\"ok\":true}");
  }

  // 屏幕坏点测试：next 进入或切换到下一个纯色，stop 退出并交回主题画面
  // 网页手动开/关屏：只改手动标志，真正的通断由主循环统一处理
  //（那里有 30 秒迟滞，避免雷达切换时反复通断电）
  void handleScreen(WiFiClient& client, const String& body) {
    StaticJsonDocument<128> doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok ||
        !doc.containsKey("on")) {
      HttpApiServer::sendJson(client, 400,
                              "{\"ok\":false,\"error\":\"invalid json\"}");
      return;
    }
    if (!display_ || !display_->ready()) {
      HttpApiServer::sendJson(
          client, 409, "{\"ok\":false,\"error\":\"display not ready\"}");
      return;
    }

    const bool on = doc["on"].as<bool>();
    const bool direct = doc["direct"] | false;
    display_->setManualOff(!on);
    // 手动关屏时顺手退出坏点测试，否则测试逻辑会一直压着屏幕不让关
    if (!on) {
      display_->stopPanelTest();
      // direct=true：跳过 30 秒迟滞，但依然走完整关屏时序（黑帧 + 断电）
      if (direct) display_->screenOff();
    }
    HttpApiServer::sendJson(
        client, 200,
        on ? "{\"ok\":true,\"screenOff\":false}"
           : "{\"ok\":true,\"screenOff\":true}");
  }

  void handleScreenTest(WiFiClient& client, const String& body) {
    StaticJsonDocument<128> doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) {
      HttpApiServer::sendJson(client, 400, "{\"ok\":false,\"error\":\"invalid json\"}");
      return;
    }
    if (!display_ || !display_->ready()) {
      HttpApiServer::sendJson(client, 409, "{\"ok\":false,\"error\":\"display not ready\"}");
      return;
    }

    const String action = doc["action"] | "";
    if (action == "next") {
      display_->nextPanelTestColor();
    } else if (action == "stop") {
      display_->stopPanelTest();
    } else {
      HttpApiServer::sendJson(
          client, 400, "{\"ok\":false,\"error\":\"unknown action\"}");
      return;
    }

    String payload = "{\"ok\":true,\"active\":";
    payload += display_->panelTestActive() ? "true" : "false";
    payload += ",\"color\":";
    payload += String(display_->panelTestColor());
    payload += '}';
    HttpApiServer::sendJson(client, 200, payload);
  }

  void handleSetTime(WiFiClient& client, const String& body) {
    StaticJsonDocument<128> doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) {
      HttpApiServer::sendJson(client, 400, "{\"ok\":false,\"error\":\"invalid json\"}");
      return;
    }

    const time_t epoch = static_cast<time_t>(doc["epoch"] | 0);
    if (epoch < 1600000000) {
      HttpApiServer::sendJson(client, 400, "{\"ok\":false,\"error\":\"invalid epoch\"}");
      return;
    }

    const bool ok = timeService_ && timeService_->setEpoch(epoch);
    HttpApiServer::sendJson(
        client, ok ? 200 : 409,
        ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"time not ready\"}");
  }

  void handleSetWifi(WiFiClient& client, const String& body) {
    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) {
      HttpApiServer::sendJson(client, 400, "{\"ok\":false,\"error\":\"invalid json\"}");
      return;
    }

    String ssid = doc["ssid"].as<String>();
    ssid.trim();
    if (!ssid.length()) {
      HttpApiServer::sendJson(client, 400, "{\"ok\":false,\"error\":\"ssid required\"}");
      return;
    }

    SettingsData& d = settings_->data();
    if (ssid != d.wifiSsid) {
      d.wifiSsid = ssid;
      d.wifiPwd = doc["password"].as<String>();
    } else {
      const String password = doc["password"].as<String>();
      if (password.length()) d.wifiPwd = password;
    }
    settings_->save();

    HttpApiServer::sendJson(client, 200, "{\"ok\":true,\"restarting\":true}");
    client.flush();
    delay(400);
    ESP.restart();
  }

  HttpApiServer server_;
  Settings* settings_ = nullptr;
  Display* display_ = nullptr;
  TimeService* timeService_ = nullptr;
  EnvSensor* env_ = nullptr;
  PresenceSensor* presence_ = nullptr;
  CountdownTimer* countdown_ = nullptr;
  GameServer* game_ = nullptr;
  EnvHistory* history_ = nullptr;
  bool started_ = false;
};
