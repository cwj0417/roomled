#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <base64.h>
#include <lwip/sockets.h>
#include <mbedtls/sha1.h>
#include <string.h>

#include "Display.h"
#include "games/Game2048.h"
#include "games/TankGame.h"
#include "games/PongGame.h"

// 极简 WebSocket 服务 + 游戏会话管理。
// WebSocket 复用 HTTP 的 80 端口（/ws），由 HttpApiServer 在识别到升级请求后
// 把连接交给 adopt()，避免额外端口被浏览器 / 代理拦截。
//
// 为什么用 WebSocket 而不是 HTTP：手柄需要把摇杆方向以几十毫秒的延迟送到
// 点阵屏，同时「玩家加入 / 主机结束 / 对局结束」必须由设备主动推给手机。
// HTTP 轮询（现有设置页 3 秒一次）既慢又会反复占用单客户端 HTTP 服务。
//
// 协议：文本帧 JSON
//   手机 -> 设备：{t:"start",g:"2048"|"tank"} / {t:"join"}
//                 {t:"move",d:0..3}      // 2048 方向
//                 {t:"axis",x,y}         // 坦克：-1/0/1，持续移动
//                 {t:"btn",down:0|1}     // 2048 重开 / 坦克开炮
//                 {t:"again"}            // 坦克一局结束后再来一局
//                 {t:"exit"} / {t:"ping"}
//   设备 -> 手机：{t:"hello"} / {t:"joined",role,p,game}
//                 {t:"state",...} / {t:"ended",reason,winner}
//                 {t:"full",reason} / {t:"pong"}
class GameServer {
 public:
  static constexpr uint8_t kMaxClients = 4;
  static constexpr uint8_t kMaxPlayers = 2;

  enum GameId : uint8_t {
    kGame2048 = 0,
    kGameTank = 1,
    kGamePong = 2,
  };

  void begin(Display* display) {
    display_ = display;
    if (started_) return;
    started_ = true;
    Serial.println("[game] websocket ready at /ws (port 80)");
  }

  // HTTP 服务检测到 Upgrade: websocket 后把连接交过来（同端口，避免额外端口被拦）
  bool adopt(WiFiClient& client, const String& path, const String& key) {
    (void)path;
    if (!started_ || !key.length()) {
      client.stop();
      return false;
    }
    const int8_t index = freeClient();
    if (index < 0) {
      client.stop();
      return false;
    }
    WsClient& c = clients_[index];
    c = WsClient();
    c.client = client;
    c.used = true;
    c.lastRx = millis();
    c.lastPing = c.lastRx;
    // 发送超时 200ms：手机锁屏/掉线后 write 不会无限阻塞把主循环拖死
    {
      const int fd = c.client.fd();
      if (fd >= 0) {
        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 200000;
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
      }
    }
    completeHandshake(index, key);
    return true;
  }

  void update(uint32_t now) {
    if (!started_) return;
    for (uint8_t i = 0; i < kMaxClients; i++) {
      if (clients_[i].used) pollClient(i, now);
    }
    // 坦克 / 乒乓都由服务端按时间推进，定期同步给手机
    if (session_.active && !session_.ended) {
      bool ticked = false;
      switch (session_.game) {
        case kGameTank:
          tank_.update(now);
          if (tank_.ended()) {
            endGame(kReasonWin, tank_.winner(), now);
          } else {
            ticked = true;
          }
          break;
        case kGamePong:
          pong_.update(now);
          if (pong_.ended()) {
            endGame(kReasonWin, pong_.winner(), now);
          } else {
            ticked = true;
          }
          break;
        default:
          break;
      }
      const uint32_t interval = session_.game == kGameTank ? 120 : 160;
      if (ticked && playerCount() >= 2 && now - lastGameBroadcast_ >= interval) {
        lastGameBroadcast_ = now;
        broadcastState();
      }
    }
    // 一局结束后：2048 结果停留几秒回时钟；其余游戏停在结果画面等「再来」
    if (session_.active && session_.ended) {
      const uint32_t hold = now - session_.endedAt;
      if (session_.game == kGame2048) {
        if (hold >= kResultHoldMs) stopSession();
      } else if (hold >= kTankRematchMs) {
        closeSession();
      }
    }
  }

  // 主循环据此决定是否让游戏接管屏幕
  bool active() const { return session_.active; }

  // 真正在玩（不含结束后的结果展示），配置页按钮据此显示「加入游戏」
  bool playing() const { return session_.active && !session_.ended; }

  uint8_t playerCount() const {
    uint8_t count = 0;
    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      if (session_.p[i].joined) count++;
    }
    return count;
  }

  uint8_t maxPlayers() const { return kMaxPlayers; }

  void render(uint32_t now) {
    if (!display_) return;
    if (session_.game == kGameTank) {
      tank::View view;
      tank_.fillView(view, now);
      view.players = playerCount();
      view.waiting = playerCount() < 2;
      view.ended = session_.ended;
      view.winner = session_.winner;
      display_->renderTankGame(view);
      return;
    }
    if (session_.game == kGamePong) {
      pong::View view;
      pong_.fillView(view, now);
      view.waiting = playerCount() < 2;
      view.ended = session_.ended;
      view.winner = session_.winner;
      display_->renderPongGame(view);
      return;
    }
    g2048::ViewState view;
    view.active = session_.active;
    view.ended = session_.ended;
    view.winner = session_.winner;
    view.players = playerCount();
    view.now = now;
    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      view.player[i].joined = session_.p[i].joined;
      view.player[i].score = boards_[i].score;
      view.player[i].status = boards_[i].status;
      memcpy(view.player[i].tiles, boards_[i].tiles,
             sizeof(view.player[i].tiles));
    }
    display_->renderGame(view);
  }

 private:
  static constexpr uint16_t kRxSize = 512;
  static constexpr uint16_t kMaxPayload = 256;
  static constexpr uint32_t kPingIntervalMs = 20000;
  // 设备每 20 秒发一次应用层 ping，正常页面会立刻回包；一分钟收不到任何数据
  // 基本可以确定手机锁屏 / 页面进后台了。尽早踢掉，别让它的 TCP 发送缓冲一直占着堆
  static constexpr uint32_t kIdleTimeoutMs = 60000;
  static constexpr uint32_t kResultHoldMs = 8000;
  static constexpr uint32_t kTankRematchMs = 60000;

  enum Reason : uint8_t {
    kReasonWin = 0,
    kReasonDead = 1,
    kReasonHostExit = 2,
    kReasonClosed = 3,
  };

  struct WsClient {
    WiFiClient client;
    bool used = false;
    bool handshaken = false;
    bool dropping = false;
    int8_t slot = -1;
    bool host = false;
    uint8_t rxBuf[kRxSize] = {0};
    uint16_t rxLen = 0;
    uint32_t lastRx = 0;
    uint32_t lastPing = 0;
  };

  struct PlayerSlot {
    bool joined = false;
    int8_t client = -1;
  };

  struct Session {
    bool active = false;
    bool ended = false;
    uint8_t game = kGame2048;
    uint8_t winner = 0;
    uint8_t reason = kReasonWin;
    uint32_t endedAt = 0;
    PlayerSlot p[kMaxPlayers];
  };

  // ---- WebSocket 连接 ----

  int8_t freeClient() const {
    for (uint8_t i = 0; i < kMaxClients; i++) {
      if (!clients_[i].used) return static_cast<int8_t>(i);
    }
    return -1;
  }

  uint8_t clientCount() const {
    uint8_t count = 0;
    for (uint8_t i = 0; i < kMaxClients; i++) {
      if (clients_[i].used) count++;
    }
    return count;
  }

  // 注意：这里绝对不要调用 WiFi.setSleep()。实测在手柄刚连上时切射频省电模式，
  // 会让射频整块挂掉（点阵屏照常在跑，但局域网里彻底找不到设备，只能断电）。
  // 省电模式开机时一次性设定（见 main.cpp 的 wifi.begin(..., true)），运行期不切换；
  // 唯一例外是 OTA 回调里临时关闭以保证传输速度。

  void pollClient(uint8_t index, uint32_t now) {
    WsClient& c = clients_[index];
    if (!c.used) return;
    if (!c.client.connected()) {
      dropClient(index, now, "closed");
      return;
    }

    if (c.client.available()) {
      const int read = c.client.read(c.rxBuf + c.rxLen, kRxSize - c.rxLen);
      if (read > 0) {
        c.rxLen += read;
        c.lastRx = now;
        if (!parseFrames(index, now)) return;
      }
    }
    if (c.rxLen >= kRxSize) {
      dropClient(index, now, "frame");
      return;
    }

    if (now - c.lastPing >= kPingIntervalMs) {
      c.lastPing = now;
      sendFrame(index, 0x9, nullptr, 0);
      // 再发一条应用层 ping：页面必须回 {t:"pong"}，用来刷新 lastRx。
      // 光靠协议层 ping 不够——手机停在「等待玩家加入」时完全不发数据，
      // 一旦浏览器没回协议 pong，65 秒空闲超时就会把人踢掉。
      sendText(index, "{\"t\":\"ping\"}");
    }
    if (now - c.lastRx > kIdleTimeoutMs) dropClient(index, now, "idle");
  }

  void completeHandshake(uint8_t index, const String& key) {
    WsClient& c = clients_[index];

    char combined[96];
    snprintf(combined, sizeof(combined), "%s%s", key.c_str(),
             "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
    uint8_t digest[20];
    mbedtls_sha1(reinterpret_cast<const unsigned char*>(combined),
                 strlen(combined), digest);
    const String accept = base64::encode(digest, sizeof(digest));

    c.client.setNoDelay(true);
    c.client.print("HTTP/1.1 101 Switching Protocols\r\n");
    c.client.print("Upgrade: websocket\r\n");
    c.client.print("Connection: Upgrade\r\n");
    c.client.print("Sec-WebSocket-Accept: ");
    c.client.print(accept);
    c.client.print("\r\n\r\n");

    c.handshaken = true;
    c.rxLen = 0;
    sendText(index, "{\"t\":\"hello\"}");
  }

  // 返回 false 表示连接已被关闭
  bool parseFrames(uint8_t index, uint32_t now) {
    WsClient& c = clients_[index];
    while (c.used) {
      if (c.rxLen < 2) return true;
      const uint8_t opcode = c.rxBuf[0] & 0x0F;
      const bool masked = (c.rxBuf[1] & 0x80) != 0;
      uint32_t length = c.rxBuf[1] & 0x7F;
      uint16_t header = 2;

      if (length == 126) {
        if (c.rxLen < 4) return true;
        length = (static_cast<uint32_t>(c.rxBuf[2]) << 8) | c.rxBuf[3];
        header = 4;
      } else if (length == 127) {
        dropClient(index, now, "frame");
        return false;
      }
      if (!masked || length > kMaxPayload) {
        dropClient(index, now, "frame");
        return false;
      }

      const uint32_t total = header + 4 + length;
      if (c.rxLen < total) return true;
      if (total >= kRxSize) {
        dropClient(index, now, "frame");
        return false;
      }

      uint8_t* mask = c.rxBuf + header;
      uint8_t* payload = mask + 4;
      for (uint32_t i = 0; i < length; i++) payload[i] ^= mask[i % 4];

      if (opcode == 0x8) {  // close
        sendFrame(index, 0x8, nullptr, 0);
        dropClient(index, now, "frame");
        return false;
      } else if (opcode == 0x9) {  // ping
        sendFrame(index, 0xA, payload, static_cast<uint16_t>(length));
      } else if (opcode == 0x1) {  // text
        payload[length] = 0;
        handleMessage(index, reinterpret_cast<const char*>(payload), now);
        if (!c.used) return false;
      }

      const uint16_t remain = c.rxLen - total;
      if (remain) memmove(c.rxBuf, c.rxBuf + total, remain);
      c.rxLen = remain;
    }
    return true;
  }

  void handleMessage(uint8_t index, const char* data, uint32_t now) {
    StaticJsonDocument<96> doc;
    if (deserializeJson(doc, data) != DeserializationError::Ok) return;

    const char* type = doc["t"] | "";
    if (!strcmp(type, "start")) {
      const char* game = doc["g"] | "2048";
      startGame(index, gameFromName(game), now);
    } else if (!strcmp(type, "join")) {
      joinGame(index);
    } else if (!strcmp(type, "move")) {
      movePlayer(index, doc["d"] | -1, now);
    } else if (!strcmp(type, "axis")) {
      axisPlayer(index, doc["x"] | 0, doc["y"] | 0);
    } else if (!strcmp(type, "pong")) {
      // 手柄回给应用层 ping 的 keepalive 也是 {t:"pong"}，没有 y 字段。
      // 不区分的话每 20 秒会把球拍强行拉回正中间一次。
      if (doc.containsKey("y")) {
        pongPlayer(index, doc["y"] | 0.5f, (doc["hit"] | 0) != 0);
      }
    } else if (!strcmp(type, "btn")) {
      buttonPlayer(index, doc["down"] | 1, now);
    } else if (!strcmp(type, "again")) {
      rematch(index, now);
    } else if (!strcmp(type, "exit")) {
      exitPlayer(index, now);
    } else if (!strcmp(type, "ping")) {
      sendText(index, "{\"t\":\"pong\"}");
    }
  }

  void dropClient(uint8_t index, uint32_t now, const char* why = "idle") {
    WsClient& c = clients_[index];
    if (!c.used || c.dropping) return;
    c.dropping = true;
    const int8_t slot = c.slot;

    // 带上断开原因，手机端弹窗能直接看到是空闲超时还是发送失败
    if (c.handshaken) sendFrame(index, 0x8, reinterpret_cast<const uint8_t*>(why),
                                strlen(why));
    c.client.stop();
    c.used = false;
    c.handshaken = false;
    c.rxLen = 0;
    c.slot = -1;
    c.host = false;

    if (slot == 0) {
      notifyHostExit(now);
      stopSession();
    } else if (slot == 1) {
      session_.p[1].joined = false;
      session_.p[1].client = -1;
      if (session_.game != kGame2048) setGamePlayers(session_.game, 1);
      // 人走光了就收掉这一局，否则屏幕会一直停在「等待玩家加入」
      if (playerCount() == 0) {
        stopSession();
      } else if (session_.active && !session_.ended) {
        broadcastState();
      }
    }
  }

  bool sendFrame(uint8_t index, uint8_t opcode, const uint8_t* data,
                 uint16_t length) {
    WsClient& c = clients_[index];
    if (!c.used || !c.handshaken) return false;
    if (!c.client.connected()) {
      dropClient(index, millis(), "send");
      return false;
    }

    uint8_t header[4];
    uint8_t headerLen = 2;
    header[0] = static_cast<uint8_t>(0x80 | opcode);
    if (length < 126) {
      header[1] = static_cast<uint8_t>(length);
    } else {
      header[1] = 126;
      header[2] = static_cast<uint8_t>(length >> 8);
      header[3] = static_cast<uint8_t>(length & 0xFF);
      headerLen = 4;
    }
    // 套接字设了 200ms 发送超时（见 adopt）：对端不再 ACK 时 write 会返回不足
    // 字节数而不是一直阻塞，这里据此把死连接甩掉，避免拖死主循环。
    if (c.client.write(header, headerLen) != headerLen ||
        (length && c.client.write(data, length) != length)) {
      dropClient(index, millis(), "send");
      return false;
    }
    return true;
  }

  bool sendText(uint8_t index, const String& payload) {
    return sendFrame(index, 0x1,
                     reinterpret_cast<const uint8_t*>(payload.c_str()),
                     static_cast<uint16_t>(payload.length()));
  }

  bool sendText(uint8_t index, const char* payload) {
    return sendFrame(index, 0x1,
                     reinterpret_cast<const uint8_t*>(payload),
                     static_cast<uint16_t>(strlen(payload)));
  }

  // ---- 游戏会话 ----

  void startGame(uint8_t index, uint8_t game, uint32_t now) {
    if (session_.active && !session_.ended) {
      // 已有对局：在局内就同步状态，否则提示稍后再来
      if (clients_[index].slot >= 0) {
        sendState(index);
      } else {
        sendText(index, "{\"t\":\"full\",\"reason\":\"busy\"}");
      }
      return;
    }

    stopSession();
    session_.active = true;
    session_.ended = false;
    session_.game = game;
    session_.winner = 0;
    lastGameBroadcast_ = now;

    session_.p[0].joined = true;
    session_.p[0].client = static_cast<int8_t>(index);
    if (game == kGame2048) {
      boards_[0].reset();
    } else {
      resetGame(game, 1, now);
    }

    clients_[index].slot = 0;
    clients_[index].host = true;
    sendJoined(index, "host", 1);
    broadcastState();
  }

  void joinGame(uint8_t index) {
    WsClient& c = clients_[index];
    if (c.slot >= 0) {
      sendJoined(index, c.slot == 0 ? "host" : "guest",
                 static_cast<uint8_t>(c.slot + 1));
      sendState(index);
      return;
    }
    if (!session_.active || session_.ended) {
      sendText(index, "{\"t\":\"full\",\"reason\":\"no_game\"}");
      return;
    }
    if (session_.p[1].joined) {
      sendText(index, "{\"t\":\"full\",\"reason\":\"full\"}");
      return;
    }

    session_.p[1].joined = true;
    session_.p[1].client = static_cast<int8_t>(index);
    c.slot = 1;
    c.host = false;

    if (session_.game == kGame2048) {
      boards_[1].reset();
    } else {
      // 两人到齐才开打，重置成干净的开局
      resetGame(session_.game, 2, millis());
      lastGameBroadcast_ = millis();
    }

    sendJoined(index, "guest", 2);
    broadcastState();
  }

  void movePlayer(uint8_t index, int dir, uint32_t now) {
    const int8_t slot = clients_[index].slot;
    if (slot < 0 || !session_.active || session_.ended) return;
    if (session_.game != kGame2048) return;
    if (dir < 0 || dir > 3) return;

    g2048::Board& board = boards_[slot];
    if (board.status != g2048::kPlaying) return;
    if (!board.move(static_cast<uint8_t>(dir))) return;

    broadcastState();
    if (board.status == g2048::kWin) {
      endGame(kReasonWin, static_cast<uint8_t>(slot + 1), now);
      return;
    }

    bool anyAlive = false;
    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      if (session_.p[i].joined &&
          boards_[i].status == g2048::kPlaying) {
        anyAlive = true;
      }
    }
    if (!anyAlive) {
      // 只有一个人玩时死亡没有胜者，避免显示成自己赢
      const uint8_t winner = playerCount() >= 2 ? bestScoreSlot() : 0;
      endGame(kReasonDead, winner, now);
    }
  }

  // 摇杆轴输入（-1/0/1）：坦克用来移动
  void axisPlayer(uint8_t index, int x, int y) {
    const int8_t slot = clients_[index].slot;
    if (slot < 0 || !session_.active || session_.ended) return;
    if (x < -1) x = -1;
    if (x > 1) x = 1;
    if (y < -1) y = -1;
    if (y > 1) y = 1;
    const int8_t ax = static_cast<int8_t>(x);
    const int8_t ay = static_cast<int8_t>(y);
    switch (session_.game) {
      case kGameTank: tank_.setInput(slot, ax, ay); break;
      default: break;
    }
  }

  // 沙狐球手柄：y 是球拍绝对位置（0 上 / 1 下），hit=1 表示按了「出手打」
  void pongPlayer(uint8_t index, float y, bool hit) {
    const int8_t slot = clients_[index].slot;
    if (slot < 0 || !session_.active || session_.ended) return;
    if (session_.game != kGamePong) return;
    pong_.setPaddle(static_cast<uint8_t>(slot), y);
    if (hit) pong_.strike(static_cast<uint8_t>(slot), millis());
  }

  void buttonPlayer(uint8_t index, int down, uint32_t now) {
    const int8_t slot = clients_[index].slot;
    if (slot < 0 || !session_.active || session_.ended) return;
    switch (session_.game) {
      case kGameTank:
        tank_.setFire(static_cast<uint8_t>(slot), down != 0);
        break;
      default:
        restartPlayer(index);
        break;
    }
  }

  // 一局结束后，任意一位玩家点「再来」就重开（双方都留在手柄里）
  void rematch(uint8_t index, uint32_t now) {
    if (clients_[index].slot < 0) return;
    if (!session_.active || !session_.ended || session_.game == kGame2048) {
      return;
    }
    session_.ended = false;
    session_.winner = 0;
    session_.endedAt = 0;
    lastGameBroadcast_ = now;
    resetGame(session_.game, playerCount(), now);
    broadcastState();
  }

  // 2048：右手机械按钮重开自己的棋盘（卡死后点一下可以继续）
  void restartPlayer(uint8_t index) {
    const int8_t slot = clients_[index].slot;
    if (slot < 0 || !session_.active || session_.ended) return;
    if (session_.game != kGame2048) return;
    boards_[slot].reset();
    broadcastState();
  }

  void exitPlayer(uint8_t index, uint32_t now) {
    WsClient& c = clients_[index];
    if (c.slot == 0) {
      notifyHostExit(now);
      stopSession();
      sendText(index, "{\"t\":\"bye\"}");
    } else if (c.slot == 1) {
      session_.p[1].joined = false;
      session_.p[1].client = -1;
      c.slot = -1;
      c.host = false;
      setGamePlayers(session_.game, 1);
      sendText(index, "{\"t\":\"bye\"}");
      // 人走光了就收掉这一局，否则屏幕会一直停在「等待玩家加入」
      if (playerCount() == 0) {
        stopSession();
      } else if (session_.active && !session_.ended) {
        broadcastState();
      }
    }
  }

  void endGame(uint8_t reason, uint8_t winner, uint32_t now) {
    if (!session_.active || session_.ended) return;
    session_.ended = true;
    session_.reason = reason;
    session_.winner = winner;
    session_.endedAt = now;
    broadcastEnded();
  }

  // 主机离开：正在打就按主机退出结算，已经结束就补发一次通知
  void notifyHostExit(uint32_t now) {
    if (!session_.active) return;
    if (!session_.ended) {
      endGame(kReasonHostExit, 0, now);
    } else {
      session_.reason = kReasonHostExit;
      broadcastEnded();
    }
  }

  // 结果画面挂太久没人再来，通知两端并收起对局
  void closeSession() {
    session_.reason = kReasonClosed;
    broadcastEnded();
    // 等满一分钟还没人「再来」：把连接也收掉，别让手机端空吊着等超时
    for (uint8_t i = 0; i < kMaxClients; i++) {
      WsClient& c = clients_[i];
      if (!c.used) continue;
      sendFrame(i, 0x8, nullptr, 0);  // WebSocket close 帧
      c.client.stop();
      c.used = false;
      c.handshaken = false;
      c.rxLen = 0;
    }
    stopSession();
  }

  void stopSession() {
    for (uint8_t i = 0; i < kMaxClients; i++) {
      clients_[i].slot = -1;
      clients_[i].host = false;
    }
    session_.active = false;
    session_.ended = false;
    session_.game = kGame2048;
    session_.winner = 0;
    session_.reason = kReasonWin;
    session_.endedAt = 0;
    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      session_.p[i].joined = false;
      session_.p[i].client = -1;
      memset(boards_[i].tiles, 0, sizeof(boards_[i].tiles));
      boards_[i].score = 0;
      boards_[i].status = g2048::kPlaying;
    }
    tank_.reset(0, millis());
    pong_.reset(0, millis());
  }

  void resetGame(uint8_t game, uint8_t players, uint32_t now) {
    switch (game) {
      case kGameTank: tank_.reset(players, now); break;
      case kGamePong: pong_.reset(players, now); break;
      default: break;
    }
  }

  void setGamePlayers(uint8_t game, uint8_t players) {
    switch (game) {
      case kGameTank: tank_.setPlayers(players); break;
      case kGamePong: pong_.setPlayers(players); break;
      default: break;
    }
  }

  static uint8_t gameFromName(const char* name) {
    if (!name) return kGame2048;
    if (!strcmp(name, "tank")) return kGameTank;
    if (!strcmp(name, "pong")) return kGamePong;
    return kGame2048;
  }

  uint8_t bestScoreSlot() const {
    uint32_t best = 0;
    uint8_t slot = 0;
    bool tie = false;
    bool found = false;
    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      if (!session_.p[i].joined) continue;
      const uint32_t score = boards_[i].score;
      if (!found || score > best) {
        best = score;
        slot = i;
        tie = false;
        found = true;
      } else if (score == best) {
        tie = true;
      }
    }
    return tie ? 0 : static_cast<uint8_t>(slot + 1);
  }

  const char* reasonText() const {
    switch (session_.reason) {
      case kReasonDead:
        return "dead";
      case kReasonHostExit:
        return "host_exit";
      case kReasonClosed:
        return "closed";
      default:
        return "win";
    }
  }

  void broadcastState() {
    for (uint8_t i = 0; i < kMaxClients; i++) {
      if (clients_[i].used && clients_[i].handshaken && clients_[i].slot >= 0) {
        sendState(i);
      }
    }
  }

  void broadcastEnded() {
    StaticJsonDocument<96> doc;
    doc["t"] = "ended";
    doc["reason"] = reasonText();
    doc["winner"] = session_.winner;
    String payload;
    serializeJson(doc, payload);
    for (uint8_t i = 0; i < kMaxClients; i++) {
      if (clients_[i].used && clients_[i].handshaken && clients_[i].slot >= 0) {
        sendText(i, payload);
      }
    }
  }

  const char* gameText() const {
    switch (session_.game) {
      case kGameTank: return "tank";
      case kGamePong: return "pong";
      default: return "2048";
    }
  }

  void sendJoined(uint8_t index, const char* role, uint8_t p) {
    StaticJsonDocument<128> doc;
    doc["t"] = "joined";
    doc["role"] = role;
    doc["p"] = p;
    doc["game"] = gameText();
    String payload;
    serializeJson(doc, payload);
    sendText(index, payload);
  }

  void sendState(uint8_t index) {
    const int8_t slot = clients_[index].slot;
    if (slot < 0) return;

    StaticJsonDocument<512> doc;
    doc["t"] = "state";
    doc["game"] = gameText();
    doc["phase"] = session_.ended ? "ended" : "playing";
    doc["p"] = slot + 1;
    doc["players"] = playerCount();
    if (session_.ended) {
      doc["winner"] = session_.winner;
      doc["reason"] = reasonText();
    }

    if (session_.game == kGameTank) {
      doc["waiting"] = playerCount() < 2;
      JsonArray hp = doc.createNestedArray("hp");
      JsonArray px = doc.createNestedArray("x");
      JsonArray py = doc.createNestedArray("y");
      JsonArray base = doc.createNestedArray("base");
      for (uint8_t i = 0; i < kMaxPlayers; i++) {
        hp.add(tank_.hp(i));
        px.add(tank_.pixelX(i));
        py.add(tank_.pixelY(i));
        base.add(tank_.baseAlive(i) ? 1 : 0);
      }
    } else if (session_.game == kGamePong) {
      doc["waiting"] = playerCount() < 2;
      JsonArray score = doc.createNestedArray("score");
      score.add(pong_.score(0));
      score.add(pong_.score(1));
    } else {
      const g2048::Board& board = boards_[slot];
      doc["score"] = board.score;
      doc["status"] = board.status;
      JsonArray tiles = doc.createNestedArray("board");
      for (uint8_t i = 0; i < g2048::kSize * g2048::kSize; i++) {
        tiles.add(tileExponent(board.tiles[i]));
      }
    }

    String payload;
    serializeJson(doc, payload);
    sendText(index, payload);
  }

  static uint8_t tileExponent(uint16_t value) {
    uint8_t exponent = 0;
    while (value > 1) {
      value >>= 1;
      exponent++;
    }
    return value ? exponent : 0;
  }

  WsClient clients_[kMaxClients];
  Session session_;
  g2048::Board boards_[kMaxPlayers];
  tank::Game tank_;
  pong::Game pong_;
  Display* display_ = nullptr;
  uint32_t lastGameBroadcast_ = 0;
  bool started_ = false;
};
