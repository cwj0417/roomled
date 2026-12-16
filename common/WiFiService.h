#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <DNSServer.h>
#include "CommonSettings.h"

// 简化版联网流程：
//   有凭据 -> STA 连接（12 秒超时）-> 成功则联网
//   无凭据/超时 -> 开热点 <apPrefix>XXXX，手机连上即可打开设置页
class WiFiService {
 public:
  enum class Mode { Idle, Connecting, Sta, Ap };

  // allowPowerSave 默认 true（开启 modem sleep）：
  //   开 = 25~40mA，关 = 90~130mA，是整机功耗最大的一项
  //   代价是单次 TCP 往返增加 0~300ms（DTIM 周期）
  // 对时序敏感的工程（点阵屏等）可显式传 false 换取响应速度
  void begin(const CommonSettings& settings, const String& hostname,
             const String& apPrefix, bool allowPowerSave = true) {
    hostname_ = hostname;
    apPrefix_ = apPrefix;
    allowPowerSave_ = allowPowerSave;
    staSsid_ = settings.wifiSsid;
    staPwd_ = settings.wifiPwd;

    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(allowPowerSave);
    WiFi.setHostname(hostname_.c_str());

    if (settings.wifiSsid.length() > 0) {
      Serial.printf("[wifi] connecting to '%s'\n", settings.wifiSsid.c_str());
      WiFi.begin(settings.wifiSsid.c_str(), settings.wifiPwd.c_str());
      mode_ = Mode::Connecting;
      stateSince_ = millis();
    } else {
      startAp();
    }
  }

  void update() {
    if (mode_ == Mode::Connecting) {
      if (WiFi.status() == WL_CONNECTED) {
        mode_ = Mode::Sta;
        networkUp_ = true;
        startMdns();
        Serial.printf("[wifi] connected, ip=%s\n", WiFi.localIP().toString().c_str());
      } else if (millis() - stateSince_ > 12000) {
        Serial.println("[wifi] connect timeout, starting setup AP");
        startAp();
      }
    } else if (mode_ == Mode::Sta) {
      if (WiFi.status() == WL_CONNECTED) {
        // 掉线期间 mDNS 可能已经跟着 netif 一起失效（射频重开、协议栈重建），
        // 不重新注册的话设备会一直「能 ping 通 IP，但 xxx.local 永远解析不出来」
        if (linkLost_) {
          linkLost_ = false;
          startMdns();
          Serial.printf("[wifi] back online, ip=%s\n",
                        WiFi.localIP().toString().c_str());
        }
        reconnectTries_ = 0;
      } else if (millis() - lastReconnect_ > 15000) {
        linkLost_ = true;
        lastReconnect_ = millis();
        if (++reconnectTries_ < 4) {
          Serial.println("[wifi] lost connection, reconnecting...");
          WiFi.reconnect();
        } else {
          // 连续几次都回不来，说明射频/协议栈已经卡死（实测表现为点阵屏照常跑、
          // 但局域网里彻底找不到设备），整块 WiFi 关掉重开一次
          reconnectTries_ = 0;
          Serial.println("[wifi] radio stuck, hard reset");
          restartRadio();
        }
      }
    } else if (mode_ == Mode::Ap) {
      dns_.processNextRequest();
    }
  }

  // 网络第一次可用时返回一次 true，用于启动 Web 服务 / 对时
  bool consumeNetworkUp() {
    bool value = networkUp_;
    networkUp_ = false;
    return value;
  }

  Mode mode() const { return mode_; }
  String apSsid() const { return apSsid_; }
  String hostname() const { return hostname_; }

  String ip() const {
    if (mode_ == Mode::Sta) return WiFi.localIP().toString();
    if (mode_ == Mode::Ap) return WiFi.softAPIP().toString();
    return "-";
  }

 private:
  void startAp() {
    apSsid_ = apPrefix_ + chipSuffix();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(apSsid_.c_str());
    dns_.start(53, "*", WiFi.softAPIP());
    startMdns();

    mode_ = Mode::Ap;
    networkUp_ = true;
    Serial.printf("[wifi] setup AP '%s', open http://%s\n", apSsid_.c_str(),
                  WiFi.softAPIP().toString().c_str());
  }

  // 彻底重开射频：先关 WiFi 再按原凭据连一次。只用于 reconnect() 连续失败的场景。
  void restartRadio() {
    if (staSsid_.length() == 0) return;
    // 必须显式收掉 mDNS：射频重开后 netif 是新的，旧 responder 已经名存实亡，
    // 留在那里会让 xxx.local 彻底解析不出来（只剩 IP 能通）
    MDNS.end();
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
    delay(200);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(allowPowerSave_);
    WiFi.setHostname(hostname_.c_str());
    WiFi.begin(staSsid_.c_str(), staPwd_.c_str());
    stateSince_ = millis();
    lastReconnect_ = millis();
    linkLost_ = true;  // 连上后由 update() 重新注册 mDNS
  }

  // 允许重复调用：先收掉旧的 responder 再注册，用于断线 / 射频重开后的恢复
  void startMdns() {
    MDNS.end();
    if (MDNS.begin(hostname_.c_str())) {
      MDNS.addService("http", "tcp", 80);
      Serial.printf("[wifi] mdns %s.local ready\n", hostname_.c_str());
    } else {
      Serial.println("[wifi] mdns start failed");
    }
  }

  String chipSuffix() {
    uint64_t mac = ESP.getEfuseMac();
    char buffer[5];
    snprintf(buffer, sizeof(buffer), "%04X", static_cast<uint16_t>(mac & 0xFFFF));
    return String(buffer);
  }

  Mode mode_ = Mode::Idle;
  unsigned long stateSince_ = 0;
  unsigned long lastReconnect_ = 0;
  uint8_t reconnectTries_ = 0;
  bool linkLost_ = false;
  bool networkUp_ = false;
  bool allowPowerSave_ = true;
  String staSsid_;
  String staPwd_;
  String hostname_ = "device";
  String apPrefix_ = "Device-";
  String apSsid_;
  DNSServer dns_;
};
