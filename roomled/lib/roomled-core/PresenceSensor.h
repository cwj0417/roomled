#pragma once

#include <Arduino.h>

// HLK-LD2410 24GHz 人体存在雷达（UART 256000 8N1 + OUT 引脚）。
// 模块持续上报目标状态帧，两种常见帧头都兼容：
//   F4 F3 F2 F1 | LEN(2, 小端) | 02 AA <state> ... | F8 F7 F6 F5
//   FD FC FB FA | LEN(2, 小端) | 02 AA <state> ... | 04 03 02 01
// state：0 无人，1 运动，2 静止，3 运动 + 静止。
class PresenceSensor {
 public:
  void begin(int rxPin, int txPin, int outPin, int powerPin = -1) {
    outPin_ = outPin;
    rxPin_ = rxPin;
    txPin_ = txPin;
    powerPin_ = powerPin;
    // 雷达 5V 走高边开关：上电前先把电源脚拉低，避免开机瞬间随机导通
    if (powerPin_ >= 0) {
      pinMode(powerPin_, OUTPUT);
      digitalWrite(powerPin_, LOW);
    }
    pinMode(outPin_, INPUT);
    enabled_ = false;
    // 有独立电源脚时不在这里默认开启，交给主循环按“按需供电”策略决定
    if (powerPin_ < 0) setEnabled(true);
  }

  // 雷达按需供电：不需要检测时先关串口、把信号脚置高阻，再切断 5V。
  // 断电时 UART/OUT 若仍被驱动，会经雷达内部 ESD 二极管倒灌供电，所以必须置高阻。
  void setEnabled(bool on) {
    if (on == enabled_) return;
    enabled_ = on;
    if (on) {
      pinMode(outPin_, INPUT_PULLDOWN);
      if (powerPin_ >= 0) {
        digitalWrite(powerPin_, HIGH);
        // LD2410 上电约 1 秒后才出帧，这里先记时间，update() 到点再开串口
        powerOnAt_ = millis() ? millis() : 1;
        serialStarted_ = false;
      } else {
        startSerial();
      }
    } else {
      serial_.end();
      serialStarted_ = false;
      pinMode(rxPin_, INPUT);
      pinMode(txPin_, INPUT);
      // OUT 去掉内部下拉，避免断电期间经下拉把雷达内部拉出电流
      pinMode(outPin_, INPUT);
      if (powerPin_ >= 0) digitalWrite(powerPin_, LOW);
    }
    // 状态清零，重新开启后要等第一帧才算在线
    parse_ = Parse::Header;
    lastFrame_ = 0;
    targetState_ = 0;
    outHigh_ = false;
    movingDistance_ = 0;
    stillDistance_ = 0;
  }

  bool enabled() const { return enabled_; }

  void update() {
    if (!enabled_) return;
    if (!serialStarted_) {
      // 等雷达上电启动完成，太早开串口会漏掉前几帧、也可能读到杂波
      if (millis() - powerOnAt_ < 1000) return;
      startSerial();
    }
    while (serial_.available() > 0) {
      feed(static_cast<uint8_t>(serial_.read()));
    }
    outHigh_ = digitalRead(outPin_) == HIGH;
  }

  // UART 有数据时以目标状态为准，收不到帧时退回 OUT 引脚
  bool present() const { return alive() ? targetState_ != 0 : outHigh_; }

  // 是否检测到正在运动的人（状态 1 = 运动，状态 3 = 运动 + 静止）
  bool moving() const {
    return alive() && (targetState_ == 1 || targetState_ == 3);
  }

  // 是否检测到静止的人（状态 2 = 静止，状态 3 = 运动 + 静止）
  bool stationary() const {
    return alive() && (targetState_ == 2 || targetState_ == 3);
  }

  // 运动目标 / 静止目标距离（cm，雷达按类别各报一个，不代表人数）
  uint16_t movingDistance() const { return movingDistance_; }
  uint16_t stillDistance() const { return stillDistance_; }

  // 是否还在持续收到雷达帧；长时间收不到说明雷达没接或没工作
  bool alive() const {
    return enabled_ && lastFrame_ != 0 && millis() - lastFrame_ < 5000;
  }

 private:
  void startSerial() {
    serial_.begin(256000, SERIAL_8N1, rxPin_, txPin_);
    serialStarted_ = true;
    parse_ = Parse::Header;
  }

  enum class Parse : uint8_t {
    Header,
    LengthLow,
    LengthHigh,
    Data,
    Tail,
  };

  void feed(uint8_t b) {
    switch (parse_) {
      case Parse::Header:
        hdr_[0] = hdr_[1];
        hdr_[1] = hdr_[2];
        hdr_[2] = hdr_[3];
        hdr_[3] = b;
        if ((hdr_[0] == 0xF4 && hdr_[1] == 0xF3 && hdr_[2] == 0xF2 &&
             hdr_[3] == 0xF1) ||
            (hdr_[0] == 0xFD && hdr_[1] == 0xFC && hdr_[2] == 0xFB &&
             hdr_[3] == 0xFA)) {
          length_ = 0;
          count_ = 0;
          tailIndex_ = 0;
          parse_ = Parse::LengthLow;
        }
        break;
      case Parse::LengthLow:
        length_ = b;
        parse_ = Parse::LengthHigh;
        break;
      case Parse::LengthHigh:
        length_ |= static_cast<uint16_t>(b) << 8;
        parse_ = (length_ == 0 || length_ > sizeof(buffer_)) ? Parse::Header
                                                             : Parse::Data;
        break;
      case Parse::Data:
        buffer_[count_++] = b;
        if (count_ >= length_) parse_ = Parse::Tail;
        break;
      case Parse::Tail:
        // 长度已知，帧尾 4 字节直接跳过
        if (++tailIndex_ >= 4) {
          handleFrame();
          parse_ = Parse::Header;
        }
        break;
    }
  }

  void handleFrame() {
    lastFrame_ = millis() ? millis() : 1;
    // 0x02 = 普通模式目标帧，0x01 = 工程模式目标帧，状态字节都在第 3 个位置
    if (length_ >= 3 && (buffer_[0] == 0x02 || buffer_[0] == 0x01) &&
        buffer_[1] == 0xAA) {
      targetState_ = buffer_[2];
      // 普通帧才带距离字段：运动距离、运动能量、静止距离、静止能量
      if (buffer_[0] == 0x02 && length_ >= 11) {
        movingDistance_ =
            static_cast<uint16_t>(buffer_[3] | (buffer_[4] << 8));
        stillDistance_ =
            static_cast<uint16_t>(buffer_[6] | (buffer_[7] << 8));
      }
    }
  }

  HardwareSerial serial_{1};
  uint8_t buffer_[64];
  uint8_t hdr_[4] = {0, 0, 0, 0};
  uint16_t length_ = 0;
  uint8_t count_ = 0;
  uint8_t tailIndex_ = 0;
  Parse parse_ = Parse::Header;
  uint8_t targetState_ = 0;
  uint16_t movingDistance_ = 0;
  uint16_t stillDistance_ = 0;
  uint32_t lastFrame_ = 0;
  int outPin_ = -1;
  int rxPin_ = -1;
  int txPin_ = -1;
  int powerPin_ = -1;
  uint32_t powerOnAt_ = 0;
  bool serialStarted_ = false;
  bool enabled_ = false;
  bool outHigh_ = false;
};
