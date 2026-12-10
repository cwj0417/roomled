#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

// 坦克大战：128x64 俯视竞技场，最多 2 人。
// 每人 3 点血 + 左下 / 右下角一个老家：血量打空或老家被对方打掉都判负。
namespace tank {

constexpr uint8_t kArenaW = 128;
constexpr uint8_t kArenaH = 64;
constexpr uint8_t kTile = 4;
constexpr uint8_t kCols = kArenaW / kTile;  // 32
constexpr uint8_t kRows = kArenaH / kTile;  // 16
constexpr uint8_t kMaxBullets = 10;
constexpr int8_t kMaxHp = 3;
constexpr uint8_t kMaxPlayers = 2;

enum Dir : uint8_t { kUp = 0, kRight = 1, kDown = 2, kLeft = 3 };

// 地图格子：砖墙可被打掉，老家被打掉即输，废墟只剩画面（可通行）
enum Tile : uint8_t {
  kTileEmpty = 0,
  kTileBrick = 1,
  kTileBaseP1 = 2,
  kTileBaseP2 = 3,
  kTileRubbleP1 = 4,
  kTileRubbleP2 = 5,
};

// 老家位置：2x2 格，贴住底边，上方与内侧各有一层砖墙保护
constexpr uint8_t kBaseRow = 13;
constexpr uint8_t kBaseColP1 = 1;
constexpr uint8_t kBaseColP2 = kCols - 3;  // 29

// 显示屏一帧所需的视图
struct View {
  bool ended = false;
  bool waiting = false;
  uint8_t winner = 0;
  uint8_t players = 0;
  uint32_t now = 0;
  bool joined[kMaxPlayers] = {false, false};
  int16_t x[kMaxPlayers] = {0, 0};
  int16_t y[kMaxPlayers] = {0, 0};
  uint8_t dir[kMaxPlayers] = {0, 0};
  int8_t hp[kMaxPlayers] = {0, 0};
  bool base[kMaxPlayers] = {true, true};
  bool flash[kMaxPlayers] = {false, false};
  bool invuln[kMaxPlayers] = {false, false};
  uint8_t tiles[kCols * kRows] = {0};
  struct BulletView {
    int16_t x;
    int16_t y;
  } bullets[kMaxBullets];
  uint8_t bulletCount = 0;
};

class Game {
 public:
  void reset(uint8_t players, uint32_t now) {
    players_ = players;
    ended_ = false;
    winner_ = 0;
    lastUpdate_ = now;
    baseAlive_[0] = true;
    baseAlive_[1] = true;
    memset(bullets_, 0, sizeof(bullets_));
    buildMap();
    resetTank(0, 12.0f, 32.0f, kRight, now);
    resetTank(1, 115.0f, 32.0f, kLeft, now);
    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      inputX_[i] = 0;
      inputY_[i] = 0;
      firing_[i] = false;
      cooldown_[i] = 0;
    }
  }

  // 客人离开后停住模拟，LED 回到等待画面
  void setPlayers(uint8_t players) {
    players_ = players;
    if (players < 2) {
      firing_[0] = false;
      firing_[1] = false;
      inputX_[0] = inputX_[1] = 0;
      inputY_[0] = inputY_[1] = 0;
    }
  }

  void setInput(uint8_t slot, int8_t x, int8_t y) {
    if (slot >= kMaxPlayers) return;
    inputX_[slot] = x;
    inputY_[slot] = y;
  }

  void setFire(uint8_t slot, bool on) {
    if (slot >= kMaxPlayers) return;
    firing_[slot] = on;
  }

  void update(uint32_t now) {
    if (players_ < 2 || ended_) return;
    uint32_t elapsed = now - lastUpdate_;
    lastUpdate_ = now;
    if (elapsed > 60) elapsed = 60;
    const float dt = elapsed / 1000.0f;

    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      moveTank(i, dt);
      tryFire(i, now);
    }
    updateBullets(dt, now);
  }

  bool ended() const { return ended_; }
  uint8_t winner() const { return winner_; }
  bool baseAlive(uint8_t slot) const {
    return slot < kMaxPlayers && baseAlive_[slot];
  }
  int8_t hp(uint8_t slot) const {
    return slot < kMaxPlayers ? tanks_[slot].hp : 0;
  }
  int16_t pixelX(uint8_t slot) const {
    return slot < kMaxPlayers ? static_cast<int16_t>(tanks_[slot].x) : 0;
  }
  int16_t pixelY(uint8_t slot) const {
    return slot < kMaxPlayers ? static_cast<int16_t>(tanks_[slot].y) : 0;
  }

  void fillView(View& view, uint32_t now) const {
    view.ended = ended_;
    view.waiting = players_ < 2;
    view.winner = winner_;
    view.players = players_;
    view.now = now;
    for (uint8_t i = 0; i < kMaxPlayers; i++) {
      view.joined[i] = i < players_;
      view.x[i] = static_cast<int16_t>(tanks_[i].x);
      view.y[i] = static_cast<int16_t>(tanks_[i].y);
      view.dir[i] = tanks_[i].dir;
      view.hp[i] = tanks_[i].hp;
      view.base[i] = baseAlive_[i];
      view.flash[i] = now < tanks_[i].flashUntil;
      view.invuln[i] = now < tanks_[i].invulnUntil;
    }
    memcpy(view.tiles, tiles_, sizeof(view.tiles));
    view.bulletCount = 0;
    for (uint8_t i = 0; i < kMaxBullets; i++) {
      if (!bullets_[i].used) continue;
      view.bullets[view.bulletCount].x = static_cast<int16_t>(bullets_[i].x);
      view.bullets[view.bulletCount].y = static_cast<int16_t>(bullets_[i].y);
      view.bulletCount++;
    }
  }

 private:
  static constexpr float kSpeed = 30.0f;
  static constexpr float kBulletSpeed = 78.0f;
  static constexpr uint32_t kFireCooldownMs = 420;
  static constexpr uint32_t kInvulnMs = 1200;

  struct Tank {
    float x = 0;
    float y = 0;
    uint8_t dir = kRight;
    int8_t hp = kMaxHp;
    uint32_t invulnUntil = 0;
    uint32_t flashUntil = 0;
  };

  struct Bullet {
    float x = 0;
    float y = 0;
    float vx = 0;
    float vy = 0;
    uint8_t owner = 0;
    bool used = false;
  };

  void resetTank(uint8_t slot, float x, float y, uint8_t dir, uint32_t now) {
    tanks_[slot].x = x;
    tanks_[slot].y = y;
    tanks_[slot].dir = dir;
    tanks_[slot].hp = kMaxHp;
    tanks_[slot].invulnUntil = now + kInvulnMs;
    tanks_[slot].flashUntil = 0;
  }

  void buildMap() {
    memset(tiles_, 0, sizeof(tiles_));
    for (uint8_t c = 0; c < kCols; c++) {
      tiles_[c] = kTileBrick;
      tiles_[(kRows - 1) * kCols + c] = kTileBrick;
    }
    for (uint8_t r = 0; r < kRows; r++) {
      tiles_[r * kCols] = kTileBrick;
      tiles_[r * kCols + kCols - 1] = kTileBrick;
    }

    // 左右镜像的掩体，中间留出一条走廊
    addMirror(7, 4, 2, 3);
    addMirror(7, 9, 2, 3);
    addMirror(11, 7, 2, 2);
    addBlock(15, 3, 2, 3);
    addBlock(15, 10, 2, 3);

    buildBase(kBaseColP1, kTileBaseP1, true);
    buildBase(kBaseColP2, kTileBaseP2, false);
  }

  void buildBase(uint8_t col, uint8_t baseTile, bool leftSide) {
    for (uint8_t r = kBaseRow; r < kBaseRow + 2; r++) {
      for (uint8_t c = col; c < col + 2; c++) {
        tiles_[r * kCols + c] = baseTile;
      }
    }
    // 正上方一层砖，靠场地中央的一侧再竖一道，从任何方向都要先打穿砖墙
    addBlock(col, kBaseRow - 1, 2, 1);
    addBlock(leftSide ? col + 2 : col - 1, kBaseRow - 1, 1, 3);
  }

  void addBlock(uint8_t col, uint8_t row, uint8_t w, uint8_t h) {
    for (uint8_t r = row; r < row + h && r < kRows; r++) {
      for (uint8_t c = col; c < col + w && c < kCols; c++) {
        tiles_[r * kCols + c] = kTileBrick;
      }
    }
  }

  void addMirror(uint8_t col, uint8_t row, uint8_t w, uint8_t h) {
    addBlock(col, row, w, h);
    addBlock(static_cast<uint8_t>(kCols - w - col), row, w, h);
  }

  void destroyBase(uint8_t owner) {
    const uint8_t col = owner == 0 ? kBaseColP1 : kBaseColP2;
    for (uint8_t r = kBaseRow; r < kBaseRow + 2; r++) {
      for (uint8_t c = col; c < col + 2; c++) {
        tiles_[r * kCols + c] =
            owner == 0 ? kTileRubbleP1 : kTileRubbleP2;
      }
    }
    baseAlive_[owner] = false;
  }

  // 砖墙和老家挡坦克，废墟不挡
  bool wallAt(float x, float y) const {
    const int col = static_cast<int>(x) / kTile;
    const int row = static_cast<int>(y) / kTile;
    if (col < 0 || col >= kCols || row < 0 || row >= kRows) return true;
    const uint8_t tile = tiles_[row * kCols + col];
    return tile == kTileBrick || tile == kTileBaseP1 || tile == kTileBaseP2;
  }

  bool blocked(float x, float y, uint8_t self) const {
    for (int8_t dy = -3; dy <= 3; dy += 3) {
      for (int8_t dx = -3; dx <= 3; dx += 3) {
        if (wallAt(x + dx, y + dy)) return true;
      }
    }
    if (players_ >= 2) {
      const uint8_t other = self == 0 ? 1 : 0;
      if (fabsf(x - tanks_[other].x) < 7.0f &&
          fabsf(y - tanks_[other].y) < 7.0f) {
        return true;
      }
    }
    return false;
  }

  void moveTank(uint8_t slot, float dt) {
    const int8_t ax = inputX_[slot];
    const int8_t ay = inputY_[slot];
    if (!ax && !ay) return;

    float dx = 0;
    float dy = 0;
    const int axAbs = ax < 0 ? -ax : ax;
    const int ayAbs = ay < 0 ? -ay : ay;
    if (axAbs >= ayAbs) {
      tanks_[slot].dir = ax > 0 ? kRight : kLeft;
      dx = (ax > 0 ? 1.0f : -1.0f) * kSpeed * dt;
    } else {
      tanks_[slot].dir = ay > 0 ? kDown : kUp;
      dy = (ay > 0 ? 1.0f : -1.0f) * kSpeed * dt;
    }

    const float nx = tanks_[slot].x + dx;
    if (!blocked(nx, tanks_[slot].y, slot)) tanks_[slot].x = nx;
    const float ny = tanks_[slot].y + dy;
    if (!blocked(tanks_[slot].x, ny, slot)) tanks_[slot].y = ny;
  }

  void tryFire(uint8_t slot, uint32_t now) {
    if (!firing_[slot] || now < cooldown_[slot]) return;
    uint8_t own = 0;
    for (uint8_t i = 0; i < kMaxBullets; i++) {
      if (bullets_[i].used && bullets_[i].owner == slot) own++;
    }
    if (own >= 2) return;

    float vx = 0;
    float vy = 0;
    switch (tanks_[slot].dir) {
      case kUp: vy = -kBulletSpeed; break;
      case kRight: vx = kBulletSpeed; break;
      case kDown: vy = kBulletSpeed; break;
      default: vx = -kBulletSpeed; break;
    }

    for (uint8_t i = 0; i < kMaxBullets; i++) {
      if (bullets_[i].used) continue;
      bullets_[i].used = true;
      bullets_[i].owner = slot;
      bullets_[i].x = tanks_[slot].x + (vx > 0 ? 6.0f : vx < 0 ? -6.0f : 0.0f);
      bullets_[i].y = tanks_[slot].y + (vy > 0 ? 6.0f : vy < 0 ? -6.0f : 0.0f);
      bullets_[i].vx = vx;
      bullets_[i].vy = vy;
      cooldown_[slot] = now + kFireCooldownMs;
      return;
    }
  }

  void updateBullets(float dt, uint32_t now) {
    for (uint8_t i = 0; i < kMaxBullets; i++) {
      if (!bullets_[i].used) continue;
      const float distance =
          sqrtf(bullets_[i].vx * bullets_[i].vx + bullets_[i].vy * bullets_[i].vy) * dt;
      const int steps = distance > 2.0f ? static_cast<int>(distance / 2.0f) + 1 : 1;
      const float stepDt = dt / steps;
      for (int s = 0; s < steps && bullets_[i].used; s++) {
        Bullet& b = bullets_[i];
        b.x += b.vx * stepDt;
        b.y += b.vy * stepDt;
        if (b.x < 2 || b.x > kArenaW - 3 || b.y < 2 || b.y > kArenaH - 3) {
          b.used = false;
          break;
        }
        const int col = static_cast<int>(b.x) / kTile;
        const int row = static_cast<int>(b.y) / kTile;
        if (col < 0 || col >= kCols || row < 0 || row >= kRows) {
          b.used = false;
          break;
        }

        const uint8_t tile = tiles_[row * kCols + col];
        if (tile == kTileBrick) {
          tiles_[row * kCols + col] = kTileEmpty;
          b.used = false;
          break;
        }
        if (tile == kTileBaseP1 || tile == kTileBaseP2) {
          b.used = false;
          const uint8_t owner = tile == kTileBaseP1 ? 0 : 1;
          // 自己的炮弹打不穿自家老家，只有对方的炮弹能端掉
          if (owner != b.owner) {
            destroyBase(owner);
            ended_ = true;
            winner_ = static_cast<uint8_t>(owner == 0 ? 2 : 1);
          }
          break;
        }

        const uint8_t target = b.owner == 0 ? 1 : 0;
        if (players_ >= 2 && now >= tanks_[target].invulnUntil &&
            fabsf(b.x - tanks_[target].x) <= 4.0f &&
            fabsf(b.y - tanks_[target].y) <= 4.0f) {
          b.used = false;
          tanks_[target].hp--;
          tanks_[target].flashUntil = now + 140;
          tanks_[target].invulnUntil = now + kInvulnMs;
          if (tanks_[target].hp <= 0) {
            tanks_[target].hp = 0;
            ended_ = true;
            winner_ = static_cast<uint8_t>(target == 0 ? 2 : 1);
          }
          break;
        }
      }
    }
  }

  Tank tanks_[kMaxPlayers];
  Bullet bullets_[kMaxBullets];
  uint8_t tiles_[kCols * kRows] = {0};
  bool baseAlive_[kMaxPlayers] = {true, true};
  int8_t inputX_[kMaxPlayers] = {0, 0};
  int8_t inputY_[kMaxPlayers] = {0, 0};
  bool firing_[kMaxPlayers] = {false, false};
  uint32_t cooldown_[kMaxPlayers] = {0, 0};
  uint8_t players_ = 0;
  bool ended_ = false;
  uint8_t winner_ = 0;
  uint32_t lastUpdate_ = 0;
};

}  // namespace tank
