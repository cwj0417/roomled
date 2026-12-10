#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <stdio.h>

#include "ThemeTypes.h"

// 主题 4：空屁 —— 无背景、无动效，只有时间和温湿度文字。
// 内容只在分钟变化或切换主题时重绘，屏幕点亮的像素也最少。
class BareTheme {
 public:
  void render(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx) {
    panel.fillScreen(0);

    const uint16_t main = panel.color565(240, 244, 250);
    const uint16_t dim = panel.color565(150, 162, 176);

    drawTime(panel, ctx, 2, main);

    // 温湿度
    char env[16];
    if (ctx.env.valid) {
      snprintf(env, sizeof(env), "%.1fC %.0f%%", ctx.env.temperature,
               ctx.env.humidity);
    } else {
      snprintf(env, sizeof(env), "--");
    }
    drawCentered(panel, env, 2, 33, dim);

    // 最下面一行：左边日期，右边气压
    panel.setTextSize(1);
    panel.setTextColor(dim);

    char month[4];
    char day[4];
    if (ctx.month > 0 && ctx.day > 0) {
      snprintf(month, sizeof(month), "%d", ctx.month);
      snprintf(day, sizeof(day), "%d", ctx.day);
    } else {
      snprintf(month, sizeof(month), "--");
      snprintf(day, sizeof(day), "--");
    }
    drawDate(panel, month, day, 12, 50, dim);

    char pressure[12];
    if (ctx.env.valid) {
      snprintf(pressure, sizeof(pressure), "%.0fhPa", ctx.env.pressure);
    } else {
      snprintf(pressure, sizeof(pressure), "--");
    }
    int16_t bx = 0;
    int16_t by = 0;
    uint16_t w = 0;
    uint16_t h = 0;
    panel.getTextBounds(pressure, 0, 0, &bx, &by, &w, &h);
    panel.setCursor(PANEL_WIDTH - 12 - static_cast<int16_t>(w), 50);
    panel.print(pressure);
  }

 private:
  // 日期：月/日，斜杠自己画一条 1px 斜线，
  // 默认 5x7 字体的 "/" 在点阵上容易看成 ">"
  static void drawDate(MatrixPanel_I2S_DMA& panel, const char* month,
                       const char* day, int16_t x, int16_t y,
                       uint16_t color) {
    panel.setTextSize(1);
    panel.setTextColor(color);
    panel.setCursor(x, y);
    panel.print(month);

    const int16_t slashX = x + static_cast<int16_t>(strlen(month) * 6);
    for (int8_t i = 0; i < 6; i++) {
      panel.drawPixel(slashX + i, y + 5 - i, color);
    }

    panel.setCursor(slashX + 6, y);
    panel.print(day);
  }

  // 大字时间：24 小时制直接 5 个字符；12 小时制把小号 AM/PM 放右侧
  static void drawTime(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx,
                       int16_t y, uint16_t color) {
    char big[8];
    const char* suffix = nullptr;

    if (!ctx.synced || ctx.hour < 0 || ctx.hour > 23) {
      snprintf(big, sizeof(big), "--:--");
    } else {
      const int minute = (ctx.minute >= 0 && ctx.minute <= 59) ? ctx.minute : 0;
      if (ctx.use24h) {
        snprintf(big, sizeof(big), "%02d:%02d", ctx.hour, minute);
      } else {
        int hour12 = ctx.hour % 12;
        if (hour12 == 0) hour12 = 12;
        suffix = (ctx.hour >= 12) ? "PM" : "AM";
        snprintf(big, sizeof(big), "%d:%02d", hour12, minute);
      }
    }

    int16_t bx = 0;
    int16_t by = 0;
    uint16_t bigW = 0;
    uint16_t bigH = 0;
    panel.setTextSize(4);
    panel.getTextBounds(big, 0, 0, &bx, &by, &bigW, &bigH);

    uint16_t suffixW = 0;
    uint16_t suffixH = 0;
    if (suffix) {
      panel.setTextSize(2);
      panel.getTextBounds(suffix, 0, 0, &bx, &by, &suffixW, &suffixH);
    }

    const int16_t gap = suffix ? 4 : 0;
    const int16_t x =
        (PANEL_WIDTH - static_cast<int16_t>(bigW + suffixW + gap)) / 2;

    panel.setTextColor(color);
    panel.setTextSize(4);
    panel.setCursor(x, y);
    panel.print(big);
    if (suffix) {
      panel.setTextSize(2);
      panel.setCursor(x + bigW + gap, y + bigH - suffixH);
      panel.print(suffix);
    }
  }

  static void drawCentered(MatrixPanel_I2S_DMA& panel, const char* text,
                           uint8_t size, int16_t y, uint16_t color) {
    int16_t bx = 0;
    int16_t by = 0;
    uint16_t w = 0;
    uint16_t h = 0;
    panel.setTextSize(size);
    panel.getTextBounds(text, 0, 0, &bx, &by, &w, &h);
    panel.setTextColor(color);
    panel.setCursor((PANEL_WIDTH - static_cast<int16_t>(w)) / 2, y);
    panel.print(text);
  }
};
