#pragma once

#include <Arduino.h>
#include <Preferences.h>

// roomled / epaper 共用的配置项
struct CommonSettings {
  bool use24h = true;
  String timeZone = "Asia/Shanghai";
  String ntpServer = "ntp.aliyun.com";
  String cachedTz;
  String cachedPosix;
  String wifiSsid;
  String wifiPwd;
};

inline void loadCommonSettings(Preferences& prefs, CommonSettings& settings) {
  settings.use24h = prefs.getBool("use24h", settings.use24h);
  settings.timeZone = prefs.getString("tz", settings.timeZone);
  settings.ntpServer = prefs.getString("ntp", settings.ntpServer);
  settings.cachedTz = prefs.getString("cachedTz", settings.cachedTz);
  settings.cachedPosix = prefs.getString("cachedPosix", settings.cachedPosix);
  settings.wifiSsid = prefs.getString("wifiSsid", settings.wifiSsid);
  settings.wifiPwd = prefs.getString("wifiPwd", settings.wifiPwd);
}

inline void saveCommonSettings(Preferences& prefs, const CommonSettings& settings) {
  prefs.putBool("use24h", settings.use24h);
  prefs.putString("tz", settings.timeZone);
  prefs.putString("ntp", settings.ntpServer);
  prefs.putString("cachedTz", settings.cachedTz);
  prefs.putString("cachedPosix", settings.cachedPosix);
  prefs.putString("wifiSsid", settings.wifiSsid);
  prefs.putString("wifiPwd", settings.wifiPwd);
}
