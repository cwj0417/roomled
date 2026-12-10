// HUB75E 128x64 面板接线自检程序（无顶部遮挡版）
// 烧录：python3 -m platformio run -d roomled -e paneltest -t upload
// 恢复主程序：python3 -m platformio run -d roomled -e esp32s3 -t upload
#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>

namespace {

constexpr uint16_t kWidth = 128;
constexpr uint16_t kHeight = 64;
constexpr uint32_t kPatternMs = 2600;
constexpr uint8_t kPatternCount = 15;

const char* const kNames[kPatternCount] = {
    "WHITE",       "RED",        "GREEN",      "BLUE",       "BLACK",
    "COLOR BARS",  "H BARS",     "ROW SCAN",   "COL SCAN",   "GRID/TEXT",
    "TOP/BOTTOM",  "CORNERS",    "TOP 16",     "ROW BANDS",  "BRIGHTNESS"};

MatrixPanel_I2S_DMA* panel = nullptr;
bool panelReady = false;
uint8_t pattern = 0;
uint32_t patternStarted = 0;

uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return panel->color565(r, g, b);
}

void barsVertical() {
  const uint16_t colors[8] = {
      rgb(255, 0, 0),   rgb(0, 255, 0),   rgb(0, 0, 255),   rgb(255, 255, 0),
      rgb(255, 0, 255), rgb(0, 255, 255), rgb(255, 255, 255), 0};
  for (uint8_t i = 0; i < 8; ++i) {
    panel->fillRect(i * 16, 0, 16, kHeight, colors[i]);
  }
}

void barsHorizontal() {
  const uint16_t colors[8] = {
      rgb(255, 0, 0),   rgb(0, 255, 0),   rgb(0, 0, 255),   rgb(255, 255, 0),
      rgb(255, 0, 255), rgb(0, 255, 255), rgb(255, 255, 255), 0};
  for (uint8_t i = 0; i < 8; ++i) {
    panel->fillRect(0, i * 8, kWidth, 8, colors[i]);
  }
}

void rowScan(uint32_t elapsed) {
  panel->fillScreen(0);
  const int y = (elapsed / 24) % kHeight;
  panel->fillRect(0, y, kWidth, 1, 0xFFFF);
}

void columnScan(uint32_t elapsed) {
  panel->fillScreen(0);
  const int x = (elapsed / 16) % kWidth;
  panel->fillRect(x, 0, 1, kHeight, 0xFFFF);
}

void grid() {
  panel->fillScreen(0);
  const uint16_t line = rgb(0, 90, 0);
  for (int x = 0; x < kWidth; x += 8) {
    panel->drawFastVLine(x, 0, kHeight, line);
  }
  for (int y = 0; y < kHeight; y += 8) {
    panel->drawFastHLine(0, y, kWidth, line);
  }
  panel->drawRect(0, 0, kWidth, kHeight, 0xFFFF);
  panel->setTextSize(2);
  panel->setTextColor(0xFFFF);
  panel->setCursor(13, 18);
  panel->print("HUB75E");
  panel->setTextSize(1);
  panel->setCursor(34, 42);
  panel->print("128 x 64");
}

void halves() {
  panel->fillRect(0, 0, kWidth, 32, rgb(255, 0, 0));
  panel->fillRect(0, 32, kWidth, 32, rgb(0, 0, 255));
}

void corners() {
  panel->fillScreen(0);
  const uint16_t c = 0xFFFF;
  panel->fillRect(0, 0, 6, 6, c);
  panel->fillRect(kWidth - 6, 0, 6, 6, c);
  panel->fillRect(0, kHeight - 6, 6, 6, c);
  panel->fillRect(kWidth - 6, kHeight - 6, 6, 6, c);
  panel->drawFastHLine(0, kHeight / 2, kWidth, rgb(0, 120, 0));
  panel->drawFastVLine(kWidth / 2, 0, kHeight, rgb(0, 120, 0));
  panel->drawRect(kWidth / 2 - 10, kHeight / 2 - 10, 20, 20, c);
}

void top16() {
  panel->fillScreen(0);
  panel->fillRect(0, 0, kWidth, 16, 0xFFFF);
}

void rowBands() {
  const uint16_t colors[8] = {
      rgb(255, 255, 255), rgb(255, 0, 0),   rgb(0, 255, 0),   rgb(0, 0, 255),
      rgb(255, 255, 0),   rgb(255, 0, 255), rgb(0, 255, 255), rgb(96, 96, 96)};
  for (uint8_t i = 0; i < 8; ++i) {
    panel->fillRect(0, i * 8, kWidth, 8, colors[i]);
  }
}

void showPattern(uint8_t p, uint32_t elapsed) {
  if (p != 14) panel->setBrightness8(96);

  switch (p) {
    case 0: panel->fillScreen(0xFFFF); break;
    case 1: panel->fillScreen(rgb(255, 0, 0)); break;
    case 2: panel->fillScreen(rgb(0, 255, 0)); break;
    case 3: panel->fillScreen(rgb(0, 0, 255)); break;
    case 4: panel->fillScreen(0); break;
    case 5: barsVertical(); break;
    case 6: barsHorizontal(); break;
    case 7: rowScan(elapsed); break;
    case 8: columnScan(elapsed); break;
    case 9: grid(); break;
    case 10: halves(); break;
    case 11: corners(); break;
    case 12: top16(); break;
    case 13: rowBands(); break;
    case 14:
      panel->setBrightness8(static_cast<uint8_t>((elapsed / 10) % 256));
      panel->fillScreen(0xFFFF);
      break;
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\nHUB75E panel test 128x64");

  HUB75_I2S_CFG cfg(kWidth, kHeight, 1);
  cfg.gpio.r1 = 4;
  cfg.gpio.g1 = 5;
  cfg.gpio.b1 = 6;
  cfg.gpio.r2 = 7;
  cfg.gpio.g2 = 15;
  cfg.gpio.b2 = 16;
  cfg.gpio.a = 18;
  cfg.gpio.b = 8;
  cfg.gpio.c = 3;
  cfg.gpio.d = 42;
  cfg.gpio.e = 21;
  cfg.gpio.clk = 41;
  cfg.gpio.lat = 40;
  cfg.gpio.oe = 2;
  cfg.clkphase = false;
  cfg.i2sspeed = HUB75_I2S_CFG::HZ_8M;

  panel = new MatrixPanel_I2S_DMA(cfg);
  panelReady = panel->begin();
  if (!panelReady) {
    Serial.println("HUB75 begin failed");
  } else {
    panel->setBrightness8(96);
    panel->clearScreen();
  }
  patternStarted = millis();
}

void loop() {
  if (!panelReady) {
    delay(500);
    return;
  }

  const uint32_t now = millis();
  if (now - patternStarted >= kPatternMs) {
    patternStarted = now;
    pattern = (pattern + 1) % kPatternCount;
    Serial.printf("pattern %u: %s\n", pattern, kNames[pattern]);
  }

  showPattern(pattern, now - patternStarted);
  delay(20);
}
