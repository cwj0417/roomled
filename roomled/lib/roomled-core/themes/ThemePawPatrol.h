#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <math.h>

#include "EnvText.h"
#include "ThemeTypes.h"

// 主题 3：汪汪队毛毛（Marshall）。
// 左边毛毛按官方海报的坐姿正面对着镜头，右边是他的红色消防车，
// 时间显示在消防车车厢侧面的深蓝屏上。
class PawPatrolTheme {
 public:
  void render(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx) {
    drawSky(panel);
    drawGround(panel);
    drawTruck(panel);
    drawMarshall(panel, ctx.now);
    drawTime(panel, ctx);

    // 车门右侧的小信息屏：深色底板 + 白字，温度和背景分开
    if (ctx.env.valid) {
      fillRoundRect(panel, 94, 6, 33, 27, 2, panel.color565(18, 24, 40));
      const uint16_t edge = panel.color565(120, 136, 164);
      panel.drawFastHLine(96, 6, 29, edge);
      panel.drawFastHLine(96, 32, 29, edge);
      panel.drawFastVLine(94, 8, 23, edge);
      panel.drawFastVLine(126, 8, 23, edge);
      drawEnvStack(panel, ctx.env, 110, 7, panel.color565(255, 255, 255), 9);
    }
  }

 private:
  struct Point {
    int16_t x;
    int16_t y;
  };

  static constexpr int16_t HOUR_X = 77;
  static constexpr int16_t HOUR_Y = 23;
  static constexpr int16_t MINUTE_X = 110;
  static constexpr int16_t MINUTE_Y = 40;

  void drawSky(MatrixPanel_I2S_DMA& panel) {
    panel.fillRect(0, 0, PANEL_WIDTH, 20, panel.color565(116, 190, 244));
    panel.fillRect(0, 20, PANEL_WIDTH, 20, panel.color565(146, 208, 247));
    panel.fillRect(0, 40, PANEL_WIDTH, 17, panel.color565(176, 222, 250));

    const uint16_t cloud = panel.color565(250, 253, 255);
    drawCloud(panel, 6, 5, cloud);
  }

  static void drawCloud(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                        uint16_t color) {
    panel.fillCircle(x, y, 2, color);
    panel.fillCircle(x + 4, y - 1, 3, color);
    panel.fillCircle(x + 8, y, 2, color);
    panel.fillRect(x, y, 9, 3, color);
  }

  void drawGround(MatrixPanel_I2S_DMA& panel) {
    const uint16_t grass = panel.color565(104, 190, 116);
    const uint16_t grassDark = panel.color565(78, 158, 92);

    panel.fillRect(0, 57, PANEL_WIDTH, 7, grass);
    panel.fillCircle(8, 57, 4, grass);
    panel.fillCircle(46, 57, 3, grass);
    panel.fillCircle(90, 57, 3, grass);
    panel.fillRect(0, 62, PANEL_WIDTH, 2, grassDark);
    drawPawPrint(panel, 54, 60, grassDark);
  }

  static void drawPawPrint(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                           uint16_t color) {
    panel.fillRect(x, y, 3, 2, color);
    panel.drawPixel(x - 1, y - 2, color);
    panel.drawPixel(x + 1, y - 3, color);
    panel.drawPixel(x + 3, y - 2, color);
  }

  // 毛毛的消防车：车头朝左，车顶有云梯，小时印在侧窗玻璃上，分钟印在红色车身上
  void drawTruck(MatrixPanel_I2S_DMA& panel) {
    const uint16_t red = panel.color565(222, 44, 54);
    const uint16_t redDark = panel.color565(160, 26, 38);
    const uint16_t yellow = panel.color565(255, 204, 60);
    const uint16_t silver = panel.color565(208, 214, 222);
    const uint16_t silverDark = panel.color565(140, 150, 164);
    const uint16_t window = panel.color565(168, 220, 246);
    const uint16_t windowLight = panel.color565(228, 248, 255);
    const uint16_t tire = panel.color565(40, 42, 50);
    const uint16_t blueDark = panel.color565(58, 110, 176);

    // 车顶行李架
    panel.drawFastHLine(62, 11, 64, silverDark);
    panel.drawPixel(70, 12, silverDark);
    panel.drawPixel(94, 12, silverDark);
    panel.drawPixel(118, 12, silverDark);

    // 车顶云梯：向右上微斜的细梯（纵梁 + 横档 + 固定支架）
    panel.drawLine(66, 10, 124, 3, silver);
    panel.drawLine(66, 7, 124, 0, silver);
    for (int16_t x = 72; x <= 120; x += 8) {
      const int16_t lower = static_cast<int16_t>(10 - (x - 66) * 7 / 58);
      const int16_t upper = static_cast<int16_t>(lower - 3);
      panel.drawFastVLine(x, static_cast<int16_t>(upper + 1), 2, silver);
    }
    panel.drawFastVLine(66, 8, 2, silver);
    panel.drawFastVLine(120, 5, 6, silverDark);

    // 红色车身
    fillRoundRect(panel, 60, 12, 68, 42, 5, redDark);
    fillRoundRect(panel, 62, 14, 64, 38, 4, red);

    // 驾驶室大侧窗：小时数字直接印在玻璃上
    fillRoundRect(panel, 63, 15, 29, 17, 3, silver);
    fillRoundRect(panel, 64, 16, 27, 15, 2, window);
    panel.drawFastVLine(66, 18, 10, windowLight);
    panel.drawFastHLine(63, 32, 30, redDark);

    // 车门缝和把手
    panel.drawFastVLine(92, 16, 36, redDark);
    panel.drawPixel(89, 33, yellow);

    // 前保险杠和大灯
    fillRoundRect(panel, 56, 42, 8, 9, 2, redDark);
    panel.fillCircle(60, 38, 2, yellow);

    // 车门上的汪汪队盾徽
    Point doorBadge[5] = {{84, 34}, {91, 34}, {91, 39}, {87, 42}, {84, 39}};
    fillPolygon(panel, doorBadge, 5, yellow);
    Point doorBadgeIn[5] = {{85, 35}, {90, 35}, {90, 39}, {87, 41}, {85, 39}};
    fillPolygon(panel, doorBadgeIn, 5, blueDark);
    panel.fillRect(86, 38, 3, 2, silver);
    panel.drawPixel(85, 36, silver);
    panel.drawPixel(87, 36, silver);
    panel.drawPixel(89, 36, silver);

    // 车尾黄色腰线
    panel.fillRect(63, 47, 63, 2, yellow);

    // 车轮和尾灯
    panel.fillCircle(72, 53, 5, tire);
    panel.fillCircle(72, 53, 2, silver);
    panel.drawPixel(72, 53, tire);
    panel.fillCircle(114, 53, 5, tire);
    panel.fillCircle(114, 53, 2, silver);
    panel.drawPixel(114, 53, tire);
    panel.fillRect(124, 42, 2, 3, yellow);
  }

  // 7x7 圆眼：深色眼眶 + 蓝色虹膜 + 瞳孔和高光，随头部一起旋转
  static void drawEye(MatrixPanel_I2S_DMA& panel, Point center, float angle,
                      uint16_t dark, uint16_t white, uint16_t iris) {
    fillRotEllipse(panel, center.x, center.y, 3, 3, angle, dark);
    fillRotEllipse(panel, center.x, center.y, 2, 2, angle, iris);

    const float c = cosf(angle);
    const float s = sinf(angle);
    for (int8_t dy = 0; dy <= 1; dy++) {
      for (int8_t dx = -1; dx <= 0; dx++) {
        panel.drawPixel(
            static_cast<int16_t>(lroundf(center.x + dx * c - dy * s)),
            static_cast<int16_t>(lroundf(center.y + dx * s + dy * c)), dark);
      }
    }
    panel.drawPixel(static_cast<int16_t>(lroundf(center.x - c + s)),
                    static_cast<int16_t>(lroundf(center.y - s - c)), white);
  }

  static void drawEar(MatrixPanel_I2S_DMA& panel, int16_t cx, int16_t cy,
                      float angle, uint16_t outline, uint16_t white,
                      uint16_t spot) {
    fillRotEllipse(panel, cx, cy, 4, 8, angle, outline);
    fillRotEllipse(panel, cx, cy, 3, 7, angle, white);
    fillRotEllipse(panel, cx, cy + 3, 1, 2, angle, spot);
    fillRotEllipse(panel, cx, cy - 2, 1, 1, angle, spot);
  }

  // 脚掌：平放在地面上，脚趾朝右（分趾缝在右端）
  static void drawFoot(MatrixPanel_I2S_DMA& panel, int16_t cx, int16_t bottom,
                       int16_t halfW, uint16_t outline, uint16_t white) {
    const int16_t top = static_cast<int16_t>(bottom - 4);
    fillRoundRect(panel, cx - halfW, top, 2 * halfW + 1, 5, 2, outline);
    fillRoundRect(panel, cx - halfW + 1, top + 1, 2 * halfW - 1, 3, 1, white);
    panel.drawFastVLine(cx + halfW - 4, top + 2, 2, outline);
    panel.drawFastVLine(cx + halfW - 2, top + 2, 2, outline);
  }

  void drawMarshall(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    const uint16_t outline = panel.color565(92, 96, 110);
    const uint16_t white = panel.color565(252, 252, 250);
    const uint16_t spot = panel.color565(48, 48, 58);
    const uint16_t helmet = panel.color565(226, 44, 56);
    const uint16_t helmetDark = panel.color565(166, 28, 42);
    const uint16_t vest = panel.color565(222, 48, 60);
    const uint16_t vestDark = panel.color565(168, 30, 44);
    const uint16_t yellow = panel.color565(255, 204, 60);
    const uint16_t silver = panel.color565(206, 214, 224);
    const uint16_t silverDark = panel.color565(130, 142, 160);
    const uint16_t iris = panel.color565(72, 152, 226);
    const uint16_t pupil = panel.color565(28, 32, 44);
    const uint16_t tongue = panel.color565(246, 120, 146);

    const int16_t bob = ((now / 700) & 1) ? 1 : 0;
    const int16_t hx = 30;
    const int16_t hy = 24 + bob;
    const int16_t wag = static_cast<int16_t>(lroundf(sinf(now / 160.0f)));

    // 整只毛毛沿倾斜的身体轴绕坐点向左略转，头、耳朵、帽子、脸一起转
    constexpr float kTilt = -0.14f;
    const int16_t pivotX = hx;
    const int16_t pivotY = static_cast<int16_t>(hy + 33);
    const float sinA = sinf(kTilt);
    const float cosA = cosf(kTilt);
    auto rot = [&](int16_t x, int16_t y) {
      return rotatePoint(x, y, pivotX, pivotY, sinA, cosA);
    };

    // 尾巴（在身体后面，带斑点）
    const int16_t tx = hx - 22 + wag;
    const int16_t tailX[3] = {tx, static_cast<int16_t>(tx - 1),
                              static_cast<int16_t>(tx - 1)};
    const int16_t tailY[3] = {static_cast<int16_t>(hy + 20),
                              static_cast<int16_t>(hy + 17),
                              static_cast<int16_t>(hy + 14)};
    Point tailPts[3];
    for (uint8_t i = 0; i < 3; i++) {
      tailPts[i] = rot(tailX[i], tailY[i]);
    }
    for (uint8_t i = 0; i < 3; i++) {
      panel.fillCircle(tailPts[i].x, tailPts[i].y, 3, outline);
    }
    for (uint8_t i = 0; i < 3; i++) {
      panel.fillCircle(tailPts[i].x, tailPts[i].y, 2, white);
    }
    panel.drawPixel(tailPts[1].x, tailPts[1].y, spot);

    // 远侧的耳朵在头后面：从头的右后方露出一截
    const Point earFar = rot(hx + 14, hy + 1);
    fillRotEllipse(panel, earFar.x, earFar.y, 4, 8, -0.15f + kTilt, outline);
    fillRotEllipse(panel, earFar.x, earFar.y, 3, 7, -0.15f + kTilt, white);
    fillRotEllipse(panel, earFar.x, earFar.y + 2, 1, 2, -0.15f + kTilt, spot);

    // 下半身侧坐：只画靠镜头这一侧的收起的后腿
    const Point hip = rot(hx - 14, hy + 25);
    const Point body = rot(hx, hy + 20);
    const Point head = rot(hx, hy);

    fillRotEllipse(panel, hip.x, hip.y, 6, 7, kTilt, outline);
    fillRotEllipse(panel, body.x, body.y, 13, 10, kTilt, outline);
    fillRotEllipse(panel, head.x, head.y, 13, 11, kTilt, outline);

    fillRotEllipse(panel, hip.x, hip.y, 5, 6, kTilt, white);
    fillRotEllipse(panel, body.x, body.y, 12, 9, kTilt, white);
    fillRotEllipse(panel, head.x, head.y, 12, 10, kTilt, white);

    // 最后边的后脚：更长，平放在地上
    drawFoot(panel, 15, static_cast<int16_t>(hy + 34), 6, outline, white);

    // 近侧的耳朵垂在脸前，耳根被头盔盖住
    const Point earNear = rot(hx - 14, hy + 6);
    drawEar(panel, earNear.x, earNear.y, 0.25f + kTilt, outline, white, spot);

    // 红色消防马甲：肩部收窄、下摆平直，留一圈深红滚边
    const int16_t vestOuter[8][2] = {
        {-6, static_cast<int16_t>(hy + 11)},
        {-10, static_cast<int16_t>(hy + 17)},
        {-10, static_cast<int16_t>(hy + 23)},
        {-8, static_cast<int16_t>(hy + 28)},
        {8, static_cast<int16_t>(hy + 28)},
        {10, static_cast<int16_t>(hy + 23)},
        {10, static_cast<int16_t>(hy + 17)},
        {6, static_cast<int16_t>(hy + 11)}};
    Point vestOuterPts[8];
    for (uint8_t i = 0; i < 8; i++) {
      vestOuterPts[i] =
          rot(static_cast<int16_t>(hx + vestOuter[i][0]), vestOuter[i][1]);
    }
    fillPolygon(panel, vestOuterPts, 8, vestDark);

    const int16_t vestInner[8][2] = {
        {-6, static_cast<int16_t>(hy + 12)},
        {-9, static_cast<int16_t>(hy + 17)},
        {-9, static_cast<int16_t>(hy + 22)},
        {-7, static_cast<int16_t>(hy + 27)},
        {7, static_cast<int16_t>(hy + 27)},
        {9, static_cast<int16_t>(hy + 22)},
        {9, static_cast<int16_t>(hy + 17)},
        {6, static_cast<int16_t>(hy + 12)}};
    Point vestInnerPts[8];
    for (uint8_t i = 0; i < 8; i++) {
      vestInnerPts[i] =
          rot(static_cast<int16_t>(hx + vestInner[i][0]), vestInner[i][1]);
    }
    fillPolygon(panel, vestInnerPts, 8, vest);

    // 黄色领口贴着脖子
    Point collar[4];
    collar[0] = rot(hx - 6, hy + 11);
    collar[1] = rot(hx + 6, hy + 11);
    collar[2] = rot(hx + 6, hy + 13);
    collar[3] = rot(hx - 6, hy + 13);
    fillPolygon(panel, collar, 4, yellow);

    // 前腿和前爪压在马甲前面
    const Point legL = rot(hx, hy + 28);
    const Point legR = rot(hx + 6, hy + 28);
    fillRotEllipse(panel, legL.x, legL.y, 3, 6, kTilt, outline);
    fillRotEllipse(panel, legR.x, legR.y, 3, 6, kTilt, outline);
    fillRotEllipse(panel, legL.x, legL.y, 2, 5, kTilt, white);
    fillRotEllipse(panel, legR.x, legR.y, 2, 5, kTilt, white);

    // 前脚平放在地上，脚趾朝右
    drawFoot(panel, 28, static_cast<int16_t>(hy + 34), 4, outline, white);
    drawFoot(panel, 37, static_cast<int16_t>(hy + 34), 4, outline, white);

    // 胸前的警犬盾徽
    const int16_t tagTop = static_cast<int16_t>(hy + 15);
    const int16_t tagMid = static_cast<int16_t>(hy + 18);
    const int16_t tagTip = static_cast<int16_t>(hy + 20);
    Point tag[5] = {{hx - 2, tagTop}, {hx + 2, tagTop}, {hx + 2, tagMid},
                    {hx, tagTip}, {hx - 2, tagMid}};
    Point tagIn[5] = {{hx - 1, static_cast<int16_t>(tagTop + 1)},
                      {hx + 1, static_cast<int16_t>(tagTop + 1)},
                      {hx + 1, tagMid},
                      {hx, static_cast<int16_t>(tagTip - 1)},
                      {hx - 1, tagMid}};
    for (uint8_t i = 0; i < 5; i++) {
      tag[i] = rot(tag[i].x, tag[i].y);
      tagIn[i] = rot(tagIn[i].x, tagIn[i].y);
    }
    fillPolygon(panel, tag, 5, silverDark);
    fillPolygon(panel, tagIn, 5, silver);
    const Point tagDot = rot(hx, hy + 16);
    panel.drawPixel(tagDot.x, tagDot.y, helmet);

    // 腿上的斑点
    const Point spot1 = rot(hx - 1, hy + 27);
    const Point spot2 = rot(hx + 5, hy + 28);
    const Point spot3 = rot(hx - 15, hy + 24);
    const Point spot4 = rot(hx - 13, hy + 28);
    panel.drawPixel(spot1.x, spot1.y, spot);
    panel.drawPixel(spot2.x, spot2.y, spot);
    panel.drawPixel(spot3.x, spot3.y, spot);
    panel.drawPixel(spot4.x, spot4.y, spot);

    // 红色消防头盔：圆顶 + 帽檐 + 银色盾徽
    const Point dome = rot(hx, hy - 14);
    const Point brim = rot(hx, hy - 8);
    fillRotEllipse(panel, dome.x, dome.y, 14, 8, kTilt, helmetDark);
    fillRotEllipse(panel, dome.x, dome.y, 13, 7, kTilt, helmet);
    fillRotEllipse(panel, brim.x, brim.y, 16, 3, kTilt, helmetDark);
    fillRotEllipse(panel, brim.x, brim.y, 15, 2, kTilt, helmet);

    const int16_t badgeTop = static_cast<int16_t>(hy - 18);
    const int16_t badgeMid = static_cast<int16_t>(hy - 15);
    const int16_t badgeTip = static_cast<int16_t>(hy - 12);
    Point badge[5] = {{hx - 3, badgeTop}, {hx + 3, badgeTop},
                      {hx + 3, badgeMid}, {hx, badgeTip}, {hx - 3, badgeMid}};
    Point badgeIn[5] = {{hx - 2, static_cast<int16_t>(badgeTop + 1)},
                        {hx + 2, static_cast<int16_t>(badgeTop + 1)},
                        {hx + 2, badgeMid},
                        {hx, static_cast<int16_t>(badgeTip - 1)},
                        {hx - 2, badgeMid}};
    for (uint8_t i = 0; i < 5; i++) {
      badge[i] = rot(badge[i].x, badge[i].y);
      badgeIn[i] = rot(badgeIn[i].x, badgeIn[i].y);
    }
    fillPolygon(panel, badge, 5, silverDark);
    fillPolygon(panel, badgeIn, 5, silver);
    const Point badgeDot = rot(hx, static_cast<int16_t>(badgeTop + 3));
    panel.drawPixel(badgeDot.x, badgeDot.y, helmetDark);

    // 眼睛、鼻子和笑嘴，随头一起转
    drawEye(panel, rot(hx - 6, hy - 1), kTilt, pupil, white, iris);
    drawEye(panel, rot(hx + 6, hy - 1), kTilt, pupil, white, iris);

    Point nose[4] = {{hx - 2, static_cast<int16_t>(hy + 4)},
                     {hx + 2, static_cast<int16_t>(hy + 4)},
                     {hx + 2, static_cast<int16_t>(hy + 6)},
                     {hx - 2, static_cast<int16_t>(hy + 6)}};
    for (uint8_t i = 0; i < 4; i++) nose[i] = rot(nose[i].x, nose[i].y);
    fillPolygon(panel, nose, 4, pupil);

    const int16_t mouthY5 = static_cast<int16_t>(hy + 5);
    const int16_t mouthY6 = static_cast<int16_t>(hy + 6);
    const int16_t mouthY7 = static_cast<int16_t>(hy + 7);
    const int16_t mouthY8 = static_cast<int16_t>(hy + 8);
    const Point mouth[8] = {rot(hx - 3, mouthY5), rot(hx + 2, mouthY5),
                            rot(hx, mouthY6),     rot(hx - 2, mouthY7),
                            rot(hx - 1, mouthY8), rot(hx, mouthY8),
                            rot(hx + 1, mouthY8), rot(hx + 2, mouthY7)};
    for (uint8_t i = 0; i < 8; i++) {
      panel.drawPixel(mouth[i].x, mouth[i].y, pupil);
    }

    Point tongueShape[4] = {{hx - 1, static_cast<int16_t>(hy + 9)},
                            {hx + 2, static_cast<int16_t>(hy + 9)},
                            {hx + 2, static_cast<int16_t>(hy + 11)},
                            {hx - 1, static_cast<int16_t>(hy + 11)}};
    for (uint8_t i = 0; i < 4; i++) {
      tongueShape[i] = rot(tongueShape[i].x, tongueShape[i].y);
    }
    fillPolygon(panel, tongueShape, 4, tongue);
  }

  // 小时印在车窗玻璃上，分钟印在红色车身上
  void drawTime(MatrixPanel_I2S_DMA& panel, const ThemeContext& ctx) {
    const uint16_t hourInk = panel.color565(28, 52, 80);
    const uint16_t minuteInk = panel.color565(252, 252, 250);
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

    drawCentered(panel, hour, HOUR_X, HOUR_Y, hourInk, 2);
    drawCentered(panel, minute, MINUTE_X, MINUTE_Y, minuteInk, 2);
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

  static Point rotatePoint(int16_t x, int16_t y, int16_t cx, int16_t cy,
                           float sinA, float cosA) {
    const float dx = static_cast<float>(x - cx);
    const float dy = static_cast<float>(y - cy);
    Point p;
    p.x = static_cast<int16_t>(lroundf(cx + dx * cosA - dy * sinA));
    p.y = static_cast<int16_t>(lroundf(cy + dx * sinA + dy * cosA));
    return p;
  }

  static void fillRotEllipse(MatrixPanel_I2S_DMA& panel, int16_t cx, int16_t cy,
                             int16_t rx, int16_t ry, float angle,
                             uint16_t color) {
    Point pts[16];
    const float c = cosf(angle);
    const float s = sinf(angle);
    for (uint8_t i = 0; i < 16; i++) {
      const float a = i * 0.3926991f;  // 2 * pi / 16
      const float ex = cosf(a) * rx;
      const float ey = sinf(a) * ry;
      pts[i].x = static_cast<int16_t>(lroundf(cx + ex * c - ey * s));
      pts[i].y = static_cast<int16_t>(lroundf(cy + ex * s + ey * c));
    }
    fillPolygon(panel, pts, 16, color);
  }

  static void fillRoundRect(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                            int16_t w, int16_t h, int16_t r, uint16_t color) {
    panel.fillRect(x + r, y, w - 2 * r, h, color);
    panel.fillRect(x, y + r, w, h - 2 * r, color);
    panel.fillCircle(x + r, y + r, r, color);
    panel.fillCircle(x + w - 1 - r, y + r, r, color);
    panel.fillCircle(x + r, y + h - 1 - r, r, color);
    panel.fillCircle(x + w - 1 - r, y + h - 1 - r, r, color);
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
};
