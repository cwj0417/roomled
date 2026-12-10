#pragma once

#include <Arduino.h>

// 所有主题共用的面板尺寸和渲染上下文
constexpr uint16_t PANEL_WIDTH = 128;
constexpr uint16_t PANEL_HEIGHT = 64;

// AHT20 + BMP280 读到的环境数据
struct EnvReading {
  float temperature = 0.0f;  // 摄氏度
  float humidity = 0.0f;     // %
  float pressure = 0.0f;     // hPa
  bool valid = false;
};

struct ThemeContext {
  int hour;
  int minute;
  bool synced;
  bool use24h;
  uint32_t now;
  EnvReading env;
  int month;  // 1-12，未同步为 -1
  int day;    // 1-31
};
