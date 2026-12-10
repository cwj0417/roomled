#pragma once

#include <Arduino.h>

// 睡觉提醒状态机：到点后按雷达状态决定屏幕怎么显示。
//   有人移动          -> 睡眠场景，计时重置
//   有人静止 / 无人   -> 30 秒后进入 2 分钟倒计时，倒完关屏
//   人睡着时倒完      -> 锁定关屏，移动也不再唤醒
//   房间无人时倒完    -> 只关屏，人回来重新点亮
class SleepMode {
 public:
  enum class Phase : uint8_t { Idle, Scene, Countdown, Off };

  static constexpr uint32_t STATIONARY_DELAY_MS = 30000;
  static constexpr uint32_t COUNTDOWN_MS = 120000;
  // 当前分钟是否处在 [start, end) 内，支持跨越午夜；start == end 视为全天
  static bool inWindow(int minuteOfDay, uint16_t startMinute,
                       uint16_t endMinute) {
    if (minuteOfDay < 0 || startMinute >= 24 * 60 || endMinute >= 24 * 60) {
      return false;
    }
    if (startMinute == endMinute) return true;
    if (startMinute > endMinute) {
      return minuteOfDay >= startMinute || minuteOfDay < endMinute;
    }
    return minuteOfDay >= startMinute && minuteOfDay < endMinute;
  }

  // active = 已到提醒时间且雷达在线；雷达掉线时应传 false，保持普通显示
  Phase update(bool active, bool present, bool moving, uint32_t now) {
    if (!active) {
      phase_ = Phase::Idle;
      stationarySinceValid_ = false;
      countdownActive_ = false;
      latchedOff_ = false;
      emptyOff_ = false;
      return phase_;
    }

    // 倒计时结束后永久关屏，移动也不再唤醒
    if (latchedOff_) {
      phase_ = Phase::Off;
      return phase_;
    }

    // 房间无人导致的关屏：人回来就重新点亮
    if (emptyOff_) {
      if (!present) {
        phase_ = Phase::Off;
        return phase_;
      }
      emptyOff_ = false;
    }

    if (present && moving) {
      // 有人在动就保持睡眠场景，静止计时和倒计时全部重来
      phase_ = Phase::Scene;
      stationarySinceValid_ = false;
      countdownActive_ = false;
      return phase_;
    }

    // 有人静止或房间无人：都走 30 秒等待 + 2 分钟倒计时，倒完才关屏
    if (!countdownActive_) {
      if (!stationarySinceValid_) {
        stationarySince_ = now;
        stationarySinceValid_ = true;
      }
      if (now - stationarySince_ >= STATIONARY_DELAY_MS) {
        countdownActive_ = true;
        countdownStart_ = now;
        phase_ = Phase::Countdown;
      } else {
        phase_ = Phase::Scene;
      }
      return phase_;
    }

    if (now - countdownStart_ >= COUNTDOWN_MS) {
      phase_ = Phase::Off;
      countdownActive_ = false;
      stationarySinceValid_ = false;
      // 人睡着时锁定，翻身不再亮屏；房间无人时只关屏，人回来还能点亮
      if (present) {
        latchedOff_ = true;
      } else {
        emptyOff_ = true;
      }
      return phase_;
    }

    phase_ = Phase::Countdown;
    return phase_;
  }

  Phase phase() const { return phase_; }

  // 倒计时结束后是否已锁定关屏（移动不再唤醒）
  bool latchedOff() const { return latchedOff_; }

  // 倒计时剩余秒数（向上取整，显示从 2:00 走到 0:00）
  int countdownSeconds(uint32_t now) const {
    if (!countdownActive_) return 0;
    const uint32_t elapsed = now - countdownStart_;
    if (elapsed >= COUNTDOWN_MS) return 0;
    return static_cast<int>((COUNTDOWN_MS - elapsed + 999) / 1000);
  }

  // 连续静止了多久（毫秒），用于画面闭眼和出现 zzz
  uint32_t stationaryMs(uint32_t now) const {
    return stationarySinceValid_ ? now - stationarySince_ : 0;
  }

 private:
  Phase phase_ = Phase::Idle;
  bool stationarySinceValid_ = false;
  bool countdownActive_ = false;
  bool latchedOff_ = false;
  bool emptyOff_ = false;
  uint32_t stationarySince_ = 0;
  uint32_t countdownStart_ = 0;
};
