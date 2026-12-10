#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <stdio.h>
#include <string.h>

#include "ThemeTypes.h"

// "时间到" 三个字的 32x32 点阵（由 Hiragino Sans GB W6 生成）
static const uint32_t TIME_UP_GLYPHS[3][32] = {
    {  // 时
        0x00000000u, 0x000001E0u, 0x000001E0u, 0x3FF001E0u,
        0x3FF001E0u, 0x3FF001E0u, 0x387001E0u, 0x387001E0u,
        0x3877FFFEu, 0x3877FFFEu, 0x3877FFFEu, 0x387001E0u,
        0x387001E0u, 0x3FF181E0u, 0x3FF3C1E0u, 0x3FF1E1E0u,
        0x3871E1E0u, 0x3870F1E0u, 0x3870F1E0u, 0x387079E0u,
        0x387079E0u, 0x387039E0u, 0x387021E0u, 0x3FF001E0u,
        0x3FF001E0u, 0x3FF001E0u, 0x387001E0u, 0x38703FE0u,
        0x38003FE0u, 0x00003FC0u, 0x00003F80u, 0x00000000u,
    },
    {  // 间
        0x00000000u, 0x00000000u, 0x07000000u, 0x078FFFF8u,
        0x038FFFF8u, 0x03CFFFF8u, 0x01E00078u, 0x00E00078u,
        0x1CC00078u, 0x1E000078u, 0x1E3FFC78u, 0x1E3FFC78u,
        0x1E3FFC78u, 0x1E381C78u, 0x1E381C78u, 0x1E381C78u,
        0x1E381C78u, 0x1E3FFC78u, 0x1E3FFC78u, 0x1E3FFC78u,
        0x1E381C78u, 0x1E381C78u, 0x1E381C78u, 0x1E3FFC78u,
        0x1E3FFC78u, 0x1E000078u, 0x1E0003F8u, 0x1E0007F0u,
        0x1E0007F0u, 0x1E0003E0u, 0x00000000u, 0x00000000u,
    },
    {  // 到
        0x00000000u, 0x0000003Cu, 0x3FFFE03Cu, 0x3FFFEE3Cu,
        0x3FFFEE3Cu, 0x03C00E3Cu, 0x03C60E3Cu, 0x038E0E3Cu,
        0x078F0E3Cu, 0x07078E3Cu, 0x0F3F8E3Cu, 0x1FFFCE3Cu,
        0x1FFFEE3Cu, 0x1FF9EE3Cu, 0x18008E3Cu, 0x00F00E3Cu,
        0x00700E3Cu, 0x00F00E3Cu, 0x1FFFCE3Cu, 0x1FFFCE3Cu,
        0x1FFFCE3Cu, 0x00700E3Cu, 0x00700E3Cu, 0x00700E3Cu,
        0x0071E03Cu, 0x00FFE03Cu, 0x3FFFE03Cu, 0x3FFF843Cu,
        0x3FF007FCu, 0x3E0007F8u, 0x000003F0u, 0x00000000u,
    },
};

// 倒计时专属页面：
//   倒计时运行中 -> 中间大字剩余时间，顶部小字当前时间 + 温湿度，底部进度条
//   时间到（爆闪阶段） -> "时间到" 弹跳字 + 扩散光环、火花、走马灯边框
class CountdownScene {
 public:
  // 倒计时页面内容每秒才变一次，由调用方按秒重绘；
  // 星空和分隔线都是静态的，不做逐帧动画，避免占用 CPU
  void render(MatrixPanel_I2S_DMA& panel, uint32_t remaining, uint32_t total,
              int hour, int minute, bool synced, const EnvReading& env) {
    drawBackground(panel);
    drawTopBar(panel, hour, minute, synced, env);
    drawCountdown(panel, remaining, total);
  }

  void renderTimeUp(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    drawTimeUpBackground(panel);
    drawRings(panel, now);
    drawSparks(panel, now);

    // 文字上下弹跳，颜色在暖白与金黄之间切换
    static const int8_t BOUNCE[4] = {0, 1, 2, 1};
    const int8_t dy = BOUNCE[(now / 160) % 4];
    const int16_t textX = 12;
    const int16_t textY = static_cast<int16_t>(16 + dy);
    const bool warm = ((now / 400) % 2) == 0;
    const uint16_t main =
        warm ? panel.color565(255, 250, 232) : panel.color565(255, 214, 96);
    const uint16_t shadow = panel.color565(96, 14, 18);
    drawGlyphText(panel, textX + 2, textY + 2, shadow);
    drawGlyphText(panel, textX, textY, main);

    drawDashedBorder(panel, now);
  }

 private:
  static int16_t textWidth(const char* text, uint8_t size) {
    const int16_t length = static_cast<int16_t>(strlen(text));
    return static_cast<int16_t>((length * 6 - 1) * size);
  }

  void drawBackground(MatrixPanel_I2S_DMA& panel) {
    // 深夜蓝渐变：越靠下越亮一点，避免整屏死黑
    for (int16_t y = 0; y < PANEL_HEIGHT; y++) {
      const uint8_t r = static_cast<uint8_t>(5 + y * 6 / 63);
      const uint8_t g = static_cast<uint8_t>(10 + y * 10 / 63);
      const uint8_t b = static_cast<uint8_t>(22 + y * 16 / 63);
      panel.drawFastHLine(0, y, PANEL_WIDTH, panel.color565(r, g, b));
    }

    // 固定星点，静态明暗，不做闪烁
    static const int8_t STARS[][2] = {
        {10, 26}, {24, 45}, {38, 6},  {52, 35}, {66, 53}, {80, 24},
        {94, 47}, {108, 8}, {118, 32}, {14, 58}, {44, 52}, {72, 60},
        {100, 57}, {122, 48},
    };
    for (uint8_t i = 0; i < sizeof(STARS) / sizeof(STARS[0]); i++) {
      panel.drawPixel(STARS[i][0], STARS[i][1],
                      (i % 3) ? panel.color565(40, 62, 90)
                              : panel.color565(150, 190, 230));
    }
  }

  void drawTopBar(MatrixPanel_I2S_DMA& panel, int hour, int minute,
                  bool synced, const EnvReading& env) {
    // 当前时间（小字）
    char clock[8];
    if (!synced || hour < 0 || hour > 23) {
      snprintf(clock, sizeof(clock), "--:--");
    } else {
      snprintf(clock, sizeof(clock), "%02d:%02d", hour, minute);
    }
    panel.setTextSize(2);
    panel.setTextColor(panel.color565(190, 206, 224));
    panel.setCursor(16, 2);
    panel.print(clock);

    // 小闹钟图标，避免顶部的"当前时间"和大字倒计时混淆
    const uint16_t icon = panel.color565(120, 140, 164);
    panel.drawCircle(9, 9, 5, icon);
    panel.drawFastVLine(9, 5, 4, icon);
    panel.drawFastHLine(9, 9, 3, icon);

    // 右侧温湿度（小字，右对齐）
    if (env.valid) {
      char line[12];
      panel.setTextSize(1);
      snprintf(line, sizeof(line), "%.1fC", env.temperature);
      panel.setTextColor(panel.color565(255, 178, 112));
      panel.setCursor(static_cast<int16_t>(122 - textWidth(line, 1)), 3);
      panel.print(line);

      snprintf(line, sizeof(line), "%.0f%%", env.humidity);
      panel.setTextColor(panel.color565(120, 202, 255));
      panel.setCursor(static_cast<int16_t>(122 - textWidth(line, 1)), 11);
      panel.print(line);
    }

    // 分隔线 + 固定的青色高亮段
    const int16_t lineY = 19;
    panel.drawFastHLine(6, lineY, 116, panel.color565(22, 42, 62));
    panel.drawFastHLine(6, lineY, 10, panel.color565(34, 211, 238));
  }

  void drawCountdown(MatrixPanel_I2S_DMA& panel, uint32_t remaining,
                     uint32_t total) {
    char text[12];
    if (remaining >= 3600) {
      snprintf(text, sizeof(text), "%u:%02u:%02u",
               static_cast<unsigned>(remaining / 3600),
               static_cast<unsigned>((remaining / 60) % 60),
               static_cast<unsigned>(remaining % 60));
    } else {
      snprintf(text, sizeof(text), "%02u:%02u",
               static_cast<unsigned>(remaining / 60),
               static_cast<unsigned>(remaining % 60));
    }

    // 数字长度不同（超过 1 小时会变成 H:MM:SS），自动选能放下的最大字号
    uint8_t size = 4;
    while (size > 2 && textWidth(text, size) > 124) size--;

    const int16_t w = textWidth(text, size);
    const int16_t h = static_cast<int16_t>(7 * size);
    const int16_t x = static_cast<int16_t>((PANEL_WIDTH - w) / 2);
    const int16_t y = static_cast<int16_t>(20 + (32 - h) / 2);

    uint16_t color;
    if (remaining <= 60) {
      color = panel.color565(255, 96, 96);
    } else if (remaining <= 600) {
      color = panel.color565(251, 191, 36);
    } else {
      color = panel.color565(56, 224, 240);
    }

    panel.setTextSize(size);
    panel.setTextColor(panel.color565(8, 24, 36));
    panel.setCursor(x + 2, y + 2);
    panel.print(text);
    panel.setTextColor(color);
    panel.setCursor(x, y);
    panel.print(text);

    // 底部进度条：已过去的比例；走完时整条填满
    const int16_t barX = 8;
    const int16_t barY = 56;
    const int16_t barW = 112;
    const int16_t barH = 5;
    panel.fillRect(barX, barY, barW, barH, panel.color565(18, 30, 44));
    const uint32_t done = total > remaining ? total - remaining : 0;
    int16_t fill = total ? static_cast<int16_t>(barW * done / total) : barW;
    if (fill > barW) fill = barW;
    if (fill > 1) {
      panel.fillRect(barX, barY, fill, barH, color);
      panel.fillCircle(static_cast<int16_t>(barX + fill - 1),
                       static_cast<int16_t>(barY + barH / 2), barH / 2, color);
    }
  }

  void drawTimeUpBackground(MatrixPanel_I2S_DMA& panel) {
    for (int16_t y = 0; y < PANEL_HEIGHT; y++) {
      const uint8_t r = static_cast<uint8_t>(32 - y * 14 / 63);
      const uint8_t g = static_cast<uint8_t>(7 - y * 3 / 63);
      const uint8_t b = static_cast<uint8_t>(12 - y * 4 / 63);
      panel.drawFastHLine(0, y, PANEL_WIDTH, panel.color565(r, g, b));
    }
  }

  // 由中心向外扩散的光环
  void drawRings(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    for (uint8_t i = 0; i < 3; i++) {
      const uint8_t phase = static_cast<uint8_t>((now / 40 + i * 20) % 60);
      if (phase > 40) continue;
      const uint8_t v = static_cast<uint8_t>(120 - phase * 2);
      panel.drawCircle(64, 32, static_cast<int16_t>(8 + phase),
                       panel.color565(v, static_cast<uint8_t>(v / 5),
                                      static_cast<uint8_t>(v / 8)));
    }
  }

  // 从文字四周飞散的火花
  void drawSparks(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    static const int8_t DIRS[8][2] = {
        {64, 0},  {45, 45},  {0, 64},  {-45, 45},
        {-64, 0}, {-45, -45}, {0, -64}, {45, -45},
    };
    for (uint8_t i = 0; i < 8; i++) {
      const uint8_t travel = static_cast<uint8_t>((now / 24 + i * 5) % 34);
      const int16_t radius = static_cast<int16_t>(14 + travel);
      const int16_t x =
          static_cast<int16_t>(64 + DIRS[i][0] * radius / 64);
      const int16_t y =
          static_cast<int16_t>(32 + DIRS[i][1] * radius / 64);
      const uint8_t fade = static_cast<uint8_t>(255 - travel * 7);
      panel.fillRect(x, y, 2, 2,
                     panel.color565(fade, static_cast<uint8_t>(fade / 4), 24));
    }
  }

  // 走马灯虚线边框
  void drawDashedBorder(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    const uint16_t color = panel.color565(238, 118, 40);
    const int16_t offset = static_cast<int16_t>((now / 70) % 8);
    for (int16_t x = 1; x < PANEL_WIDTH - 1; x++) {
      if (((x + offset) / 4) % 2 == 0) {
        panel.drawPixel(x, 1, color);
        panel.drawPixel(x, PANEL_HEIGHT - 2, color);
      }
    }
    for (int16_t y = 1; y < PANEL_HEIGHT - 1; y++) {
      if (((y + offset) / 4) % 2 == 0) {
        panel.drawPixel(1, y, color);
        panel.drawPixel(PANEL_WIDTH - 2, y, color);
      }
    }
  }

  static void drawGlyphText(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                            uint16_t color) {
    constexpr int16_t GAP = 4;
    constexpr int16_t GLYPH = 32;
    for (uint8_t g = 0; g < 3; g++) {
      const int16_t gx = static_cast<int16_t>(x + g * (GLYPH + GAP));
      for (uint8_t row = 0; row < GLYPH; row++) {
        const uint32_t bits = TIME_UP_GLYPHS[g][row];
        for (uint8_t col = 0; col < GLYPH; col++) {
          if (bits & (0x80000000u >> col)) {
            panel.drawPixel(static_cast<int16_t>(gx + col),
                            static_cast<int16_t>(y + row), color);
          }
        }
      }
    }
  }
};
