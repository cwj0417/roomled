#pragma once

#include <Arduino.h>
#include <Wire.h>

#include "themes/ThemeTypes.h"

// AHT20 + BMP280/BME280 组合模块（I2C）。
// AHT20 地址 0x38 提供温度和湿度；BMP280（0x76/0x77）提供气压。
// update() 是非阻塞的：先触发 AHT20 转换，轮询到测量完成后再读回，
// 每 2 秒刷新一次。
class EnvSensor {
 public:
  void begin(int sdaPin, int sclPin) {
    sdaPin_ = sdaPin;
    sclPin_ = sclPin;
    Wire.begin(sdaPin, sclPin);
    Wire.setClock(50000);
    delay(100);  // AHT20 上电稳定

    // AHT20：软复位 + 校准初始化
    ahtOk_ = initAht();

    // BMP280 / BME280：两种地址都试一下
    probeBmp();
    if (bmpAddr_ != 0) bmpOk_ = bmpInit();
    if (bmpOk_) bmpInitAt_ = millis();

    Serial.printf("[env] aht=%d bmpAddr=0x%02X bmpId=0x%02X bmpInit=%d\n",
                  ahtOk_, bmpAddr_, bmpId_, bmpOk_);
  }

  void update() {
    const uint32_t now = millis();

    if (state_ == State::WaitAht) {
      // AHT20 单次转换约 80ms：先等够时间再查状态。
      // 从 30ms 就开始轮询会把部分兼容芯片卡在忙状态（之后再不应答，只能断电恢复）
      if (now - waitStart_ < 90) return;
      if (now - lastPoll_ < 20) return;
      lastPoll_ = now;

      const uint8_t st = readReg(0x38, 0x71);
      lastAhtStatus_ = st;
      if (st == 0xFF || (st & 0x80)) {
        if (now - waitStart_ < 400) return;  // 最多再等 300ms
        ahtReadErr_++;
        ahtOk_ = false;
        nextAhtInit_ = now + 10000;
        state_ = State::Idle;
        data_.valid = false;
        logInvalid(false, false);
        return;
      }

      const bool aht = readAht();
      if (!aht) {
        ahtOk_ = false;
        nextAhtInit_ = now + 10000;
      }
      const bool bmp = bmpOk_ && readPressure();
      data_.valid = aht && bmp;
      if (data_.valid) {
        okReads_++;
      } else {
        logInvalid(aht, bmp);
      }
      state_ = State::Idle;
      return;
    }

    // Idle：每 2 秒一轮
    if (lastCycle_ != 0 && now - lastCycle_ < 2000) return;
    lastCycle_ = now;

    // AHT 自愈：软复位连续失败后 10 秒再试，避免把卡住的芯片越打越死
    if ((!ahtOk_ || !ahtRawOk_) &&
        (nextAhtInit_ == 0 || static_cast<int32_t>(now - nextAhtInit_) >= 0)) {
      if (ahtInitErrs_ > 0) recoverBus();
      ahtOk_ = initAht();
      if (ahtOk_) {
        ahtInitErrs_ = 0;
        nextAhtInit_ = 0;
      } else {
        ahtInitErrs_++;
        nextAhtInit_ = now + 10000;
      }
    }

    // BMP 自愈：只在配置丢失时重新初始化（bmpAddr_ 为 0 时重新探测地址）
    if (!bmpOk_) {
      if (bmpAddr_ == 0) probeBmp();
      if (bmpAddr_ != 0 && bmpInit()) {
        bmpOk_ = true;
        bmpInitAt_ = now;
      }
    }

    if (ahtOk_) {
      const uint8_t trigger[] = {0xAC, 0x33, 0x00};
      if (writeBytesErr(0x38, trigger, sizeof(trigger)) == 0) {
        state_ = State::WaitAht;
        waitStart_ = now;
        lastPoll_ = now;
        return;
      }
      // 芯片 NACK：先做总线恢复，等它重新上电稳定后再初始化
      ahtTriggerErr_++;
      ahtOk_ = false;
      nextAhtInit_ = now + 2000;
      recoverBus();
    }

    // AHT 不可用时仍单独读气压；初始化当拍要跳过，等一次转换完成再读
    if (bmpOk_ && (bmpInitAt_ == 0 || now - bmpInitAt_ >= 20)) {
      readPressure();
    }
    data_.valid = false;
    logInvalid(false, false);
  }

  const EnvReading& data() const { return data_; }

  // 以下仅供诊断接口读取
  bool ahtOk() const { return ahtOk_; }
  bool bmpOk() const { return bmpOk_; }
  uint8_t bmpAddr() const { return bmpAddr_; }
  uint8_t bmpId() const { return bmpId_; }
  uint8_t lastAhtStatus() const { return lastAhtStatus_; }
  bool ahtRawOk() const { return ahtRawOk_; }
  bool bmpRawOk() const { return bmpRawOk_; }
  uint32_t okReads() const { return okReads_; }
  uint32_t ahtTriggerErrs() const { return ahtTriggerErr_; }
  uint32_t ahtReadErrs() const { return ahtReadErr_; }
  uint32_t ahtInitErrs() const { return ahtInitErrs_; }
  uint32_t bmpReadErrs() const { return bmpReadErr_; }
  uint8_t bmpErrStep() const { return bmpErrStep_; }
  const uint8_t* bmpRaw() const { return bmpRaw_; }

 private:
  enum class State : uint8_t { Idle, WaitAht };

  static uint8_t writeBytesErr(uint8_t addr, const uint8_t* data,
                               size_t len) {
    Wire.beginTransmission(addr);
    for (size_t i = 0; i < len; i++) Wire.write(data[i]);
    return Wire.endTransmission();
  }

  // 复位并校准 AHT20
  static bool initAht() {
    const uint8_t reset = 0xBA;
    const uint8_t e1 = writeBytesErr(0x38, &reset, 1);
    delay(20);
    const uint8_t init[] = {0xBE, 0x08, 0x00};
    const uint8_t e2 = writeBytesErr(0x38, init, sizeof(init));
    delay(10);
    return e1 == 0 && e2 == 0;
  }

  // 在 0x76 / 0x77 上探测 BMP280(0x58) / BME280(0x60)
  void probeBmp() {
    bmpAddr_ = 0;
    bmpId_ = 0xFF;
    const uint8_t addrs[] = {0x76, 0x77};
    for (uint8_t i = 0; i < 2; i++) {
      const uint8_t id = readReg(addrs[i], 0xD0);
      if (id == 0x58 || id == 0x60) {
        bmpAddr_ = addrs[i];
        bmpId_ = id;
        return;
      }
    }
  }

  // 失败日志限流：每 30 秒最多一条，避免刷爆串口
  void logInvalid(bool aht, bool bmp) {
    const uint32_t now = millis();
    if (lastLog_ != 0 && now - lastLog_ < 30000) return;
    lastLog_ = now;
    Serial.printf(
        "[env] invalid aht=%d bmp=%d st=0x%02X ahtOk=%d bmpOk=%d "
        "rawA=%d rawB=%d tErr=%lu aErr=%lu iErr=%lu bErr=%lu\n",
        aht, bmp, lastAhtStatus_, ahtOk_, bmpOk_, ahtRawOk_, bmpRawOk_,
        static_cast<unsigned long>(ahtTriggerErr_),
        static_cast<unsigned long>(ahtReadErr_),
        static_cast<unsigned long>(ahtInitErrs_),
        static_cast<unsigned long>(bmpReadErr_));
  }

  // 软复位 + 读校准 + 配置为正常测量模式
  bool bmpInit() {
    if (bmpAddr_ == 0) return false;
    if (writeReg(bmpAddr_, 0xE0, 0xB6) != 0) return false;
    delay(10);
    if (!readCalibration()) return false;
    if (writeReg(bmpAddr_, 0xF5, 0x00) != 0) return false;
    if (writeReg(bmpAddr_, 0xF4, 0x27) != 0) return false;
    return true;
  }

  // I2C 总线被从机拉死后，手动打 9 个时钟再重启 Wire
  void recoverBus() {
    Wire.end();
    pinMode(sclPin_, OUTPUT);
    pinMode(sdaPin_, INPUT_PULLUP);
    for (uint8_t i = 0; i < 9; i++) {
      digitalWrite(sclPin_, LOW);
      delayMicroseconds(5);
      digitalWrite(sclPin_, HIGH);
      delayMicroseconds(5);
    }
    Wire.begin(sdaPin_, sclPin_);
    Wire.setClock(50000);
  }

  static uint8_t readReg(uint8_t addr, uint8_t reg) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission() != 0) return 0xFF;
    if (Wire.requestFrom(addr, static_cast<uint8_t>(1)) != 1) return 0xFF;
    return Wire.read();
  }

  static uint8_t writeReg(uint8_t addr, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission();
  }

  bool readAht() {
    if (Wire.requestFrom(static_cast<uint8_t>(0x38),
                         static_cast<uint8_t>(7)) != 7) {
      ahtReadErr_++;
      return false;
    }
    uint8_t b[7];
    for (uint8_t i = 0; i < 7; i++) b[i] = Wire.read();
    if (b[0] & 0x80) {  // 还在忙
      ahtReadErr_++;
      return false;
    }

    const uint32_t rawH =
        (static_cast<uint32_t>(b[1]) << 12) |
        (static_cast<uint32_t>(b[2]) << 4) | (b[3] >> 4);
    const uint32_t rawT =
        (static_cast<uint32_t>(b[3] & 0x0F) << 16) |
        (static_cast<uint32_t>(b[4]) << 8) | b[5];

    data_.humidity = rawH * 100.0f / 1048576.0f;
    data_.temperature = rawT * 200.0f / 1048576.0f - 50.0f;
    ahtRawOk_ = (b[1] | b[2] | b[3] | b[4] | b[5]) != 0;
    return ahtRawOk_;
  }

  bool readCalibration() {
    Wire.beginTransmission(bmpAddr_);
    Wire.write(0x88);
    if (Wire.endTransmission() != 0) return false;
    if (Wire.requestFrom(bmpAddr_, static_cast<uint8_t>(24)) != 24) return false;

    uint8_t c[24];
    for (uint8_t i = 0; i < 24; i++) c[i] = Wire.read();

    digT1_ = static_cast<uint16_t>(c[0] | (c[1] << 8));
    digT2_ = static_cast<int16_t>(c[2] | (c[3] << 8));
    digT3_ = static_cast<int16_t>(c[4] | (c[5] << 8));
    digP1_ = static_cast<uint16_t>(c[6] | (c[7] << 8));
    digP2_ = static_cast<int16_t>(c[8] | (c[9] << 8));
    digP3_ = static_cast<int16_t>(c[10] | (c[11] << 8));
    digP4_ = static_cast<int16_t>(c[12] | (c[13] << 8));
    digP5_ = static_cast<int16_t>(c[14] | (c[15] << 8));
    digP6_ = static_cast<int16_t>(c[16] | (c[17] << 8));
    digP7_ = static_cast<int16_t>(c[18] | (c[19] << 8));
    digP8_ = static_cast<int16_t>(c[20] | (c[21] << 8));
    digP9_ = static_cast<int16_t>(c[22] | (c[23] << 8));
    return true;
  }

  // 失败环节：1=无地址 2=写寄存器 NACK 3=读数据失败 4=复位默认值
  bool bmpFail(uint8_t step) {
    bmpReadErr_++;
    bmpErrStep_ = step;
    // 连续失败说明芯片被复位或掉线，下一轮重新初始化
    if (++bmpFailStreak_ >= 3) bmpOk_ = false;
    return false;
  }

  bool readPressure() {
    if (bmpAddr_ == 0) return bmpFail(1);
    Wire.beginTransmission(bmpAddr_);
    Wire.write(0xF7);
    if (Wire.endTransmission() != 0) return bmpFail(2);
    if (Wire.requestFrom(bmpAddr_, static_cast<uint8_t>(6)) != 6) {
      return bmpFail(3);
    }

    uint8_t b[6];
    for (uint8_t i = 0; i < 6; i++) b[i] = Wire.read();
    for (uint8_t i = 0; i < 6; i++) bmpRaw_[i] = b[i];
    // 0x80000/0x80000 是 BMP280 复位后的默认值（睡眠模式），说明芯片被复位过
    bmpRawOk_ = !(b[0] == 0x80 && b[1] == 0x00 && b[2] == 0x00 &&
                  b[3] == 0x80 && b[4] == 0x00 && b[5] == 0x00);
    if (!bmpRawOk_) {
      bmpOk_ = false;  // 配置已丢，必须重新初始化
      return bmpFail(4);
    }
    bmpFailStreak_ = 0;
    bmpErrStep_ = 0;

    const int32_t adcP = (static_cast<int32_t>(b[0]) << 12) |
                         (static_cast<int32_t>(b[1]) << 4) | (b[2] >> 4);
    const int32_t adcT = (static_cast<int32_t>(b[3]) << 12) |
                         (static_cast<int32_t>(b[4]) << 4) | (b[5] >> 4);

    compensateTemperature(adcT);
    const double pa = compensatePressure(adcP);
    if (pa <= 0.0) return false;
    data_.pressure = static_cast<float>(pa / 100.0);  // Pa -> hPa
    return true;
  }

  // Bosch 数据手册里的浮点补偿公式
  float compensateTemperature(int32_t adcT) {
    const double var1 = (adcT / 16384.0 - digT1_ / 1024.0) * digT2_;
    const double var2 = (adcT / 131072.0 - digT1_ / 8192.0) *
                        (adcT / 131072.0 - digT1_ / 8192.0) * digT3_;
    tFine_ = static_cast<int32_t>(var1 + var2);
    return static_cast<float>((var1 + var2) / 5120.0);
  }

  double compensatePressure(int32_t adcP) const {
    double var1 = tFine_ / 2.0 - 64000.0;
    double var2 = var1 * var1 / 32768.0 * digP6_;
    var2 = var2 + var1 * digP5_ * 2.0;
    var2 = var2 / 4.0 + digP4_ * 65536.0;
    var1 = (digP3_ * var1 * var1 / 524288.0 + digP2_ * var1) / 524288.0;
    var1 = (1.0 + var1 / 32768.0) * digP1_;
    if (var1 == 0.0) return 0.0;

    double p = 1048576.0 - adcP;
    p = (p - var2 / 4096.0) * 6250.0 / var1;
    var1 = digP9_ * p * p / 2147483648.0;
    var2 = p * digP8_ / 32768.0;
    return p + (var1 + var2 + digP7_) / 16.0;
  }

  EnvReading data_;
  State state_ = State::Idle;
  uint32_t lastCycle_ = 0;
  uint32_t waitStart_ = 0;
  uint32_t lastPoll_ = 0;
  int sdaPin_ = -1;
  int sclPin_ = -1;
  bool ahtOk_ = false;
  bool bmpOk_ = false;
  bool ahtRawOk_ = false;
  bool bmpRawOk_ = false;
  uint8_t bmpAddr_ = 0;
  uint8_t bmpId_ = 0xFF;
  uint8_t lastAhtStatus_ = 0;
  uint32_t okReads_ = 0;
  uint32_t ahtTriggerErr_ = 0;
  uint32_t ahtReadErr_ = 0;
  uint32_t bmpReadErr_ = 0;
  uint32_t ahtInitErrs_ = 0;
  uint32_t nextAhtInit_ = 0;
  uint32_t bmpInitAt_ = 0;
  uint8_t bmpFailStreak_ = 0;
  uint8_t bmpErrStep_ = 0;
  uint8_t bmpRaw_[6] = {0, 0, 0, 0, 0, 0};
  uint32_t lastLog_ = 0;
  int32_t tFine_ = 0;

  uint16_t digT1_ = 0;
  int16_t digT2_ = 0;
  int16_t digT3_ = 0;
  uint16_t digP1_ = 0;
  int16_t digP2_ = 0;
  int16_t digP3_ = 0;
  int16_t digP4_ = 0;
  int16_t digP5_ = 0;
  int16_t digP6_ = 0;
  int16_t digP7_ = 0;
  int16_t digP8_ = 0;
  int16_t digP9_ = 0;
};
