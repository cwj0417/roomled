#pragma once

#include <Arduino.h>
#include <esp_system.h>
#include <cstring>

#include "GameTypes.h"

namespace g2048 {

// 单个玩家的 4x4 棋盘：纯逻辑，不涉及显示
struct Board {
  uint16_t tiles[kSize * kSize] = {0};
  uint32_t score = 0;
  uint8_t status = kPlaying;

  void reset() {
    memset(tiles, 0, sizeof(tiles));
    score = 0;
    status = kPlaying;
    spawn();
    spawn();
  }

  bool hasEmpty() const {
    for (uint8_t i = 0; i < kSize * kSize; i++) {
      if (!tiles[i]) return true;
    }
    return false;
  }

  bool spawn() {
    uint8_t empty[kSize * kSize];
    uint8_t count = 0;
    for (uint8_t i = 0; i < kSize * kSize; i++) {
      if (!tiles[i]) empty[count++] = i;
    }
    if (!count) return false;
    const uint8_t pos = empty[esp_random() % count];
    tiles[pos] = (esp_random() % 10 == 0) ? 4 : 2;
    return true;
  }

  bool canMove() const {
    for (uint8_t i = 0; i < kSize * kSize; i++) {
      if (!tiles[i]) return true;
      const uint8_t row = i / kSize;
      const uint8_t col = i % kSize;
      if (col + 1 < kSize && tiles[i] == tiles[i + 1]) return true;
      if (row + 1 < kSize && tiles[i] == tiles[i + kSize]) return true;
    }
    return false;
  }

  uint16_t maxTile() const {
    uint16_t best = 0;
    for (uint8_t i = 0; i < kSize * kSize; i++) {
      if (tiles[i] > best) best = tiles[i];
    }
    return best;
  }

  // dir: 0=上 1=右 2=下 3=左；返回棋盘是否发生变化
  bool move(uint8_t dir) {
    bool moved = false;
    for (uint8_t line = 0; line < kSize; line++) {
      uint16_t values[kSize] = {0};
      uint8_t count = 0;
      for (uint8_t i = 0; i < kSize; i++) {
        const uint16_t value = tiles[cellIndex(dir, line, i)];
        if (value) values[count++] = value;
      }

      uint16_t merged[kSize] = {0};
      uint8_t out = 0;
      for (uint8_t i = 0; i < count; i++) {
        if (i + 1 < count && values[i] == values[i + 1]) {
          uint32_t sum = static_cast<uint32_t>(values[i]) * 2;
          if (sum > 65535) sum = 65535;
          merged[out++] = static_cast<uint16_t>(sum);
          score += static_cast<uint16_t>(sum);
          i++;
        } else {
          merged[out++] = values[i];
        }
      }

      for (uint8_t i = 0; i < kSize; i++) {
        const uint8_t index = cellIndex(dir, line, i);
        if (tiles[index] != merged[i]) moved = true;
        tiles[index] = merged[i];
      }
    }

    if (!moved) return false;

    spawn();
    if (maxTile() >= kTarget) {
      status = kWin;
    } else if (!canMove()) {
      status = kDead;
    }
    return true;
  }

 private:
  // 把「第 line 条、第 i 个」映射到实际下标：保证 i=0 是移动方向的最外侧
  static uint8_t cellIndex(uint8_t dir, uint8_t line, uint8_t i) {
    const uint8_t last = kSize - 1;
    switch (dir) {
      case 0:  // 上：一列从上往下
        return i * kSize + line;
      case 1:  // 右：一行从右往左
        return line * kSize + (last - i);
      case 2:  // 下：一列从下往上
        return (last - i) * kSize + line;
      default:  // 左：一行从左往右
        return line * kSize + i;
    }
  }
};

}  // namespace g2048
