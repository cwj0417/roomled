#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include "ClockText.h"
#include "EnvText.h"
#include "ThemeTypes.h"

// 主题 1：Minecraft 方块天空 + 草地 + 行走角色 + 木牌时钟
class MinecraftTheme {
 public:
  void render(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx) {
    drawSky(panel);
    drawSun(panel);
    drawCloud(panel, cloudX(ctx.now, 170, 0), 3);
    drawCloud(panel, cloudX(ctx.now, 240, 70), 14);
    drawGround(panel);

    // 四个角色在互不重叠的“跑道”内来回走，腿部交替、身体轻微上下浮动
    const int16_t steveX = walkX(ctx.now, 55, 2, 20);
    const int16_t creeperX = walkX(ctx.now, 70, 33, 45);
    const int16_t zombieX = walkX(ctx.now, 85, 58, 72);
    const int16_t pigX = walkX(ctx.now, 62, 88, 112);

    drawShadow(panel, steveX + 1, 10);
    drawShadow(panel, creeperX + 1, 10);
    drawShadow(panel, zombieX + 1, 14);
    drawShadow(panel, pigX + 1, 13);

    drawSteve(panel, steveX, GROUND_Y, step(ctx.now, 0), bob(ctx.now, 0));
    drawCreeper(panel, creeperX, GROUND_Y, step(ctx.now, 3), bob(ctx.now, 2));
    drawZombie(panel, zombieX, GROUND_Y, step(ctx.now, 5), bob(ctx.now, 1));
    drawPig(panel, pigX, GROUND_Y, step(ctx.now, 2), bob(ctx.now, 3));

    drawClockSign(panel, ctx);

    // 底部泥土层显示温湿度气压
    drawEnvLine(panel, ctx.env, 13, 56, panel.color565(246, 244, 232));
  }

 private:
  static constexpr int16_t GROUND_Y = 46;

  static int16_t step(uint32_t now, uint8_t phase) {
    return (((now / 150) + phase) & 1) ? 1 : -1;
  }

  static int16_t bob(uint32_t now, uint8_t phase) {
    return (((now / 300) + phase) & 1) ? -1 : 0;
  }

  static int16_t walkX(uint32_t now, uint16_t msPerPixel, int16_t minX,
                       int16_t maxX) {
    const int16_t range = maxX - minX;
    if (range <= 0) return minX;
    const int16_t pos = static_cast<int16_t>((now / msPerPixel) % (2 * range));
    return (pos <= range) ? minX + pos : minX + (2 * range - pos);
  }

  static int16_t cloudX(uint32_t now, uint16_t msPerPixel, int16_t phase) {
    const int span = PANEL_WIDTH + 48;
    const int offset = static_cast<int>(now / msPerPixel) + phase;
    return static_cast<int16_t>(PANEL_WIDTH + 8 - (offset % span));
  }

  void drawSky(MatrixPanel_I2S_DMA& panel) {
    panel.fillRect(0, 0, PANEL_WIDTH, GROUND_Y,
                   panel.color565(116, 168, 255));
    panel.fillRect(0, GROUND_Y - 6, PANEL_WIDTH, 6,
                   panel.color565(146, 192, 255));
  }

  void drawSun(MatrixPanel_I2S_DMA& panel) {
    const uint16_t sun = panel.color565(255, 226, 96);
    const uint16_t edge = panel.color565(255, 246, 168);
    panel.fillRect(1, 1, 7, 7, sun);
    panel.fillRect(2, 2, 5, 5, edge);
  }

  void drawCloud(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y) {
    const uint16_t white = panel.color565(250, 252, 255);
    const uint16_t shade = panel.color565(212, 226, 244);
    panel.fillRect(x + 4, y, 14, 4, white);
    panel.fillRect(x, y + 4, 24, 4, white);
    panel.fillRect(x + 2, y + 8, 18, 4, white);
    panel.fillRect(x + 18, y + 6, 6, 5, white);
    panel.fillRect(x + 4, y + 12, 14, 3, shade);
  }

  void drawGround(MatrixPanel_I2S_DMA& panel) {
    const uint16_t grass = panel.color565(96, 168, 64);
    const uint16_t grassDark = panel.color565(66, 128, 44);
    const uint16_t dirt = panel.color565(134, 96, 60);
    const uint16_t dirtDark = panel.color565(104, 74, 46);
    const uint16_t stone = panel.color565(126, 126, 126);

    panel.fillRect(0, GROUND_Y, PANEL_WIDTH, PANEL_HEIGHT - GROUND_Y, dirt);
    panel.fillRect(0, GROUND_Y, PANEL_WIDTH, 4, grass);
    panel.fillRect(0, GROUND_Y + 4, PANEL_WIDTH, 1, grassDark);

    // 方块接缝：草地竖缝 + 泥土错位竖缝
    for (int16_t x = 0; x < PANEL_WIDTH; x += 8) {
      panel.drawFastVLine(x, GROUND_Y, 4, grassDark);
      panel.drawFastVLine(x + 4, GROUND_Y + 5, PANEL_HEIGHT - GROUND_Y - 5,
                          dirtDark);
    }

    // 几块石头，避免泥土太单调
    panel.fillRect(18, 54, 3, 2, stone);
    panel.fillRect(52, 58, 2, 2, stone);
    panel.fillRect(92, 56, 4, 2, stone);
  }

  void drawShadow(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t width) {
    panel.fillRect(x, GROUND_Y, width, 1, panel.color565(60, 118, 42));
  }

  void drawSteve(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t baseline,
                 int16_t legSwing, int16_t bobOffset) {
    const uint16_t skin = panel.color565(198, 134, 92);
    const uint16_t hair = panel.color565(74, 48, 30);
    const uint16_t shirt = panel.color565(54, 154, 170);
    const uint16_t pants = panel.color565(48, 64, 152);
    const uint16_t shoes = panel.color565(54, 54, 58);
    const uint16_t white = panel.color565(245, 245, 235);
    const uint16_t eye = panel.color565(56, 86, 170);

    const int16_t y = baseline - 18 + bobOffset;
    const int16_t legA = (legSwing > 0) ? 0 : 1;
    const int16_t legB = 1 - legA;

    // 腿和鞋
    panel.fillRect(x + 2, y + 14 + legA, 3, 3, pants);
    panel.fillRect(x + 6, y + 14 + legB, 3, 3, pants);
    panel.fillRect(x + 2, y + 17 + legA, 3, 1, shoes);
    panel.fillRect(x + 6, y + 17 + legB, 3, 1, shoes);

    // 身体和手臂
    panel.fillRect(x + 1, y + 8, 8, 6, shirt);
    panel.fillRect(x - 1, y + 8 + legA, 2, 6, skin);
    panel.fillRect(x + 9, y + 8 + legB, 2, 6, skin);

    // 头、头发和脸
    panel.fillRect(x + 1, y, 8, 8, skin);
    panel.fillRect(x + 1, y, 8, 2, hair);
    panel.fillRect(x + 2, y + 3, 2, 2, white);
    panel.fillRect(x + 6, y + 3, 2, 2, white);
    panel.fillRect(x + 3, y + 4, 1, 1, eye);
    panel.fillRect(x + 7, y + 4, 1, 1, eye);
    panel.fillRect(x + 3, y + 6, 4, 1, panel.color565(126, 78, 56));
  }

  void drawCreeper(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t baseline,
                   int16_t legSwing, int16_t bobOffset) {
    const uint16_t green = panel.color565(94, 190, 60);
    const uint16_t dark = panel.color565(52, 126, 36);
    const uint16_t black = panel.color565(22, 28, 22);

    const int16_t y = baseline - 16 + bobOffset;
    const int16_t legA = (legSwing > 0) ? 0 : 1;

    // 头
    panel.fillRect(x + 1, y, 8, 8, green);
    panel.fillRect(x + 2, y + 1, 2, 2, dark);
    panel.fillRect(x + 1, y + 2, 2, 2, black);
    panel.fillRect(x + 7, y + 2, 2, 2, black);
    panel.fillRect(x + 3, y + 5, 4, 2, black);
    panel.fillRect(x + 4, y + 4, 2, 1, black);

    // 身体和四条腿
    panel.fillRect(x + 2, y + 8, 6, 5, green);
    panel.fillRect(x + 1, y + 13 + legA, 2, 3, dark);
    panel.fillRect(x + 7, y + 13 + (1 - legA), 2, 3, dark);
  }

  void drawZombie(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t baseline,
                  int16_t legSwing, int16_t bobOffset) {
    const uint16_t skin = panel.color565(108, 150, 82);
    const uint16_t shirt = panel.color565(58, 102, 102);
    const uint16_t pants = panel.color565(48, 58, 92);
    const uint16_t black = panel.color565(26, 34, 26);

    const int16_t y = baseline - 18 + bobOffset;
    const int16_t legA = (legSwing > 0) ? 0 : 1;

    // 前伸的手臂
    panel.fillRect(x + 9, y + 8, 5, 2, skin);
    panel.fillRect(x + 9, y + 10, 3, 2, shirt);

    // 腿
    panel.fillRect(x + 2, y + 14 + legA, 3, 4, pants);
    panel.fillRect(x + 6, y + 14 + (1 - legA), 3, 4, pants);

    // 身体
    panel.fillRect(x + 1, y + 8, 8, 6, shirt);

    // 头
    panel.fillRect(x + 1, y, 8, 8, skin);
    panel.fillRect(x + 2, y + 3, 2, 2, black);
    panel.fillRect(x + 6, y + 3, 2, 2, black);
    panel.fillRect(x + 3, y + 6, 4, 1, black);
  }

  void drawPig(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t baseline,
               int16_t legSwing, int16_t bobOffset) {
    const uint16_t pink = panel.color565(242, 164, 164);
    const uint16_t darkPink = panel.color565(204, 112, 112);
    const uint16_t black = panel.color565(40, 30, 30);

    const int16_t y = baseline - 10 + bobOffset;
    const int16_t legA = (legSwing > 0) ? 0 : 1;

    // 身体、头和猪鼻
    panel.fillRect(x + 1, y + 2, 10, 5, pink);
    panel.fillRect(x + 8, y + 1, 5, 5, pink);
    panel.fillRect(x + 11, y + 3, 3, 2, darkPink);
    panel.fillRect(x + 12, y + 3, 1, 1, black);
    panel.fillRect(x + 9, y + 2, 1, 1, black);

    // 短腿
    panel.fillRect(x + 2, y + 7 + legA, 2, 3, darkPink);
    panel.fillRect(x + 7, y + 7 + (1 - legA), 2, 3, darkPink);
  }

  void drawClockSign(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx) {
    const uint16_t border = panel.color565(82, 54, 30);
    const uint16_t wood = panel.color565(150, 108, 66);
    const uint16_t plank = panel.color565(126, 88, 52);

    panel.fillRect(10, 1, 108, 26, border);
    panel.fillRect(12, 3, 104, 22, wood);
    panel.drawFastHLine(12, 9, 104, plank);
    panel.drawFastHLine(12, 20, 104, plank);
    panel.drawPixel(14, 5, border);
    panel.drawPixel(113, 5, border);
    panel.drawPixel(14, 22, border);
    panel.drawPixel(113, 22, border);

    drawClockText(panel, ctx, 10, 1, 108, 26, panel.color565(255, 248, 230),
                  panel.color565(48, 32, 18), true);
  }
};
