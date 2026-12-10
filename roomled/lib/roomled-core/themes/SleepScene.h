#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include "ThemeTypes.h"

// 睡觉提醒场景：夜空 + 弯月 + 斜视 3D 床，一家人盖着被子；
// 猫在房间里来回走，经过窗口时跳一下；进入睡觉倒计时后猫找个地方睡下
class SleepScene {
 public:
  void render(MatrixPanel_I2S_DMA& panel, uint32_t now, int countdownSeconds,
              bool asleep = true) {
    drawRoom(panel);
    drawStars(panel, now);
    drawMoon(panel);
    drawShootingStar(panel, now);
    drawLandscape(panel);
    drawWindow(panel);
    drawBedShadow(panel);
    drawBed(panel, breatheOffset(now), asleep, now);
    drawZzz(panel, now, asleep);
    drawBikes(panel, now, countdownSeconds >= 0);
    drawCat(panel, now, countdownSeconds >= 0);
  }

 private:
  // 流星状态：每次随机起点、终点、飞行时长和下一次出现的间隔
  bool meteorInit_ = false;
  uint32_t meteorSeed_ = 1;
  uint32_t meteorStart_ = 0;
  uint32_t meteorNext_ = 0;
  uint32_t meteorFly_ = 900;
  int8_t meteorX0_ = 74;
  int8_t meteorY0_ = 4;
  int8_t meteorX1_ = 124;
  int8_t meteorY1_ = 34;

  // 睡着时的拥抱状态：0 = 爸爸+宝宝，1 = 宝宝+妈妈，2 = 爸爸+妈妈（宝宝换位），3 = 三人
  uint8_t hugPair_ = 0;
  bool hugStarted_ = false;
  uint32_t hugUntil_ = 0;

  // 猫：睡下后停在随机挑的位置
  bool catSleepInit_ = false;
  uint8_t catSpot_ = 0;

  // 线性同余伪随机：不依赖 Arduino random()，主机预览也能跑
  uint32_t nextRandom() {
    meteorSeed_ = meteorSeed_ * 1664525u + 1013904223u;
    return meteorSeed_ >> 8;
  }

  static int16_t breatheOffset(uint32_t now) {
    return (now % 4600) >= 2300 ? -1 : 0;
  }

  // 侧墙与地板交线：与床的侧边同斜率，从三面交汇点 (70,14) 向右下延伸
  static int16_t sideBaseX(int16_t y) {
    return static_cast<int16_t>(70 + (y - 14) * 12 / 51);
  }

  // 房间：后墙、地板、与两者垂直的侧墙；侧墙是延伸到屏幕外的木框落地窗
  void drawRoom(MatrixPanel_I2S_DMA& panel) {
    const uint16_t wallBack = panel.color565(48, 42, 60);
    const uint16_t corner = panel.color565(28, 24, 40);
    // 地板用冷色：与棕色床架、紫灰墙壁都能拉开差异，低亮度下也不会糊成一片
    const uint16_t floor = panel.color565(66, 84, 112);
    const uint16_t floorEdge = panel.color565(104, 124, 156);
    const uint16_t trim = panel.color565(86, 100, 128);
    const uint16_t sky = panel.color565(7, 11, 28);
    panel.fillScreen(wallBack);
    // 地板：只画到侧墙交线
    for (int16_t y = 14; y < 64; y++) {
      const int16_t xb = sideBaseX(y);
      panel.drawFastHLine(0, y, static_cast<int16_t>(xb + 1), floor);
      panel.drawPixel(xb, y, floorEdge);
    }
    // 后墙踢脚线与地板边
    panel.fillRect(0, 11, 70, 3, trim);
    panel.drawFastHLine(0, 14, 70, floorEdge);
    // 两面墙的转角竖缝
    panel.fillRect(69, 0, 1, 14, corner);
    // 侧墙整面玻璃：从转角向右，贴着与床平行的斜交线
    panel.fillRect(70, 0, 58, 14, sky);
    for (int16_t y = 14; y < 64; y++) {
      const int16_t xb = sideBaseX(y);
      panel.fillRect(static_cast<int16_t>(xb + 1), y,
                     static_cast<int16_t>(127 - xb), 1, sky);
    }
  }

  // 床脚落地阴影
  void drawBedShadow(MatrixPanel_I2S_DMA& panel) {
    panel.fillRect(17, 57, 51, 7, panel.color565(44, 58, 82));
  }

  // 右侧落地窗：去掉木棂，只在墙与地面、墙与另一面墙的交界处留薄墙
  void drawWindow(MatrixPanel_I2S_DMA& panel) {
    const uint16_t edge = panel.color565(38, 33, 50);
    // 与另一面墙的交界：转角处 2 像素薄墙
    panel.fillRect(70, 0, 2, 14, edge);
    // 与地面的交界：沿斜墙脚上方 2 像素的薄墙
    for (int16_t y = 14; y < 64; y++) {
      const int16_t xb = sideBaseX(y);
      panel.drawPixel(static_cast<int16_t>(xb + 1),
                      static_cast<int16_t>(y - 1), edge);
      panel.drawPixel(static_cast<int16_t>(xb + 2),
                      static_cast<int16_t>(y - 1), edge);
    }
  }

  void drawStars(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    static const int8_t kStars[][2] = {
        {74, 6},  {80, 12}, {86, 20}, {92, 8},  {96, 26}, {100, 14},
        {104, 22}, {112, 30}, {118, 16}, {122, 26}, {76, 28}, {88, 34},
        {108, 32}, {116, 34},
    };
    const uint16_t bright = panel.color565(214, 228, 255);
    const uint16_t dim = panel.color565(96, 116, 168);
    for (uint8_t i = 0; i < sizeof(kStars) / sizeof(kStars[0]); i++) {
      const bool on = ((now / 700) + i) % 3 != 0;
      panel.drawPixel(kStars[i][0], kStars[i][1], on ? bright : dim);
    }
  }

  void drawMoon(MatrixPanel_I2S_DMA& panel) {
    const uint16_t moon = panel.color565(255, 226, 150);
    panel.fillCircle(110, 10, 5, moon);
    // 用夜空色挖掉左上一块，剩下弯月
    panel.fillCircle(107, 7, 4, panel.color565(7, 11, 28));
  }

  // 一棵夜间松树剪影
  void drawTree(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t base, int16_t h,
                uint16_t canopy, uint16_t trunk) {
    panel.fillRect(static_cast<int16_t>(x - 1),
                   static_cast<int16_t>(base - h / 3), 2,
                   static_cast<int16_t>(h / 3), trunk);
    for (int8_t layer = 0; layer < 3; layer++) {
      const int16_t w = static_cast<int16_t>(1 + layer);
      const int16_t top = static_cast<int16_t>(base - h + layer * h / 4);
      for (int16_t i = 0; i <= w; i++) {
        panel.drawFastHLine(static_cast<int16_t>(x - w + i),
                            static_cast<int16_t>(top + i),
                            static_cast<int16_t>((w - i) * 2 + 1), canopy);
      }
    }
  }

  // 落地窗内的夜景：天空约 60%，下方是斜向地平线、山丘和树木
  // 亮度很低时颜色值低于 ~50 的通道会整段熄掉，所以地面整体抬高到与室内地板
  // 同一量级（60~110），保证亮度 2 时仍能看出地面，而不是一片黑。
  void drawLandscape(MatrixPanel_I2S_DMA& panel) {
    const uint16_t ground = panel.color565(64, 84, 70);
    const uint16_t groundNear = panel.color565(98, 118, 98);
    const uint16_t hill = panel.color565(104, 126, 100);
    const uint16_t canopy = panel.color565(50, 68, 56);
    const uint16_t trunk = panel.color565(84, 64, 46);

    // 地面：斜向地平线，只在玻璃范围内，右侧不会越过墙脚进入房间
    for (int16_t x = 70; x <= 127; x++) {
      const int16_t yTop = static_cast<int16_t>(34 + (x - 70) * 6 / 57);
      int16_t yBottom = static_cast<int16_t>(14 + (x - 70) * 51 / 12);
      if (yBottom > 63) {
        yBottom = 63;
      }
      if (yTop < yBottom) {
        panel.drawFastVLine(x, yTop, static_cast<int16_t>(yBottom - yTop),
                            ground);
        panel.drawFastVLine(x, yTop, static_cast<int16_t>(1 + (x * 5) % 3),
                            hill);
      }
    }
    // 近处地面加深
    for (int16_t y = 52; y < 64; y++) {
      const int16_t xb = static_cast<int16_t>(sideBaseX(y) + 1);
      const int16_t left = (xb < 70) ? 70 : xb;
      if (left <= 127) {
        panel.drawFastHLine(left, y, static_cast<int16_t>(128 - left),
                            groundNear);
      }
    }
    // 树全部放在墙脚右侧，避免任何部分伸进房间
    drawTree(panel, 80, 38, 6, canopy, trunk);
    drawTree(panel, 86, 40, 8, canopy, trunk);
    drawTree(panel, 84, 50, 13, canopy, trunk);
    drawTree(panel, 120, 40, 7, canopy, trunk);
    drawTree(panel, 124, 41, 9, canopy, trunk);
    drawTree(panel, 118, 52, 14, canopy, trunk);
  }

  // 草地上停着两辆摩托，猫走近时前灯闪一下
  void drawBikes(MatrixPanel_I2S_DMA& panel, uint32_t now, bool sleeping) {
    const int16_t cx = sleeping ? -50 : catWalkX(now);
    const bool blink = ((now / 300) % 2) == 0;
    // 本田裂行：红为主，配白、蓝三色
    drawScooter(panel, 88, 50, panel.color565(206, 48, 44),
                panel.color565(128, 26, 26), panel.color565(44, 96, 190),
                panel.color565(226, 226, 230), blink && cx > 74 && cx < 100);
    // 春风 800MT：陨石灰车身 + 春风蓝点缀
    drawAdventureBike(panel, 106, 50, panel.color565(154, 156, 162),
                      panel.color565(96, 98, 106), panel.color565(52, 116, 208),
                      blink && cx > 92 && cx < 118);
  }

  // 本田裂行：小轮、低车身，车头向右下收尖，踏板中段是透空的（跨式车架）
  void drawScooter(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                   uint16_t body, uint16_t dark, uint16_t accent,
                   uint16_t white, bool lampOn) {
    const uint16_t tire = panel.color565(52, 52, 58);
    const uint16_t hub = panel.color565(150, 150, 158);
    const uint16_t silver = panel.color565(122, 122, 130);
    const uint16_t lamp = lampOn ? panel.color565(255, 250, 208)
                                 : panel.color565(164, 160, 140);
    // 小直径轮：2x2
    panel.fillRect(static_cast<int16_t>(x + 1), static_cast<int16_t>(y - 1), 2, 2,
                   tire);
    panel.fillRect(static_cast<int16_t>(x + 10), static_cast<int16_t>(y - 1), 2, 2,
                   tire);
    panel.drawPixel(static_cast<int16_t>(x + 2), static_cast<int16_t>(y - 1), hub);
    panel.drawPixel(static_cast<int16_t>(x + 11), static_cast<int16_t>(y - 1), hub);
    // 踏板：只有一条薄踏板，上方留空
    panel.drawFastHLine(static_cast<int16_t>(x + 3), static_cast<int16_t>(y - 2), 8,
                        silver);
    // 后车身：右侧上窄下宽的梯形（坐垫窄、车身宽）
    panel.fillRect(static_cast<int16_t>(x + 2), static_cast<int16_t>(y - 6), 5, 2,
                   dark);
    panel.fillRect(static_cast<int16_t>(x + 2), static_cast<int16_t>(y - 4), 6, 2,
                   body);
    // 三色：白色侧板 + 蓝色饰条
    panel.fillRect(static_cast<int16_t>(x + 4), static_cast<int16_t>(y - 5), 2, 2,
                   white);
    panel.drawPixel(static_cast<int16_t>(x + 5), static_cast<int16_t>(y - 3), accent);
    // 车头：从车把向右下收成一个尖，罩住前轮
    panel.fillRect(static_cast<int16_t>(x + 10), static_cast<int16_t>(y - 8), 2, 1,
                   dark);
    panel.fillRect(static_cast<int16_t>(x + 10), static_cast<int16_t>(y - 7), 2, 1,
                   body);
    panel.fillRect(static_cast<int16_t>(x + 10), static_cast<int16_t>(y - 6), 3, 2,
                   body);
    panel.fillRect(static_cast<int16_t>(x + 11), static_cast<int16_t>(y - 4), 2, 1,
                   body);
    panel.drawPixel(static_cast<int16_t>(x + 11), static_cast<int16_t>(y - 3), body);
    // 前挡泥板，压在车轮上方并把车头接上
    panel.fillRect(static_cast<int16_t>(x + 10), static_cast<int16_t>(y - 2), 3, 1,
                   dark);
    // 前灯在车头正面
    panel.drawPixel(static_cast<int16_t>(x + 12), static_cast<int16_t>(y - 5), lamp);
    if (lampOn) {
      panel.drawPixel(static_cast<int16_t>(x + 13), static_cast<int16_t>(y - 5),
                      lamp);
      panel.drawPixel(static_cast<int16_t>(x + 14), static_cast<int16_t>(y - 6),
                      lamp);
    }
  }

  // 春风 800MT：大轮、高重心，尾部塑料壳包住后轮，带三箱（尾箱 + 两侧边箱）
  void drawAdventureBike(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                         uint16_t body, uint16_t dark, uint16_t accent,
                         bool lampOn) {
    const uint16_t tire = panel.color565(52, 52, 58);
    const uint16_t hub = panel.color565(150, 150, 158);
    const uint16_t silver = panel.color565(122, 122, 130);
    const uint16_t alu = panel.color565(198, 200, 204);
    const uint16_t aluDark = panel.color565(118, 120, 126);
    const uint16_t lamp = lampOn ? panel.color565(255, 250, 208)
                                 : panel.color565(164, 160, 140);
    const uint16_t glass = panel.color565(150, 190, 232);

    // 车轮：3 宽 5 高的圆轮，比踏板车的 2x2 大两圈
    const int16_t rearX = static_cast<int16_t>(x + 5);
    const int16_t frontX = static_cast<int16_t>(x + 12);
    for (uint8_t w = 0; w < 2; w++) {
      const int16_t cx = w == 0 ? rearX : frontX;
      panel.drawPixel(cx, static_cast<int16_t>(y - 4), tire);
      panel.drawFastHLine(static_cast<int16_t>(cx - 1),
                          static_cast<int16_t>(y - 3), 3, tire);
      panel.drawPixel(static_cast<int16_t>(cx - 1), static_cast<int16_t>(y - 2),
                      tire);
      panel.drawPixel(cx, static_cast<int16_t>(y - 2), hub);
      panel.drawPixel(static_cast<int16_t>(cx + 1), static_cast<int16_t>(y - 2),
                      tire);
      panel.drawFastHLine(static_cast<int16_t>(cx - 1),
                          static_cast<int16_t>(y - 1), 3, tire);
      panel.drawPixel(cx, y, tire);
    }
    // 车架与排气
    panel.drawFastHLine(static_cast<int16_t>(x + 6), static_cast<int16_t>(y - 5), 6,
                        silver);
    panel.drawFastHLine(static_cast<int16_t>(x + 6), static_cast<int16_t>(y - 4), 3,
                        hub);
    // 三箱：近侧边箱、远侧边箱露一条边、尾箱
    panel.fillRect(static_cast<int16_t>(x + 1), static_cast<int16_t>(y - 7), 3, 4,
                   alu);
    panel.drawFastHLine(static_cast<int16_t>(x + 1), static_cast<int16_t>(y - 6), 3,
                        aluDark);
    panel.drawPixel(static_cast<int16_t>(x + 4), static_cast<int16_t>(y - 7),
                    aluDark);
    panel.fillRect(static_cast<int16_t>(x + 3), static_cast<int16_t>(y - 11), 5, 3,
                   alu);
    panel.drawFastHLine(static_cast<int16_t>(x + 3), static_cast<int16_t>(y - 10), 5,
                        aluDark);
    // 尾部塑料壳：一直包到后轮上方
    panel.fillRect(static_cast<int16_t>(x + 5), static_cast<int16_t>(y - 9), 7, 4,
                   body);
    panel.fillRect(static_cast<int16_t>(x + 5), static_cast<int16_t>(y - 9), 4, 2,
                   dark);
    panel.drawFastHLine(static_cast<int16_t>(x + 9), static_cast<int16_t>(y - 7), 3,
                        accent);
    // 车头：前叉、正对镜头的面板、前灯
    panel.drawPixel(static_cast<int16_t>(frontX + 1), static_cast<int16_t>(y - 5),
                    silver);
    panel.fillRect(static_cast<int16_t>(x + 12), static_cast<int16_t>(y - 9), 3, 4,
                   body);
    panel.drawPixel(static_cast<int16_t>(x + 13), static_cast<int16_t>(y - 8), lamp);
    if (lampOn) {
      panel.drawPixel(static_cast<int16_t>(x + 14), static_cast<int16_t>(y - 8),
                      lamp);
      panel.drawPixel(static_cast<int16_t>(x + 15), static_cast<int16_t>(y - 9),
                      lamp);
    }
    // 车把与高风挡
    panel.fillRect(static_cast<int16_t>(x + 12), static_cast<int16_t>(y - 10), 4, 1,
                   dark);
    panel.fillRect(static_cast<int16_t>(x + 13), static_cast<int16_t>(y - 13), 2, 3,
                   glass);
    panel.drawPixel(static_cast<int16_t>(x + 14), static_cast<int16_t>(y - 14), glass);
  }

  void drawZzz(MatrixPanel_I2S_DMA& panel, uint32_t now, bool asleep) {
    if (!asleep) return;
    constexpr uint32_t kCycle = 3000;
    constexpr uint32_t kRise = 2400;
    for (uint8_t i = 0; i < 3; i++) {
      const uint32_t t = (now + i * (kCycle / 3)) % kCycle;
      if (t >= kRise) continue;

      const int16_t p = static_cast<int16_t>(t * 10 / kRise);
      uint16_t color;
      if (p < 4) {
        color = panel.color565(190, 212, 255);
      } else if (p < 8) {
        color = panel.color565(146, 170, 226);
      } else {
        color = panel.color565(104, 126, 180);
      }
      // 床右侧墙面上方，避免压住落地窗玻璃
      const int16_t zx = static_cast<int16_t>(59 + p * 7 / 10);
      const int16_t zy = static_cast<int16_t>(13 - p / 2);
      drawZ(panel, static_cast<int16_t>(zx + 1), static_cast<int16_t>(zy + 1),
            p < 5 ? 2 : 3, panel.color565(8, 12, 30));
      drawZ(panel, zx, zy, p < 5 ? 2 : 3, color);
    }
  }

  static void drawZ(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                    int16_t size, uint16_t color) {
    const int16_t w = static_cast<int16_t>(size * 2 + 1);
    panel.drawFastHLine(x, y, w, color);
    panel.drawFastHLine(x, y + size * 2, w, color);
    for (int16_t i = 1; i < size * 2; i++) {
      panel.drawPixel(x + w - 1 - (i * (w - 1)) / (size * 2), y + i, color);
    }
  }

  // 流星：出现间隔、起点、终点、飞行时长都随机，但每条都横穿整片天空
  void drawShootingStar(MatrixPanel_I2S_DMA& panel, uint32_t now) {
    if (!meteorInit_) {
      meteorInit_ = true;
      meteorSeed_ = now * 2654435761u + 12345u;
      meteorNext_ = now;
    }
    if (static_cast<int32_t>(now - meteorNext_) >= 0) {
      const uint32_t r1 = nextRandom();
      const uint32_t r2 = nextRandom();
      meteorX0_ = static_cast<int8_t>(70 + r1 % 16);          // 70..85
      meteorY0_ = static_cast<int8_t>(1 + (r1 >> 8) % 7);     // 1..7
      meteorX1_ = static_cast<int8_t>(119 + (r1 >> 12) % 8);  // 119..126
      meteorY1_ = static_cast<int8_t>(24 + (r1 >> 16) % 11);  // 24..34
      meteorFly_ = 700 + (r2 >> 4) % 700;                     // 700..1399 ms
      meteorStart_ = now;
      // 下一次：飞行结束后再随机等 2.5~11.5 秒
      meteorNext_ = now + meteorFly_ + 2500 + (r2 >> 12) % 9000;
    }
    if (now - meteorStart_ >= meteorFly_) return;

    const int16_t p =
        static_cast<int16_t>((now - meteorStart_) * 100 / meteorFly_);
    const int16_t dx = static_cast<int16_t>(meteorX1_ - meteorX0_);
    const int16_t dy = static_cast<int16_t>(meteorY1_ - meteorY0_);
    const int16_t hx = static_cast<int16_t>(meteorX0_ + dx * p / 100);
    const int16_t hy = static_cast<int16_t>(meteorY0_ + dy * p / 100);

    for (int8_t i = 1; i <= 5; i++) {
      const int16_t tx = static_cast<int16_t>(hx - i);
      if (tx < 70) continue;  // 尾巴不能伸进房间
      const int16_t ty = static_cast<int16_t>(hy - (i * dy + dx / 2) / dx);
      uint16_t color;
      if (i <= 2) {
        color = panel.color565(226, 236, 255);
      } else if (i <= 4) {
        color = panel.color565(150, 172, 226);
      } else {
        color = panel.color565(96, 116, 170);
      }
      panel.drawPixel(tx, ty, color);
    }
    panel.drawPixel(hx, hy, panel.color565(255, 240, 198));
    if (hx > 70) {
      panel.drawPixel(static_cast<int16_t>(hx - 1), hy,
                      panel.color565(255, 226, 150));
    }
  }

  // 斜视 3D 床：床头在左上方，床尾向右下延伸，右侧露出床体厚度
  void drawBed(MatrixPanel_I2S_DMA& panel, int16_t o, bool asleep,
               uint32_t now) {
    const uint16_t mattress = panel.color565(92, 112, 154);
    const uint16_t blanket = panel.color565(84, 120, 192);
    const uint16_t blanketLight = panel.color565(126, 166, 226);
    const uint16_t blanketDark = panel.color565(58, 88, 150);
    const uint16_t sheet = panel.color565(206, 220, 246);
    const uint16_t frame = panel.color565(104, 68, 48);
    const uint16_t frameTop = panel.color565(148, 102, 70);
    const uint16_t pillow = panel.color565(218, 226, 242);
    const uint16_t pillowShade = panel.color565(176, 188, 214);
    const uint16_t hair = panel.color565(74, 46, 36);
    const uint16_t dadHair = panel.color565(96, 68, 50);
    const uint16_t face = panel.color565(246, 202, 168);
    const uint16_t babyFace = panel.color565(252, 218, 188);
    const uint16_t eye = panel.color565(86, 54, 42);
    const uint16_t white = panel.color565(250, 250, 250);
    const uint16_t blush = panel.color565(234, 142, 152);

    // 床垫顶面：逐行插值出平行四边形（整体左移 4 像素，尺寸不变）
    for (int16_t y = 6; y <= 57; y++) {
      const int16_t shove = static_cast<int16_t>((y - 6) * 12 / 51);
      const int16_t left = static_cast<int16_t>(4 + shove);
      const int16_t right = static_cast<int16_t>(56 + shove);
      panel.drawFastHLine(left, y, right - left, y < 28 ? mattress : blanket);
    }

    // 棕色栅栏床板：整体向右倾斜，越靠上越往右，缝隙露出墙面
    const uint16_t gap = panel.color565(48, 42, 60);
    for (int16_t y = 1; y <= 14; y++) {
      const int16_t s = static_cast<int16_t>((14 - y) * 2 / 13);
      panel.drawFastHLine(4, y, static_cast<int16_t>(54 + s), gap);
      const bool topRail = y <= 2;
      const bool bottomRail = y >= 13;
      panel.drawFastHLine(static_cast<int16_t>(4 + s), y, 4,
                          topRail ? frameTop : frame);
      panel.drawFastHLine(static_cast<int16_t>(54 + s), y, 4, frame);
      if (topRail) {
        panel.drawFastHLine(static_cast<int16_t>(8 + s), y, 46, frameTop);
      } else if (bottomRail) {
        panel.drawFastHLine(static_cast<int16_t>(8 + s), y, 46, frame);
      } else {
        for (int8_t i = 0; i < 5; i++) {
          panel.drawFastHLine(static_cast<int16_t>(14 + i * 8 + s), y, 3,
                              frame);
        }
      }
    }
    // 床脚：右移到枕头后侧，大部分被枕头遮住
    panel.fillRect(5, 15, 3, 12, frame);

    // 枕头：继续下移，位于床板下方
    for (int16_t y = 19; y <= 26; y++) {
      const int16_t x0 = static_cast<int16_t>(8 + (y - 19) / 6);
      const int16_t x1 = static_cast<int16_t>(55 + (y - 19) / 6);
      panel.drawFastHLine(x0, y, x1 - x0, y == 26 ? pillowShade : pillow);
    }
    panel.fillCircle(8, 22, 3, pillow);
    panel.fillCircle(55, 22, 3, pillow);

    // 被子恢复水平上沿，长度缩短
    for (int16_t y = 28; y <= 30; y++) {
      const int16_t shove = static_cast<int16_t>((y - 6) * 12 / 51);
      panel.drawFastHLine(static_cast<int16_t>(4 + shove), y, 52,
                          y == 28 ? sheet : blanketLight);
    }
    // 被子纹路：斜率与床沿一致，保持平行（共 6 条）
    for (int8_t i = 0; i < 6; i++) {
      const int16_t topX = static_cast<int16_t>(16 + i * 8);
      panel.drawLine(topX, 31, static_cast<int16_t>(topX + 6), 55, blanketDark);
    }

    // 床尾板：水平木板压住被角，下方两根床脚，向下留出地板
    panel.fillRect(15, 53, 52, 4, frame);
    panel.drawFastHLine(15, 53, 52, frameTop);
    panel.fillRect(15, 57, 3, 4, frame);
    panel.fillRect(64, 57, 3, 4, frame);

    // 醒着时眼珠缓慢左右上下转动
    const int8_t gazeX = static_cast<int8_t>((now / 650) % 3) - 1;
    const int8_t gazeY = static_cast<int8_t>((now / 1100) % 2);

    // 睡着时随机挑两人抱在一起：爸爸+宝宝、宝宝+妈妈、爸爸+妈妈，20~40 秒换一次
    // 睡着时随机切换：0 爸爸+宝宝、1 宝宝+妈妈、2 爸爸+妈妈（宝宝换到右边）、3 三人抱一起
    int16_t dadDx = 0;
    int16_t babyDx = 0;
    int16_t momDx = 0;
    if (asleep) {
      if (!hugStarted_ || static_cast<int32_t>(now - hugUntil_) >= 0) {
        const uint32_t r = nextRandom();
        uint8_t pick = static_cast<uint8_t>(r % 4);
        if (hugStarted_ && pick == hugPair_) {
          pick = static_cast<uint8_t>((pick + 1) % 4);  // 别连着两次一样
        }
        hugPair_ = pick;
        hugStarted_ = true;
        hugUntil_ = now + 20000 + (r >> 8) % 20000;
      }
      if (hugPair_ == 0) {  // 爸爸 + 宝宝
        dadDx = 3;
        babyDx = -3;
      } else if (hugPair_ == 1) {  // 宝宝 + 妈妈
        babyDx = 3;
        momDx = -3;
      } else if (hugPair_ == 2) {  // 爸爸 + 妈妈：宝宝换到原来妈妈的位置
        dadDx = 2;
        momDx = -18;
        babyDx = 17;
      } else {  // 三人抱在一起：爸妈从两侧靠向宝宝
        dadDx = 4;
        momDx = -4;
      }
    } else {
      hugStarted_ = false;
    }

    // 三人平分床位：爸爸 x15、宝宝 x32、妈妈 x49；抱在一起时各向对方靠 2 像素
    // 爸爸：短发、浅一档发色
    panel.fillCircle(static_cast<int16_t>(15 + dadDx), 22 + o, 7, dadHair);
    panel.fillCircle(static_cast<int16_t>(16 + dadDx), 24 + o, 6, face);
    panel.fillRect(static_cast<int16_t>(10 + dadDx), 18 + o, 12, 2, dadHair);
    if (asleep) {
      panel.drawFastHLine(static_cast<int16_t>(12 + dadDx), 23 + o, 3, eye);
      panel.drawFastHLine(static_cast<int16_t>(17 + dadDx), 23 + o, 3, eye);
    } else {
      panel.fillRect(static_cast<int16_t>(11 + dadDx), 21 + o, 3, 3, white);
      panel.fillRect(static_cast<int16_t>(16 + dadDx), 21 + o, 3, 3, white);
      panel.drawPixel(static_cast<int16_t>(12 + dadDx + gazeX),
                      static_cast<int16_t>(22 + o + gazeY), eye);
      panel.drawPixel(static_cast<int16_t>(17 + dadDx + gazeX),
                      static_cast<int16_t>(22 + o + gazeY), eye);
    }
    panel.drawPixel(static_cast<int16_t>(16 + dadDx), 27 + o, eye);
    panel.drawPixel(static_cast<int16_t>(11 + dadDx), 27 + o, blush);

    // 妈妈：发髻在左侧，靠向宝宝
    panel.fillCircle(static_cast<int16_t>(49 + momDx), 22 + o, 8, hair);
    panel.fillCircle(static_cast<int16_t>(42 + momDx), 17 + o, 3, hair);
    panel.fillCircle(static_cast<int16_t>(49 + momDx), 24 + o, 6, face);
    panel.fillRect(static_cast<int16_t>(43 + momDx), 18 + o, 12, 2, hair);
    if (asleep) {
      panel.drawFastHLine(static_cast<int16_t>(45 + momDx), 23 + o, 3, eye);
      panel.drawFastHLine(static_cast<int16_t>(51 + momDx), 23 + o, 3, eye);
    } else {
      panel.fillRect(static_cast<int16_t>(44 + momDx), 21 + o, 3, 3, white);
      panel.fillRect(static_cast<int16_t>(50 + momDx), 21 + o, 3, 3, white);
      panel.drawPixel(static_cast<int16_t>(45 + momDx + gazeX),
                      static_cast<int16_t>(22 + o + gazeY), eye);
      panel.drawPixel(static_cast<int16_t>(51 + momDx + gazeX),
                      static_cast<int16_t>(22 + o + gazeY), eye);
    }
    panel.drawPixel(static_cast<int16_t>(49 + momDx), 27 + o, eye);
    panel.drawPixel(static_cast<int16_t>(44 + momDx), 27 + o, blush);

    // 宝宝：居中、个头最小
    panel.drawPixel(static_cast<int16_t>(31 + babyDx), 21 + o, hair);
    panel.drawPixel(static_cast<int16_t>(32 + babyDx), 20 + o, hair);
    panel.drawPixel(static_cast<int16_t>(33 + babyDx), 21 + o, hair);
    panel.fillCircle(static_cast<int16_t>(32 + babyDx), 26 + o, 5, babyFace);
    if (asleep) {
      panel.drawFastHLine(static_cast<int16_t>(29 + babyDx), 26 + o, 2, eye);
      panel.drawFastHLine(static_cast<int16_t>(34 + babyDx), 26 + o, 2, eye);
    } else {
      panel.fillRect(static_cast<int16_t>(28 + babyDx), 24 + o, 3, 3, white);
      panel.fillRect(static_cast<int16_t>(33 + babyDx), 24 + o, 3, 3, white);
      panel.drawPixel(static_cast<int16_t>(29 + babyDx + gazeX),
                      static_cast<int16_t>(25 + o + gazeY), eye);
      panel.drawPixel(static_cast<int16_t>(34 + babyDx + gazeX),
                      static_cast<int16_t>(25 + o + gazeY), eye);
    }
    panel.drawPixel(static_cast<int16_t>(32 + babyDx), 29 + o, eye);
    panel.drawPixel(static_cast<int16_t>(28 + babyDx), 28 + o, blush);
    panel.drawPixel(static_cast<int16_t>(36 + babyDx), 28 + o, blush);

    // 抱着的时候，大人的手臂从下巴搭到对方被子上
    if (asleep && hugPair_ != 1) {  // 0 / 2 / 3 都有爸爸的手臂
      panel.drawFastHLine(static_cast<int16_t>(17 + dadDx), 31 + o, 5, face);
      panel.drawFastHLine(static_cast<int16_t>(22 + dadDx), 32 + o, 5, face);
      panel.drawPixel(static_cast<int16_t>(27 + dadDx), 32 + o, blush);
    }
    if (asleep && (hugPair_ == 1 || hugPair_ == 3)) {
      panel.drawFastHLine(static_cast<int16_t>(44 + momDx), 31 + o, 5, face);
      panel.drawFastHLine(static_cast<int16_t>(39 + momDx), 32 + o, 5, face);
      panel.drawPixel(static_cast<int16_t>(39 + momDx), 32 + o, blush);
    }
  }

  static constexpr int16_t kCatMinX = 42;
  static constexpr int16_t kCatSpan = 74;

  // 猫沿地板的水平位置（三角波来回走）
  static int16_t catWalkX(uint32_t now) {
    const uint32_t leg = (now / 140) % (2 * kCatSpan);
    return static_cast<int16_t>(
        kCatMinX + (leg <= static_cast<uint32_t>(kCatSpan)
                        ? leg
                        : 2 * kCatSpan - leg));
  }

  // 猫：平时在房间里来回走，经过窗户（侧墙与地板交线）时跳一下；
  // 睡觉倒计时开始后，随机挑一个地方蜷起来睡
  void drawCat(MatrixPanel_I2S_DMA& panel, uint32_t now, bool sleeping) {
    static const int16_t kSpots[][2] = {{58, 50}, {24, 62}, {70, 62}};
    if (sleeping) {
      if (!catSleepInit_) {
        catSleepInit_ = true;
        catSpot_ = static_cast<uint8_t>(nextRandom() % 3);
      }
      drawCatSleeping(panel, kSpots[catSpot_][0], kSpots[catSpot_][1]);
      return;
    }
    catSleepInit_ = false;

    // 沿地板来回走：42..116，每 140ms 走 1 像素
    const uint32_t tick = now / 140;
    const bool right = (tick % (2 * kCatSpan)) <= static_cast<uint32_t>(kCatSpan);
    const int16_t x = catWalkX(now);
    // 经过窗口（墙脚在 81 附近）时起跳
    int16_t lift = 0;
    if (x >= 76 && x <= 86) {
      const int16_t t = static_cast<int16_t>(x - 76);
      lift = static_cast<int16_t>(-(6 * 4 * t * (10 - t)) / 100);
    }
    drawCatWalking(panel, x, static_cast<int16_t>(62 + lift), right,
                   static_cast<uint8_t>(tick));
  }

  void drawCatWalking(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y,
                      bool right, uint8_t frame) {
    const uint16_t fur = panel.color565(202, 190, 176);
    const uint16_t furDark = panel.color565(150, 138, 126);
    const uint16_t eye = panel.color565(40, 36, 34);
    const int16_t bodyX = right ? static_cast<int16_t>(x + 1) : x;
    const int16_t headX = right ? static_cast<int16_t>(x + 6) : x;
    // 尾巴在身后
    const int16_t tailX = right ? static_cast<int16_t>(x - 1)
                                : static_cast<int16_t>(x + 8);
    panel.drawPixel(tailX, static_cast<int16_t>(y - 6), furDark);
    panel.drawPixel(tailX, static_cast<int16_t>(y - 5), furDark);
    panel.drawPixel(right ? static_cast<int16_t>(tailX - 1)
                          : static_cast<int16_t>(tailX + 1),
                    static_cast<int16_t>(y - 6), furDark);
    // 身体与头
    panel.fillRect(bodyX, static_cast<int16_t>(y - 5), 7, 3, fur);
    panel.fillRect(headX, static_cast<int16_t>(y - 6), 4, 4, fur);
    panel.drawFastHLine(bodyX, static_cast<int16_t>(y - 3), 7, furDark);
    // 耳朵
    panel.drawPixel(right ? static_cast<int16_t>(headX + 3) : headX,
                    static_cast<int16_t>(y - 7), furDark);
    // 眼睛
    panel.drawPixel(right ? static_cast<int16_t>(headX + 3) : headX,
                    static_cast<int16_t>(y - 5), eye);
    // 四条腿：两两交替抬起
    const bool odd = (frame & 4) != 0;
    panel.drawPixel(static_cast<int16_t>(bodyX + 1),
                    static_cast<int16_t>(y - 2 - (odd ? 1 : 0)), furDark);
    panel.drawPixel(static_cast<int16_t>(bodyX + 5),
                    static_cast<int16_t>(y - 2 - (odd ? 0 : 1)), furDark);
  }

  // 蜷成一团的睡猫
  void drawCatSleeping(MatrixPanel_I2S_DMA& panel, int16_t x, int16_t y) {
    const uint16_t fur = panel.color565(202, 190, 176);
    const uint16_t furDark = panel.color565(150, 138, 126);
    const uint16_t eye = panel.color565(40, 36, 34);
    panel.fillRect(static_cast<int16_t>(x - 4), static_cast<int16_t>(y - 4), 9, 4,
                   fur);
    panel.fillRect(static_cast<int16_t>(x - 3), static_cast<int16_t>(y - 5), 7, 1,
                   fur);
    panel.fillCircle(static_cast<int16_t>(x + 3), static_cast<int16_t>(y - 3), 2,
                     fur);
    // 耳朵
    panel.drawPixel(static_cast<int16_t>(x + 3), static_cast<int16_t>(y - 6),
                    furDark);
    panel.drawPixel(static_cast<int16_t>(x + 5), static_cast<int16_t>(y - 5),
                    furDark);
    // 闭着的眼睛
    panel.drawFastHLine(static_cast<int16_t>(x + 3), static_cast<int16_t>(y - 3), 2,
                        eye);
    // 卷起来的尾巴
    panel.drawFastHLine(static_cast<int16_t>(x - 5), static_cast<int16_t>(y - 1), 4,
                        furDark);
    panel.drawPixel(static_cast<int16_t>(x - 5), static_cast<int16_t>(y - 2),
                    furDark);
  }

};
