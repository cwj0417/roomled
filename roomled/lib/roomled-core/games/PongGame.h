#pragma once

#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <cmath>
#include <cstdint>
#include <stdio.h>

#include "GameFont.h"

// 沙狐球（原「双人乒乓」）：128x64 左右对推。
// 球拍改成贴着边线的半圆，只露出朝向球场的 90° 弧：球打在弧的哪个位置，
// 就按那个位置的法线弹出去，弧本身自带「打到上沿往上飞」的手感。
// 手机左侧拖条直接映射球拍上下位置，右半屏点「出手打」把半圆往前顶出去，
// 顶出去的窗口里正好接住球，球会额外加速。
// 场地中间会定时刷出能量块，谁的球碰到就为己方吃下：
//   变大   —— 自己的半圆半径加大，持续 10 秒
//   加速   —— 全场球速 ×1.25，持续 8 秒
//   障碍   —— 在对手近处塞一个方块/三角/圆形障碍，挡 3 次球或 20 秒
//   额外球 —— 延迟 1.2 秒后从自己这侧发出第二颗球，对手挡到就消失
namespace pong {

constexpr uint8_t kCourtW = 128;
constexpr uint8_t kCourtH = 64;
constexpr uint8_t kPaddleW = 3;
constexpr float kArcR = 7.5f;         // 半圆半径（露出 90°，半高 R×sin45）
constexpr float kArcRBig = 10.5f;     // 吃到「变大」后的半径
constexpr float kArcSin45 = 0.7071f;
constexpr int16_t kPaddleX[2] = {5, static_cast<int16_t>(kCourtW - 5 - kPaddleW)};
constexpr uint8_t kWinScore = 7;
constexpr uint32_t kStrikeMs = 240;   // 「出手打」顶出的持续时长
constexpr float kStrikeReach = 5.0f;  // 最多往前顶几像素
constexpr float kStrikeBoost = 1.28f; // 顶出窗口内接球的加速倍率
// 触板后的最大纵向分量：sin45，保证与挡板夹角 ≥ 45°
constexpr float kMaxOutDy = 0.7071f;

constexpr uint8_t kMaxBalls = 3;
constexpr uint8_t kMaxBlocks = 2;
constexpr uint8_t kMaxObstacles = 3;

// 能量块种类
enum BlockKind : uint8_t {
  kBlockGrow = 0,
  kBlockSpeed = 1,
  kBlockObstacle = 2,
  kBlockExtra = 3,
};

// 障碍形状
enum ObstacleShape : uint8_t {
  kShapeSquare = 0,
  kShapeTriangle = 1,
  kShapeCircle = 2,
};

struct BallView {
  float x = kCourtW / 2.0f;
  float y = kCourtH / 2.0f;
  bool extra = false;
  bool pending = false;
};

struct BlockView {
  float x = 0;
  float y = 0;
  uint8_t kind = 0;
};

struct ObstacleView {
  float x = 0;
  float y = 0;
  uint8_t shape = 0;
  bool fading = false;  // 只剩最后一击时闪烁
};

struct View {
  bool waiting = false;
  bool ended = false;
  uint8_t winner = 0;
  uint8_t score[2] = {0, 0};
  int16_t paddleY[2] = {32, 32};
  float paddleR[2] = {kArcR, kArcR};
  uint8_t lunge[2] = {0, 0};       // 出手打前顶的像素
  bool striking[2] = {false, false};
  bool serving = true;
  bool speedBuff = false;
  BallView balls[kMaxBalls];
  uint8_t ballCount = 0;
  BlockView blocks[kMaxBlocks];
  uint8_t blockCount = 0;
  ObstacleView obstacles[kMaxObstacles];
  uint8_t obstacleCount = 0;
  uint32_t now = 0;
};

class Game {
 public:
  void reset(uint8_t players, uint32_t now) {
    players_ = players;
    ended_ = false;
    winner_ = 0;
    score_[0] = score_[1] = 0;
    paddleY_[0] = paddleY_[1] = kCourtH / 2.0f;
    targetY_[0] = targetY_[1] = kCourtH / 2.0f;
    strikeUntil_[0] = strikeUntil_[1] = 0;
    growUntil_[0] = growUntil_[1] = 0;
    speedUntil_ = 0;
    obstacleCursor_ = 0;
    shapeCursor_ = 0;
    rally_ = 0;
    lastUpdate_ = now;
    rng_ = 0x9E3779B9u ^ now;
    for (uint8_t i = 0; i < kMaxBalls; i++) balls_[i] = Ball();
    for (uint8_t i = 0; i < kMaxBlocks; i++) blocks_[i] = Block();
    for (uint8_t i = 0; i < kMaxObstacles; i++) obstacles_[i] = Obstacle();
    serve(now, 0);
  }

  void setPlayers(uint8_t players) {
    players_ = players;
    if (players < 2) {
      targetY_[0] = targetY_[1] = kCourtH / 2.0f;
      strikeUntil_[0] = strikeUntil_[1] = 0;
    }
  }

  // 手机手柄：y 是球拍的绝对位置（0=最上，1=最下）
  void setPaddle(uint8_t slot, float y) {
    if (slot > 1) return;
    if (!(y >= 0.0f)) y = 0.0f;
    if (y > 1.0f) y = 1.0f;
    const float half = radius(slot, lastUpdate_) * kArcSin45;
    const float top = half + 2.0f;
    const float bottom = kCourtH - half - 2.0f;
    targetY_[slot] = top + (bottom - top) * y;
  }

  // 出手打：半圆往前顶一下，这个窗口内接到的球会额外加速
  void strike(uint8_t slot, uint32_t now) {
    if (slot < 2) strikeUntil_[slot] = now + kStrikeMs;
  }

  void update(uint32_t now) {
    if (players_ < 2 || ended_) return;
    uint32_t elapsed = now - lastUpdate_;
    lastUpdate_ = now;
    if (elapsed > 60) elapsed = 60;
    const float dt = elapsed / 1000.0f;

    for (uint8_t i = 0; i < 2; i++) {
      // 手机 25Hz 发绝对位置，这里插值追过去，避免球拍一格一格地跳
      const float half = radius(i, now) * kArcSin45;
      float target = targetY_[i];
      if (target < half + 2) target = half + 2;
      if (target > kCourtH - half - 2) target = kCourtH - half - 2;
      float step = dt * 30.0f;
      if (step > 1.0f) step = 1.0f;
      paddleY_[i] += (target - paddleY_[i]) * step;
      if (paddleY_[i] < half + 2) paddleY_[i] = half + 2;
      if (paddleY_[i] > kCourtH - half - 2) paddleY_[i] = kCourtH - half - 2;
    }

    updateObstacles(now);

    if (serving_) {
      if (now >= serveAt_) launchServe(now);
      return;
    }

    // 能量块：场上最多两块，被吃掉或过期后换位置再刷
    for (uint8_t i = 0; i < kMaxBlocks; i++) {
      Block& k = blocks_[i];
      if (k.used && static_cast<int32_t>(now - k.expireAt) >= 0) k.used = false;
    }
    if (now >= blockAt_) {
      if (blockCount() < kMaxBlocks) spawnBlock(now);
      blockAt_ = now + kBlockGapMin + rnd() % kBlockGapJitter;
    }

    for (uint8_t i = 0; i < kMaxBalls; i++) {
      Ball& b = balls_[i];
      if (!b.used) continue;
      if (b.pending) {
        if (now >= b.launchAt) launchExtra(b);
        continue;
      }
      if (moveBall(b, now, dt)) return;  // 得分后本分结束，数组已重置
    }
  }

  bool ended() const { return ended_; }
  uint8_t winner() const { return winner_; }
  uint8_t score(uint8_t slot) const { return slot < 2 ? score_[slot] : 0; }

  void fillView(View& view, uint32_t now) const {
    view.waiting = players_ < 2;
    view.ended = ended_;
    view.winner = winner_;
    view.score[0] = score_[0];
    view.score[1] = score_[1];
    view.paddleY[0] = static_cast<int16_t>(paddleY_[0]);
    view.paddleY[1] = static_cast<int16_t>(paddleY_[1]);
    view.paddleR[0] = radius(0, now);
    view.paddleR[1] = radius(1, now);
    view.lunge[0] = static_cast<uint8_t>(lunge(0, now) + 0.5f);
    view.lunge[1] = static_cast<uint8_t>(lunge(1, now) + 0.5f);
    view.striking[0] = static_cast<int32_t>(now - strikeUntil_[0]) < 0;
    view.striking[1] = static_cast<int32_t>(now - strikeUntil_[1]) < 0;
    view.serving = serving_;
    view.speedBuff = speedUntil_ > now;
    view.ballCount = 0;
    for (uint8_t i = 0; i < kMaxBalls; i++) {
      if (!balls_[i].used) continue;
      BallView& out = view.balls[view.ballCount++];
      out.x = balls_[i].x;
      out.y = balls_[i].y;
      out.extra = balls_[i].extra;
      out.pending = balls_[i].pending;
    }
    view.blockCount = 0;
    for (uint8_t i = 0; i < kMaxBlocks; i++) {
      if (!blocks_[i].used) continue;
      BlockView& out = view.blocks[view.blockCount++];
      out.x = blocks_[i].x;
      out.y = blocks_[i].y;
      out.kind = blocks_[i].kind;
    }
    view.obstacleCount = 0;
    for (uint8_t i = 0; i < kMaxObstacles; i++) {
      if (!obstacles_[i].used) continue;
      ObstacleView& out = view.obstacles[view.obstacleCount++];
      out.x = obstacles_[i].x;
      out.y = obstacles_[i].y;
      out.shape = obstacles_[i].shape;
      out.fading = obstacles_[i].hitCount + 1 >= kObstacleHits;
    }
    view.now = now;
  }

 private:
  struct Ball {
    float x = 0;
    float y = 0;
    float dirX = 1;
    float dirY = 0;
    float speed = kBaseSpeed;
    uint8_t owner = 0;    // 额外球算分给谁
    uint8_t lastHit = 0;  // 最后击球的玩家，吃能量块时算他的
    bool used = false;
    bool extra = false;
    bool pending = false;
    uint32_t launchAt = 0;
  };

  struct Block {
    float x = 0;
    float y = 0;
    uint8_t kind = 0;
    bool used = false;
    uint32_t expireAt = 0;
  };

  struct Obstacle {
    float x = 0;
    float y = 0;
    uint8_t shape = 0;
    uint8_t hitCount = 0;
    bool used = false;
    uint32_t expireAt = 0;
  };

  static constexpr float kBaseSpeed = 62.0f;
  static constexpr float kMaxSpeed = 150.0f;
  static constexpr float kSpeedBuff = 1.25f;
  static constexpr uint32_t kGrowMs = 10000;
  static constexpr uint32_t kSpeedMs = 8000;
  static constexpr uint32_t kObstacleMs = 20000;
  static constexpr uint32_t kBlockMs = 12000;
  static constexpr uint32_t kExtraDelayMs = 1200;
  static constexpr uint8_t kObstacleHits = 3;
  static constexpr uint32_t kBlockGapMin = 3100;     // 能量块刷新间隔（略频繁一点）
  static constexpr uint32_t kBlockGapJitter = 1900;
  static constexpr float kObstacleHalf = 4.0f;   // 障碍半宽
  static constexpr float kBallHalf = 1.5f;
  static constexpr float kBlockRadius = 6.5f;    // 吃块的判定半径

  void serve(uint32_t now, int8_t dir) {
    serving_ = true;
    serveAt_ = now + 800;
    serveDir_ = dir >= 0 ? 1 : -1;
    serveOwner_ = dir >= 0 ? 0 : 1;
    for (uint8_t i = 0; i < kMaxBalls; i++) balls_[i] = Ball();
    for (uint8_t i = 0; i < kMaxBlocks; i++) blocks_[i] = Block();
    blockAt_ = now + 1200 + rnd() % 900;
  }

  void launchServe(uint32_t now) {
    (void)now;
    serving_ = false;
    Ball& b = balls_[0];
    b = Ball();
    b.used = true;
    b.x = kCourtW / 2.0f;
    b.y = kCourtH / 2.0f;
    b.owner = serveOwner_;
    b.lastHit = serveOwner_;
    b.speed = kBaseSpeed;
    const float dy = (static_cast<int8_t>(rnd() % 5) - 2) * 0.16f;
    const float dx = sqrtf(1.0f - dy * dy);
    b.dirX = serveDir_ > 0 ? dx : -dx;
    b.dirY = dy;
  }

  void launchExtra(Ball& b) {
    b.pending = false;
    b.speed = kBaseSpeed * 1.05f;
    const float dy = (static_cast<int8_t>(rnd() % 5) - 2) * 0.14f;
    const float dx = sqrtf(1.0f - dy * dy);
    b.dirX = b.owner == 0 ? dx : -dx;
    b.dirY = dy;
  }

  // 返回 true 表示这一分结束（球已重置，外层要立刻返回）
  bool moveBall(Ball& b, uint32_t now, float dt) {
    const float speed = b.speed * (speedUntil_ > now ? kSpeedBuff : 1.0f);
    b.x += b.dirX * speed * dt;
    b.y += b.dirY * speed * dt;

    if (b.y < 2.0f) {
      b.y = 2.0f;
      b.dirY = fabsf(b.dirY);
    } else if (b.y > kCourtH - 2.0f) {
      b.y = kCourtH - 2.0f;
      b.dirY = -fabsf(b.dirY);
    }

    // 球拍：跟这一帧扫过的线段求交，球再快也不会穿过去
    const float px = b.x - b.dirX * speed * dt;
    const float py = b.y - b.dirY * speed * dt;
    for (uint8_t slot = 0; slot < 2; slot++) {
      if (slot == 0 && b.dirX > 0) continue;
      if (slot == 1 && b.dirX < 0) continue;
      float nx = 0;
      float ny = 0;
      if (!hitArc(px, py, b.x, b.y, slot, now, nx, ny)) continue;
      if (b.extra) {
        b.used = false;
        return false;
      }
      bounce(b, slot, now, nx, ny);
      break;
    }

    // 障碍
    for (uint8_t i = 0; i < kMaxObstacles; i++) {
      Obstacle& o = obstacles_[i];
      if (!o.used) continue;
      if (!hitObstacle(b, o)) continue;
      o.hitCount++;
      if (o.hitCount >= kObstacleHits) o.used = false;
      break;
    }

    // 能量块
    for (uint8_t i = 0; i < kMaxBlocks; i++) {
      Block& k = blocks_[i];
      if (!k.used) continue;
      const float dx = b.x - k.x;
      const float dy = b.y - k.y;
      if (dx * dx + dy * dy > kBlockRadius * kBlockRadius) continue;
      k.used = false;
      applyBlock(k.kind, b.lastHit, now);
    }

    if (b.x < -2.0f) {      if (!b.extra || b.owner == 1) {
        scorePoint(1, now);
        return true;
      }
      b.used = false;
    } else if (b.x > kCourtW + 2.0f) {
      if (!b.extra || b.owner == 0) {
        scorePoint(0, now);
        return true;
      }
      b.used = false;
    }
    return false;
  }

  // 球这一帧扫过的线段与「半圆弧」求交，nx/ny 是命中点的外法线。
  // 只挡朝向球场的 90°，贴墙那一侧和弧的两个末端算擦边，不判命中。
  bool hitArc(float px, float py, float bx, float by, uint8_t slot,
              uint32_t now, float& nx, float& ny) const {
    const float cx = centerX(slot, now);
    const float cy = paddleY_[slot];
    const float rr = radius(slot, now) + kBallHalf;
    const float fx = px - cx;
    const float fy = py - cy;
    const float sx = bx - px;
    const float sy = by - py;
    const float a = sx * sx + sy * sy;
    if (a < 1e-6f) return false;
    const float c = fx * fx + fy * fy - rr * rr;
    float hx = 0;
    float hy = 0;
    if (c <= 0.0f) {
      // 起点已经在弧内：挡板刚往前顶，把球罩住了，或者球已经漏过去了。
      // 还朝墙里飞、且在弧正前方才算接住，否则放过。
      if (slot == 0) {
        if (sx >= 0.0f || bx <= cx) return false;
      } else {
        if (sx <= 0.0f || bx >= cx) return false;
      }
      hx = fx;
      hy = fy;
    } else {
      const float half = 2.0f * (fx * sx + fy * sy);
      const float disc = half * half - 4.0f * a * c;
      if (disc < 0.0f) return false;
      const float t = (-half - sqrtf(disc)) / (2.0f * a);
      if (t < 0.0f || t > 1.0f) return false;
      hx = fx + sx * t;
      hy = fy + sy * t;
    }
    if (fabsf(hy) > rr * 0.80f) return false;  // 只挡 ±45°
    if (slot == 0 ? hx <= 0.0f : hx >= 0.0f) return false;
    const float len = sqrtf(hx * hx + hy * hy);
    if (len < 1e-4f) return false;
    nx = hx / len;
    ny = hy / len;
    return true;
  }

  void bounce(Ball& b, uint8_t slot, uint32_t now, float nx, float ny) {
    float dx = b.dirX;
    float dy = b.dirY;
    const float dot = dx * nx + dy * ny;
    if (dot < 0) {
      dx -= 2.0f * dot * nx;
      dy -= 2.0f * dot * ny;
    }
    // 沿法线把球顶到弧外面，避免下一帧又判一次
    b.x += nx * 1.5f;
    b.y += ny * 1.5f;
    if (b.y < 2.0f) b.y = 2.0f;
    if (b.y > kCourtH - 2.0f) b.y = kCourtH - 2.0f;
    // 先归一化，再夹纵向分量：与挡板（竖直）至少 45°，|dy| ≤ sin45，
    // 避免球贴着上下边界来回弹、两边只能干等
    float len = sqrtf(dx * dx + dy * dy);
    if (len < 1e-4f) {
      dx = 1.0f;
      dy = 0.0f;
      len = 1.0f;
    }
    dy /= len;
    if (dy > kMaxOutDy) dy = kMaxOutDy;
    if (dy < -kMaxOutDy) dy = -kMaxOutDy;
    // 也不许完全水平，否则两边都不动就能无限对拉
    if (dy > -0.22f && dy < 0.22f) {
      rally_++;
      dy = (rally_ & 1) ? 0.22f : -0.22f;
    }
    // 剩下的分量给横向，保证始终朝场内飞
    const float ax = sqrtf(1.0f - dy * dy);
    b.dirX = slot == 0 ? ax : -ax;
    b.dirY = dy;
    // 正好撞在「出手打」顶出的窗口里就加速
    const bool punched = static_cast<int32_t>(now - strikeUntil_[slot]) < 0;
    b.speed *= punched ? kStrikeBoost : 1.04f;
    if (b.speed > kMaxSpeed) b.speed = kMaxSpeed;
    b.lastHit = slot;
    b.owner = slot;
  }

  // 把方向重新摆成纵向分量不超过 maxDy，横向保持原来的左右朝向。
  // 触板和撞障碍都用它，避免球斜着贴上下边界长时间来回弹。
  static void limitVertical(Ball& b, float maxDy) {
    float dy = b.dirY;
    if (dy > maxDy) dy = maxDy;
    if (dy < -maxDy) dy = -maxDy;
    if (dy > -0.22f && dy < 0.22f) dy = dy >= 0.0f ? 0.22f : -0.22f;
    const float ax = sqrtf(1.0f - dy * dy);
    b.dirX = b.dirX >= 0.0f ? ax : -ax;
    b.dirY = dy;
  }

  bool hitObstacle(Ball& b, Obstacle& o) const {
    const float half = kObstacleHalf + kBallHalf;
    const float dx = b.x - o.x;
    const float dy = b.y - o.y;
    if (dx < -half || dx > half || dy < -half || dy > half) return false;
    if (o.shape == kShapeCircle) {
      const float dist = sqrtf(dx * dx + dy * dy);
      if (dist > half) return false;
      if (dist < 0.01f) {
        b.dirX = -b.dirX;
        limitVertical(b, kMaxOutDy);
        return true;
      }
      const float nx = dx / dist;
      const float ny = dy / dist;
      const float dot = b.dirX * nx + b.dirY * ny;
      if (dot < 0) {
        b.dirX -= 2.0f * dot * nx;
        b.dirY -= 2.0f * dot * ny;
      }
      b.x = o.x + nx * half;
      b.y = o.y + ny * half;
      limitVertical(b, kMaxOutDy);
      return true;
    }
    // 方块 / 三角按轴对齐盒处理，从穿入较浅的一侧弹出
    if (fabsf(dx) > fabsf(dy)) {
      b.dirX = dx > 0 ? fabsf(b.dirX) : -fabsf(b.dirX);
      b.x = o.x + (dx > 0 ? half : -half);
    } else {
      b.dirY = dy > 0 ? fabsf(b.dirY) : -fabsf(b.dirY);
      b.y = o.y + (dy > 0 ? half : -half);
    }
    limitVertical(b, kMaxOutDy);
    return true;
  }

  void applyBlock(uint8_t kind, uint8_t slot, uint32_t now) {
    switch (kind) {
      case kBlockGrow:
        growUntil_[slot] = now + kGrowMs;
        break;
      case kBlockSpeed:
        speedUntil_ = now + kSpeedMs;
        break;
      case kBlockObstacle:
        // 吃到障碍块的玩家把障碍塞到对手那半场
        addObstacle(slot == 0 ? 1 : 0, now);
        break;
      case kBlockExtra:
        spawnExtra(slot, now);
        break;
      default:
        break;
    }
  }

  void spawnExtra(uint8_t owner, uint32_t now) {
    for (uint8_t i = 1; i < kMaxBalls; i++) {
      if (balls_[i].used) continue;
      Ball& b = balls_[i];
      b = Ball();
      b.used = true;
      b.extra = true;
      b.pending = true;
      b.owner = owner;
      b.lastHit = owner;
      b.x = owner == 0 ? 26.0f : kCourtW - 26.0f;
      b.y = 14.0f + rnd() % 37;
      b.launchAt = now + kExtraDelayMs;
      return;
    }
  }

  void addObstacle(uint8_t side, uint32_t now) {
    Obstacle& o = obstacles_[obstacleCursor_ % kMaxObstacles];
    obstacleCursor_++;
    o = Obstacle();
    o.used = true;
    o.shape = shapeCursor_++ % 3;
    o.expireAt = now + kObstacleMs;
    o.x = side == 0 ? 18.0f + rnd() % 25 : 86.0f + rnd() % 25;
    o.y = 12.0f + rnd() % 41;
  }

  void updateObstacles(uint32_t now) {
    for (uint8_t i = 0; i < kMaxObstacles; i++) {
      Obstacle& o = obstacles_[i];
      if (o.used && static_cast<int32_t>(now - o.expireAt) >= 0) o.used = false;
    }
  }

  void spawnBlock(uint32_t now) {
    uint8_t slot = 0;
    for (uint8_t i = 0; i < kMaxBlocks; i++) {
      if (!blocks_[i].used) {
        slot = i;
        break;
      }
    }
    Block& k = blocks_[slot];
    k = Block();
    k.used = true;
    k.expireAt = now + kBlockMs;
    k.x = 44.0f + rnd() % 41;
    k.y = 22.0f + rnd() % 29;
    const uint32_t roll = rnd() % 100;
    if (roll < 30) {
      k.kind = kBlockGrow;
    } else if (roll < 55) {
      k.kind = kBlockSpeed;
    } else if (roll < 80) {
      k.kind = kBlockObstacle;
    } else {
      k.kind = kBlockExtra;
    }
  }

  uint8_t blockCount() const {
    uint8_t count = 0;
    for (uint8_t i = 0; i < kMaxBlocks; i++) {
      if (blocks_[i].used) count++;
    }
    return count;
  }

  float radius(uint8_t slot, uint32_t now) const {
    return growUntil_[slot] > now ? kArcRBig : kArcR;
  }

  // 圆心贴在边线上，出手打时整块往场内顶出去
  float centerX(uint8_t slot, uint32_t now) const {
    const float base = slot == 0 ? static_cast<float>(kPaddleX[0])
                                 : static_cast<float>(kPaddleX[1] + kPaddleW);
    const float out = lunge(slot, now);
    return slot == 0 ? base + out : base - out;
  }

  // 顶出量：快速顶到最大再收回，中间那段时间接球算加速
  float lunge(uint8_t slot, uint32_t now) const {
    if (static_cast<int32_t>(now - strikeUntil_[slot]) >= 0) return 0.0f;
    const float left = static_cast<float>(strikeUntil_[slot] - now) / kStrikeMs;
    if (left > 0.62f) return kStrikeReach * (1.0f - left) / 0.38f;
    return kStrikeReach * left / 0.62f;
  }

  uint32_t rnd() {
    rng_ = rng_ * 1664525u + 1013904223u;
    return rng_ >> 8;
  }

  void scorePoint(uint8_t slot, uint32_t now) {
    score_[slot]++;
    if (score_[slot] >= kWinScore) {
      ended_ = true;
      winner_ = slot + 1;
      return;
    }
    // 得分方开球，球朝失分方飞过去
    serve(now, slot == 0 ? 1 : -1);
  }

  float paddleY_[2] = {kCourtH / 2.0f, kCourtH / 2.0f};
  float targetY_[2] = {kCourtH / 2.0f, kCourtH / 2.0f};
  uint32_t strikeUntil_[2] = {0, 0};
  uint32_t growUntil_[2] = {0, 0};
  uint32_t speedUntil_ = 0;
  uint32_t blockAt_ = 0;
  Ball balls_[kMaxBalls];
  Block blocks_[kMaxBlocks];
  Obstacle obstacles_[kMaxObstacles];
  uint8_t obstacleCursor_ = 0;
  uint8_t shapeCursor_ = 0;
  uint8_t score_[2] = {0, 0};
  uint8_t rally_ = 0;
  uint32_t lastUpdate_ = 0;
  uint32_t serveAt_ = 0;
  int8_t serveDir_ = 1;
  uint8_t serveOwner_ = 0;
  bool serving_ = true;
  uint8_t players_ = 0;
  bool ended_ = false;
  uint8_t winner_ = 0;
  uint32_t rng_ = 0x9E3779B9u;
};

class Scene {
 public:
  void render(MatrixPanel_I2S_DMA& panel, const View& view) {
    panel.fillScreen(0);
    if (view.waiting) {
      drawWaiting(panel, view);
      return;
    }
    drawCourt(panel, view);
    drawObstacles(panel, view);
    drawBlocks(panel, view);
    drawPaddles(panel, view);
    drawBalls(panel, view);
    drawScore(panel, view);
    if (view.ended) drawResult(panel, view);
  }

 private:
  static void drawCourt(MatrixPanel_I2S_DMA& panel, const View& view) {
    (void)view;
    const uint16_t line = panel.color565(24, 40, 54);
    panel.drawFastHLine(0, 0, kCourtW, line);
    panel.drawFastHLine(0, kCourtH - 1, kCourtW, line);
    for (int16_t y = 4; y < kCourtH - 4; y += 8) {
      panel.drawFastVLine(kCourtW / 2, y, 5, line);
    }
  }

  static void drawScore(MatrixPanel_I2S_DMA& panel, const View& view) {
    char text[6];
    panel.setTextSize(2);
    panel.setTextColor(panel.color565(230, 240, 250));
    snprintf(text, sizeof(text), "%u", view.score[0]);
    panel.setCursor(44, 5);
    panel.print(text);
    panel.setTextColor(panel.color565(230, 240, 250));
    snprintf(text, sizeof(text), "%u", view.score[1]);
    panel.setCursor(72, 5);
    panel.print(text);
  }

  static void drawPaddles(MatrixPanel_I2S_DMA& panel, const View& view) {
    const uint16_t cyan = panel.color565(34, 211, 238);
    const uint16_t gold = panel.color565(255, 196, 0);
    const uint16_t edge = panel.color565(255, 255, 255);
    for (uint8_t i = 0; i < 2; i++) {
      const uint16_t body = i == 0 ? cyan : gold;
      const float r = view.paddleR[i];
      const int16_t dir = i == 0 ? 1 : -1;
      const int16_t cx = (i == 0 ? kPaddleX[0] : kPaddleX[1] + kPaddleW) +
                         dir * static_cast<int16_t>(view.lunge[i]);
      const int16_t cy = view.paddleY[i];
      // 只画朝向球场的那 90°：dy 在 ±R·sin45 之间，x 取圆上对应的点
      const int16_t half = static_cast<int16_t>(r * kArcSin45 + 0.5f);
      for (int16_t dy = -half; dy <= half; dy++) {
        const float t = r * r - static_cast<float>(dy) * dy;
        if (t <= 0.0f) continue;
        const int16_t dx = static_cast<int16_t>(sqrtf(t) + 0.5f);
        const int16_t x = cx + dir * dx;
        panel.fillRect(dir > 0 ? x - 1 : x, cy + dy, 2, 1, body);
      }
      // 弧顶来一像素高光，出手打的时候更亮
      panel.drawPixel(cx + dir * static_cast<int16_t>(r), cy,
                      view.striking[i] ? edge : body);
    }
  }

  static void drawBalls(MatrixPanel_I2S_DMA& panel, const View& view) {
    for (uint8_t i = 0; i < view.ballCount; i++) {
      const BallView& b = view.balls[i];
      const int16_t x = static_cast<int16_t>(b.x);
      const int16_t y = static_cast<int16_t>(b.y);
      const uint16_t extraColor = panel.color565(110, 240, 160);
      if (b.pending) {
        // 额外球还没发射：闪一个空心方块
        if ((view.now / 120) % 2 == 0) {
          panel.drawRect(x - 2, y - 2, 5, 5, extraColor);
        }
        continue;
      }
      uint16_t color = panel.color565(240, 250, 255);
      if (b.extra) {
        color = extraColor;
      } else if (view.speedBuff) {
        color = panel.color565(255, 214, 64);
      }
      if (!b.extra) {
        const int16_t trailX = x - static_cast<int16_t>(b.x >= 64 ? 3 : -3);
        panel.fillRect(trailX, y, 2, 1, panel.color565(80, 110, 130));
      }
      panel.fillRect(x - 1, y - 1, 3, 3, color);
    }
    if (view.serving && (view.now / 140) % 2 == 0) {
      panel.drawRect(kCourtW / 2 - 2, kCourtH / 2 - 2, 5, 5,
                     panel.color565(120, 140, 160));
    }
  }

  static uint16_t blockColor(MatrixPanel_I2S_DMA& panel, uint8_t kind) {
    switch (kind) {
      case kBlockGrow: return panel.color565(34, 211, 238);
      case kBlockSpeed: return panel.color565(255, 214, 64);
      case kBlockObstacle: return panel.color565(248, 96, 96);
      default: return panel.color565(110, 240, 160);
    }
  }

  static void drawBlocks(MatrixPanel_I2S_DMA& panel, const View& view) {
    for (uint8_t i = 0; i < view.blockCount; i++) {
      const BlockView& k = view.blocks[i];
      const int16_t x = static_cast<int16_t>(k.x);
      const int16_t y = static_cast<int16_t>(k.y);
      const uint16_t color = blockColor(panel, k.kind);
      const bool blink = (view.now / 260 + i) % 2 == 0;
      panel.fillRect(x - 4, y - 4, 8, 8, panel.color565(8, 16, 24));
      panel.drawRect(x - 4, y - 4, 8, 8,
                     blink ? color : panel.color565(26, 38, 50));
      switch (k.kind) {
        case kBlockGrow:  // 竖着的球拍
          panel.fillRect(x - 1, y - 2, 3, 5, color);
          panel.drawPixel(x - 3, y - 2, color);
          panel.drawPixel(x + 3, y + 2, color);
          break;
        case kBlockSpeed:  // 向右的箭头
          panel.drawPixel(x - 2, y, color);
          panel.drawPixel(x - 1, y, color);
          panel.drawPixel(x, y - 2, color);
          panel.drawPixel(x, y - 1, color);
          panel.drawPixel(x, y, color);
          panel.drawPixel(x, y + 1, color);
          panel.drawPixel(x, y + 2, color);
          break;
        case kBlockObstacle:  // 砖块
          panel.drawFastHLine(x - 2, y - 2, 5, color);
          panel.drawFastHLine(x - 2, y + 1, 5, color);
          panel.fillRect(x - 1, y - 1, 1, 2, color);
          panel.fillRect(x + 1, y - 1, 1, 2, color);
          break;
        default:  // 两个小球
          panel.fillRect(x - 3, y - 1, 2, 2, color);
          panel.fillRect(x + 1, y - 1, 2, 2, color);
          break;
      }
    }
  }

  static void drawObstacles(MatrixPanel_I2S_DMA& panel, const View& view) {
    const uint16_t red = panel.color565(248, 76, 76);
    const uint16_t purple = panel.color565(178, 102, 255);
    const uint16_t gold = panel.color565(255, 196, 0);
    for (uint8_t i = 0; i < view.obstacleCount; i++) {
      const ObstacleView& o = view.obstacles[i];
      // 只剩最后一次机会时闪烁提醒
      if (o.fading && (view.now / 160) % 2 == 0) continue;
      const int16_t x = static_cast<int16_t>(o.x);
      const int16_t y = static_cast<int16_t>(o.y);
      if (o.shape == kShapeSquare) {
        panel.fillRect(x - 4, y - 4, 9, 9, red);
        panel.drawRect(x - 4, y - 4, 9, 9, panel.color565(255, 160, 160));
      } else if (o.shape == kShapeTriangle) {
        for (int16_t r = 0; r < 9; r++) {
          const int16_t w = r + 1;
          panel.drawFastHLine(x - w / 2, y - 4 + r, w, purple);
        }
      } else {
        panel.fillCircle(x, y, 4, gold);
      }
    }
  }

  static void drawResult(MatrixPanel_I2S_DMA& panel, const View& view) {
    const int16_t bandY = 23;
    panel.fillRect(14, bandY, 100, 20, 0);
    panel.drawRect(14, bandY, 100, 20, panel.color565(255, 196, 0));
    char text[10];
    if (view.winner) {
      snprintf(text, sizeof(text), "P%u WIN", view.winner);
    } else {
      snprintf(text, sizeof(text), "DRAW");
    }
    panel.setTextSize(2);
    panel.setTextColor(panel.color565(255, 214, 64));
    int16_t bx = 0;
    int16_t by = 0;
    uint16_t w = 0;
    uint16_t h = 0;
    panel.getTextBounds(text, 0, 0, &bx, &by, &w, &h);
    panel.setCursor(14 + (100 - static_cast<int16_t>(w)) / 2, bandY + 2);
    panel.print(text);
  }

  static void drawWaiting(MatrixPanel_I2S_DMA& panel, const View& view) {
    const bool blink = (view.now / 500) % 2 == 0;
    const uint16_t color = blink ? panel.color565(150, 168, 190)
                                 : panel.color565(82, 96, 116);
    static const uint8_t kLine1[] = {gamefont::kDeng, gamefont::kDai,
                                     gamefont::kWan, gamefont::kJia};
    for (uint8_t i = 0; i < 4; i++) {
      drawGlyph(panel, 34 + i * gamefont::kGlyphSize, 17, kLine1[i], color);
    }
    drawGlyph(panel, 43, 34, gamefont::kTwo, color);
    drawGlyph(panel, 54, 34, gamefont::kJiaRu, color);
    drawGlyph(panel, 69, 34, gamefont::kRu, color);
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
};

}  // namespace pong
