#pragma once

#include <Arduino.h>
#include <ezTime.h>
#include <functional>
#include "CommonSettings.h"

// 时间管理：NTP 对时 + Olson 时区解析 + POSIX 缓存
class TimeService {
 public:
  // 联网成功后调用一次；persist 用于把时区缓存写回 NVS
  void begin(CommonSettings& settings, std::function<void()> persist) {
    if (begun_) return;
    begun_ = true;
    settings_ = &settings;
    persist_ = persist;

    ezt::setServer(settings.ntpServer);
    applyTimezone(true);
    ezt::updateNTP();
  }

  // 设置页修改时间相关配置后调用
  void applySettings(CommonSettings& settings) {
    settings_ = &settings;
    if (!begun_) return;

    ezt::setServer(settings.ntpServer);
    if (settings.timeZone != currentTz_) {
      applyTimezone(true);
    }
    ezt::updateNTP();
  }

  // 用手机/电脑时间手动校准
  bool setEpoch(time_t epoch) {
    if (!begun_) return false;
    ezt::setTime(epoch);
    return true;
  }

  bool synced() const { return begun_ && ezt::timeStatus() == timeSet; }

  int hour() { return synced() ? tz_.hour() : -1; }
  int minute() { return synced() ? tz_.minute() : -1; }
  int second() { return synced() ? tz_.second() : -1; }
  int year() { return synced() ? tz_.year() : -1; }
  int month() { return synced() ? tz_.month() : -1; }
  int day() { return synced() ? tz_.day() : -1; }
  // 1=周日 ... 7=周六
  int weekday() { return synced() ? tz_.weekday() : -1; }

  // 本地小时序号：把本地墙上时间当作 UTC 求 epoch/3600。
  // 用于按本地整点分桶（跨时区/夏令时也保持“本地几点”稳定），未同步返回 0
  uint32_t localHourId() {
    if (!synced()) return 0;
    const time_t t = ezt::makeTime(
        static_cast<uint8_t>(tz_.hour()), static_cast<uint8_t>(tz_.minute()), 0,
        static_cast<uint8_t>(tz_.day()), static_cast<uint8_t>(tz_.month()),
        static_cast<uint16_t>(tz_.year()));
    if (t <= 0) return 0;
    return static_cast<uint32_t>(t / 3600);
  }

  String nowString() {
    if (!begun_ || ezt::timeStatus() != timeSet) return "--";
    return tz_.dateTime(settings_ && settings_->use24h ? "Y-m-d H:i:s" : "Y-m-d g:i:s A");
  }

 private:
  void applyTimezone(bool lookup) {
    if (!settings_) return;

    const String zone = settings_->timeZone;
    const bool hasCache =
        settings_->cachedTz == zone && settings_->cachedPosix.length() > 0;

    // 先用缓存，保证开机瞬间就是本地时间；有缓存时不再联网查询
    if (hasCache) {
      tz_.setPosix(settings_->cachedPosix.c_str());
      currentTz_ = zone;
      return;
    }

    if (!lookup) return;

    bool resolved = false;
    for (uint8_t attempt = 0; attempt < 2; attempt++) {
      if (tz_.setLocation(zone)) {
        resolved = true;
        break;
      }
      delay(300);
    }

    if (!resolved) {
      Serial.printf("[time] timezone '%s' lookup failed%s\n", zone.c_str(),
                    hasCache ? " (using cache)" : "");
      return;
    }

    const String posix = tz_.getPosix();
    if (posix.length() == 0) return;

    currentTz_ = zone;
    settings_->cachedTz = zone;
    settings_->cachedPosix = posix;
    if (persist_) persist_();
    Serial.printf("[time] timezone '%s' -> %s\n", zone.c_str(), posix.c_str());
  }

  Timezone tz_;
  CommonSettings* settings_ = nullptr;
  std::function<void()> persist_;
  String currentTz_;
  bool begun_ = false;
};
