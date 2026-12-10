#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include "ThemeTypes.h"

// 只显示 HH:MM，不再绘制秒数。
// 12 小时制时把 AM/PM 以小字放在时间右侧；24 小时制不显示后缀。
inline void drawClockText(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx,
                          int16_t areaX, int16_t areaY, int16_t areaW,
                          int16_t areaH, uint16_t color, uint16_t shadow,
                          bool drawShadow) {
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
  panel.setTextSize(3);
  panel.getTextBounds(big, 0, 0, &bx, &by, &bigW, &bigH);

  uint16_t suffixW = 0;
  uint16_t suffixH = 0;
  if (suffix) {
    panel.setTextSize(1);
    panel.getTextBounds(suffix, 0, 0, &bx, &by, &suffixW, &suffixH);
  }

  const int16_t gap = suffix ? 4 : 0;
  const int16_t totalW = static_cast<int16_t>(bigW) + gap +
                         static_cast<int16_t>(suffixW);
  int16_t x = areaX + (areaW - totalW) / 2;
  if (x < areaX) x = areaX;
  const int16_t y =
      areaY + (areaH - static_cast<int16_t>(bigH)) / 2;

  if (drawShadow) {
    panel.setTextColor(shadow);
    panel.setTextSize(3);
    panel.setCursor(x + 1, y + 1);
    panel.print(big);
    if (suffix) {
      panel.setTextSize(1);
      panel.setCursor(x + bigW + gap + 1, y + bigH - suffixH + 1);
      panel.print(suffix);
    }
  }

  panel.setTextColor(color);
  panel.setTextSize(3);
  panel.setCursor(x, y);
  panel.print(big);
  if (suffix) {
    panel.setTextSize(1);
    panel.setCursor(x + bigW + gap, y + bigH - suffixH);
    panel.print(suffix);
  }
}
