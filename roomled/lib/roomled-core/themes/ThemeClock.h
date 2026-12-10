#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include "ClockText.h"
#include "EnvText.h"
#include "Portrait.h"
#include "ThemeTypes.h"

// 主题 0：蓝天白云 + 左侧头像 + 右侧 HH:MM
class ClockTheme {
 public:
  void render(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx) {
    drawBackground(panel);

    drawCloud(panel, cloudX(ctx.now, 90, 0), 5, false);
    drawCloud(panel, cloudX(ctx.now, 150, 70), 21, false);
    drawCloud(panel, cloudX(ctx.now, 230, 130), 34, true);

    // 左侧头像，加一圈白边当相框
    const uint16_t white = panel.color565(246, 249, 253);
    panel.fillRect(0, 4, PORTRAIT_W + 2, PORTRAIT_H + 2, white);
    panel.drawRGBBitmap(1, 5, PORTRAIT, PORTRAIT_W, PORTRAIT_H);

    const int16_t areaX = PORTRAIT_W + 4;
    drawClockText(panel, ctx, areaX, 0, PANEL_WIDTH - areaX, PANEL_HEIGHT,
                  panel.color565(18, 22, 30), 0, false);

    // 底部草地上显示温湿度气压
    drawEnvLine(panel, ctx.env, 13, 56, panel.color565(236, 252, 240));
  }

 private:
  static constexpr int16_t HORIZON_Y = 46;  // 天空与草地的分界

  void drawBackground(MatrixPanel_I2S_DMA& panel) {
    // 天空分三段渐变，越靠下越亮
    panel.fillRect(0, 0, PANEL_WIDTH, 16, panel.color565(72, 158, 246));
    panel.fillRect(0, 16, PANEL_WIDTH, 16, panel.color565(92, 176, 250));
    panel.fillRect(0, 32, PANEL_WIDTH, HORIZON_Y - 32,
                   panel.color565(112, 192, 252));

    // 草地：顶部一条亮绿，下面是深绿
    panel.fillRect(0, HORIZON_Y, PANEL_WIDTH, PANEL_HEIGHT - HORIZON_Y,
                   panel.color565(38, 120, 52));
    panel.fillRect(0, HORIZON_Y, PANEL_WIDTH, 1,
                   panel.color565(104, 196, 92));

    // 几簇深色草叶，让草地不至于太平
    const uint16_t blade = panel.color565(26, 92, 42);
    const int16_t tufts[][2] = {{44, 54}, {76, 58}, {104, 52}, {118, 58}};
    for (const auto& tuft : tufts) {
      panel.fillRect(tuft[0], tuft[1], 1, 3, blade);
      panel.fillRect(tuft[0] + 2, tuft[1] + 1, 1, 2, blade);
    }
  }

  // 云从右向左漂，移出左边后从右侧重新进入
  int16_t cloudX(uint32_t now, uint16_t msPerPixel, int16_t phase) {
    const int span = PANEL_WIDTH + 48;
    const int offset = static_cast<int>(now / msPerPixel) + phase;
    return static_cast<int16_t>(PANEL_WIDTH + 8 - (offset % span));
  }

  void drawCloud(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y, bool small) {
    const uint16_t body = panel.color565(250, 252, 255);
    const uint16_t shade = panel.color565(205, 222, 240);

    if (small) {
      panel.fillRect(x + 2, y + 6, 22, 5, shade);
      panel.fillRect(x + 2, y + 4, 22, 5, body);
      panel.fillCircle(x + 7, y + 5, 4, body);
      panel.fillCircle(x + 14, y + 3, 5, body);
      panel.fillCircle(x + 20, y + 5, 3, body);
    } else {
      panel.fillRect(x + 2, y + 8, 28, 6, shade);
      panel.fillRect(x + 2, y + 6, 28, 6, body);
      panel.fillCircle(x + 8, y + 6, 5, body);
      panel.fillCircle(x + 16, y + 4, 7, body);
      panel.fillCircle(x + 25, y + 7, 4, body);
    }
  }
};
