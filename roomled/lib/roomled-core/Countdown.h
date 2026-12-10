#pragma once

#include <Arduino.h>

// 设置页手动倒计时：到点后板载 RGB 灯爆闪 30 秒，随后自动结束。
// 计时状态只保存在内存中，重启即取消。
class CountdownTimer {
 public:
  static constexpr uint32_t FLASH_MS = 30000;

  void start(uint16_t minutes, uint32_t now) {
    if (minutes == 0) return;
    durationMs_ = static_cast<uint32_t>(minutes) * 60000UL;
    startMs_ = now;
    running_ = true;
    flashing_ = false;
  }

  void stop() {
    running_ = false;
    flashing_ = false;
  }

  void update(uint32_t now) {
    if (!running_) return;
    if (!flashing_) {
      if (now - startMs_ >= durationMs_) {
        flashing_ = true;
        flashStart_ = now;
      }
      return;
    }
    if (now - flashStart_ >= FLASH_MS) stop();
  }

  bool running() const { return running_; }
  bool flashing() const { return flashing_; }

  // 本次倒计时的总秒数
  uint32_t totalSeconds() const { return durationMs_ / 1000; }

  // 倒计时剩余秒数（向上取整）；爆闪阶段返回 0
  uint32_t remainingSeconds(uint32_t now) const {
    if (!running_ || flashing_) return 0;
    const uint32_t elapsed = now - startMs_;
    if (elapsed >= durationMs_) return 0;
    return (durationMs_ - elapsed + 999) / 1000;
  }

 private:
  bool running_ = false;
  bool flashing_ = false;
  uint32_t startMs_ = 0;
  uint32_t flashStart_ = 0;
  uint32_t durationMs_ = 0;
};
