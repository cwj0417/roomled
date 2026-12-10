// 主机端预览：直接编译固件里的主题源码，把一帧渲染成 PPM。
// 用法：preview <theme> <hour> <minute> <use24h> <synced> <now_ms> <out.ppm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "gfx_stub.h"
#include "games/GameScene.h"
#include "games/TankScene.h"
#include "games/PongGame.h"
#include "themes/CountdownScene.h"
#include "themes/ThemeBare.h"
#include "themes/ThemeCinnamoroll.h"
#include "themes/ThemeClock.h"
#include "themes/ThemeMinecraft.h"
#include "themes/ThemePawPatrol.h"

static void writePpm(const MatrixPanel_I2S_DMA& panel, const char* path) {
  FILE* f = std::fopen(path, "wb");
  if (!f) {
    std::fprintf(stderr, "cannot open %s\n", path);
    std::exit(1);
  }
  std::fprintf(f, "P6\n%d %d\n255\n", MatrixPanel_I2S_DMA::WIDTH,
               MatrixPanel_I2S_DMA::HEIGHT);
  for (int i = 0; i < MatrixPanel_I2S_DMA::WIDTH * MatrixPanel_I2S_DMA::HEIGHT;
       i++) {
    const uint16_t c = panel.fb[i];
    const uint8_t rgb[3] = {
        static_cast<uint8_t>(((c >> 11) & 0x1F) * 255 / 31),
        static_cast<uint8_t>(((c >> 5) & 0x3F) * 255 / 63),
        static_cast<uint8_t>((c & 0x1F) * 255 / 31),
    };
    std::fwrite(rgb, 1, 3, f);
  }
  std::fclose(f);
}

int main(int argc, char** argv) {
  const int theme = argc > 1 ? std::atoi(argv[1]) : 2;
  const int hour = argc > 2 ? std::atoi(argv[2]) : 22;
  const int minute = argc > 3 ? std::atoi(argv[3]) : 5;
  const bool use24h = argc > 4 ? std::atoi(argv[4]) != 0 : true;
  const bool synced = argc > 5 ? std::atoi(argv[5]) != 0 : true;
  const uint32_t now =
      argc > 6 ? static_cast<uint32_t>(std::strtoul(argv[6], nullptr, 10)) : 0;
  const char* out = argc > 7 ? argv[7] : "frame.ppm";
  const uint32_t remaining =
      argc > 8 ? static_cast<uint32_t>(std::strtoul(argv[8], nullptr, 10)) : 754;

  MatrixPanel_I2S_DMA panel;
  EnvReading env;
  env.temperature = 24.5f;
  env.humidity = 56.0f;
  env.pressure = 1013.0f;
  env.valid = true;
  const ThemeContext ctx{hour, minute, synced, use24h, now, env, 12, 3};

  switch (theme) {
    case 0: {
      ClockTheme t;
      t.render(panel, ctx);
      break;
    }
    case 1: {
      MinecraftTheme t;
      t.render(panel, ctx);
      break;
    }
    case 2: {
      CinnamorollTheme t;
      t.render(panel, ctx);
      break;
    }
    case 3: {
      PawPatrolTheme t;
      t.render(panel, ctx);
      break;
    }
    case 4: {
      CountdownScene t;
      t.render(panel, remaining, 1800, hour, minute, synced, env);
      break;
    }
    case 5: {
      CountdownScene t;
      t.renderTimeUp(panel, now);
      break;
    }
    case 6: {
      BareTheme t;
      t.render(panel, ctx);
      break;
    }
    case 7: {
      GameScene scene;
      g2048::ViewState state;
      state.active = true;
      state.players = 1;
      state.now = now;
      state.player[0].joined = true;
      state.player[0].score = 1284;
      const uint16_t tiles[16] = {2, 4, 8, 16, 32, 64, 128, 256,
                                  512, 1024, 2, 0, 4, 8, 0, 2};
      for (int i = 0; i < 16; i++) state.player[0].tiles[i] = tiles[i];
      scene.render(panel, state);
      break;
    }
    case 8: {
      GameScene scene;
      g2048::ViewState state;
      state.active = true;
      state.ended = true;
      state.winner = 1;
      state.players = 2;
      state.now = now;
      state.player[0].joined = true;
      state.player[0].score = 20480;
      state.player[0].status = g2048::kWin;
      state.player[1].joined = true;
      state.player[1].score = 1024;
      state.player[1].status = g2048::kDead;
      for (int i = 0; i < 16; i++) {
        state.player[0].tiles[i] = i % 5 == 0 ? 2048 : 256;
        state.player[1].tiles[i] = i % 3 == 0 ? 64 : 0;
      }
      scene.render(panel, state);
      break;
    }
    case 9: {
      TankScene scene;
      tank::Game game;
      game.reset(2, 0);
      game.setInput(0, 1, 0);
      game.setFire(0, true);
      game.update(200);
      tank::View view;
      game.fillView(view, 200);
      scene.render(panel, view);
      break;
    }
    case 10: {
      TankScene scene;
      tank::Game game;
      game.reset(1, 0);
      tank::View view;
      game.fillView(view, 0);
      view.waiting = true;
      scene.render(panel, view);
      break;
    }
    case 11: {
      // 沙狐球：手动摆一帧，把能量块 / 障碍 / 额外球 / 变大挡板 / 出手打都摆出来
      pong::View view;
      view.paddleY[0] = 36;
      view.paddleY[1] = 26;
      view.paddleR[0] = pong::kArcRBig;
      view.paddleR[1] = pong::kArcR;
      view.lunge[0] = 5;
      view.striking[0] = true;
      view.score[0] = 3;
      view.score[1] = 2;
      view.speedBuff = true;
      view.serving = false;
      view.ballCount = 3;
      view.balls[0].x = 61;
      view.balls[0].y = 28;
      view.balls[1].x = 92;
      view.balls[1].y = 46;
      view.balls[1].extra = true;
      view.balls[2].x = 104;
      view.balls[2].y = 16;
      view.balls[2].extra = true;
      view.balls[2].pending = true;
      view.blockCount = 2;
      view.blocks[0].x = 50;
      view.blocks[0].y = 24;
      view.blocks[0].kind = pong::kBlockExtra;
      view.blocks[1].x = 58;
      view.blocks[1].y = 44;
      view.blocks[1].kind = pong::kBlockSpeed;
      view.obstacleCount = 3;
      view.obstacles[0].x = 98;
      view.obstacles[0].y = 20;
      view.obstacles[0].shape = pong::kShapeSquare;
      view.obstacles[1].x = 30;
      view.obstacles[1].y = 46;
      view.obstacles[1].shape = pong::kShapeTriangle;
      view.obstacles[2].x = 92;
      view.obstacles[2].y = 34;
      view.obstacles[2].shape = pong::kShapeCircle;
      view.now = 520;
      pong::Scene scene;
      scene.render(panel, view);
      break;
    }
    default: {
      CinnamorollTheme t;
      t.render(panel, ctx);
      break;
    }
  }

  writePpm(panel, out);
  return 0;
}
