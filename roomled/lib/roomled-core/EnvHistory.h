#pragma once

#include <Arduino.h>
#include <LittleFS.h>

#include "TimeService.h"
#include "themes/ThemeTypes.h"

// 环境历史曲线：每小时记录温度 / 湿度 / 气压的最高与最低值。
// 存储按 30 天一个文件（720 条 × 14 字节 = 10080 字节），环形保留 122 个文件
// ≈ 10 年；新周期开始时删掉 10 年前的那份。
//   - 每条记录 14 字节：4 字节小时序号 + 9 字节位压缩的 6 个极值 + 1 字节有效位
//   - 跨小时落盘，运行中每 5 分钟补写当前小时，掉电最多丢最近几分钟的极值
//   - 小时序号来自 TimeService::localHourId()，按本地整点分桶；
//     时间未同步时不记录，避免把数据写到错误的小时槽
class EnvHistory {
 public:
  static constexpr uint16_t HOURS_PER_FILE = 720;  // 30 天
  static constexpr uint16_t FILE_COUNT = 122;      // ≈ 10 年
  static constexpr uint32_t CAPACITY = HOURS_PER_FILE * FILE_COUNT;
  static constexpr uint32_t FLUSH_MS = 5UL * 60UL * 1000UL;
  static constexpr uint8_t REC_SIZE = 14;
  static constexpr uint16_t FLAG_T = 0x01;
  static constexpr uint16_t FLAG_H = 0x02;
  static constexpr uint16_t FLAG_P = 0x04;

  // 内存中的一条记录：数值均为 ×10 放大后的整数
  struct Record {
    uint32_t hour;
    int16_t tMin;
    int16_t tMax;
    uint16_t hMin;
    uint16_t hMax;
    uint16_t pMin;
    uint16_t pMax;
    uint16_t flags;
  };

  void begin() {
    mounted_ = LittleFS.begin(true);
    if (!mounted_) {
      Serial.println("[hist] LittleFS mount failed");
      return;
    }
    // 清掉早期版本留下的单文件存储与测试文件，释放分区
    LittleFS.remove("/envhist.bin");
    LittleFS.remove("/envhist.tst");
    Serial.printf("[hist] ready, free=%u\n",
                  static_cast<unsigned>(LittleFS.totalBytes() -
                                        LittleFS.usedBytes()));
  }

  void update(const EnvReading& reading, bool ahtOk, bool bmpOk,
              TimeService& time) {
    if (!mounted_) return;
    const uint32_t hour = time.localHourId();
    if (hour == 0) return;

    if (!hourValid_) {
      hour_ = hour;
      hourValid_ = true;
      clearAccum();
      restore(hour);
    } else if (hour != hour_) {
      // 时间正好走了整小时才落盘上一小时；时钟跳变（对时/改时区）直接重来
      if (hour == hour_ + 1) writeSlot();
      hour_ = hour;
      clearAccum();
      restore(hour);
    }

    // AHT20 / BMP280 分开记录：任一模块掉线不影响另一项继续累积
    if (ahtOk && inRange(reading.temperature, -40.0f, 85.0f)) {
      if (!(flags_ & FLAG_T)) {
        tMin_ = tMax_ = reading.temperature;
        flags_ |= FLAG_T;
      } else {
        if (reading.temperature < tMin_) tMin_ = reading.temperature;
        if (reading.temperature > tMax_) tMax_ = reading.temperature;
      }
      dirty_ = true;
    }
    if (ahtOk && inRange(reading.humidity, 0.0f, 100.0f)) {
      if (!(flags_ & FLAG_H)) {
        hMin_ = hMax_ = reading.humidity;
        flags_ |= FLAG_H;
      } else {
        if (reading.humidity < hMin_) hMin_ = reading.humidity;
        if (reading.humidity > hMax_) hMax_ = reading.humidity;
      }
      dirty_ = true;
    }
    if (bmpOk && inRange(reading.pressure, 300.0f, 1100.0f)) {
      if (!(flags_ & FLAG_P)) {
        pMin_ = pMax_ = reading.pressure;
        flags_ |= FLAG_P;
      } else {
        if (reading.pressure < pMin_) pMin_ = reading.pressure;
        if (reading.pressure > pMax_) pMax_ = reading.pressure;
      }
      dirty_ = true;
    }

    if (dirty_ && millis() - lastFlush_ >= FLUSH_MS) writeSlot();
  }

  // 前端曲线用的 JSON：recs 每项为桶 [起始小时, tMin, tMax, hMin, hMax, pMin, pMax, flags]，
  // 数值为 ×10 整数；bucket 是聚合粒度（1=每小时，24=每天，720=每 30 天）
  String json(uint32_t hours, uint16_t bucket, uint32_t nowHour) {
    if (hours < 1) hours = 1;
    if (hours > CAPACITY) hours = CAPACITY;
    if (bucket < 1) bucket = 1;
    // 桶数上限 720，避免一次请求生成过大的 JSON
    if (hours / bucket > 720) bucket = static_cast<uint16_t>((hours + 719) / 720);

    const uint32_t startHour = nowHour - hours + 1;
    const uint32_t firstBucket = startHour / bucket;
    uint16_t bucketCount = 0;
    if (nowHour != 0) {
      bucketCount = static_cast<uint16_t>(nowHour / bucket - firstBucket + 1);
      if (bucketCount > MAX_BUCKETS) bucketCount = MAX_BUCKETS;
      resetAgg(bucketCount);
    }

    String out;
    out.reserve(120 + static_cast<size_t>(bucketCount) * 34);
    out += "{\"now\":";
    out += static_cast<unsigned>(nowHour);
    out += ",\"cap\":";
    out += static_cast<unsigned>(CAPACITY);
    out += ",\"hours\":";
    out += static_cast<unsigned>(hours);
    out += ",\"bucket\":";
    out += static_cast<unsigned>(bucket);
    out += ",\"recs\":[";

    if (bucketCount && mounted_) scanRange(startHour, hours, bucket, firstBucket,
                                           bucketCount);

    bool first = true;
    for (uint16_t i = 0; i < bucketCount; i++) {
      const Agg& a = aggs_[i];
      if (a.flags == 0) continue;
      if (!first) out += ',';
      first = false;
      out += '[';
      out += static_cast<unsigned>((firstBucket + i) * bucket);
      appendValue(out, a.tMin, a.flags & FLAG_T);
      appendValue(out, a.tMax, a.flags & FLAG_T);
      appendValue(out, a.hMin, a.flags & FLAG_H);
      appendValue(out, a.hMax, a.flags & FLAG_H);
      appendValue(out, a.pMin, a.flags & FLAG_P);
      appendValue(out, a.pMax, a.flags & FLAG_P);
      out += ',';
      out += static_cast<unsigned>(a.flags);
      out += ']';
    }

    out += "]}";
    return out;
  }

  // 以下仅用于诊断接口
  bool mounted() const { return mounted_; }
  uint32_t fileSize() {
    char path[24];
    File f = LittleFS.open(pathFor(currentPeriod(), path, sizeof(path)), "r");
    if (!f) return 0;
    const uint32_t size = f.size();
    f.close();
    return size;
  }
  uint32_t currentHour() const { return hourValid_ ? hour_ : 0; }
  uint16_t currentFlags() const { return flags_; }
  bool pending() const { return dirty_; }
  uint32_t writeFails() const { return writeFails_; }
  uint32_t writeCount() const { return writeCount_; }
  uint32_t flushAge() const { return millis() - lastFlush_; }
  uint32_t readbackHour() const { return readbackHour_; }
  uint16_t readbackFlags() const { return readbackFlags_; }

  // 诊断：立即写盘并读回校验
  bool flushNow() {
    writeSlot();
    readbackHour_ = 0;
    readbackFlags_ = 0;
    Record rec;
    if (readSlot(hour_, rec)) {
      readbackHour_ = rec.hour;
      readbackFlags_ = rec.flags;
    }
    return readbackHour_ == hour_ && readbackFlags_ == flags_;
  }

 private:
  static constexpr int16_t T_OFFSET = 400;
  static constexpr int32_t P_OFFSET = 3000;
  static constexpr uint16_t MAX_BUCKETS = 800;

  struct Agg {
    int16_t tMin = 32767, tMax = -32768;
    int16_t hMin = 32767, hMax = -32768;
    int16_t pMin = 32767, pMax = -32768;
    uint16_t flags = 0;
  };

  static uint32_t currentPeriodOf(uint32_t hour) { return hour / HOURS_PER_FILE; }
  uint32_t currentPeriod() const {
    return hourValid_ ? currentPeriodOf(hour_) : 0;
  }

  static const char* pathFor(uint32_t period, char* buf, size_t len) {
    snprintf(buf, len, "/envh%04u.bin", static_cast<unsigned>(period % 1000));
    return buf;
  }

  static bool inRange(float v, float lo, float hi) { return v >= lo && v <= hi; }

  static void appendValue(String& out, int value, bool valid) {
    out += ',';
    out += valid ? value : -32768;  // 缺数据用哨兵值，前端以 flags 为准
  }

  static int16_t toI16(float v, int16_t lo, int16_t hi) {
    long r = lroundf(v * 10.0f);
    if (r < lo) r = lo;
    if (r > hi) r = hi;
    return static_cast<int16_t>(r);
  }

  static uint32_t getBits(const uint8_t* p, uint16_t bit, uint8_t n) {
    uint32_t v = 0;
    for (uint8_t i = 0; i < n; i++) {
      const uint16_t b = bit + i;
      if (p[b >> 3] & (1u << (b & 7))) v |= (1u << i);
    }
    return v;
  }

  static void setBits(uint8_t* p, uint16_t bit, uint8_t n, uint32_t v) {
    for (uint8_t i = 0; i < n; i++) {
      const uint16_t b = bit + i;
      if (v & (1u << i)) {
        p[b >> 3] |= static_cast<uint8_t>(1u << (b & 7));
      } else {
        p[b >> 3] &= static_cast<uint8_t>(~(1u << (b & 7)));
      }
    }
  }

  // 14 字节落盘格式：[0..3] 小时序号 LE，[4..12] 位压缩极值，[13] 有效位
  static void encode(const Record& r, uint8_t out[REC_SIZE]) {
    memset(out, 0, REC_SIZE);
    out[0] = static_cast<uint8_t>(r.hour);
    out[1] = static_cast<uint8_t>(r.hour >> 8);
    out[2] = static_cast<uint8_t>(r.hour >> 16);
    out[3] = static_cast<uint8_t>(r.hour >> 24);
    const uint32_t tMin =
        constrain(static_cast<int32_t>(r.tMin) + T_OFFSET, 0, 2047);
    const uint32_t tMax =
        constrain(static_cast<int32_t>(r.tMax) + T_OFFSET, 0, 2047);
    setBits(out + 4, 0, 11, tMin);
    setBits(out + 4, 11, 11, tMax);
    setBits(out + 4, 22, 10, constrain(static_cast<uint32_t>(r.hMin), 0u, 1023u));
    setBits(out + 4, 32, 10, constrain(static_cast<uint32_t>(r.hMax), 0u, 1023u));
    setBits(out + 4, 42, 13,
            constrain(static_cast<int32_t>(r.pMin) - P_OFFSET, 0L, 8191L));
    setBits(out + 4, 55, 13,
            constrain(static_cast<int32_t>(r.pMax) - P_OFFSET, 0L, 8191L));
    out[13] = static_cast<uint8_t>(r.flags);
  }

  static void decode(const uint8_t in[REC_SIZE], Record& r) {
    r.hour = static_cast<uint32_t>(in[0]) |
             (static_cast<uint32_t>(in[1]) << 8) |
             (static_cast<uint32_t>(in[2]) << 16) |
             (static_cast<uint32_t>(in[3]) << 24);
    r.tMin = static_cast<int16_t>(getBits(in + 4, 0, 11)) - T_OFFSET;
    r.tMax = static_cast<int16_t>(getBits(in + 4, 11, 11)) - T_OFFSET;
    r.hMin = static_cast<uint16_t>(getBits(in + 4, 22, 10));
    r.hMax = static_cast<uint16_t>(getBits(in + 4, 32, 10));
    r.pMin = static_cast<uint16_t>(getBits(in + 4, 42, 13) + P_OFFSET);
    r.pMax = static_cast<uint16_t>(getBits(in + 4, 55, 13) + P_OFFSET);
    r.flags = in[13];
  }

  void resetAgg(uint16_t count) {
    for (uint16_t i = 0; i < count; i++) {
      aggs_[i].tMin = 32767;
      aggs_[i].tMax = -32768;
      aggs_[i].hMin = 32767;
      aggs_[i].hMax = -32768;
      aggs_[i].pMin = 32767;
      aggs_[i].pMax = -32768;
      aggs_[i].flags = 0;
    }
  }

  // 确保周期文件存在且大小正确；新建时顺手删除 10 年前的老文件
  bool ensurePeriodFile(uint32_t period) {
    const size_t want = static_cast<size_t>(HOURS_PER_FILE) * REC_SIZE;
    char path[24];
    File f = LittleFS.open(pathFor(period, path, sizeof(path)), "r");
    if (f && f.size() == want) {
      f.close();
      return true;
    }
    if (f) f.close();
    LittleFS.remove(path);

    if (period >= FILE_COUNT) {
      char oldPath[24];
      LittleFS.remove(pathFor(period - FILE_COUNT, oldPath, sizeof(oldPath)));
    }

    f = LittleFS.open(path, "w");
    if (!f) return false;
    static const uint8_t zeros[256] = {0};
    size_t left = want;
    while (left) {
      const size_t chunk = left < sizeof(zeros) ? left : sizeof(zeros);
      if (f.write(zeros, chunk) != chunk) break;
      left -= chunk;
    }
    f.close();
    Serial.printf("[hist] %s created\n", path);
    return true;
  }

  // 顺序扫描涉及的周期文件（每个文件一次打开，按块读），按桶聚合到 aggs_
  void scanRange(uint32_t startHour, uint32_t hours, uint16_t bucket,
                 uint32_t firstBucket, uint16_t bucketCount) {
    const uint32_t endHour = startHour + hours;
    uint32_t hour = startHour;
    static const uint8_t CHUNK = 32;
    uint8_t buf[CHUNK * REC_SIZE];

    while (hour < endHour) {
      const uint32_t period = currentPeriodOf(hour);
      const uint32_t offset = hour % HOURS_PER_FILE;
      uint32_t n = HOURS_PER_FILE - offset;
      if (n > endHour - hour) n = endHour - hour;

      char path[24];
      File f = LittleFS.open(pathFor(period, path, sizeof(path)), "r");
      if (f) {
        // 每个文件只 seek 一次，之后顺序读，避免逐块 seek 拖慢大范围查询
        if (!f.seek(offset * REC_SIZE)) {
          f.close();
          hour += n;
          continue;
        }
        uint32_t done = 0;
        while (done < n) {
          uint32_t cnt = n - done;
          if (cnt > CHUNK) cnt = CHUNK;
          const size_t got = f.read(buf, cnt * REC_SIZE);
          const uint32_t recs = got / REC_SIZE;
          for (uint32_t i = 0; i < recs; i++) {
            Record rec;
            decode(buf + i * REC_SIZE, rec);
            const uint32_t h = hour + done + i;
            if (rec.hour != h || rec.flags == 0) continue;
            const uint32_t b = rec.hour / bucket - firstBucket;
            if (b >= bucketCount) continue;
            Agg& a = aggs_[b];
            if (rec.flags & FLAG_T) {
              if (rec.tMin < a.tMin) a.tMin = rec.tMin;
              if (rec.tMax > a.tMax) a.tMax = rec.tMax;
            }
            if (rec.flags & FLAG_H) {
              if (rec.hMin < a.hMin) a.hMin = rec.hMin;
              if (rec.hMax > a.hMax) a.hMax = rec.hMax;
            }
            if (rec.flags & FLAG_P) {
              if (rec.pMin < a.pMin) a.pMin = rec.pMin;
              if (rec.pMax > a.pMax) a.pMax = rec.pMax;
            }
            a.flags |= rec.flags;
          }
          if (recs == 0) break;
          done += recs;
        }
        f.close();
      }
      hour += n;
    }
  }

  void clearAccum() {
    flags_ = 0;
    dirty_ = false;
  }

  // 开机/换小时时把槽位里已有的同小时记录读回来，掉电重启后继续累积
  void restore(uint32_t hour) {
    Record rec;
    if (!readSlot(hour, rec)) return;
    if (rec.hour != hour || rec.flags == 0) return;
    flags_ = rec.flags;
    tMin_ = rec.tMin / 10.0f;
    tMax_ = rec.tMax / 10.0f;
    hMin_ = rec.hMin / 10.0f;
    hMax_ = rec.hMax / 10.0f;
    pMin_ = rec.pMin / 10.0f;
    pMax_ = rec.pMax / 10.0f;
    dirty_ = false;
    lastFlush_ = millis();
  }

  bool readSlot(uint32_t hour, Record& rec) {
    uint8_t raw[REC_SIZE];
    char path[24];
    File f = LittleFS.open(
        pathFor(currentPeriodOf(hour), path, sizeof(path)), "r");
    if (!f) return false;
    const bool ok = f.seek((hour % HOURS_PER_FILE) * REC_SIZE) &&
                    f.read(raw, REC_SIZE) == REC_SIZE;
    f.close();
    if (!ok) return false;
    decode(raw, rec);
    return true;
  }

  void writeSlot() {
    if (!hourValid_ || flags_ == 0) {
      dirty_ = false;
      return;
    }

    Record rec;
    rec.hour = hour_;
    rec.flags = flags_;
    rec.tMin = toI16(tMin_, -400, 850);
    rec.tMax = toI16(tMax_, -400, 850);
    rec.hMin = static_cast<uint16_t>(toI16(hMin_, 0, 1000));
    rec.hMax = static_cast<uint16_t>(toI16(hMax_, 0, 1000));
    rec.pMin = static_cast<uint16_t>(
        constrain(lroundf(pMin_ * 10.0f), 3000L, 11000L));
    rec.pMax = static_cast<uint16_t>(
        constrain(lroundf(pMax_ * 10.0f), 3000L, 11000L));

    uint8_t raw[REC_SIZE];
    encode(rec, raw);

    bool ok = false;
    if (ensurePeriodFile(currentPeriodOf(hour_))) {
      char path[24];
      File f = LittleFS.open(
          pathFor(currentPeriodOf(hour_), path, sizeof(path)), "r+");
      if (f) {
        if (f.seek((hour_ % HOURS_PER_FILE) * REC_SIZE)) {
          ok = f.write(raw, REC_SIZE) == REC_SIZE;
        }
        f.close();
      }
    }
    dirty_ = !ok;
    if (ok) writeCount_++;
    else writeFails_++;
    lastFlush_ = millis();
  }

  bool mounted_ = false;
  bool hourValid_ = false;
  uint32_t hour_ = 0;
  uint16_t flags_ = 0;
  bool dirty_ = false;
  uint32_t writeFails_ = 0;
  uint32_t writeCount_ = 0;
  uint32_t readbackHour_ = 0;
  uint16_t readbackFlags_ = 0;
  uint32_t lastFlush_ = 0;
  float tMin_ = 0, tMax_ = 0;
  float hMin_ = 0, hMax_ = 0;
  float pMin_ = 0, pMax_ = 0;
  Agg aggs_[MAX_BUCKETS];
};
