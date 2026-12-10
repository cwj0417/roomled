#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <stdio.h>
#include <string.h>

#include "GameFont.h"
#include "GameTypes.h"

// 2048 双人分屏画面：左半 P1、右半 P2，各 64x64
class GameScene {
 public:
  void render(MatrixPanel_I2S_DMA& panel, const g2048::ViewState& state) {
    panel.fillScreen(0);

    // 中间分隔线（深色，避免抢走棋盘注意力）
    const uint16_t divider = panel.color565(22, 32, 44);
    for (int16_t y = 0; y < kHalf * 2; y++) panel.drawPixel(63, y, divider);

    drawHalf(panel, state, 0);
    drawHalf(panel, state, 1);
  }

 private:
  static constexpr int16_t kHalf = 64;
  static constexpr int16_t kTile = 12;
  static constexpr int16_t kGap = 2;
  static constexpr int16_t kBoardX = 5;
  static constexpr int16_t kBoardY = 10;
  static constexpr int16_t kBoardSize = 54;

  struct Palette {
    uint16_t bg;
    uint16_t fg;
  };

  static void drawHalf(MatrixPanel_I2S_DMA& panel,
                       const g2048::ViewState& state, uint8_t index) {
    const int16_t x0 = index * kHalf;
    const g2048::PlayerView& player = state.player[index];

    if (!player.joined) {
      drawWaiting(panel, state, x0);
      return;
    }

    drawHeader(panel, player, index, x0);
    drawBoard(panel, player, x0);

    if (state.ended || player.status != g2048::kPlaying) {
      const char* text = "LOSE";
      if (state.ended && state.winner == index + 1) {
        text = "WIN";
      } else if (state.ended && state.winner == 0 && state.players >= 2) {
        text = "DRAW";
      }
      drawResult(panel, x0, text);
    }
  }

  static void drawHeader(MatrixPanel_I2S_DMA& panel,
                         const g2048::PlayerView& player, uint8_t index,
                         int16_t x0) {
    const uint16_t accent = index == 0 ? panel.color565(34, 211, 238)
                                       : panel.color565(255, 196, 0);
    const uint16_t white = panel.color565(225, 232, 242);
    const uint16_t red = panel.color565(248, 113, 113);

    panel.setTextSize(1);
    panel.setTextColor(accent);
    panel.setCursor(x0 + 4, 1);
    panel.print(index == 0 ? "P1" : "P2");

    char score[12];
    snprintf(score, sizeof(score), "%lu",
             static_cast<unsigned long>(player.score));
    uint16_t scoreColor = white;
    if (player.status == g2048::kDead) {
      scoreColor = red;
    } else if (player.status == g2048::kWin) {
      scoreColor = accent;
    }
    panel.setTextColor(scoreColor);
    const uint16_t width = textWidth(panel, score, 1);
    panel.setCursor(x0 + 60 - static_cast<int16_t>(width), 1);
    panel.print(score);
  }

  static void drawBoard(MatrixPanel_I2S_DMA& panel,
                        const g2048::PlayerView& player, int16_t x0) {
    for (uint8_t row = 0; row < g2048::kSize; row++) {
      for (uint8_t col = 0; col < g2048::kSize; col++) {
        const int16_t x = x0 + kBoardX + col * (kTile + kGap);
        const int16_t y = kBoardY + row * (kTile + kGap);
        const uint16_t value = player.tiles[row * g2048::kSize + col];
        if (!value) {
          panel.fillRect(x, y, kTile, kTile, panel.color565(8, 13, 20));
          continue;
        }
        Palette palette;
        paletteFor(panel, value, palette);
        panel.fillRect(x, y, kTile, kTile, palette.bg);
        drawTileValue(panel, value, x, y, palette.fg);
      }
    }
  }

  static void drawTileValue(MatrixPanel_I2S_DMA& panel, uint16_t value,
                            int16_t x, int16_t y, uint16_t fg) {
    char text[8];
    if (value < 1000) {
      snprintf(text, sizeof(text), "%u", value);
    } else {
      snprintf(text, sizeof(text), "%uK", value / 1000);
    }

    if (value >= 100 && value < 1000) {
      drawTinyNumber(panel, value, x, y + 3, fg);
      return;
    }

    panel.setTextSize(1);
    panel.setTextColor(fg);
    const uint16_t width = textWidth(panel, text, 1);
    panel.setCursor(x + (kTile - static_cast<int16_t>(width)) / 2, y + 3);
    panel.print(text);
  }

  // 3x5 数字：三位数也能塞进 12px 的格子
  static void drawTinyNumber(MatrixPanel_I2S_DMA& panel, uint16_t value,
                             int16_t x, int16_t y, uint16_t color) {
    uint8_t digits[3];
    uint8_t count = 0;
    do {
      digits[count++] = value % 10;
      value /= 10;
    } while (value && count < 3);

    int16_t cursor = x + (kTile - (count * 4 - 1)) / 2;
    for (uint8_t i = count; i > 0; i--) {
      drawTinyDigit(panel, digits[i - 1], cursor, y, color);
      cursor += 4;
    }
  }

  static void drawTinyDigit(MatrixPanel_I2S_DMA& panel, uint8_t digit,
                            int16_t x, int16_t y, uint16_t color) {
    static const uint8_t kDigits[10][5] = {
        {0x7, 0x5, 0x5, 0x5, 0x7}, {0x2, 0x6, 0x2, 0x2, 0x2},
        {0x7, 0x1, 0x7, 0x4, 0x7}, {0x7, 0x1, 0x3, 0x1, 0x7},
        {0x5, 0x5, 0x7, 0x1, 0x1}, {0x7, 0x4, 0x7, 0x1, 0x7},
        {0x7, 0x4, 0x7, 0x5, 0x7}, {0x7, 0x1, 0x2, 0x2, 0x2},
        {0x7, 0x5, 0x7, 0x5, 0x7}, {0x7, 0x5, 0x7, 0x1, 0x7},
    };
    if (digit > 9) return;
    for (uint8_t row = 0; row < 5; row++) {
      for (uint8_t col = 0; col < 3; col++) {
        if (kDigits[digit][row] & (0x4 >> col)) {
          panel.drawPixel(x + col, y + row, color);
        }
      }
    }
  }

  static void drawResult(MatrixPanel_I2S_DMA& panel, int16_t x0,
                         const char* text) {
    const int16_t bandX = x0 + kBoardX;
    const int16_t bandY = kBoardY + 18;
    panel.fillRect(bandX, bandY, kBoardSize, 18, 0);

    const bool win = strcmp(text, "WIN") == 0;
    const bool draw = strcmp(text, "DRAW") == 0;
    const uint16_t border = win ? panel.color565(255, 196, 0)
                          : draw ? panel.color565(148, 163, 184)
                                 : panel.color565(248, 113, 113);
    const uint16_t color = win ? panel.color565(255, 214, 64)
                         : draw ? panel.color565(203, 213, 225)
                                : panel.color565(252, 165, 165);
    panel.drawRect(bandX, bandY, kBoardSize, 18, border);

    panel.setTextSize(2);
    panel.setTextColor(color);
    const uint16_t width = textWidth(panel, text, 2);
    panel.setCursor(bandX + (kBoardSize - static_cast<int16_t>(width)) / 2,
                    bandY + 3);
    panel.print(text);
  }

  static void drawWaiting(MatrixPanel_I2S_DMA& panel,
                          const g2048::ViewState& state, int16_t x0) {
    const bool blink = (state.now / 500) % 2 == 0;
    const uint16_t color = blink ? panel.color565(150, 168, 190)
                                 : panel.color565(82, 96, 116);

    static const uint8_t kLine1[] = {gamefont::kDeng, gamefont::kDai,
                                     gamefont::kWan, gamefont::kJia};
    drawGlyphs(panel, x0 + 2, 17, kLine1, 4, color);

    // 第二行："2" 是半角数字，跟中文之间少留一点空隙
    int16_t x = x0 + 11;
    drawGlyph(panel, x, 34, gamefont::kTwo, color);
    x += 11;
    drawGlyph(panel, x, 34, gamefont::kJiaRu, color);
    x += gamefont::kGlyphSize;
    drawGlyph(panel, x, 34, gamefont::kRu, color);
  }

  static void drawGlyphs(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                         const uint8_t* glyphs, uint8_t count, uint16_t color) {
    for (uint8_t g = 0; g < count; g++) {
      drawGlyph(panel, x + g * gamefont::kGlyphSize, y, glyphs[g], color);
    }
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

  static uint16_t textWidth(MatrixPanel_I2S_DMA& panel, const char* text,
                            uint8_t size) {
    int16_t bx = 0;
    int16_t by = 0;
    uint16_t w = 0;
    uint16_t h = 0;
    panel.setTextSize(size);
    panel.getTextBounds(text, 0, 0, &bx, &by, &w, &h);
    return w;
  }

  static void paletteFor(MatrixPanel_I2S_DMA& panel, uint16_t value,
                         Palette& palette) {
    switch (value) {
      case 2:
        palette = {panel.color565(22, 32, 46), panel.color565(190, 205, 225)};
        break;
      case 4:
        palette = {panel.color565(34, 52, 76), panel.color565(214, 228, 246)};
        break;
      case 8:
        palette = {panel.color565(0, 96, 180), panel.color565(240, 248, 255)};
        break;
      case 16:
        palette = {panel.color565(0, 150, 165), panel.color565(8, 20, 20)};
        break;
      case 32:
        palette = {panel.color565(0, 165, 105), panel.color565(8, 20, 12)};
        break;
      case 64:
        palette = {panel.color565(190, 155, 0), panel.color565(24, 18, 0)};
        break;
      case 128:
        palette = {panel.color565(210, 125, 0), panel.color565(26, 16, 0)};
        break;
      case 256:
        palette = {panel.color565(215, 75, 35), panel.color565(255, 240, 230)};
        break;
      case 512:
        palette = {panel.color565(200, 40, 75), panel.color565(255, 235, 240)};
        break;
      case 1024:
        palette = {panel.color565(145, 70, 205), panel.color565(245, 238, 255)};
        break;
      default:
        palette = {panel.color565(255, 205, 0), panel.color565(40, 26, 0)};
        break;
    }
  }
};
