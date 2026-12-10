#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <math.h>

#include "EnvText.h"
#include "ThemeTypes.h"

// 主题 2：大耳狗坐在倾斜的月牙上，左上方太阳显示小时，右下方星星显示分钟。
// 形象按官方设定：白色小狗、浅棕描边、长而下垂的圆头耳朵、蓝色竖椭圆眼、
// 粉腮红、小 w 嘴、肉桂卷尾巴，不戴围巾。
// 耳朵使用路径帧动画：每帧一套路径偏移，沿路径展开成多边形后整体填充，
// 不是用圆形拼出来的。
class CinnamorollTheme {
 public:
  void render(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx) {
    drawSky(panel);
    drawTwinkles(panel, ctx.now);
    drawMoon(panel);
    drawSun(panel);
    drawStar(panel);
    drawCloud(panel);
    drawCinnamoroll(panel, ctx.now);
    drawTime(panel, ctx);

    // 底部浅色区域用深色字显示温湿度气压
    drawEnvLine(panel, ctx.env, 13, 56, panel.color565(64, 78, 108));
  }

 private:
  struct Point {
    int16_t x;
    int16_t y;
  };

  static constexpr int16_t HOUR_X = 14;
  static constexpr int16_t HOUR_Y = 22;
  static constexpr int16_t MINUTE_X = 110;
  static constexpr int16_t MINUTE_Y = 42;

  // 耳朵绕与头部的接触点沿 z 轴（屏幕平面内）转动：
  // 身体上浮时耳朵向上转，落下时向下转，形成连贯的呼吸感
  static float earAngle(uint32_t now) {
    constexpr float kTau = 6.2831853f;
    constexpr float kDeg = 0.0174533f;
    const float phase = static_cast<float>(now % 1400) / 1400.0f;
    // bob 为 0 时本体在上方，此时 sin 为正，正角度让左耳上翘
    return 5.0f * kDeg * sinf(phase * kTau);
  }

  void drawSky(MatrixPanel_I2S_DMA& panel) {
    // 参考图的浅蓝天空，四段渐变
    panel.fillRect(0, 0, PANEL_WIDTH, 16, panel.color565(120, 186, 236));
    panel.fillRect(0, 16, PANEL_WIDTH, 16, panel.color565(146, 202, 242));
    panel.fillRect(0, 32, PANEL_WIDTH, 16, panel.color565(172, 214, 246));
    panel.fillRect(0, 48, PANEL_WIDTH, 16, panel.color565(196, 226, 250));
  }

  void drawTwinkles(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    const uint16_t white = panel.color565(255, 255, 255);
    const uint16_t pink = panel.color565(255, 176, 208);
    drawSparkle(panel, 26, 7, ((now / 500) & 1) ? white : pink);
    drawSparkle(panel, 48, 4, ((now / 500 + 1) & 1) ? pink : white);
    drawSparkle(panel, 78, 3, ((now / 500 + 2) & 1) ? white : pink);
    drawSparkle(panel, 96, 10, ((now / 500 + 3) & 1) ? pink : white);

    const uint16_t heart = panel.color565(255, 150, 190);
    drawHeart(panel, 8, 50, heart);
    drawHeart(panel, 120, 58, heart);
  }

  static void drawSparkle(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                          uint16_t color) {
    panel.drawPixel(x, y, color);
    panel.drawPixel(x - 1, y, color);
    panel.drawPixel(x + 1, y, color);
    panel.drawPixel(x, y - 1, color);
    panel.drawPixel(x, y + 1, color);
  }

  static void drawHeart(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                        uint16_t color) {
    panel.drawPixel(x, y, color);
    panel.drawPixel(x + 3, y, color);
    panel.drawFastHLine(x, y + 1, 4, color);
    panel.drawPixel(x + 1, y + 2, color);
    panel.drawPixel(x + 2, y + 2, color);
  }

  void drawSun(MatrixPanel_I2S_DMA& panel) {
    const uint16_t glow = panel.color565(255, 242, 196);
    const uint16_t core = panel.color565(255, 226, 122);
    const uint16_t ray = panel.color565(255, 204, 96);

    // 柔和外圈光晕
    panel.fillCircle(HOUR_X, HOUR_Y, 16, glow);

    // 8 根圆头光线，长短交替，末端做圆角
    for (uint8_t i = 0; i < 8; i++) {
      const float a = i * 0.7853982f;
      const float ca = cosf(a);
      const float sa = sinf(a);
      const int16_t len = (i & 1) ? 18 : 20;
      const int16_t x1 = HOUR_X + static_cast<int16_t>(lroundf(ca * 13));
      const int16_t y1 = HOUR_Y + static_cast<int16_t>(lroundf(sa * 13));
      const int16_t x2 = HOUR_X + static_cast<int16_t>(lroundf(ca * len));
      const int16_t y2 = HOUR_Y + static_cast<int16_t>(lroundf(sa * len));
      // 沿法线方向偏移 1 像素，让光线粗细均匀
      const int16_t nx = -static_cast<int16_t>(lroundf(sa));
      const int16_t ny = static_cast<int16_t>(lroundf(ca));
      panel.drawLine(x1, y1, x2, y2, ray);
      panel.drawLine(x1 + nx, y1 + ny, x2 + nx, y2 + ny, ray);
      panel.fillCircle(x2, y2, 1, ray);
    }

    panel.fillCircle(HOUR_X, HOUR_Y, 14, core);
  }

  void drawStar(MatrixPanel_I2S_DMA& panel) {
    const uint16_t face = panel.color565(255, 228, 126);
    const uint16_t edge = panel.color565(216, 182, 118);

    // 圆润的五角星：外 17.5 / 内 7.5，星身较饱满，中央圆盘正好藏在星形内
    Point starEdge[10];
    Point starFace[10];
    for (uint8_t i = 0; i < 10; i++) {
      const float a = -1.5707963f + i * 0.6283185f;
      const float rEdge = (i & 1) ? 7.5f : 17.5f;
      const float rFace = (i & 1) ? 6.9f : 16.7f;
      starEdge[i].x =
          static_cast<int16_t>(lroundf(MINUTE_X + cosf(a) * rEdge));
      starEdge[i].y =
          static_cast<int16_t>(lroundf(MINUTE_Y + sinf(a) * rEdge));
      starFace[i].x =
          static_cast<int16_t>(lroundf(MINUTE_X + cosf(a) * rFace));
      starFace[i].y =
          static_cast<int16_t>(lroundf(MINUTE_Y + sinf(a) * rFace));
    }
    fillPolygon(panel, starEdge, 10, edge);
    fillPolygon(panel, starFace, 10, face);

    // 中央圆盘保证两位分钟数字有完整底色
    panel.fillCircle(MINUTE_X, MINUTE_Y, 11, face);
  }

  // 月牙：沿一段真正的圆弧展开，两端自然收尖、中间最厚。
  // 圆的曲率固定，不做横向拉伸，形状更自然。
  static void buildMoonBand(Point* pts, int16_t grow) {
    constexpr int16_t SEG = 28;
    constexpr float CX = 73.50f;
    constexpr float CY = 14.49f;
    constexpr float R = 35.11f;
    constexpr float A_START = 3.4451f;  // 左上尖
    constexpr float A_END = 0.9474f;    // 右下尖，末端向上翘
    constexpr float kPi = 3.14159265f;

    for (int16_t i = 0; i <= SEG; i++) {
      const float t = static_cast<float>(i) / SEG;
      const float a = A_START + (A_END - A_START) * t;
      const float ca = cosf(a);
      const float sa = sinf(a);
      const int16_t x = static_cast<int16_t>(lroundf(CX + R * ca));
      const int16_t y = static_cast<int16_t>(lroundf(CY + R * sa));

      // 半宽沿弧长做平滑的正弦收放，两端为 1 像素
      const int16_t half =
          static_cast<int16_t>(lroundf(1.0f + 6.0f * sinf(kPi * t))) + grow;
      const int16_t ox = static_cast<int16_t>(lroundf(ca * half));
      const int16_t oy = static_cast<int16_t>(lroundf(sa * half));
      const int16_t rev = 2 * SEG + 1 - i;

      pts[i].x = x + ox;
      pts[i].y = y + oy;
      pts[rev].x = x - ox;
      pts[rev].y = y - oy;
    }
  }

  void drawMoon(MatrixPanel_I2S_DMA& panel) {
    constexpr int16_t SEG = 28;
    const uint16_t outline = panel.color565(214, 182, 128);
    const uint16_t cream = panel.color565(255, 240, 186);
    Point band[2 * (SEG + 1)];

    buildMoonBand(band, 1);
    fillPolygon(panel, band, 2 * (SEG + 1), outline);
    buildMoonBand(band, 0);
    fillPolygon(panel, band, 2 * (SEG + 1), cream);

    // 淡淡的环形山，避免月牙太平
    const uint16_t crater = panel.color565(244, 230, 176);
    panel.fillCircle(43, 34, 2, crater);
    panel.fillCircle(84, 47, 2, crater);
    panel.fillCircle(60, 51, 1, crater);
  }

  void drawCloud(MatrixPanel_I2S_DMA& panel) {
    const uint16_t white = panel.color565(246, 252, 255);
    panel.fillCircle(50, 61, 4, white);
    panel.fillCircle(64, 62, 5, white);
    panel.fillCircle(78, 61, 4, white);
    panel.fillRect(46, 61, 36, 3, white);
  }

  void drawCinnamoroll(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    const uint16_t outline = panel.color565(198, 168, 132);
    const uint16_t white = panel.color565(253, 251, 250);
    const uint16_t eye = panel.color565(74, 160, 220);
    const uint16_t blush = panel.color565(250, 186, 204);

    // 呼吸：每 0.7 秒轻轻上浮 1 像素
    const int16_t bob = ((now / 700) & 1) ? 1 : 0;
    const int16_t hx = 64;
    const int16_t hy = 25 + bob;

    // 肉桂卷尾巴（身体左下，从身体后侧露出来）
    panel.fillCircle(hx - 9, hy + 15, 4, outline);
    panel.fillCircle(hx - 9, hy + 15, 3, white);
    panel.drawCircle(hx - 9, hy + 15, 1, outline);
    panel.drawPixel(hx - 9, hy + 15, outline);

    // 小圆身体
    fillEllipse(panel, hx, hy + 12, 8, 6, outline);
    fillEllipse(panel, hx, hy + 12, 7, 5, white);

    // 耳朵先画、头后画：耳根被头部盖住，轮廓自然连成一整块。
    // 耳根提到眼睛上沿，中心线先下垂、末端再向外弯出去；
    // 整只耳朵绕耳根（与头部的接触点）旋转，两耳镜像同步
    const float angle = earAngle(now);
    drawEar(panel, hx - 8, hy - 3, hx - 12, hy - 1, hx - 15, hy + 6, hx - 19,
            hy + 8, outline, 1, 4, angle);
    drawEar(panel, hx + 8, hy - 3, hx + 12, hy - 1, hx + 15, hy + 6, hx + 19,
            hy + 8, outline, 1, 4, -angle);
    drawEar(panel, hx - 8, hy - 3, hx - 12, hy - 1, hx - 15, hy + 6, hx - 19,
            hy + 8, white, 0, 4, angle);
    drawEar(panel, hx + 8, hy - 3, hx + 12, hy - 1, hx + 15, hy + 6, hx + 19,
            hy + 8, white, 0, 4, -angle);

    // 头部：上窄下宽的圆角三角（脸颊最宽）
    // 白色层跳过最上一行，让头顶整行由棕色描边包住
    drawHead(panel, hx, hy, outline, 1, 0);
    drawHead(panel, hx, hy, white, 0, 1);

    // 蓝色竖椭圆眼睛 + 高光
    panel.fillRect(hx - 6, hy - 3, 1, 5, eye);
    panel.fillRect(hx - 7, hy - 2, 1, 3, eye);
    panel.fillRect(hx - 5, hy - 2, 1, 3, eye);
    panel.fillRect(hx + 6, hy - 3, 1, 5, eye);
    panel.fillRect(hx + 5, hy - 2, 1, 3, eye);
    panel.fillRect(hx + 7, hy - 2, 1, 3, eye);
    panel.drawPixel(hx - 6, hy - 3, white);
    panel.drawPixel(hx + 6, hy - 3, white);

    // 粉色腮红 + 小 w 嘴
    panel.fillRect(hx - 9, hy + 2, 3, 2, blush);
    panel.fillRect(hx + 7, hy + 2, 3, 2, blush);
    panel.drawPixel(hx - 2, hy + 3, outline);
    panel.drawPixel(hx - 1, hy + 4, outline);
    panel.drawPixel(hx, hy + 3, outline);
    panel.drawPixel(hx + 1, hy + 4, outline);
    panel.drawPixel(hx + 2, hy + 3, outline);

    // 两只前爪搭在身体底部
    panel.fillCircle(hx - 4, hy + 14, 3, outline);
    panel.fillCircle(hx - 4, hy + 14, 2, white);
    panel.fillCircle(hx + 4, hy + 14, 3, outline);
    panel.fillCircle(hx + 4, hy + 14, 2, white);
  }

  static constexpr int16_t EAR_SEG = 10;

  // 把三次贝塞尔中心路径拓宽成闭合多边形：靠脸一侧更厚向外鼓，
  // 外侧收薄，末端自然外弯；grow 用于描边层
  static void buildEar(Point* outer, int16_t bx, int16_t by, int16_t c1x,
                       int16_t c1y, int16_t c2x, int16_t c2y, int16_t tx,
                       int16_t ty, int16_t grow) {
    constexpr int16_t SEG = EAR_SEG;
    constexpr float kPi = 3.14159265f;
    for (int16_t i = 0; i <= SEG; i++) {
      const float t = static_cast<float>(i) / static_cast<float>(SEG);
      const float u = 1.0f - t;
      const float w0 = u * u * u;
      const float w1 = 3.0f * u * u * t;
      const float w2 = 3.0f * u * t * t;
      const float w3 = t * t * t;
      const float px = w0 * bx + w1 * c1x + w2 * c2x + w3 * tx;
      const float py = w0 * by + w1 * c1y + w2 * c2y + w3 * ty;
      const float dx = 3.0f * u * u * (c1x - bx) +
                       6.0f * u * t * (c2x - c1x) +
                       3.0f * t * t * (tx - c2x);
      const float dy = 3.0f * u * u * (c1y - by) +
                       6.0f * u * t * (c2y - c1y) +
                       3.0f * t * t * (ty - c2y);
      const float len = sqrtf(dx * dx + dy * dy);
      const int16_t hOuter = static_cast<int16_t>(
                                 lroundf(1.4f + 1.8f * sinf(kPi * t))) +
                             grow;
      const int16_t hInner = static_cast<int16_t>(
                                 lroundf(2.4f + 2.2f * sinf(kPi * t))) +
                             grow;
      // 左耳方向朝左下，法线 (-dy, dx) 指向外侧；右耳相反
      const bool leftEar = tx < bx;
      const int16_t hPos = leftEar ? hOuter : hInner;
      const int16_t hNeg = leftEar ? hInner : hOuter;
      const int16_t rev = 2 * SEG + 1 - i;
      const int16_t pxo =
          static_cast<int16_t>(lroundf(-dy / len * hPos));
      const int16_t pyo =
          static_cast<int16_t>(lroundf(dx / len * hPos));
      const int16_t pxi =
          static_cast<int16_t>(lroundf(-dy / len * hNeg));
      const int16_t pyi =
          static_cast<int16_t>(lroundf(dx / len * hNeg));
      outer[i].x = static_cast<int16_t>(lroundf(px)) + pxo;
      outer[i].y = static_cast<int16_t>(lroundf(py)) + pyo;
      outer[rev].x = static_cast<int16_t>(lroundf(px)) - pxi;
      outer[rev].y = static_cast<int16_t>(lroundf(py)) - pyi;
    }
  }

  // 绕耳根在屏幕平面内旋转
  static void rotateAround(float& x, float& y, float cx, float cy, float sinA,
                           float cosA) {
    const float dx = x - cx;
    const float dy = y - cy;
    x = cx + dx * cosA - dy * sinA;
    y = cy + dx * sinA + dy * cosA;
  }

  static void drawEar(MatrixPanel_I2S_DMA& panel, int16_t bx, int16_t by,
                      int16_t c1x, int16_t c1y, int16_t c2x, int16_t c2y,
                      int16_t tx, int16_t ty, uint16_t color, int16_t grow,
                      int16_t capR, float angle) {
    // 控制点绕耳根旋转，耳根不动，耳朵不会被甩离头部
    const float sinA = sinf(angle);
    const float cosA = cosf(angle);
    float x1 = c1x, y1 = c1y, x2 = c2x, y2 = c2y, xt = tx, yt = ty;
    rotateAround(x1, y1, bx, by, sinA, cosA);
    rotateAround(x2, y2, bx, by, sinA, cosA);
    rotateAround(xt, yt, bx, by, sinA, cosA);

    Point outer[2 * (EAR_SEG + 1)];
    const int16_t capX = static_cast<int16_t>(lroundf(xt));
    const int16_t capY = static_cast<int16_t>(lroundf(yt));
    panel.fillCircle(capX, capY, capR + grow, color);
    buildEar(outer, bx, by, static_cast<int16_t>(lroundf(x1)),
             static_cast<int16_t>(lroundf(y1)),
             static_cast<int16_t>(lroundf(x2)),
             static_cast<int16_t>(lroundf(y2)), capX, capY, grow);
    fillPolygon(panel, outer, 2 * (EAR_SEG + 1), color);
  }

  // 头部轮廓：从头顶到下巴逐行的半宽，上窄下宽，脸颊最宽。
  // 压扁后共 16 行（dy -8..+7），头顶做圆，眼睛正好落在垂直中间。
  // first 用于白色层跳过最上面一行，让头顶整行由棕色描边包住
  static int16_t buildHead(Point* pts, int16_t hx, int16_t hy, int16_t grow,
                           int16_t first) {
    static const int8_t HALF[16] = {4, 5, 7, 8, 9, 10, 10, 11,
                                    11, 12, 12, 12, 11, 10, 8, 4};
    constexpr int16_t N = 16;
    const int16_t rows = N - first;
    for (int16_t j = 0; j < rows; j++) {
      const int16_t i = j + first;
      const int16_t dy = i - 8;
      const int16_t half = HALF[i] + grow;
      pts[j].x = hx + half;
      pts[j].y = hy + dy;
      pts[2 * rows - 1 - j].x = hx - half;
      pts[2 * rows - 1 - j].y = hy + dy;
    }
    return 2 * rows;
  }

  static void drawHead(MatrixPanel_I2S_DMA& panel, int16_t hx, int16_t hy,
                       uint16_t color, int16_t grow, int16_t first) {
    Point pts[2 * 16];
    const int16_t n = buildHead(pts, hx, hy, grow, first);
    fillPolygon(panel, pts, static_cast<uint8_t>(n), color);
  }

  static void fillPolygon(MatrixPanel_I2S_DMA& panel, const Point* pts,
                          uint8_t count, uint16_t color) {
    int16_t minY = pts[0].y;
    int16_t maxY = pts[0].y;
    for (uint8_t i = 1; i < count; i++) {
      if (pts[i].y < minY) minY = pts[i].y;
      if (pts[i].y > maxY) maxY = pts[i].y;
    }
    if (minY < 0) minY = 0;
    if (maxY >= PANEL_HEIGHT) maxY = PANEL_HEIGHT - 1;

    int16_t xs[12];
    for (int16_t y = minY; y <= maxY; y++) {
      uint8_t n = 0;
      for (uint8_t i = 0; i < count; i++) {
        const Point& a = pts[i];
        const Point& b = pts[(i + 1) % count];
        if ((y >= a.y && y < b.y) || (y >= b.y && y < a.y)) {
          if (n < 12) {
            xs[n++] = a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y);
          }
        }
      }
      for (uint8_t i = 1; i < n; i++) {
        const int16_t v = xs[i];
        int8_t j = static_cast<int8_t>(i - 1);
        while (j >= 0 && xs[j] > v) {
          xs[j + 1] = xs[j];
          j--;
        }
        xs[j + 1] = v;
      }
      for (uint8_t i = 0; i + 1 < n; i += 2) {
        panel.drawFastHLine(xs[i], y, xs[i + 1] - xs[i] + 1, color);
      }
    }
  }

  static void fillEllipse(MatrixPanel_I2S_DMA& panel, int16_t cx, int16_t cy,
                          int16_t rx, int16_t ry, uint16_t color) {
    for (int16_t dy = -ry; dy <= ry; dy++) {
      const int32_t v =
          static_cast<int32_t>(ry) * ry - static_cast<int32_t>(dy) * dy;
      if (v <= 0) continue;
      const int16_t w =
          static_cast<int16_t>(sqrtf(static_cast<float>(v)) * rx / ry);
      panel.drawFastHLine(cx - w, cy + dy, 2 * w + 1, color);
    }
  }

  void drawTime(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx) {
    const uint16_t ink = panel.color565(104, 72, 44);
    char hour[4];
    char minute[4];

    if (!ctx.synced || ctx.hour < 0 || ctx.hour > 23) {
      hour[0] = '-';
      hour[1] = '-';
      hour[2] = '\0';
      minute[0] = '-';
      minute[1] = '-';
      minute[2] = '\0';
    } else {
      int h = ctx.hour;
      if (!ctx.use24h) {
        h %= 12;
        if (h == 0) h = 12;
      }
      snprintf(hour, sizeof(hour), "%02d", h);
      snprintf(minute, sizeof(minute), "%02d",
               (ctx.minute >= 0 && ctx.minute <= 59) ? ctx.minute : 0);
    }

    drawCentered(panel, hour, HOUR_X, HOUR_Y, ink, 2);
    drawCentered(panel, minute, MINUTE_X, MINUTE_Y, ink, 2);

    if (!ctx.use24h && ctx.synced && ctx.hour >= 0) {
      const char* suffix = (ctx.hour >= 12) ? "PM" : "AM";
      drawCentered(panel, suffix, HOUR_X, 55, ink, 1);
    }
  }

  static void drawCentered(MatrixPanel_I2S_DMA& panel, const char* text,
                           int16_t cx, int16_t cy, uint16_t color,
                           uint8_t size) {
    int16_t bx = 0;
    int16_t by = 0;
    uint16_t w = 0;
    uint16_t h = 0;
    panel.setTextSize(size);
    panel.getTextBounds(text, 0, 0, &bx, &by, &w, &h);
    panel.setTextColor(color);
    panel.setCursor(cx - w / 2 - bx, cy - h / 2 - by);
    panel.print(text);
  }
};
