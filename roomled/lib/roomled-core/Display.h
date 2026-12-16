#pragma once

#include <Arduino.h>
#include <soc/gpio_struct.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

#include "Settings.h"
#include "games/GameScene.h"
#include "games/TankScene.h"
#include "games/PongGame.h"
#include "themes/CountdownScene.h"
#include "themes/ThemeBare.h"
#include "themes/ThemeCinnamoroll.h"
#include "themes/ThemeClock.h"
#include "themes/ThemeMinecraft.h"
#include "themes/ThemePawPatrol.h"
#include "themes/SleepScene.h"
#include "themes/ThemeTypes.h"

// OTA 升级画面的 24x24 单色字模："固件更新"
// 每行一个 24 位掩码，最高位对应最左像素
static const uint32_t OTA_TITLE_GLYPHS[4][24] = {
    {  // 固
        0x000000, 0x000000, 0x000000, 0x1FFFF8, 0x1FFFF8, 0x180018,
        0x181818, 0x181818, 0x181818, 0x1BFFD8, 0x181818, 0x181818,
        0x181818, 0x19FF18, 0x198118, 0x198118, 0x198118, 0x19FF18,
        0x19FF18, 0x180018, 0x1FFFF8, 0x1FFFF8, 0x180018, 0x000000,
    },
    {  // 件
        0x000000, 0x000000, 0x020180, 0x031980, 0x073980, 0x063180,
        0x063180, 0x0E3FFC, 0x0E7FFC, 0x1E6180, 0x3E6180, 0x36C180,
        0x664180, 0x060180, 0x067FFE, 0x067FFE, 0x060180, 0x060180,
        0x060180, 0x060180, 0x060180, 0x060180, 0x060180, 0x060180,
    },
    {  // 更
        0x000000, 0x000000, 0x000000, 0x3FFFFE, 0x3FFFFE, 0x001800,
        0x001800, 0x0FFFF0, 0x0FFFF0, 0x0C1830, 0x0C1830, 0x0FFFF0,
        0x0C1830, 0x0C1830, 0x0FFFF0, 0x0FFFF0, 0x001800, 0x031800,
        0x01B000, 0x00F000, 0x00FC00, 0x07DFFC, 0x3F03FC, 0x38001C,
    },
    {  // 新
        0x000000, 0x000000, 0x018000, 0x01803C, 0x3FFBFC, 0x3FFB00,
        0x0C2300, 0x0C7300, 0x046300, 0x06C300, 0x3FFBFE, 0x0303FE,
        0x030330, 0x3FF330, 0x3FF330, 0x070330, 0x070330, 0x0F6730,
        0x0F3630, 0x1B1630, 0x330E30, 0x330C30, 0x031C30, 0x010030,
    },
};

// 面板 5V 高边开关（AO3401 + S8050 倒相）：GPIO 高 = 供电，低 = 断电
static constexpr uint8_t PANEL_POWER_PIN = 47;
// 断电后先放 20ms，让面板母线电容泄放，避免热插拔式浪涌
static constexpr uint16_t PANEL_DISCHARGE_MS = 20;
// 上 5V 后等 500ms：地线松动问题修好后，原来为压瞬态放宽的 1.5s 可以收回
static constexpr uint16_t PANEL_SETTLE_MS = 500;
// 上电后先以 0 亮度出第一帧，保持 1000ms 再恢复设定亮度，避免冷态灯珠承受浪涌 + 亮度突变
static constexpr uint16_t PANEL_WAKE_DARK_MS = 1000;
// 临时诊断：开屏后固定按最低亮度跑，用来判断剩下的那一下闪是不是亮度台阶造成的
static constexpr uint8_t PANEL_WAKE_BRIGHTNESS = 2;

class Display {
 public:
  // 面板上电：先断电 20ms 放掉母线电容，再上 5V 等 500ms 稳定。
  // 调用前必须保证信号脚已钉死（OE 关断），否则等待期间会闪花屏。
  void panelPowerOn() {
    digitalWrite(PANEL_POWER_PIN, LOW);
    delay(PANEL_DISCHARGE_MS);
    digitalWrite(PANEL_POWER_PIN, HIGH);
    delay(PANEL_SETTLE_MS);
  }

  // 上电前把 HUB75 信号脚钉到安全电平：OE 拉高（低有效 = 关断输出），其余拉低。
  // 不钉的话，从面板通电到 DMA 跑起来这段时间引脚是悬空的，
  // 移位寄存器收到的随机电平会直接点亮灯珠 —— 就是开机/上电那一下明显的毛刺。
  void parkPanelPins(const HUB75_I2S_CFG& cfg) {
    const int8_t pins[] = {cfg.gpio.r1, cfg.gpio.g1, cfg.gpio.b1, cfg.gpio.r2,
                           cfg.gpio.g2, cfg.gpio.b2, cfg.gpio.a,   cfg.gpio.b,
                           cfg.gpio.c,  cfg.gpio.d,  cfg.gpio.e,   cfg.gpio.lat,
                           cfg.gpio.clk};
    for (int8_t pin : pins) {
      if (pin < 0) continue;
      pinMode(pin, OUTPUT);
      digitalWrite(pin, LOW);
    }
    if (cfg.gpio.oe >= 0) {
      pinMode(cfg.gpio.oe, OUTPUT);
      digitalWrite(cfg.gpio.oe, HIGH);  // OE 低有效，HIGH = 关断行驱动
    }
  }

  bool begin(const SettingsData& settings) {
    HUB75_I2S_CFG cfg(PANEL_WIDTH, PANEL_HEIGHT, 1);

    if (settings.swapBlueGreen) {
      // 面板实际是 RBG 时交换蓝/绿
      const int8_t b1 = cfg.gpio.b1;
      const int8_t b2 = cfg.gpio.b2;
      cfg.gpio.b1 = cfg.gpio.g1;
      cfg.gpio.b2 = cfg.gpio.g2;
      cfg.gpio.g1 = b1;
      cfg.gpio.g2 = b2;
    }
    if (settings.swapBlueRed) {
      // 面板实际是 BGR 时交换蓝/红
      const int8_t b1 = cfg.gpio.b1;
      const int8_t b2 = cfg.gpio.b2;
      cfg.gpio.b1 = cfg.gpio.r1;
      cfg.gpio.b2 = cfg.gpio.r2;
      cfg.gpio.r1 = b1;
      cfg.gpio.r2 = b2;
    }

    cfg.gpio.e = settings.ePin;
    // 记录最终使用的 14 根引脚，关屏时要把它们从 LCD 外设解绑
    const int8_t hubPins[] = {cfg.gpio.r1, cfg.gpio.g1, cfg.gpio.b1,
                              cfg.gpio.r2, cfg.gpio.g2, cfg.gpio.b2,
                              cfg.gpio.a,  cfg.gpio.b,  cfg.gpio.c,
                              cfg.gpio.d,  cfg.gpio.e,  cfg.gpio.lat,
                              cfg.gpio.clk, cfg.gpio.oe};
    hubPinCount_ = sizeof(hubPins) / sizeof(hubPins[0]);
    for (uint8_t i = 0; i < hubPinCount_; i++) hubPins_[i] = hubPins[i];
    oePin_ = cfg.gpio.oe;
    cfg.clkphase = false;
    // SM16237 这类带列下消影的驱动芯片，换行瞬间需要多个消隐时钟才能把上一行关断干净。
    // 默认只给 1 个时钟时，细内容会横向重影/撕裂，亮度调到 0 还会残留一层暗红底影。
    cfg.latch_blanking = 3;
    // 双缓冲：先画到后台缓冲，整帧画完再切换，避免头像等细节重绘时闪烁/撕裂
    cfg.double_buff = true;

    if (settings.driver <= 6) {
      cfg.driver = static_cast<HUB75_I2S_CFG::shift_driver>(settings.driver);
    }
    if (settings.i2sSpeed == 8000000 || settings.i2sSpeed == 16000000 ||
        settings.i2sSpeed == 20000000) {
      cfg.i2sspeed = static_cast<HUB75_I2S_CFG::clk_speed>(settings.i2sSpeed);
    }
    // 刷新率下限：调高会让库自动砍色彩深度换取更高刷新率，用于判断花屏是否刷新不足所致
    const uint16_t minRefresh =
        settings.minRefreshRate < 30 ? 30
                                     : (settings.minRefreshRate > 255
                                            ? 255
                                            : settings.minRefreshRate);
    cfg.min_refresh_rate = static_cast<uint8_t>(minRefresh);

    // 面板 5V 由高边开关控制（GPIO 高 = 供电）。必须先把面板上电、等电源稳定，
    // 再初始化 DMA：反过来试过（DMA 先跑、面板后上电），DMA 会在面板无电时
    // 用 3.3V 信号给模组 5V 轨倒灌供电，直接把 3.3V 拉塌触发 brownout。
    parkPanelPins(cfg);
    pinMode(PANEL_POWER_PIN, OUTPUT);
    panelPowerOn();

    panel_ = new MatrixPanel_I2S_DMA(cfg);
    if (!panel_->begin()) {
      panel_ = nullptr;
      return false;
    }

    // 记录每根 HUB75 信号脚当前的 GPIO matrix 输出配置。
    // 关屏时解绑成普通 GPIO 拉低，开屏时原样写回，DMA 不需要停。
    for (uint8_t i = 0; i < hubPinCount_; i++) {
      const int8_t pin = hubPins_[i];
      outCfg_[i] = pin >= 0 ? GPIO.func_out_sel_cfg[pin].val : 0;
    }

    theme_ = settings.theme;
    // 第一帧固定 0 亮度全黑：DMA 刚起来时缓冲内容是未定义的，
    // 直接按正常亮度输出会闪一下雪花。
    panel_->setBrightness8(0);
    panel_->clearScreen();
    panel_->flipDMABuffer();
    setRotation(settings.rotation);
    // 亮度先不恢复：冷态灯珠 + 电源同时承受浪涌和亮度突变容易损伤，
    // 保持最暗 PANEL_WAKE_DARK_MS 后再由 tickPower() 恢复
    targetBrightness_ = settings.brightness > MAX_BRIGHTNESS
                            ? MAX_BRIGHTNESS
                            : settings.brightness;
    wakeStartedMs_ = millis();
    waking_ = true;
    powered_ = true;
    return true;
  }

  bool ready() const { return panel_ != nullptr; }

  MatrixPanel_I2S_DMA* panel() { return panel_; }

  void setBrightness(uint8_t value) {
    // 统一在出口处夹紧，保证任何来源（网页 / 时间表 / 爆闪）都不会超过上限
    if (value > MAX_BRIGHTNESS) value = MAX_BRIGHTNESS;
    targetBrightness_ = value;
    // 上电缓起期间只记目标值，等 tickPower() 到点再真正写 OE
    if (!waking_) applyBrightness(value);
  }

  // 主循环每轮调用：面板上电后先保持最暗 PANEL_WAKE_DARK_MS，再按最低亮度点亮。
  // 现在不直接回到设定亮度 —— 剩下的那一下闪要先确认是不是亮度台阶拉塌了 5V
  void tickPower(uint32_t now) {
    if (!waking_) return;
    if (now - wakeStartedMs_ < PANEL_WAKE_DARK_MS) return;
    waking_ = false;
    if (powered_) applyBrightness(PANEL_WAKE_BRIGHTNESS);
  }

  void applyBrightness(uint8_t value) {
    if (panel_) panel_->setBrightness8(value);
  }

  // ---- 面板 5V 电源开关 ----
  bool powered() const { return powered_; }

  // 网页手动关屏标志：置位后主循环忽略雷达/倒计时/游戏，直到用户再点开屏。
  // 只存内存，重启后恢复自动逻辑。
  void setManualOff(bool off) { manualOff_ = off; }
  bool manualOff() const { return manualOff_; }

  // 主循环每轮同步"当前是否该显示画面"，网页据此区分「正在关屏」（通电但无内容）
  void setContentOn(bool on) { contentOn_ = on; }
  bool contentOn() const { return contentOn_; }

  // 关屏时序倒计时（秒）：通电但已无画面时，主循环会在 30 秒后自动断电，
  // 网页据此在「直接关屏」旁边显示剩余秒数，0 表示当前没有待执行的断电
  void setOffCountdown(uint8_t seconds) { offCountdown_ = seconds; }
  uint8_t offCountdown() const { return offCountdown_; }

  // 关屏：先关亮度并刷一帧全黑，再断开面板 5V，最后把 14 根信号脚从 LCD 外设
  // 解绑拉低。DMA 继续运行，但引脚已不再驱动，信号线不会经 ESD 二极管倒灌。
  void screenOff() {
    if (!panel_ || !powered_) return;
    testActive_ = false;
    waking_ = false;  // 缓起未到点就断电，别再往断电的面板写亮度
    panel_->setBrightness8(0);
    panel_->clearScreen();
    panel_->flipDMABuffer();
    delay(30);  // 等全黑帧真正写进面板再断电，避免残影
    digitalWrite(PANEL_POWER_PIN, LOW);
    powered_ = false;
    contentOn_ = false;
    detachPanelPins();
  }

  // 把 14 根 HUB75 信号脚从 LCD 外设解绑：数据/时钟/地址拉低，OE 用内部上拉
  // 保持高（面板没焊 10k，避免浮空随机点亮）。DMA 不停，开屏时原样恢复。
  void detachPanelPins() {
    if (pinsDetached_ || hubPinCount_ == 0) return;
    for (uint8_t i = 0; i < hubPinCount_; i++) {
      const int8_t pin = hubPins_[i];
      if (pin < 0) continue;
      pinMatrixOutDetach(static_cast<uint8_t>(pin), false, false);
      if (pin == oePin_) {
        pinMode(pin, INPUT_PULLUP);
        continue;
      }
      pinMode(pin, OUTPUT);
      digitalWrite(pin, LOW);
    }
    pinsDetached_ = true;
  }

  // 把保存的 GPIO matrix 配置写回，重新接上 LCD 信号。必须在面板上电前调用。
  void attachPanelPins() {
    if (!pinsDetached_) return;
    for (uint8_t i = 0; i < hubPinCount_; i++) {
      const int8_t pin = hubPins_[i];
      if (pin < 0) continue;
      pinMode(pin, OUTPUT);
      GPIO.func_out_sel_cfg[static_cast<uint8_t>(pin)].val = outCfg_[i];
    }
    pinsDetached_ = false;
  }

  // 开屏：先把 DMA 刷成全黑再上电，顺序反了会把断电前最后一帧（比如坏点测试色）
  // 在等待上电的几百毫秒里直接闪出来；上电后同样先最暗，由 tickPower() 恢复亮度
  void screenOn() {
    if (!panel_ || powered_) return;
    panel_->setBrightness8(0);
    panel_->clearScreen();
    panel_->flipDMABuffer();
    delay(10);  // 让全黑帧先写进面板，此时还断着电，无害
    // 先恢复信号脚与 LCD 外设的连接，再给面板上电，避免上电瞬间收到错位数据
    attachPanelPins();
    delay(5);
    panelPowerOn();
    powered_ = true;
    wakeStartedMs_ = millis();
    waking_ = true;
  }

  void setRotation(uint8_t degrees) {
    // 旋转只改 DMA 缓冲里的扫描顺序，与面板是否上电无关，begin() 里也要能调用
    if (!panel_) return;
    // Adafruit_GFX 使用 0-3 表示 90 度步进
    panel_->setRotation((degrees / 90) % 4);
  }

  void setTheme(uint8_t theme) {
    if (theme < ROOM_THEME_COUNT) theme_ = theme;
  }

  void clear(uint16_t color = 0) {
    if (panel_) panel_->fillScreen(color);
  }

  // 每帧只负责选主题并整帧翻转；具体绘制在各主题文件里
  void renderScene(int hour, int minute, bool synced, bool use24h,
                   const EnvReading& env, int month, int day) {
    if (!panel_ || !powered_) return;

    const ThemeContext ctx{hour, minute, synced, use24h, millis(), env, month,
                           day};
    if (theme_ == ROOM_THEME_MINECRAFT) {
      minecraftTheme_.render(*panel_, ctx);
    } else if (theme_ == ROOM_THEME_CINNAMOROLL) {
      cinnamorollTheme_.render(*panel_, ctx);
    } else if (theme_ == ROOM_THEME_PAW_PATROL) {
      pawPatrolTheme_.render(*panel_, ctx);
    } else if (theme_ == ROOM_THEME_BARE) {
      bareTheme_.render(*panel_, ctx);
    } else {
      clockTheme_.render(*panel_, ctx);
    }
    panel_->flipDMABuffer();
  }

  // 睡觉提醒画面：countdownSeconds < 0 显示睡觉场景，否则显示倒计时；
  // asleep 控制闭眼和 zzz
  void renderSleep(uint32_t now, int countdownSeconds, bool asleep = true) {
    if (!panel_ || !powered_) return;
    sleepScene_.render(*panel_, now, countdownSeconds, asleep);
    panel_->flipDMABuffer();
  }

  // 倒计时页面：大字剩余时间 + 小字当前时间 / 温湿度 + 进度条
  void renderCountdown(uint32_t remaining, uint32_t total, int hour,
                       int minute, bool synced, const EnvReading& env) {
    if (!panel_ || !powered_) return;
    countdownScene_.render(*panel_, remaining, total, hour, minute, synced,
                           env);
    panel_->flipDMABuffer();
  }

  // 时间到（爆闪阶段）动画
  void renderTimeUp(uint32_t now) {
    if (!panel_ || !powered_) return;
    countdownScene_.renderTimeUp(*panel_, now);
    panel_->flipDMABuffer();
  }

  // 2048 双人分屏：游戏会话期间接管屏幕
  void renderGame(const g2048::ViewState& state) {
    if (!panel_ || !powered_) return;
    gameScene_.render(*panel_, state);
    panel_->flipDMABuffer();
  }

  // 坦克大战：整屏竞技场
  void renderTankGame(const tank::View& view) {
    if (!panel_ || !powered_) return;
    tankScene_.render(*panel_, view);
    panel_->flipDMABuffer();
  }

  // 双人乒乓
  void renderPongGame(const pong::View& view) {
    if (!panel_ || !powered_) return;
    pongScene_.render(*panel_, view);
    panel_->flipDMABuffer();
  }

  // ---- 屏幕坏点测试 ----
  // 整屏纯色，点一次换一种颜色；测试期间固定最高亮度，
  // 退出后由主循环按当前配置重新写入亮度。
  bool panelTestActive() const { return testActive_; }
  uint8_t panelTestColor() const { return testIndex_; }

  void nextPanelTestColor() {
    if (!panel_ || !powered_) return;
    // 首次进入从白色（全亮）开始，之后每次 +1 循环，不自动轮播
    testIndex_ = testActive_
                     ? static_cast<uint8_t>((testIndex_ + 1) % PANEL_TEST_COLORS)
                     : 0;
    testActive_ = true;
    testTouchedMs_ = millis();
    if (testIndex_ == PANEL_TEST_ADDR_SCAN) {
      addrScanStartMs_ = testTouchedMs_;
      addrScanStep_ = 0;
    }
    // 逐行扫描只点亮一行，可以全亮度；整屏测试色走低亮度
    panel_->setBrightness8(testIndex_ == PANEL_TEST_ADDR_SCAN ? MAX_BRIGHTNESS
                                                              : PANEL_TEST_BRIGHTNESS);
    paintPanelTest();
  }

  void stopPanelTest() {
    if (!panel_ || !testActive_) return;
    testActive_ = false;
    // 双缓冲里各留着一帧测试色，两个缓冲都清掉再交回主题，避免残影
    panel_->fillScreen(0);
    panel_->flipDMABuffer();
    panel_->fillScreen(0);
  }

  // 长时间无人操作自动退出，避免网页关掉后整屏一直停在测试色
  void tickPanelTest(uint32_t now) {
    if (!testActive_) return;

    // 逐行扫描模式：每 1.2 秒换一行，0~63 走完再留一拍空白，
    // 哪一行屏幕完全没反应，就是那一行对应的地址/驱动有问题
    if (testIndex_ == PANEL_TEST_ADDR_SCAN) {
      const uint8_t step = static_cast<uint8_t>(
          (now - addrScanStartMs_) / PANEL_TEST_STEP_MS % (PANEL_HEIGHT + 1));
      if (step != addrScanStep_) {
        addrScanStep_ = step;
        paintPanelTest();
      }
    }

    if (now - testTouchedMs_ >= PANEL_TEST_TIMEOUT_MS) {
      stopPanelTest();
    }
  }

  // OTA 升级提示："固件更新" + 百分比 + 进度条，percent 取 0-100
  void renderOta(int percent) {
    if (!panel_ || !powered_) return;
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;

    panel_->fillScreen(0);

    const uint16_t amber = panel_->color565(255, 190, 0);
    const uint16_t white = panel_->color565(240, 244, 250);
    const uint16_t track = panel_->color565(26, 40, 46);
    const uint16_t bar = panel_->color565(0, 190, 120);

    // 标题 4 个字，整体水平居中
    constexpr int16_t glyph = 24;
    const int16_t titleX = (PANEL_WIDTH - glyph * 4) / 2;
    for (uint8_t g = 0; g < 4; g++) {
      for (uint8_t y = 0; y < glyph; y++) {
        const uint32_t row = OTA_TITLE_GLYPHS[g][y];
        for (uint8_t x = 0; x < glyph; x++) {
          if (row & (1u << (23 - x))) {
            panel_->drawPixel(titleX + g * glyph + x, 2 + y, amber);
          }
        }
      }
    }

    char text[8];
    snprintf(text, sizeof(text), "%d%%", percent);
    int16_t bx = 0;
    int16_t by = 0;
    uint16_t textW = 0;
    uint16_t textH = 0;
    panel_->setTextWrap(false);
    panel_->setTextSize(2);
    panel_->getTextBounds(text, 0, 0, &bx, &by, &textW, &textH);
    panel_->setTextColor(white);
    panel_->setCursor((PANEL_WIDTH - static_cast<int16_t>(textW)) / 2, 28);
    panel_->print(text);

    // 进度条
    const int16_t barX = 10;
    const int16_t barY = 46;
    const int16_t barW = PANEL_WIDTH - 20;
    const int16_t barH = 11;
    panel_->drawRect(barX, barY, barW, barH, white);
    panel_->fillRect(barX + 1, barY + 1, barW - 2, barH - 2, track);
    const int16_t fillW = (barW - 2) * percent / 100;
    if (fillW > 0) {
      panel_->fillRect(barX + 1, barY + 1, fillW, barH - 2, bar);
    }

    panel_->flipDMABuffer();
  }

 private:
  // 坏点测试：白（全亮）、红、绿、蓝、黑（全灭）、逐行扫描、行映射分色
  static constexpr uint8_t PANEL_TEST_COLORS = 7;
  static constexpr uint8_t PANEL_TEST_ADDR_SCAN = 5;
  static constexpr uint8_t PANEL_TEST_ROW_MAP = 6;
  static constexpr uint32_t PANEL_TEST_STEP_MS = 1200;
  static constexpr uint32_t PANEL_TEST_TIMEOUT_MS = 10UL * 60 * 1000;
  // 整屏测试色和分色图用低亮度跑，避免满屏点亮时电流过大、电源被拉垮
  static constexpr uint8_t PANEL_TEST_BRIGHTNESS = 12;

  void paintPanelTest() {
    // 逐行扫描：一次只点亮一行，用来定位点不亮的那几行
    if (testIndex_ == PANEL_TEST_ADDR_SCAN) {
      panel_->fillScreen(0);
      if (addrScanStep_ < PANEL_HEIGHT) {
        panel_->drawFastHLine(0, addrScanStep_, PANEL_WIDTH,
                              panel_->color565(0, 220, 140));
      }
      panel_->flipDMABuffer();
      return;
    }

    // 行映射诊断：8 段颜色 × 8 行，拍一张照就能反推物理行被排成了什么顺序
    if (testIndex_ == PANEL_TEST_ROW_MAP) {
      static const uint8_t bands[8][3] = {
          {255, 0, 0},     {255, 255, 0},   {0, 255, 0},     {0, 255, 255},
          {0, 0, 255},     {255, 0, 255},   {255, 255, 255}, {255, 128, 0},
      };
      for (uint8_t i = 0; i < 8; i++) {
        panel_->fillRect(0, i * (PANEL_HEIGHT / 8), PANEL_WIDTH,
                         PANEL_HEIGHT / 8,
                         panel_->color565(bands[i][0], bands[i][1], bands[i][2]));
      }
      panel_->flipDMABuffer();
      return;
    }

    const uint16_t colors[PANEL_TEST_COLORS] = {
        panel_->color565(255, 255, 255), panel_->color565(255, 0, 0),
        panel_->color565(0, 255, 0),     panel_->color565(0, 0, 255),
        0,
    };
    panel_->fillScreen(colors[testIndex_]);
    panel_->flipDMABuffer();
  }

  MatrixPanel_I2S_DMA* panel_ = nullptr;
  // 面板 5V 是否处于供电状态：断电期间所有绘制直接跳过，避免空转
  bool powered_ = false;
  int8_t hubPins_[14] = {0};
  uint8_t hubPinCount_ = 0;
  int8_t oePin_ = -1;
  // 每根信号脚 begin() 后的 GPIO matrix 输出配置，解绑/重绑时原样保存恢复
  uint32_t outCfg_[14] = {0};
  bool pinsDetached_ = false;
  // 上电缓起：上电后先保持最暗 PANEL_WAKE_DARK_MS，tickPower() 到点恢复目标亮度
  bool waking_ = false;
  uint8_t targetBrightness_ = 0;
  uint32_t wakeStartedMs_ = 0;
  bool manualOff_ = false;
  bool testActive_ = false;
  bool contentOn_ = false;
  uint8_t offCountdown_ = 0;
  uint8_t testIndex_ = 0;
  uint32_t testTouchedMs_ = 0;
  uint8_t addrScanStep_ = 0;
  uint32_t addrScanStartMs_ = 0;
  uint8_t theme_ = ROOM_THEME_CLOCK;
  ClockTheme clockTheme_;
  MinecraftTheme minecraftTheme_;
  CinnamorollTheme cinnamorollTheme_;
  PawPatrolTheme pawPatrolTheme_;
  BareTheme bareTheme_;
  SleepScene sleepScene_;
  CountdownScene countdownScene_;
  GameScene gameScene_;
  TankScene tankScene_;
  pong::Scene pongScene_;
};
