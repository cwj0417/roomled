#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <stdio.h>

#include "GameFont.h"
#include "TankGame.h"

// 坦克大战画面：整屏竞技场 + 结果 / 等待覆盖
class TankScene {
 public:
  void render(MatrixPanel_I2S_DMA& panel, const tank::View& view) {
    panel.fillScreen(0);
    if (view.waiting) {
      drawWaiting(panel, view);
      drawHud(panel, view);
      return;
    }

    drawBackground(panel);
    drawWalls(panel, view);
    drawBases(panel, view);
    drawBullets(panel, view);
    drawTanks(panel, view);
    drawHud(panel, view);
    if (view.ended) drawResult(panel, view);
  }

 private:
  static void drawBackground(MatrixPanel_I2S_DMA& panel) {
    const uint16_t dot = panel.color565(12, 18, 28);
    for (int16_t y = 7; y < tank::kArenaH - 4; y += 10) {
      for (int16_t x = 7; x < tank::kArenaW - 4; x += 10) {
        panel.drawPixel(x, y, dot);
      }
    }
  }

  static void drawWalls(MatrixPanel_I2S_DMA& panel, const tank::View& view) {
    const uint16_t brick = panel.color565(126, 84, 44);
    const uint16_t edge = panel.color565(66, 42, 20);
    for (uint8_t row = 0; row < tank::kRows; row++) {
      for (uint8_t col = 0; col < tank::kCols; col++) {
        if (view.tiles[row * tank::kCols + col] != tank::kTileBrick) continue;
        const int16_t x = col * tank::kTile;
        const int16_t y = row * tank::kTile;
        panel.fillRect(x, y, tank::kTile, tank::kTile, brick);
        panel.drawFastHLine(x, y + tank::kTile - 1, tank::kTile, edge);
        panel.drawFastVLine(x + tank::kTile - 1, y, tank::kTile, edge);
      }
    }
  }

  // 老家是 2x2 格，找到左上角那格后整块画成 8x8 的小房子，废墟画成碎砖
  static void drawBases(MatrixPanel_I2S_DMA& panel, const tank::View& view) {
    const uint16_t p1 = panel.color565(34, 211, 238);
    const uint16_t p2 = panel.color565(255, 196, 0);
    const uint16_t rubble = panel.color565(70, 76, 88);
    for (uint8_t row = 0; row < tank::kRows; row++) {
      for (uint8_t col = 0; col < tank::kCols; col++) {
        const uint8_t tile = view.tiles[row * tank::kCols + col];
        const bool isP1 = tile == tank::kTileBaseP1 || tile == tank::kTileRubbleP1;
        const bool isP2 = tile == tank::kTileBaseP2 || tile == tank::kTileRubbleP2;
        if (!isP1 && !isP2) continue;
        if (col > 0 && view.tiles[row * tank::kCols + col - 1] == tile) continue;
        if (row > 0 && view.tiles[(row - 1) * tank::kCols + col] == tile) continue;
        const bool alive = tile == tank::kTileBaseP1 || tile == tank::kTileBaseP2;
        drawBaseSprite(panel, col * tank::kTile, row * tank::kTile,
                       alive ? (isP1 ? p1 : p2) : rubble, alive,
                       panel.color565(8, 12, 18));
      }
    }
  }

  static void drawBaseSprite(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                             uint16_t color, bool alive, uint16_t door) {
    static const uint8_t kHouse[8] = {
        0b00011000, 0b00111100, 0b01111110, 0b11111111,
        0b11111111, 0b11011011, 0b11111111, 0b01111110,
    };
    static const uint8_t kRuin[8] = {
        0b00000000, 0b01001000, 0b00110100, 0b01000110,
        0b00110000, 0b01001100, 0b00100110, 0b01001000,
    };
    const uint8_t* rows = alive ? kHouse : kRuin;
    for (uint8_t row = 0; row < 8; row++) {
      for (uint8_t col = 0; col < 8; col++) {
        if (!(rows[row] & (1u << (7 - col)))) continue;
        // 房子中间挖一个 2x2 的门，一眼能认出是老家
        if (alive && row >= 5 && row <= 6 && col >= 3 && col <= 4) {
          panel.drawPixel(x + col, y + row, door);
        } else {
          panel.drawPixel(x + col, y + row, color);
        }
      }
    }
  }

  static void drawTanks(MatrixPanel_I2S_DMA& panel, const tank::View& view) {
    const uint16_t white = panel.color565(240, 248, 255);
    for (uint8_t i = 0; i < tank::kMaxPlayers; i++) {
      if (!view.joined[i]) continue;
      if (view.invuln[i] && (view.now / 130) % 2 == 0) continue;

      const uint16_t body = view.flash[i]
                                ? white
                                : (i == 0 ? panel.color565(34, 211, 238)
                                          : panel.color565(255, 196, 0));
      const uint16_t core = i == 0 ? panel.color565(10, 74, 88)
                                   : panel.color565(96, 68, 0);
      const int16_t x = view.x[i];
      const int16_t y = view.y[i];

      switch (view.dir[i]) {
        case tank::kUp:
          panel.fillRect(x - 1, y - 7, 2, 5, body);
          break;
        case tank::kRight:
          panel.fillRect(x + 2, y - 1, 5, 2, body);
          break;
        case tank::kDown:
          panel.fillRect(x - 1, y + 2, 2, 5, body);
          break;
        default:
          panel.fillRect(x - 7, y - 1, 5, 2, body);
          break;
      }
      panel.fillRect(x - 3, y - 3, 7, 7, body);
      panel.fillRect(x - 1, y - 1, 3, 3, core);
    }
  }

  static void drawBullets(MatrixPanel_I2S_DMA& panel, const tank::View& view) {
    const uint16_t color = panel.color565(255, 236, 180);
    for (uint8_t i = 0; i < view.bulletCount; i++) {
      panel.fillRect(view.bullets[i].x - 1, view.bullets[i].y - 1, 2, 2,
                     color);
    }
  }

  static void drawHud(MatrixPanel_I2S_DMA& panel, const tank::View& view) {
    for (uint8_t i = 0; i < tank::kMaxPlayers; i++) {
      const uint16_t alive = i == 0 ? panel.color565(34, 211, 238)
                                    : panel.color565(255, 196, 0);
      const uint16_t lost = panel.color565(32, 40, 50);
      for (uint8_t pip = 0; pip < tank::kMaxHp; pip++) {
        const int16_t x = i == 0 ? 6 + pip * 8 : 100 + pip * 8;
        panel.fillRect(x, 1, 6, 2, pip < view.hp[i] ? alive : lost);
      }
      // 老家状态：亮块表示还在，灰块表示已经被端掉
      const int16_t baseX = i == 0 ? 32 : 92;
      panel.fillRect(baseX, 0, 4, 4, view.base[i] ? alive : lost);
    }
  }

  static void drawWaiting(MatrixPanel_I2S_DMA& panel, const tank::View& view) {
    const bool blink = (view.now / 500) % 2 == 0;
    const uint16_t color = blink ? panel.color565(150, 168, 190)
                                 : panel.color565(82, 96, 116);

    static const uint8_t kLine1[] = {gamefont::kDeng, gamefont::kDai,
                                     gamefont::kWan, gamefont::kJia};
    for (uint8_t i = 0; i < 4; i++) {
      drawGlyph(panel, 34 + i * gamefont::kGlyphSize, 17, kLine1[i], color);
    }
    drawGlyph(panel, 43, 34, gamefont::kTwo, color);
    drawGlyph(panel, 54, 34, gamefont::kJiaRu, color);
    drawGlyph(panel, 69, 34, gamefont::kRu, color);
  }

  static void drawGlyph(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                        uint8_t glyph, uint16_t color) {
    const uint16_t* rows = gamefont::GLYPHS[glyph];
    for (uint8_t row = 0; row < gamefont::kGlyphSize; row++) {
      for (uint8_t col = 0; col < gamefont::kGlyphSize; col++) {
        if (rows[row] & (1u << (gamefont::kGlyphSize - 1 - col))) {
          panel.drawPixel(x + col, y + row, color);
        }
      }
    }
  }

  static void drawResult(MatrixPanel_I2S_DMA& panel, const tank::View& view) {
    const int16_t bandX = 14;
    const int16_t bandY = 21;
    const int16_t bandW = 100;
    const int16_t bandH = 22;
    panel.fillRect(bandX, bandY, bandW, bandH, 0);
    const uint16_t border = panel.color565(255, 196, 0);
    panel.drawRect(bandX, bandY, bandW, bandH, border);

    char text[10];
    if (view.winner) {
      snprintf(text, sizeof(text), "P%u WIN", view.winner);
    } else {
      snprintf(text, sizeof(text), "DRAW");
    }
    panel.setTextSize(2);
    panel.setTextColor(panel.color565(255, 214, 64));
    int16_t bx = 0;
    int16_t by = 0;
    uint16_t w = 0;
    uint16_t h = 0;
    panel.getTextBounds(text, 0, 0, &bx, &by, &w, &h);
    panel.setCursor(bandX + (bandW - static_cast<int16_t>(w)) / 2, bandY + 4);
    panel.print(text);
  }
};
