#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

#include "font5x7.h"

// 主机端模拟 HUB75 面板：只实现主题用到的 Adafruit_GFX 子集。
// 像素格式与固件一致（RGB565），渲染结果可导出为 PPM/PNG 预览。
class MatrixPanel_I2S_DMA {
 public:
  static constexpr int16_t WIDTH = 128;
  static constexpr int16_t HEIGHT = 64;

  uint16_t fb[WIDTH * HEIGHT] = {};

  uint16_t color565(uint8_t r, uint8_t g, uint8_t b) const {
    return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) |
                                 (b >> 3));
  }

  void fillScreen(uint16_t color) {
    for (int i = 0; i < WIDTH * HEIGHT; i++) fb[i] = color;
  }

  void drawPixel(int16_t x, int16_t y, uint16_t color) {
    if (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) return;
    fb[y * WIDTH + x] = color;
  }

  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) {
    for (int16_t i = 0; i < w; i++) drawPixel(x + i, y, color);
  }

  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) {
    for (int16_t i = 0; i < h; i++) drawPixel(x, y + i, color);
  }

  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    for (int16_t j = 0; j < h; j++) drawFastHLine(x, y + j, w, color);
  }

  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) {
    drawFastHLine(x, y, w, color);
    drawFastHLine(x, y + h - 1, w, color);
    drawFastVLine(x, y, h, color);
    drawFastVLine(x + w - 1, y, h, color);
  }

  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                uint16_t color) {
    int16_t dx = static_cast<int16_t>(std::abs(x1 - x0));
    const int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t dy = static_cast<int16_t>(-std::abs(y1 - y0));
    const int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = static_cast<int16_t>(dx + dy);
    for (;;) {
      drawPixel(x0, y0, color);
      if (x0 == x1 && y0 == y1) break;
      const int16_t e2 = static_cast<int16_t>(2 * err);
      if (e2 >= dy) {
        err = static_cast<int16_t>(err + dy);
        x0 = static_cast<int16_t>(x0 + sx);
      }
      if (e2 <= dx) {
        err = static_cast<int16_t>(err + dx);
        y0 = static_cast<int16_t>(y0 + sy);
      }
    }
  }

  void fillCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    for (int16_t dy = -r; dy <= r; dy++) {
      const int16_t w =
          static_cast<int16_t>(std::sqrt(static_cast<float>(r * r - dy * dy)));
      drawFastHLine(x0 - w, y0 + dy, 2 * w + 1, color);
    }
  }

  void drawCircle(int16_t x0, int16_t y0, int16_t r, uint16_t color) {
    int16_t f = static_cast<int16_t>(1 - r);
    int16_t ddF_x = 1;
    int16_t ddF_y = static_cast<int16_t>(-2 * r);
    int16_t x = 0;
    int16_t y = r;
    drawPixel(x0, y0 + r, color);
    drawPixel(x0, y0 - r, color);
    drawPixel(x0 + r, y0, color);
    drawPixel(x0 - r, y0, color);
    while (x < y) {
      if (f >= 0) {
        y--;
        ddF_y = static_cast<int16_t>(ddF_y + 2);
        f = static_cast<int16_t>(f + ddF_y);
      }
      x++;
      ddF_x = static_cast<int16_t>(ddF_x + 2);
      f = static_cast<int16_t>(f + ddF_x);
      drawPixel(x0 + x, y0 + y, color);
      drawPixel(x0 - x, y0 + y, color);
      drawPixel(x0 + x, y0 - y, color);
      drawPixel(x0 - x, y0 - y, color);
      drawPixel(x0 + y, y0 + x, color);
      drawPixel(x0 - y, y0 + x, color);
      drawPixel(x0 + y, y0 - x, color);
      drawPixel(x0 - y, y0 - x, color);
    }
  }

  void drawRGBBitmap(int16_t x, int16_t y, const uint16_t* bitmap, int16_t w,
                     int16_t h) {
    for (int16_t j = 0; j < h; j++) {
      for (int16_t i = 0; i < w; i++) {
        drawPixel(x + i, y + j, bitmap[j * w + i]);
      }
    }
  }

  void setTextSize(uint8_t s) { textSize_ = s ? s : 1; }

  void setTextColor(uint16_t color) {
    textColor_ = color;
    transparent_ = true;
  }

  void setTextColor(uint16_t color, uint16_t bg) {
    textColor_ = color;
    textBg_ = bg;
    transparent_ = false;
  }

  void setCursor(int16_t x, int16_t y) {
    cursorX_ = x;
    cursorY_ = y;
  }

  void print(const char* text) {
    while (*text) drawChar(*text++);
  }

  void getTextBounds(const char* text, int16_t x, int16_t y, int16_t* x1,
                     int16_t* y1, uint16_t* w, uint16_t* h) {
    int16_t minX = 32767;
    int16_t minY = 32767;
    int16_t maxX = -32768;
    int16_t maxY = -32768;
    int16_t curX = x;
    int16_t curY = y;

    while (*text) {
      const uint8_t* glyph = glyph5x7(*text++);
      for (uint8_t col = 0; col < 5; col++) {
        for (uint8_t row = 0; row < 7; row++) {
          if (!(glyph[col] & (1 << row))) continue;
          const int16_t px = static_cast<int16_t>(curX + col * textSize_);
          const int16_t py = static_cast<int16_t>(curY + row * textSize_);
          if (px < minX) minX = px;
          if (py < minY) minY = py;
          if (px + textSize_ - 1 > maxX) maxX = px + textSize_ - 1;
          if (py + textSize_ - 1 > maxY) maxY = py + textSize_ - 1;
        }
      }
      curX = static_cast<int16_t>(curX + 6 * textSize_);
    }

    if (maxX < minX) {
      *x1 = x;
      *y1 = y;
      *w = 0;
      *h = 0;
      return;
    }
    *x1 = minX;
    *y1 = minY;
    *w = static_cast<uint16_t>(maxX - minX + 1);
    *h = static_cast<uint16_t>(maxY - minY + 1);
  }

 private:
  void drawChar(char c) {
    const uint8_t* glyph = glyph5x7(c);
    for (uint8_t col = 0; col < 5; col++) {
      for (uint8_t row = 0; row < 7; row++) {
        const bool on = (glyph[col] & (1 << row)) != 0;
        if (!on && transparent_) continue;
        fillRect(static_cast<int16_t>(cursorX_ + col * textSize_),
                 static_cast<int16_t>(cursorY_ + row * textSize_), textSize_,
                 textSize_, on ? textColor_ : textBg_);
      }
    }
    cursorX_ = static_cast<int16_t>(cursorX_ + 6 * textSize_);
  }

  uint8_t textSize_ = 1;
  uint16_t textColor_ = 0xFFFF;
  uint16_t textBg_ = 0x0000;
  bool transparent_ = true;
  int16_t cursorX_ = 0;
  int16_t cursorY_ = 0;
};
