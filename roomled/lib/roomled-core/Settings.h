#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <CommonSettings.h>

// 主题编号：新增主题时在这里加一项，并在 WebPage 里补一个选项
enum RoomTheme : uint8_t {
  ROOM_THEME_CLOCK = 0,
  ROOM_THEME_MINECRAFT = 1,
  ROOM_THEME_CINNAMOROLL = 2,
  ROOM_THEME_PAW_PATROL = 3,
  ROOM_THEME_BARE = 4,
  ROOM_THEME_COUNT = 5,
};

// 随机挑一个与当前不同的主题
inline uint8_t randomOtherTheme(uint8_t current) {
  if (ROOM_THEME_COUNT <= 1) return 0;
  if (current >= ROOM_THEME_COUNT) current = 0;
  const uint8_t pick =
      static_cast<uint8_t>(esp_random() % (ROOM_THEME_COUNT - 1));
  return pick < current ? pick : static_cast<uint8_t>(pick + 1);
}

// 时间亮度表的一行：每天第 minute 分钟把亮度切到 brightness（0 = 关屏）
struct BrightnessSlot {
  uint16_t minute = 0;    // 0-1439
  uint8_t brightness = 0; // 0-MAX_BRIGHTNESS（120）
};

static constexpr uint8_t MAX_BRIGHTNESS_SLOTS = 8;

// 亮度硬上限：实测整机 120≈5W、255≈10W，限制在 120 以内控制功耗与发热
static constexpr uint8_t MAX_BRIGHTNESS = 120;

// RoomLED 专属配置 + 共用的 WiFi / 时间配置
struct SettingsData : CommonSettings {
  uint8_t brightness = 6;         // 0-MAX_BRIGHTNESS（120），默认低档位控制功耗
  uint8_t rotation = 0;           // 0 / 90 / 180 / 270
  uint8_t theme = ROOM_THEME_CLOCK;
  bool randomTheme = true;        // 每小时随机切换主题
  bool presenceEnabled = true;    // 雷达开关：开启后有人才点亮屏幕（LD2410）
  bool sleepReminderEnabled = true;      // 到点提醒睡觉（雷达联动）
  uint16_t sleepStartMinute = 21 * 60;   // 睡觉提醒开始时间
  uint16_t sleepEndMinute = 7 * 60;      // 睡觉提醒结束时间（起床时间）
  uint16_t sleepForceOffMinute = 23 * 60;  // 强制关机时间点，到点无条件关屏
  uint16_t countdownMinutes = 30;        // 设置页倒计时时长（分钟）
  uint16_t moveDebounceMs = 1000;        // 连续运动超过该时长才算"在动"
  bool wakeAlarmEnabled = false;         // 起床时间用板载 RGB 灯爆闪
  uint16_t alarmDebounceMs = 3000;       // 爆闪停止所需的持续运动时长
  uint8_t alarmBrightness = 96;          // 爆闪亮度 0-MAX_BRIGHTNESS（120）
  uint8_t alarmWindowMinutes = 10;       // 爆闪最长持续分钟数
  uint8_t wakeBrightness = 10;           // 起床时若屏幕为 0 亮度，切到该值

  bool swapBlueGreen = false;
  bool swapBlueRed = false;
  uint8_t driver = 0;             // HUB75 shift_driver
  uint32_t i2sSpeed = 8000000;    // 8M / 16M / 20M
  // 刷新率下限：调高会强制库降低色彩深度来换更高刷新率（重启生效）
  uint16_t minRefreshRate = 60;
  uint8_t ePin = 21;              // HUB75E 的 E 线（ESP32-S3 默认空闲脚）

  // 时间亮度表：到点执行一次亮度切换，之后仍可使用手动亮度
  BrightnessSlot brightnessSlots[MAX_BRIGHTNESS_SLOTS];
  uint8_t brightnessSlotCount = 0;
};

class Settings {
 public:
  static Settings& instance() {
    static Settings value;
    return value;
  }

  SettingsData& data() { return data_; }

  void load() {
    loadCommonSettings(prefs_, data_);

    data_.brightness = constrain(prefs_.getUChar("bright", data_.brightness),
                                 static_cast<uint8_t>(0), MAX_BRIGHTNESS);
    data_.rotation = prefs_.getUChar("rotation", data_.rotation);
    data_.theme = prefs_.getUChar("theme", data_.theme);
    data_.randomTheme = prefs_.getBool("randTheme", data_.randomTheme);
    data_.presenceEnabled = prefs_.getBool("presence", data_.presenceEnabled);
    data_.sleepReminderEnabled =
        prefs_.getBool("sleepOn", data_.sleepReminderEnabled);
    const uint16_t legacyStart =
        prefs_.getUShort("sleepMin", data_.sleepStartMinute);
    data_.sleepStartMinute = prefs_.getUShort("sleepStart", legacyStart);
    data_.sleepEndMinute = prefs_.getUShort("sleepEnd", data_.sleepEndMinute);
    data_.sleepForceOffMinute =
        prefs_.getUShort("sleepOff", data_.sleepForceOffMinute);
    data_.countdownMinutes =
        prefs_.getUShort("cdMin", data_.countdownMinutes);
    data_.moveDebounceMs = prefs_.getUShort("moveHold", data_.moveDebounceMs);
    data_.wakeAlarmEnabled =
        prefs_.getBool("wakeAlarm", data_.wakeAlarmEnabled);
    data_.alarmDebounceMs = prefs_.getUShort("alarmDb", data_.alarmDebounceMs);
    data_.alarmBrightness = constrain(
        prefs_.getUChar("alarmLv", data_.alarmBrightness),
        static_cast<uint8_t>(0), MAX_BRIGHTNESS);
    data_.alarmWindowMinutes =
        prefs_.getUChar("alarmWin", data_.alarmWindowMinutes);
    data_.wakeBrightness = constrain(
        prefs_.getUChar("wakeLv", data_.wakeBrightness),
        static_cast<uint8_t>(0), MAX_BRIGHTNESS);
    data_.swapBlueGreen = prefs_.getBool("swapBG", data_.swapBlueGreen);
    data_.swapBlueRed = prefs_.getBool("swapBR", data_.swapBlueRed);
    data_.driver = prefs_.getUChar("driver", data_.driver);
    data_.i2sSpeed = prefs_.getUInt("i2sSpeed", data_.i2sSpeed);
    data_.minRefreshRate = prefs_.getUShort("minRef", data_.minRefreshRate);
    data_.ePin = prefs_.getUChar("ePin", data_.ePin);

    // 时间亮度表存成 "分钟:亮度,分钟:亮度" 的字符串
    data_.brightnessSlotCount = 0;
    const String schedule = prefs_.getString("sched", "");
    int start = 0;
    while (start < static_cast<int>(schedule.length()) &&
           data_.brightnessSlotCount < MAX_BRIGHTNESS_SLOTS) {
      int comma = schedule.indexOf(',', start);
      if (comma < 0) comma = schedule.length();
      const String item = schedule.substring(start, comma);
      const int colon = item.indexOf(':');
      if (colon > 0) {
        const long minute = item.substring(0, colon).toInt();
        // 旧配置里可能存了超过上限的档位，夹紧到 MAX_BRIGHTNESS 而不是丢掉这一行
        const long brightness =
            constrain(item.substring(colon + 1).toInt(), 0L,
                      static_cast<long>(MAX_BRIGHTNESS));
        if (minute >= 0 && minute < 1440) {
          data_.brightnessSlots[data_.brightnessSlotCount++] = {
              static_cast<uint16_t>(minute), static_cast<uint8_t>(brightness)};
        }
      }
      start = comma + 1;
    }
  }

  void save() {
    saveCommonSettings(prefs_, data_);

    prefs_.putUChar("bright", data_.brightness);
    prefs_.putUChar("rotation", data_.rotation);
    prefs_.putUChar("theme", data_.theme);
    prefs_.putBool("randTheme", data_.randomTheme);
    prefs_.putBool("presence", data_.presenceEnabled);
    prefs_.putBool("sleepOn", data_.sleepReminderEnabled);
    prefs_.putUShort("sleepStart", data_.sleepStartMinute);
    prefs_.putUShort("sleepEnd", data_.sleepEndMinute);
    prefs_.putUShort("sleepOff", data_.sleepForceOffMinute);
    prefs_.putUShort("cdMin", data_.countdownMinutes);
    prefs_.putUShort("moveHold", data_.moveDebounceMs);
    prefs_.putBool("wakeAlarm", data_.wakeAlarmEnabled);
    prefs_.putUShort("alarmDb", data_.alarmDebounceMs);
    prefs_.putUChar("alarmLv", data_.alarmBrightness);
    prefs_.putUChar("alarmWin", data_.alarmWindowMinutes);
    prefs_.putUChar("wakeLv", data_.wakeBrightness);
    prefs_.putBool("swapBG", data_.swapBlueGreen);
    prefs_.putBool("swapBR", data_.swapBlueRed);
    prefs_.putUChar("driver", data_.driver);
    prefs_.putUInt("i2sSpeed", data_.i2sSpeed);
    prefs_.putUShort("minRef", data_.minRefreshRate);
    prefs_.putUChar("ePin", data_.ePin);

    String schedule;
    for (uint8_t i = 0; i < data_.brightnessSlotCount; i++) {
      if (i) schedule += ',';
      schedule += String(data_.brightnessSlots[i].minute);
      schedule += ':';
      schedule += String(data_.brightnessSlots[i].brightness);
    }
    prefs_.putString("sched", schedule);
  }

 private:
  Settings() { prefs_.begin("roomled", false); }

  Preferences prefs_;
  SettingsData data_;
};
