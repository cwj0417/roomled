#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <stdio.h>
#include <string.h>

#include "ThemeTypes.h"

// 单行环境信息，例如 "24.5C 56% 1013hPa"
inline void drawEnvLine(MatrixPanel_I2S_DMA& panel, const EnvReading& env,
                        int16_t x, int16_t y, uint16_t color) {
  if (!env.valid) return;
  char text[32];
  snprintf(text, sizeof(text), "%.1fC %.0f%% %.0fhPa", env.temperature,
           env.humidity, env.pressure);
  panel.setTextSize(1);
  panel.setTextColor(color);
  panel.setCursor(x, y);
  panel.print(text);
}

// 三行堆叠（每行居中），用于窄的地方：温度 / 湿度 / 气压
inline void drawEnvStack(MatrixPanel_I2S_DMA& panel, const EnvReading& env,
                         int16_t cx, int16_t y, uint16_t color,
                         uint8_t pitch = 7) {
  if (!env.valid) return;
  char line[16];
  panel.setTextSize(1);
  panel.setTextColor(color);

  snprintf(line, sizeof(line), "%.1fC", env.temperature);
  panel.setCursor(static_cast<int16_t>(cx - strlen(line) * 3), y);
  panel.print(line);

  snprintf(line, sizeof(line), "%.0f%%", env.humidity);
  panel.setCursor(static_cast<int16_t>(cx - strlen(line) * 3), y + pitch);
  panel.print(line);

  snprintf(line, sizeof(line), "%.0f", env.pressure);
  panel.setCursor(static_cast<int16_t>(cx - strlen(line) * 3),
                  y + pitch * 2);
  panel.print(line);
}
