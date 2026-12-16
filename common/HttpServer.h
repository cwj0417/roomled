#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <lwip/sockets.h>
#include <functional>

struct HttpRequest {
  String method;
  String path;
  String query;
  String body;
};

// 极简 HTTP 服务：单客户端轮询 + 请求解析 + 响应工具。
// 业务路由由各项目的 WebService 负责。
class HttpApiServer {
 public:
  // WebSocket 升级接管：返回 true 表示连接已交给回调，HTTP 不再处理
  using WebSocketHandler =
      std::function<bool(WiFiClient&, const String& path, const String& key)>;

  void begin(uint16_t port = 80) {
    server_ = WiFiServer(port);
    server_.begin();
    started_ = true;
  }

  void onWebSocket(WebSocketHandler handler) { wsHandler_ = handler; }

  bool next(HttpRequest& request, WiFiClient& client) {
    if (!started_) return false;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    client = server_.accept();
#else
    client = server_.available();
#endif
    if (!client) return false;

    // 响应是一次阻塞 write 发出去的（/game 那页约 80KB）。手机读到一半掉线、
    // 对端不再 ACK 时，send() 会一直卡在协议栈里把主循环拖死几秒甚至更久。
    // 给 1 秒上限：发不完就直接断开，对端自然会重试。
    {
      const int fd = client.fd();
      if (fd >= 0) {
        struct timeval tv;
        tv.tv_sec = 1;
        tv.tv_usec = 0;
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
      }
    }

    // 浏览器会提前建立空闲连接（预连接），这类连接没有请求数据。
    // 只短暂等待后就丢弃，避免 parse() 卡满超时把主循环一起拖住。
    const uint32_t waitStart = millis();
    while (!client.available() && client.connected() &&
           millis() - waitStart < 100) {
      delay(1);
    }
    if (!client.available()) {
      client.stop();
      return false;
    }
    return parse(client, request);
  }

  static void sendJson(WiFiClient& client, int code, const String& payload) {
    client.printf("HTTP/1.1 %d %s\r\n", code, code == 200 ? "OK" : "Error");
    client.println("Content-Type: application/json; charset=utf-8");
    client.printf("Content-Length: %u\r\n", static_cast<unsigned>(payload.length()));
    client.println("Cache-Control: no-store");
    client.println("Connection: close");
    client.println();
    client.print(payload);
  }

  static void sendHtml(WiFiClient& client, const char* page) {
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: text/html; charset=utf-8");
    client.printf("Content-Length: %u\r\n", static_cast<unsigned>(strlen_P(page)));
    client.println("Cache-Control: no-store");
    client.println("Connection: close");
    client.println();
    client.print(page);
  }

 private:
  bool parse(WiFiClient& client, HttpRequest& request) {
    // 局域网请求很小，超时给短一点，避免异常连接长时间占用主循环
    const uint32_t deadline = millis() + 300;

    String requestLine = readLine(client, deadline);
    if (!requestLine.length()) return false;

    const int firstSpace = requestLine.indexOf(' ');
    const int secondSpace = requestLine.indexOf(' ', firstSpace + 1);
    if (firstSpace < 0 || secondSpace < 0) return false;

    request.method = requestLine.substring(0, firstSpace);
    request.path = requestLine.substring(firstSpace + 1, secondSpace);
    const int query = request.path.indexOf('?');
    if (query >= 0) {
      request.query = request.path.substring(query + 1);
      request.path = request.path.substring(0, query);
    } else {
      request.query = "";
    }

    int contentLength = 0;
    String upgrade;
    String wsKey;
    while (millis() < deadline) {
      String header = readLine(client, deadline);
      if (!header.length()) break;
      // HTTP 头名大小写不敏感：Node/undici fetch 之类客户端会发小写的 content-length
      String lower = header;
      lower.toLowerCase();
      if (lower.startsWith("content-length:")) {
        contentLength = header.substring(15).toInt();
      } else if (lower.startsWith("upgrade:")) {
        upgrade = header.substring(8);
        upgrade.trim();
        upgrade.toLowerCase();
      } else if (lower.startsWith("sec-websocket-key:")) {
        wsKey = header.substring(18);
        wsKey.trim();
      }
    }

    // 同端口 WebSocket：把已读到的请求头交给回调，后续由 GameServer 直接读写该连接
    if (upgrade == "websocket" && wsKey.length() && wsHandler_) {
      wsHandler_(client, request.path, wsKey);
      return false;
    }

    request.body = "";
    if (contentLength > 0) {
      request.body.reserve(contentLength);
      const uint32_t bodyDeadline = millis() + 1000;
      while (request.body.length() < static_cast<unsigned>(contentLength) &&
             millis() < bodyDeadline) {
        while (client.available() &&
               request.body.length() < static_cast<unsigned>(contentLength)) {
          request.body += static_cast<char>(client.read());
        }
        if (request.body.length() < static_cast<unsigned>(contentLength)) delay(1);
      }
    }
    return true;
  }

  String readLine(WiFiClient& client, uint32_t deadline) {
    String line;
    while (millis() < deadline) {
      while (client.available()) {
        char c = static_cast<char>(client.read());
        if (c == '\n') {
          line.trim();
          return line;
        }
        if (c != '\r') line += c;
        if (line.length() > 512) {
          line.trim();
          return line;
        }
      }
      if (!client.connected()) break;
      delay(1);
    }
    line.trim();
    return line;
  }

  WiFiServer server_{80};
  WebSocketHandler wsHandler_;
  bool started_ = false;
};
