#pragma once

#include <cstdint>

// 游戏共用类型：只依赖标准类型，方便主机端预览工具直接编译
namespace g2048 {

constexpr uint8_t kSize = 4;
constexpr uint16_t kTarget = 2048;
constexpr uint8_t kMaxPlayers = 2;

enum PlayerStatus : uint8_t {
  kPlaying = 0,
  kWin = 1,
  kDead = 2,
};

struct PlayerView {
  bool joined = false;
  uint16_t tiles[kSize * kSize] = {0};
  uint32_t score = 0;
  uint8_t status = kPlaying;
};

// 显示屏一帧所需的完整视图，由 GameServer 按会话状态填充
struct ViewState {
  bool active = false;
  bool ended = false;
  uint8_t winner = 0;  // 1/2，0 = 平局或无
  uint8_t players = 0;
  uint32_t now = 0;
  PlayerView player[kMaxPlayers];
};

}  // namespace g2048
