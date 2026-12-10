#pragma once

#include <Arduino.h>

// 游戏选择 + 横屏手柄页。设置页的「游戏 / 加入游戏」按钮会跳到本页。
// 通过 WebSocket（端口 81）和固件里的 GameServer 通信。
const char GAME_PAGE[] PROGMEM = R"GAMEPAGE(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
<meta name="theme-color" content="#05070d">
<title>RoomLED 游戏</title>
<style>
  :root {
    --bg: #05070d;
    --panel: #0b1119;
    --line: #1b2734;
    --text: #e8eef7;
    --muted: #8294a8;
    --cyan: #22d3ee;
    --green: #34d399;
    --gold: #ffc400;
    --red: #f87171;
    --cell: clamp(18px, 6.6vh, 32px);
  }
  * { box-sizing: border-box; }
  html, body { height: 100%; }
  body {
    margin: 0;
    color: var(--text);
    background:
      linear-gradient(rgba(34, 211, 238, .045) 1px, transparent 1px),
      linear-gradient(90deg, rgba(34, 211, 238, .045) 1px, transparent 1px),
      radial-gradient(900px 420px at 80% -10%, #0d2b33 0%, transparent 60%),
      var(--bg);
    background-size: 24px 24px, 24px 24px, auto, auto;
    font-family: -apple-system, BlinkMacSystemFont, "PingFang SC", "Microsoft YaHei", sans-serif;
    -webkit-font-smoothing: antialiased;
    -webkit-user-select: none;
    user-select: none;
    -webkit-touch-callout: none;
    -webkit-tap-highlight-color: transparent;
    overflow-x: hidden;
  }
  button { font-family: inherit; touch-action: manipulation; }

  /* ---------- 游戏选择 ---------- */
  #pick {
    max-width: 720px;
    margin: 0 auto;
    padding: 28px 22px 60px;
  }
  .back {
    display: inline-block;
    color: var(--muted);
    text-decoration: none;
    font-size: 13px;
    padding: 8px 0;
  }
  .back:hover { color: var(--cyan); }
  h1 {
    margin: 10px 0 4px;
    font-size: clamp(22px, 4.2vw, 30px);
    letter-spacing: 2px;
  }
  .sub { margin: 0 0 22px; color: var(--muted); font-size: 13px; line-height: 1.7; }
  .game-item {
    display: block;
    width: 100%;
    border: 1px solid var(--line);
    border-radius: 18px;
    padding: 18px;
    background: linear-gradient(160deg, #101a24, #0a0f16);
    color: var(--text);
    cursor: pointer;
    text-align: left;
    transition: border-color .15s, transform .1s, box-shadow .15s;
  }
  .game-item:hover { border-color: #2c4a5a; box-shadow: 0 0 0 3px rgba(34, 211, 238, .08); }
  .game-item:active { transform: scale(.99); }
  .game-item:disabled { opacity: .5; }
  .gi-head { display: flex; align-items: center; justify-content: space-between; gap: 14px; }
  .gi-title {
    font-size: 26px;
    font-weight: 800;
    letter-spacing: 3px;
    background: linear-gradient(135deg, #67e8f9, #34d399 60%, #fbbf24);
    -webkit-background-clip: text;
    background-clip: text;
    color: transparent;
    font-family: ui-monospace, Menlo, monospace;
  }
  .gi-meta { color: var(--muted); font-size: 12px; margin-top: 6px; letter-spacing: .4px; }
  .preview {
    display: grid;
    grid-template-columns: repeat(4, 20px);
    gap: 3px;
  }
  .preview span {
    width: 20px;
    height: 20px;
    border-radius: 4px;
    font-size: 9px;
    font-weight: 800;
    display: flex;
    align-items: center;
    justify-content: center;
    font-family: ui-monospace, Menlo, monospace;
  }
  .tank-preview {
    position: relative;
    width: 58px;
    height: 38px;
    background: #0b1119;
    border: 1px solid #1b2734;
    border-radius: 7px;
    flex: 0 0 auto;
  }
  .tank-preview i {
    position: absolute;
    width: 9px;
    height: 9px;
    border-radius: 2px;
  }
  .tank-preview .t1 { left: 7px; top: 15px; background: #22d3ee; box-shadow: 0 0 8px rgba(34,211,238,.55); }
  .tank-preview .t2 { right: 7px; top: 15px; background: #ffc400; box-shadow: 0 0 8px rgba(255,196,0,.5); }
  .tank-preview .b { left: 50%; top: 19px; width: 5px; height: 3px; background: #fff3c4; transform: translateX(-50%); }
  .game-item + .game-item { margin-top: 12px; }
  .pick-tip { margin-top: 20px; color: var(--muted); font-size: 12px; line-height: 1.8; }

  /* ---------- 手柄 ---------- */
  /* 手柄永远按横屏布局：整块旋转 90°，不看手机方向，系统锁了旋转也照样横着玩 */
  #pad { display: none; }
  body.pad-open #pad {
    position: fixed;
    top: 0;
    left: 0;
    /* 用 vmax/vmin 不用 vh/vw：手机换方向时这两个值不变，界面不会跟着重排 */
    width: 100vmax;
    height: 100vmin;
    width: 100dvmax;
    height: 100dvmin;
    transform-origin: top left;
    transform: rotate(90deg) translateY(-100%);
    display: grid;
    grid-template-columns: 1fr auto 1fr;
    align-items: stretch;
    gap: 8px;
    padding: 6px clamp(8px, 2vmin, 24px) max(6px, env(safe-area-inset-bottom));
  }
  body.pad-open { overflow: hidden; }
  html:has(body.pad-open) { overflow: hidden; }
  body.pad-open #pick { display: none; }

  /* 摇杆和按钮都贴住底部两侧，握持时拇指正好落下 */
  .side { position: relative; display: flex; align-items: flex-end; justify-content: center; min-width: 0; }
  /* 左右两侧的大小/位置都能按这台手机单独调，存在 localStorage */
  .side-stick {
    transform: translate(var(--pad-stick-x, 0px),
                         calc(-1 * var(--pad-stick-y, 0px)));
  }
  .side-action {
    transform: translate(calc(-1 * var(--pad-btn-x, 20px)),
                         calc(-1 * var(--pad-btn-y, 30px)));
  }
  /* 乒乓的拖条自己居中，不吃按钮/摇杆的偏移 */
  body.mode-pong .side-stick,
  body.mode-pong .side-action { transform: none; }
  /* 2048 的方向键要铺满整列高度，去掉偏移让绝对定位挂到 .side 上 */
  body.mode-2048 .side-stick { transform: none; }

  /* 沙狐球的左侧竖向拖条：纵向居中、上下留一样多的空白 */
  .rail {
    position: relative;
    display: none;
    flex: 0 0 auto;
    align-self: center;
    width: calc(min(36vmin, 220px) * var(--pad-stick-scale, 1));
    height: min(54vmin, 320px);
    margin: 0;
    border-radius: 16px;
    border: 1px solid #1b2734;
    background: linear-gradient(180deg, rgba(18, 30, 42, .55), rgba(7, 12, 18, .8));
    box-shadow: inset 0 0 24px rgba(34, 211, 238, .07);
    align-items: center;
    justify-content: center;
    touch-action: none;
    overflow: hidden;
  }
  .rail-line,
  .rail-mid,
  .rail-thumb,
  .rail-tip { pointer-events: none; }
  .rail-line {
    position: absolute;
    left: 50%;
    top: 16px;
    bottom: 26px;
    width: 3px;
    margin-left: -1.5px;
    border-radius: 999px;
    background: repeating-linear-gradient(180deg, #24343f 0 7px, transparent 7px 13px);
  }
  .rail-mid {
    position: absolute;
    left: 10px;
    right: 10px;
    top: 50%;
    height: 1px;
    background: rgba(34, 211, 238, .3);
  }
  .rail-thumb {
    position: absolute;
    left: 10px;
    right: 10px;
    top: 50%;
    height: 22px;
    border-radius: 7px;
    background: linear-gradient(180deg, #67e8f9, #0ea5c4);
    box-shadow: 0 0 14px rgba(34, 211, 238, .55);
  }
  .rail-tip {
    position: absolute;
    left: 0;
    right: 0;
    bottom: 7px;
    text-align: center;
    font-size: 10px;
    letter-spacing: 2px;
    color: rgba(130, 148, 168, .75);
    pointer-events: none;
  }

  /* 沙狐球「出手打」：看着是一个按钮，实际整块右半屏都能按 */
  .hit-zone {
    display: none;
    position: absolute;
    inset: 0;
    align-items: center;
    justify-content: center;
    touch-action: none;
  }
  .hit-btn {
    display: flex;
    align-items: center;
    justify-content: center;
    width: min(32vmin, 200px);
    aspect-ratio: 1;
    border-radius: 50%;
    font-size: clamp(15px, 4.4vmin, 26px);
    font-weight: 800;
    letter-spacing: 3px;
    color: #04202a;
    background: radial-gradient(circle at 36% 30%, #a5f3fc, #22d3ee 52%, #0e7490);
    box-shadow: 0 0 0 3px rgba(34, 211, 238, .22), 0 0 26px -8px rgba(34, 211, 238, .6);
    transition: transform .06s, filter .06s;
    pointer-events: none;
  }
  .hit-zone.pressing .hit-btn {
    transform: scale(.93);
    filter: brightness(1.35);
  }

  /* 2048 的方向键：三行铺满整列高度，每个键都占满自己那一块，
     手指落在哪一行就触发哪个方向，不用瞄准小按钮 */
  #dpad {
    display: none;
    position: absolute;
    inset: 0;
    padding: 4px;
    gap: 8px;
    grid-template-columns: 1fr 1fr;
    grid-template-rows: 1fr 1fr 1fr;
    touch-action: none;
  }
  .dpad-key {
    display: flex;
    align-items: center;
    justify-content: center;
    border-radius: 16px;
    border: 1px solid #223040;
    background: linear-gradient(180deg, #14212c, #0a1119);
    color: #9fd8ea;
    font-size: clamp(18px, 5vmin, 34px);
    box-shadow: inset 0 0 18px rgba(34, 211, 238, .08);
    transition: transform .06s, background .06s;
  }
  .dpad-key.up,
  .dpad-key.down { grid-column: 1 / span 2; }
  .dpad-key.pressed {
    transform: scale(.97);
    background: linear-gradient(180deg, #1c3a4a, #0f2532);
    color: #e8fbff;
  }
  body.mode-2048 #stick { display: none; }
  body.mode-2048 #dpad { display: grid; }
  body.mode-2048 #cfgStick { display: none; }

  #stick {
    position: relative;
    width: calc(min(36vmin, 220px) * var(--pad-stick-scale, 1));
    aspect-ratio: 1;
    border-radius: 50%;
    background:
      radial-gradient(circle at 50% 45%, #101a24 0%, #0a1119 62%, #070c12 100%);
    border: 1px solid #223040;
    box-shadow: inset 0 0 26px rgba(34, 211, 238, .10), 0 10px 30px -20px #000;
    touch-action: none;
  }
  #stick::before {
    content: "";
    position: absolute;
    inset: 18%;
    border-radius: 50%;
    border: 1px dashed rgba(34, 211, 238, .18);
  }
  #knob {
    position: absolute;
    left: 50%;
    top: 50%;
    width: 42%;
    height: 42%;
    margin: -21% 0 0 -21%;
    border-radius: 50%;
    background: radial-gradient(circle at 34% 30%, #7df3ff, #22b8d4 45%, #0d6d86 100%);
    box-shadow: 0 0 18px rgba(34, 211, 238, .5), inset 0 -4px 10px rgba(0, 0, 0, .3);
    transition: transform .06s linear;
    will-change: transform;
  }
  #stick .arrows { position: absolute; inset: 0; pointer-events: none; color: rgba(120, 160, 180, .4); font-size: 12px; }
  #stick .arrows i { position: absolute; font-style: normal; }
  #stick .arrows .u { top: 8px; left: 50%; transform: translateX(-50%); }
  #stick .arrows .d { bottom: 8px; left: 50%; transform: translateX(-50%); }
  #stick .arrows .l { left: 10px; top: 50%; transform: translateY(-50%); }
  #stick .arrows .r { right: 10px; top: 50%; transform: translateY(-50%); }

  .center {
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 8px;
    min-width: 0;
  }
  .hud {
    display: flex;
    align-items: center;
    gap: 12px;
    font-family: ui-monospace, Menlo, monospace;
    font-size: 13px;
    letter-spacing: 1px;
  }
  .hud .who { font-weight: 800; color: var(--cyan); }
  .hud .who.p2 { color: var(--gold); }
  .hud .meta { color: var(--muted); }
  .hud .score { color: var(--text); font-weight: 700; }
  body.mode-tank #score { display: none; }

  .tank-hud {
    display: none;
    align-items: center;
    gap: 16px;
    font-family: ui-monospace, Menlo, monospace;
    font-size: 11px;
    color: var(--muted);
    letter-spacing: 1px;
  }
  body.mode-tank .tank-hud { display: flex; }
  .hp-group { display: flex; align-items: center; gap: 5px; }
  .hp-pips { display: flex; gap: 3px; }
  .hp-pips i {
    width: 14px;
    height: 5px;
    border-radius: 2px;
    background: #1d2836;
  }
  .hp-pips.self i.on { background: var(--cyan); box-shadow: 0 0 6px rgba(34,211,238,.5); }
  .hp-pips.enemy i.on { background: var(--gold); box-shadow: 0 0 6px rgba(255,196,0,.45); }

  #radar { display: none; }
  body.mode-tank #radar { display: block; }
  body.mode-tank #board { display: none; }
  #radar {
    position: relative;
    width: min(38vw, 230px);
    aspect-ratio: 2 / 1;
    border-radius: 9px;
    border: 1px solid #1a2836;
    background:
      linear-gradient(rgba(34, 211, 238, .06) 1px, transparent 1px),
      linear-gradient(90deg, rgba(34, 211, 238, .06) 1px, transparent 1px),
      #070c13;
    background-size: 16px 16px, 16px 16px, auto;
    overflow: hidden;
    box-shadow: inset 0 0 20px rgba(0, 0, 0, .65);
  }
  #radar .dot {
    position: absolute;
    width: 7px;
    height: 7px;
    border-radius: 50%;
    background: currentColor;
    box-shadow: 0 0 7px currentColor;
    transform: translate(-50%, -50%);
  }
  #radar .dot.self { color: var(--cyan); }
  #radar .dot.enemy { color: var(--gold); }
  #radar .base {
    position: absolute;
    width: 9px;
    height: 9px;
    border-radius: 2px;
    transform: translate(-50%, -50%);
    background: currentColor;
    box-shadow: 0 0 6px currentColor;
  }
  #radar .base.self { color: var(--cyan); left: 5.9%; top: 86.7%; }
  #radar .base.enemy { color: var(--gold); left: 94.1%; top: 86.7%; }
  #radar .base.dead { background: #26313f; box-shadow: none; opacity: .7; }

  #board {
    display: grid;
    grid-template-columns: repeat(4, var(--cell));
    gap: 4px;
    padding: 5px;
    border-radius: 10px;
    background: #070c13;
    border: 1px solid #1a2836;
    box-shadow: inset 0 0 18px rgba(0, 0, 0, .6);
  }
  .tile {
    width: var(--cell);
    height: var(--cell);
    border-radius: 5px;
    display: flex;
    align-items: center;
    justify-content: center;
    font-family: ui-monospace, Menlo, monospace;
    font-weight: 800;
    font-size: calc(var(--cell) * .4);
    color: #f4f8ff;
    background: rgba(255, 255, 255, .045);
    transition: background .1s;
  }
  .tile.big { font-size: calc(var(--cell) * .29); letter-spacing: -.5px; }
  .tile.pop { animation: pop .16s ease-out; }
  @keyframes pop {
    0% { transform: scale(.72); }
    70% { transform: scale(1.08); }
    100% { transform: scale(1); }
  }

  .mid-actions { display: flex; align-items: center; gap: 10px; }
  #exitBtn {
    border: 1px solid #4a2530;
    background: #1c1013;
    color: #fca5a5;
    padding: 9px 22px;
    border-radius: 999px;
    font-size: 13px;
    font-weight: 700;
    letter-spacing: 3px;
  }
  #exitBtn:active { transform: scale(.97); }
  #padCfgBtn {
    border: 1px solid #24435a;
    background: #0d1a24;
    color: var(--cyan);
    padding: 9px 16px;
    border-radius: 999px;
    font-size: 13px;
    font-weight: 700;
    letter-spacing: 1px;
  }
  #padCfgBtn:active { transform: scale(.97); }
  /* 乒乓的拖条铺满整块屏幕，没有可调项，入口直接隐藏 */
  body.mode-pong #padCfgBtn { display: none; }

  /* 操作设置弹层也跟着手柄一起转，避免横着拿手机时文字是躺着的 */
  #padCfg {
    display: none;
    position: fixed;
    top: 0;
    left: 0;
    width: 100vmax;
    height: 100vmin;
    width: 100dvmax;
    height: 100dvmin;
    transform-origin: top left;
    transform: rotate(90deg) translateY(-100%);
    z-index: 40;
    align-items: center;
    justify-content: center;
    padding: 14px;
    background: rgba(3, 6, 10, .74);
  }
  body.cfg-open #padCfg { display: flex; }
  .cfg-card {
    width: min(70vmax, 620px);
    max-height: 92%;
    overflow: auto;
    padding: 16px 18px;
    display: grid;
    gap: 12px;
    border: 1px solid var(--line);
    border-radius: 16px;
    background: #0b1119;
    box-shadow: 0 20px 60px -24px #000;
  }
  .cfg-head { font-size: 15px; font-weight: 800; letter-spacing: 2px; color: var(--text); }
  #cfgStick { display: grid; gap: 12px; }
  .cfg-tip { margin: 0; color: var(--muted); font-size: 12px; line-height: 1.6; }
  .cfg-group {
    padding-left: 8px;
    border-left: 3px solid var(--cyan);
    font-size: 12px;
    font-weight: 800;
    letter-spacing: 3px;
    color: var(--text);
  }
  .cfg-row { display: grid; gap: 6px; }
  .cfg-row label {
    display: flex;
    justify-content: space-between;
    align-items: baseline;
    color: var(--muted);
    font-size: 12px;
    letter-spacing: 1px;
  }
  .cfg-row b {
    color: var(--cyan);
    font-family: ui-monospace, Menlo, monospace;
    font-size: 13px;
  }
  .cfg-row input[type="range"] {
    width: 100%;
    height: 22px;
    accent-color: #22d3ee;
    background: transparent;
  }
  .cfg-actions { display: flex; justify-content: flex-end; gap: 10px; margin-top: 2px; }
  .cfg-btn {
    border: 1px solid #2a4a55;
    background: #10303c;
    color: var(--cyan);
    padding: 9px 18px;
    border-radius: 999px;
    font-size: 13px;
    font-weight: 700;
    letter-spacing: 1px;
  }
  .cfg-btn.ghost { border-color: #2a3642; background: transparent; color: var(--muted); }
  .cfg-btn:active { transform: scale(.97); }
  #padMsg {
    min-height: 16px;
    font-size: 12px;
    color: var(--muted);
    letter-spacing: .5px;
    text-align: center;
  }
  body.locked #padMsg { color: var(--gold); }

  #actionBtn {
    position: relative;
    width: calc(min(26vmin, 150px) * var(--pad-btn-scale, 1.15));
    aspect-ratio: 1;
    border-radius: 50%;
    border: 1px solid #2a4a55;
    background: radial-gradient(circle at 34% 28%, #8ff6ff, #22b8d4 44%, #0d6076 100%);
    color: #04222b;
    box-shadow: 0 0 24px rgba(34, 211, 238, .28), inset 0 -6px 14px rgba(0, 0, 0, .28);
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 2px;
    overflow: hidden;
  }
  #actionBtn .a-label { font-size: clamp(15px, 3.4vmin, 20px); font-weight: 800; letter-spacing: 3px; }
  #actionBtn .a-hint { font-size: 10px; letter-spacing: 2px; opacity: .62; }
  #actionBtn .ring {
    position: absolute;
    inset: 0;
    border-radius: 50%;
    background: conic-gradient(rgba(255, 255, 255, .55) var(--p, 0%), transparent 0);
    opacity: 0;
    pointer-events: none;
    mix-blend-mode: overlay;
  }
  #actionBtn.holding .ring { opacity: 1; }
  #actionBtn.holding { transform: scale(.97); }
  body.locked .side { opacity: .28; pointer-events: none; filter: grayscale(.4); }
  body.locked #exitBtn { opacity: 1; }
  /* 一局结束：摇杆锁住，右侧按钮变成「再来」 */
  body.round-over #stick { opacity: .25; pointer-events: none; filter: grayscale(.5); }
  body.round-over #pongY { opacity: .25; pointer-events: none; filter: grayscale(.5); }
  /* 沙狐球：左边拖条移球拍，右半屏「出手打」；一局结束后换回「再来」按钮 */
  body.mode-pong #stick,
  body.mode-pong #actionBtn { display: none; }
  body.mode-pong #pongY,
  body.mode-pong .hit-zone { display: flex; }
  body.mode-pong.round-over .hit-zone { display: none; }
  body.mode-pong.round-over #actionBtn { display: flex; }

  /* ---------- 乒乓的中心信息 ---------- */
  .game-hud {
    display: none;
    flex-direction: column;
    align-items: center;
    gap: 6px;
    min-width: min(46vw, 260px);
    font-family: ui-monospace, Menlo, monospace;
    font-size: 12px;
    letter-spacing: 1px;
    color: var(--muted);
  }
  body.mode-pong #pongHud { display: flex; }
  body.mode-pong .hud { display: none; }
  body.mode-pong #board { display: none; }
  .gh-role { color: var(--cyan); font-weight: 700; letter-spacing: 2px; }
  .pong-score {
    display: flex;
    align-items: baseline;
    gap: 10px;
    font-size: 30px;
    font-weight: 800;
    color: var(--text);
    letter-spacing: 2px;
  }
  .pong-score span { color: var(--muted); font-size: 16px; }

  /* ---------- 游戏选择页的小预览 ---------- */
  .mini-preview {
    position: relative;
    width: 58px;
    height: 38px;
    flex: 0 0 auto;
    background: #070c13;
    border: 1px solid #1b2734;
    border-radius: 7px;
    overflow: hidden;
  }
  .mini-preview i { position: absolute; display: block; }
  .pong-mini i.p { width: 8px; height: 13px; top: 12px; }
  .pong-mini i.p1 { left: 5px; background: #22d3ee; border-radius: 0 50% 50% 0; }
  .pong-mini i.p2 { right: 5px; background: #ffc400; border-radius: 50% 0 0 50%; }
  .pong-mini i.b {
    left: 27px; top: 18px; width: 4px; height: 4px;
    border-radius: 50%; background: #f2fbff;
  }
  .pong-mini i.c {
    left: 36px; top: 8px; width: 6px; height: 6px;
    border-radius: 50%; background: #2ed480;
    box-shadow: 0 0 6px rgba(46, 212, 128, .7);
  }

  #toast {
    position: fixed;
    left: 50%;
    bottom: 24px;
    transform: translate(-50%, 16px);
    padding: 10px 18px;
    border-radius: 999px;
    background: #101a24;
    border: 1px solid var(--line);
    color: var(--text);
    font-size: 13px;
    opacity: 0;
    pointer-events: none;
    transition: opacity .2s, transform .2s;
    z-index: 60;
    max-width: 86vw;
    text-align: center;
  }
  #toast.show { opacity: 1; transform: translate(-50%, 0); }

  @media (max-width: 400px), (max-height: 400px) {
    .center { gap: 5px; }
    #stick { width: calc(min(42vmin, 180px) * var(--pad-stick-scale, 1)); }
    #actionBtn { width: calc(min(30vmin, 120px) * var(--pad-btn-scale, 1.15)); }
    .hud { font-size: 11px; }
  }
</style>
</head>
<body>

<main id="pick">
  <a class="back" href="/">← 返回控制台</a>
  <h1>游戏选择</h1>
  <p class="sub">选一个游戏开始，LED 点阵屏会自动切换成游戏画面。第一位玩家进入后，其他人可以在控制台首页点「加入游戏」。</p>

  <button class="game-item" id="game2048" type="button">
    <div class="gi-head">
      <div>
        <div class="gi-title">2048</div>
        <div class="gi-meta">双人同屏 · 4 × 4 · 最多 2 人</div>
      </div>
      <div class="preview">
        <span style="background:#0060b4">2</span>
        <span style="background:#0096a5">0</span>
        <span style="background:#00a569">4</span>
        <span style="background:#be9b00;color:#1a1200">8</span>
        <span style="background:#22344c">4</span>
        <span style="background:#d27d00;color:#1a1200">8</span>
        <span style="background:#d74b23">16</span>
        <span style="background:#9146cd">32</span>
      </div>
    </div>
  </button>

  <button class="game-item" id="gameTank" type="button">
    <div class="gi-head">
      <div>
        <div class="gi-title">坦克大战</div>
        <div class="gi-meta">双人对战 · 3 点血 + 老家 · 最多 2 人</div>
      </div>
      <div class="tank-preview"><i class="t1"></i><i class="b"></i><i class="t2"></i></div>
    </div>
  </button>

  <button class="game-item" id="gamePong" type="button">
    <div class="gi-head">
      <div>
        <div class="gi-title">沙狐球</div>
        <div class="gi-meta">双人对战 · 半圆挡板 · 能量块道具 · 先到 7 分 · 最多 2 人</div>
      </div>
      <div class="mini-preview pong-mini"><i class="p p1"></i><i class="c"></i><i class="b"></i><i class="p p2"></i></div>
    </div>
  </button>

  <p class="pick-tip">点击游戏开始：LED 点阵屏会切换成游戏画面。<br>2048：摇杆滑动方向，棋盘合计到 2048 获胜。<br>坦克大战：摇杆移动，右侧按钮开炮。打空对方 3 点血，或端掉对方老家即获胜。<br>沙狐球：左侧拖条直接拖动半圆挡板的位置，右半屏点「出手打」把挡板往前顶出去，正好接住球时会加速；先到 7 分。场地中间会刷出能量块：挡板变大、球速提升、给对方场地塞三角/方块/圆形障碍、或者多放一颗延迟发射的球。<br>每局结束都能点「再来」直接重开。</p>
</main>

<div id="pad">
  <div class="side side-stick">
    <div id="stick">
      <div class="arrows"><i class="u">▲</i><i class="d">▼</i><i class="l">◀</i><i class="r">▶</i></div>
      <div id="knob"></div>
    </div>
    <div id="pongY" class="rail">
      <i class="rail-line"></i>
      <i class="rail-thumb" id="pongYThumb"></i>
      <span class="rail-tip">球拍位置</span>
    </div>
    <div id="dpad">
      <button class="dpad-key up" type="button" data-dir="0">▲</button>
      <button class="dpad-key left" type="button" data-dir="3">◀</button>
      <button class="dpad-key right" type="button" data-dir="1">▶</button>
      <button class="dpad-key down" type="button" data-dir="2">▼</button>
    </div>
  </div>

  <div class="center">
    <div class="hud">
      <span class="who" id="who">P1</span>
      <span class="meta" id="players">玩家 1/2</span>
      <span class="score" id="score">0</span>
    </div>
    <div class="tank-hud">
      <span class="hp-group">我 <span class="hp-pips self" id="hpSelf"></span></span>
      <span class="hp-group">敌 <span class="hp-pips enemy" id="hpEnemy"></span></span>
    </div>
    <div class="game-hud" id="pongHud">
      <div class="pong-score"><b id="pongA">0</b><span>:</span><b id="pongB">0</b></div>
      <div class="gh-role" id="pongRole">你守左边</div>
    </div>
    <div id="board"></div>
    <div id="radar">
      <span class="dot self" id="dotSelf"></span>
      <span class="dot enemy" id="dotEnemy"></span>
      <span class="base self" id="baseSelf"></span>
      <span class="base enemy" id="baseEnemy"></span>
    </div>
    <div class="mid-actions">
      <button id="exitBtn" type="button">退出</button>
      <button id="padCfgBtn" type="button">设置操作</button>
    </div>
    <div id="padMsg"></div>
  </div>

  <div class="side side-action">
    <button id="actionBtn" type="button">
      <span class="a-label">重开</span>
      <span class="a-hint">长按</span>
      <span class="ring"></span>
    </button>
    <div id="pongHit" class="hit-zone">
      <span class="hit-btn">出手打</span>
    </div>
  </div>
</div>

<div id="padCfg">
  <div class="cfg-card">
    <div class="cfg-head">操作布局</div>
    <p class="cfg-tip">摇杆和按钮的大小、位置只保存在这台手机上，换设备互不影响。</p>
    <div id="cfgStick">
      <div class="cfg-group">摇杆（左）</div>
      <div class="cfg-row">
        <label>摇杆大小 <b id="cfgStickSizeVal">100%</b></label>
        <input id="cfgStickSize" type="range" min="70" max="150" step="5">
      </div>
      <div class="cfg-row">
        <label>向右移动 <b id="cfgStickXVal">0px</b></label>
        <input id="cfgStickX" type="range" min="0" max="110" step="2">
      </div>
      <div class="cfg-row">
        <label>向上移动 <b id="cfgStickYVal">0px</b></label>
        <input id="cfgStickY" type="range" min="0" max="140" step="2">
      </div>
    </div>
    <div class="cfg-group">按钮（右）</div>
    <div class="cfg-row">
      <label>按钮大小 <b id="cfgSizeVal">115%</b></label>
      <input id="cfgSize" type="range" min="80" max="170" step="5">
    </div>
    <div class="cfg-row">
      <label>向左移动 <b id="cfgXVal">20px</b></label>
      <input id="cfgX" type="range" min="0" max="110" step="2">
    </div>
    <div class="cfg-row">
      <label>向上移动 <b id="cfgYVal">30px</b></label>
      <input id="cfgY" type="range" min="0" max="140" step="2">
    </div>
    <div class="cfg-actions">
      <button class="cfg-btn ghost" id="cfgReset" type="button">恢复默认</button>
      <button class="cfg-btn" id="cfgDone" type="button">完成</button>
    </div>
  </div>
</div>

<div id="toast"></div>

<script>
  const $ = (id) => document.getElementById(id);
  const BOARD_SIZE = 16;
  const TILE_COLORS = {
    2: '#16202e', 4: '#22344c', 8: '#0060b4', 16: '#0096a5',
    32: '#00a569', 64: '#be9b00', 128: '#d27d00', 256: '#d74b23',
    512: '#c8284b', 1024: '#9146cd', 2048: '#ffcd00'
  };

  let ws = null;
  let role = null;
  let gameKind = '2048';
  let playerNo = 0;
  let myBoard = new Array(BOARD_SIZE).fill(0);
  let myScore = 0;
  let myStatus = 0;
  let players = 1;
  let hpValues = [0, 0];
  let baseAlive = [1, 1];
  let roundOver = false;
  let locked = false;
  let padOpen = false;
  let leaving = false;
  let toastTimer = 0;

  const autoJoin = new URLSearchParams(location.search).get('join') === '1';

  // 需要持续轴输入的玩法（2048 是离散滑动）
  const AXIS_GAMES = { tank: 1 };
  const isAxisGame = () => AXIS_GAMES[gameKind] === 1;
  const GAME_NAMES = {
    '2048': '2048', tank: '坦克大战', pong: '沙狐球'
  };

  function toast(text) {
    const el = $('toast');
    el.textContent = text;
    el.classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => el.classList.remove('show'), 2200);
  }

  function vibrate(ms) {
    if (navigator.vibrate) navigator.vibrate(ms);
  }

  function socketUrl() {
    return 'ws://' + location.host + '/ws';
  }

  function send(message) {
    if (ws && ws.readyState === 1) ws.send(JSON.stringify(message));
  }

  // 主动收连接：退出游戏、切走页面时立刻关掉，不要让它空吊在设备上
  function closeSocket() {
    if (!ws) return;
    const sock = ws;
    ws = null;
    try { sock.close(); } catch (e) {}
  }
  window.addEventListener('pagehide', closeSocket);
  window.addEventListener('beforeunload', closeSocket);

  let reconnectTimer = 0;
  let reconnectTries = 0;

  // 重连后重新入座：主机重开一局，客人重新加入
  function resumeSession() {
    if (role === 'host') send({ t: 'start', g: gameKind });
    else send({ t: 'join' });
  }

  function scheduleReconnect() {
    if (!padOpen || leaving || reconnectTimer) return;
    const delay = Math.min(4000, 800 + reconnectTries * 600);
    reconnectTimer = setTimeout(() => {
      reconnectTimer = 0;
      reconnectTries++;
      if (!padOpen || leaving) return;
      connect(() => {
        reconnectTries = 0;
        resumeSession();
      });
    }, delay);
  }

  function connect(then) {
    if (ws && ws.readyState === 1) { then(); return; }
    if (ws && ws.readyState === 0) {
      ws.addEventListener('open', then, { once: true });
      return;
    }
    const sock = new WebSocket(socketUrl());
    ws = sock;
    sock.addEventListener('open', () => { if (ws === sock) then(); });
    sock.addEventListener('message', (event) => {
      let message = null;
      try { message = JSON.parse(event.data); } catch (e) { return; }
      handleMessage(message);
    });
    sock.addEventListener('close', (event) => {
      if (ws === sock) ws = null;
      if (padOpen && !leaving) {
        // 手机锁屏 / 切到后台时页面会被挂起、心跳停掉，设备按超时踢人属于正常现象。
        // 这里不再让用户看死页面，直接自动重连并重新入座。
        locked = false;
        document.body.classList.remove('locked');
        setPadMsg('连接中断（' + ((event && event.reason) || '网络') + '），正在重连…');
        scheduleReconnect();
      }
    });
    sock.addEventListener('error', () => {});
  }

  function enterPad() {
    padOpen = true;
    roundOver = false;
    document.body.classList.add('pad-open');
    document.body.classList.remove('round-over');
    document.body.classList.remove('cfg-open');
  }

  function showPick() {
    padOpen = false;
    locked = false;
    roundOver = false;
    document.body.classList.remove('pad-open');
    document.body.classList.remove('locked');
    document.body.classList.remove('round-over');
    document.body.classList.remove('cfg-open');
    setPadMsg('');
  }

  function setPadMsg(text) {
    $('padMsg').textContent = text || '';
  }

  function setHud() {
    const who = $('who');
    who.textContent = playerNo ? 'P' + playerNo : 'P1';
    who.classList.toggle('p2', playerNo === 2);
    $('players').textContent = '玩家 ' + players + '/2';
    $('score').textContent = String(myScore);
  }

  function buildBoard() {
    const board = $('board');
    board.innerHTML = '';
    for (let i = 0; i < BOARD_SIZE; i++) {
      const cell = document.createElement('div');
      cell.className = 'tile';
      cell.dataset.v = '0';
      board.appendChild(cell);
    }
  }

  function renderBoard() {
    const cells = $('board').children;
    for (let i = 0; i < BOARD_SIZE; i++) {
      const cell = cells[i];
      const exp = myBoard[i] || 0;
      const value = exp ? Math.pow(2, exp) : 0;
      const text = value === 0 ? '' : (value >= 1000 ? (value / 1000) + 'K' : String(value));
      const changed = cell.dataset.v !== String(value);
      cell.textContent = text;
      cell.dataset.v = String(value);
      cell.style.background = value ? (TILE_COLORS[value] || '#ffcd00') : 'rgba(255, 255, 255, .045)';
      cell.style.color = (value >= 64 && value < 256) ? '#1a1200' : '#f4f8ff';
      cell.classList.toggle('big', value >= 100);
      if (changed && value) {
        cell.classList.remove('pop');
        void cell.offsetWidth;
        cell.classList.add('pop');
      }
    }
  }

  function updateAction() {
    const label = $('actionBtn').querySelector('.a-label');
    const hint = $('actionBtn').querySelector('.a-hint');
    if (roundOver && gameKind !== '2048') {
      label.textContent = '再来';
      hint.textContent = '点按重开';
      return;
    }
    if (gameKind === 'tank') {
      label.textContent = '开炮';
      hint.textContent = '按住连发';
      return;
    }
    if (gameKind === 'pong') {
      label.textContent = '扣杀';
      hint.textContent = '按住击球加速';
      return;
    }
    label.textContent = '重开';
    hint.textContent = (myStatus === 2 && !locked) ? '点按' : '长按';
  }

  function applyGameMode() {
    const wasPong = document.body.classList.contains('mode-pong');
    document.body.classList.toggle('mode-tank', gameKind === 'tank');
    document.body.classList.toggle('mode-pong', gameKind === 'pong');
    document.body.classList.toggle('mode-2048', gameKind === '2048');
    if (playerNo) {
      $('pongRole').textContent = playerNo === 2 ? '你守右边' : '你守左边';
    }
    // 只在刚切进沙狐球时归位一次；对局中每 160ms 的状态包不能重置，
    // 否则手一松拖条就被拉回中间
    if (gameKind === 'pong' && !wasPong) {
      pongPos = 0.5;
      pongPaint();
    }
    updateAction();
  }

  function renderHp() {
    const self = $('hpSelf');
    const enemy = $('hpEnemy');
    self.innerHTML = '';
    enemy.innerHTML = '';
    const myHp = playerNo === 2 ? hpValues[1] : hpValues[0];
    const otherHp = playerNo === 2 ? hpValues[0] : hpValues[1];
    for (let i = 0; i < 3; i++) {
      const a = document.createElement('i');
      a.className = i < myHp ? 'on' : '';
      self.appendChild(a);
      const b = document.createElement('i');
      b.className = i < otherHp ? 'on' : '';
      enemy.appendChild(b);
    }
  }

  function updateBase() {
    const selfAlive = playerNo === 2 ? baseAlive[1] : baseAlive[0];
    const enemyAlive = playerNo === 2 ? baseAlive[0] : baseAlive[1];
    $('baseSelf').classList.toggle('dead', !selfAlive);
    $('baseEnemy').classList.toggle('dead', !enemyAlive);
  }

  function updateRadar(xs, ys) {
    if (!Array.isArray(xs) || !Array.isArray(ys)) return;
    const enemySlot = playerNo === 2 ? 0 : 1;
    const selfSlot = playerNo === 2 ? 1 : 0;
    $('dotSelf').style.left = (xs[selfSlot] / 128 * 100) + '%';
    $('dotSelf').style.top = (ys[selfSlot] / 64 * 100) + '%';
    $('dotEnemy').style.left = (xs[enemySlot] / 128 * 100) + '%';
    $('dotEnemy').style.top = (ys[enemySlot] / 64 * 100) + '%';
  }

  function lockPad(reason, winner) {
    locked = true;
    document.body.classList.add('locked');
    if (reason === 'host_exit') {
      setPadMsg('主机已结束游戏');
    } else if (reason === 'closed') {
      setPadMsg('对局已关闭');
    } else if (winner && winner === playerNo) {
      setPadMsg('你赢了！');
    } else if (winner) {
      setPadMsg('游戏结束 · 玩家 ' + winner + ' 获胜');
    } else {
      setPadMsg('游戏结束');
    }
    updateAction();
  }

  function clearRoundOver() {
    roundOver = false;
    document.body.classList.remove('round-over');
    updateAction();
  }

  // 一局结束不退出：右侧按钮变成「再来」，双方都留在手柄页
  function roundEnded(message) {
    if (roundOver) return;
    roundOver = true;
    document.body.classList.add('round-over');
    const winner = Number(message.winner) || 0;
    if (winner && winner === playerNo) {
      setPadMsg('你赢了 · 点「再来」继续');
    } else if (winner) {
      setPadMsg('玩家 ' + winner + ' 获胜 · 点「再来」继续');
    } else {
      setPadMsg('平局 · 点「再来」继续');
    }
    updateAction();
  }

  function applyState(message) {
    if (message.game) gameKind = message.game;
    playerNo = Number(message.p) || playerNo;
    players = Number(message.players) || 1;
    applyGameMode();

    if (gameKind === 'tank') {
      hpValues = Array.isArray(message.hp) ? message.hp : hpValues;
      if (Array.isArray(message.base) && message.base.length >= 2) {
        baseAlive = message.base;
      }
      setHud();
      renderHp();
      updateBase();
      updateRadar(message.x, message.y);
      if (message.phase === 'ended') {
        roundEnded(message);
        return;
      }
      if (roundOver) clearRoundOver();
      setPadMsg(message.waiting ? '等待玩家 2 加入' : '');
      return;
    }

    if (gameKind === 'pong') {
      const score = Array.isArray(message.score) ? message.score : [0, 0];
      $('pongA').textContent = String(score[0] || 0);
      $('pongB').textContent = String(score[1] || 0);
      if (message.phase === 'ended') {
        roundEnded(message);
        return;
      }
      if (roundOver) clearRoundOver();
      setPadMsg(message.waiting ? '等待玩家 2 加入' : '');
      return;
    }

    myBoard = Array.isArray(message.board) ? message.board : myBoard;
    myScore = Number(message.score) || 0;
    myStatus = Number(message.status) || 0;
    setHud();
    renderBoard();
    updateAction();

    if (message.phase === 'ended') {
      lockPad(message.reason, Number(message.winner) || 0);
      return;
    }
    if (myStatus === 2) {
      setPadMsg('你的棋盘卡住了 · 重开可以继续');
    } else if (role === 'host' && players < 2) {
      setPadMsg('等待玩家 2 加入');
    } else {
      setPadMsg('');
    }
  }

  function handleMessage(message) {
    if (message.t === 'ping') { send({ t: 'pong' }); return; }
    if (message.t === 'hello' || message.t === 'pong') return;

    if (message.t === 'joined') {
      role = message.role === 'guest' ? 'guest' : 'host';
      if (message.game) gameKind = message.game;
      playerNo = Number(message.p) || 1;
      enterPad();
      applyGameMode();
      setHud();
      renderBoard();
      renderHp();
      setPadMsg(role === 'host' ? '等待玩家 2 加入' : '已加入游戏');
      return;
    }

    if (message.t === 'state') {
      applyState(message);
      return;
    }

    if (message.t === 'ended') {
      const reason = message.reason;
      if (gameKind !== '2048' &&
          (reason === 'win' || reason === 'clear' || reason === 'dead')) {
        roundEnded(message);
        return;
      }
      lockPad(reason, Number(message.winner) || 0);
      return;
    }

    if (message.t === 'full') {
      const text = message.reason === 'full'
        ? '游戏已超过最大游玩人数'
        : message.reason === 'busy'
          ? '游戏已经开始，请稍后再试'
          : '游戏已经结束了';
      toast(text);
      locked = true;
      document.body.classList.add('locked');
      setTimeout(() => { location.href = '/'; }, 1400);
      return;
    }

    if (message.t === 'bye') {
      showPick();
    }
  }

  // ---- 操作布局（摇杆/按钮的大小与位置，存在本地） ----
  const PAD_KEY = 'roomled.pad.v1';
  const PAD_DEFAULTS = {
    size: 115, x: 20, y: 30,
    stickSize: 100, stickX: 0, stickY: 0
  };
  let padCfg = {
    size: PAD_DEFAULTS.size, x: PAD_DEFAULTS.x, y: PAD_DEFAULTS.y,
    stickSize: PAD_DEFAULTS.stickSize, stickX: PAD_DEFAULTS.stickX,
    stickY: PAD_DEFAULTS.stickY
  };

  function padNum(value, fallback, min, max) {
    const n = Number(value);
    if (!isFinite(n)) return fallback;
    return Math.max(min, Math.min(max, Math.round(n)));
  }

  function bindRange(id, key, fallback, min, max) {
    $(id).addEventListener('input', (event) => {
      padCfg[key] = padNum(event.target.value, fallback, min, max);
      applyPadCfg();
      savePadCfg();
    });
  }

  function applyPadCfg() {
    const style = document.documentElement.style;
    style.setProperty('--pad-btn-scale', String(padCfg.size / 100));
    style.setProperty('--pad-btn-x', padCfg.x + 'px');
    style.setProperty('--pad-btn-y', padCfg.y + 'px');
    style.setProperty('--pad-stick-scale', String(padCfg.stickSize / 100));
    style.setProperty('--pad-stick-x', padCfg.stickX + 'px');
    style.setProperty('--pad-stick-y', padCfg.stickY + 'px');
    $('cfgSize').value = String(padCfg.size);
    $('cfgX').value = String(padCfg.x);
    $('cfgY').value = String(padCfg.y);
    $('cfgStickSize').value = String(padCfg.stickSize);
    $('cfgStickX').value = String(padCfg.stickX);
    $('cfgStickY').value = String(padCfg.stickY);
    $('cfgSizeVal').textContent = padCfg.size + '%';
    $('cfgXVal').textContent = padCfg.x + 'px';
    $('cfgYVal').textContent = padCfg.y + 'px';
    $('cfgStickSizeVal').textContent = padCfg.stickSize + '%';
    $('cfgStickXVal').textContent = padCfg.stickX + 'px';
    $('cfgStickYVal').textContent = padCfg.stickY + 'px';
  }

  function savePadCfg() {
    try {
      localStorage.setItem(PAD_KEY, JSON.stringify(padCfg));
    } catch (e) {}
  }

  function loadPadCfg() {
    try {
      const raw = localStorage.getItem(PAD_KEY);
      if (raw) {
        const saved = JSON.parse(raw) || {};
        padCfg = {
          size: padNum(saved.size, PAD_DEFAULTS.size, 80, 170),
          x: padNum(saved.x, PAD_DEFAULTS.x, 0, 110),
          y: padNum(saved.y, PAD_DEFAULTS.y, 0, 140),
          stickSize: padNum(saved.stickSize, PAD_DEFAULTS.stickSize, 70, 150),
          stickX: padNum(saved.stickX, PAD_DEFAULTS.stickX, 0, 110),
          stickY: padNum(saved.stickY, PAD_DEFAULTS.stickY, 0, 140)
        };
      }
    } catch (e) {}
    applyPadCfg();
  }

  function bindPadCfg() {
    $('padCfgBtn').addEventListener('click', () => {
      applyPadCfg();
      document.body.classList.add('cfg-open');
    });
    $('cfgDone').addEventListener('click', () => {
      document.body.classList.remove('cfg-open');
    });
    $('padCfg').addEventListener('click', (event) => {
      if (event.target === $('padCfg')) {
        document.body.classList.remove('cfg-open');
      }
    });
    $('cfgReset').addEventListener('click', () => {
      padCfg = {
        size: PAD_DEFAULTS.size, x: PAD_DEFAULTS.x, y: PAD_DEFAULTS.y,
        stickSize: PAD_DEFAULTS.stickSize, stickX: PAD_DEFAULTS.stickX,
        stickY: PAD_DEFAULTS.stickY
      };
      applyPadCfg();
      savePadCfg();
      vibrate(12);
    });
    bindRange('cfgSize', 'size', PAD_DEFAULTS.size, 80, 170);
    bindRange('cfgX', 'x', PAD_DEFAULTS.x, 0, 110);
    bindRange('cfgY', 'y', PAD_DEFAULTS.y, 0, 140);
    bindRange('cfgStickSize', 'stickSize', PAD_DEFAULTS.stickSize, 70, 150);
    bindRange('cfgStickX', 'stickX', PAD_DEFAULTS.stickX, 0, 110);
    bindRange('cfgStickY', 'stickY', PAD_DEFAULTS.stickY, 0, 140);
  }

  // ---- 开始 / 加入 ----
  function beginGame(kind) {
    gameKind = kind;
    applyGameMode();
    enterPad();
    setPadMsg('正在进入' + (GAME_NAMES[kind] || '游戏') + '...');
    connect(() => send({ t: 'start', g: kind }));
  }

  $('game2048').addEventListener('click', () => beginGame('2048'));
  $('gameTank').addEventListener('click', () => beginGame('tank'));
  $('gamePong').addEventListener('click', () => beginGame('pong'));

  if (autoJoin) {
    enterPad();
    setPadMsg('正在加入游戏...');
    connect(() => send({ t: 'join' }));
  }

  // ---- 摇杆 ----
  const stick = $('stick');
  const knob = $('knob');
  let stickPointer = null;
  let sentDir = -1;
  let axisX = 0;
  let axisY = 0;
  let axisTimer = 0;
  let lastAxisAt = 0;

  function stickVector(event) {
    const rect = stick.getBoundingClientRect();
    const cx = rect.left + rect.width / 2;
    const cy = rect.top + rect.height / 2;
    // 手柄整块被 rotate(90deg) 转过，屏幕坐标 (sx, sy) 对应控件本地 (sy, -sx)。
    // 不做这步换算，摇杆推的方向和屏幕上看到的方向差 90°，坦克就会乱走。
    const sx = event.clientX - cx;
    const sy = event.clientY - cy;
    return { dx: sy, dy: -sx, r: rect.width / 2 };
  }

  // 坦克是持续移动，轴状态限流到 25Hz，避免刷爆 WebSocket
  function flushAxis() {
    if (axisTimer) {
      clearTimeout(axisTimer);
      axisTimer = 0;
    }
    lastAxisAt = Date.now();
    send({ t: 'axis', x: axisX, y: axisY });
  }

  function sendAxis(x, y) {
    if (x === axisX && y === axisY) return;
    axisX = x;
    axisY = y;
    const wait = 40 - (Date.now() - lastAxisAt);
    if (wait <= 0) {
      flushAxis();
    } else if (!axisTimer) {
      axisTimer = setTimeout(flushAxis, wait);
    }
  }

  function stickMove(event) {
    if (event.pointerId !== stickPointer || locked) return;
    const v = stickVector(event);
    const len = Math.hypot(v.dx, v.dy) || 1;
    const max = v.r * 0.62;
    const k = Math.min(1, max / len);
    knob.style.transform = 'translate(' + (v.dx * k) + 'px,' + (v.dy * k) + 'px)';

    if (len < v.r * 0.3) {
      if (isAxisGame()) sendAxis(0, 0);
      else sentDir = -1;
      return;
    }

    if (isAxisGame()) {
      const nx = v.dx / (v.r * 0.62);
      const ny = v.dy / (v.r * 0.62);
      sendAxis(Math.abs(nx) > 0.36 ? Math.sign(nx) : 0,
               Math.abs(ny) > 0.36 ? Math.sign(ny) : 0);
      return;
    }

    const dir = Math.abs(v.dx) > Math.abs(v.dy)
      ? (v.dx > 0 ? 1 : 3)
      : (v.dy > 0 ? 2 : 0);
    if (dir !== sentDir) {
      sentDir = dir;
      send({ t: 'move', d: dir });
      vibrate(8);
    }
  }

  function stickEnd(event) {
    if (event.pointerId !== stickPointer) return;
    stickPointer = null;
    sentDir = -1;
    knob.style.transform = 'translate(0, 0)';
    if (isAxisGame()) sendAxis(0, 0);
  }

  stick.addEventListener('pointerdown', (event) => {
    if (locked) return;
    stickPointer = event.pointerId;
    try { stick.setPointerCapture(event.pointerId); } catch (e) {}
    stickMove(event);
  });
  stick.addEventListener('pointermove', stickMove);
  stick.addEventListener('pointerup', stickEnd);
  stick.addEventListener('pointercancel', stickEnd);
  stick.addEventListener('contextmenu', (event) => event.preventDefault());

  // 2048 方向键：按下即走一步，和键盘方向键用同一条消息
  document.querySelectorAll('#dpad .dpad-key').forEach((key) => {
    key.addEventListener('pointerdown', (event) => {
      if (locked) return;
      event.preventDefault();
      key.classList.add('pressed');
      vibrate(10);
      send({ t: 'move', d: Number(key.dataset.dir) });
    });
    const release = () => key.classList.remove('pressed');
    key.addEventListener('pointerup', release);
    key.addEventListener('pointercancel', release);
    key.addEventListener('pointerleave', release);
    key.addEventListener('contextmenu', (event) => event.preventDefault());
  });

  // ---- 沙狐球手柄：左拖条 = 挡板位置（绝对），右半屏 = 出手打 ----
  const pongY = $('pongY');
  const pongYThumb = $('pongYThumb');
  const pongHit = $('pongHit');
  let pongPos = 0.5;
  let pongYPointer = null;
  let pongTimer = 0;
  let pongLastAt = 0;

  // 手柄整块旋转了 90°：拖条的「上下」在屏幕上变成了「左右」，
  // 所以本地 y=0（顶端）对应旋转后包围盒的最右边，不能用 clientY。
  function railFraction(rail, event) {
    const rect = rail.getBoundingClientRect();
    if (!rect.width) return 0.5;
    const f = (rect.right - event.clientX) / rect.width;
    return Math.max(0, Math.min(1, f));
  }

  function pongPaint() {
    // 拇指整块留在轨道内：位置 = (轨道长 - 拇指厚) × 比例
    pongYThumb.style.top = 'calc((100% - 22px) * ' + pongPos.toFixed(4) + ')';
  }

  // 位置要跟手，限流到 25Hz 就够了
  function flushPong() {
    if (pongTimer) {
      clearTimeout(pongTimer);
      pongTimer = 0;
    }
    pongLastAt = Date.now();
    send({ t: 'pong', y: Math.round(pongPos * 100) / 100 });
  }

  function queuePong() {
    const wait = 40 - (Date.now() - pongLastAt);
    if (wait <= 0) flushPong();
    else if (!pongTimer) pongTimer = setTimeout(flushPong, wait);
  }

  pongY.addEventListener('pointerdown', (event) => {
    if (locked) return;
    pongYPointer = event.pointerId;
    try { pongY.setPointerCapture(event.pointerId); } catch (e) {}
    pongPos = railFraction(pongY, event);
    pongPaint();
    flushPong();
  });
  pongY.addEventListener('pointermove', (event) => {
    if (event.pointerId !== pongYPointer || locked) return;
    pongPos = railFraction(pongY, event);
    pongPaint();
    queuePong();
  });
  const pongYEnd = (event) => {
    if (event.pointerId !== pongYPointer) return;
    pongYPointer = null;
    flushPong();
  };
  pongY.addEventListener('pointerup', pongYEnd);
  pongY.addEventListener('pointercancel', pongYEnd);
  pongY.addEventListener('contextmenu', (event) => event.preventDefault());

  // 出手打：看着是个圆按钮，实际整块右半屏都能触发
  const pongHitDown = (event) => {
    if (locked) return;
    event.preventDefault();
    pongHit.classList.add('pressing');
    vibrate(12);
    if (pongTimer) {
      clearTimeout(pongTimer);
      pongTimer = 0;
    }
    send({ t: 'pong', y: Math.round(pongPos * 100) / 100, hit: 1 });
  };
  const pongHitUp = () => pongHit.classList.remove('pressing');
  pongHit.addEventListener('pointerdown', pongHitDown);
  pongHit.addEventListener('pointerup', pongHitUp);
  pongHit.addEventListener('pointercancel', pongHitUp);
  pongHit.addEventListener('pointerleave', pongHitUp);
  pongHit.addEventListener('contextmenu', (event) => event.preventDefault());

  // ---- 右按钮：长按重开；卡住时点按直接重开 ----
  const actionBtn = $('actionBtn');
  const ring = actionBtn.querySelector('.ring');
  let actionDownAt = 0;
  let actionHoldTimer = 0;
  let actionFired = false;

  function resetAction() {
    if (actionHoldTimer) cancelAnimationFrame(actionHoldTimer);
    actionHoldTimer = 0;
    actionBtn.classList.remove('holding');
    ring.style.setProperty('--p', '0%');
  }

  function fireRestart() {
    if (locked || actionFired) return;
    actionFired = true;
    send({ t: 'btn', down: 1 });
    vibrate(24);
    toast('已重开你的棋盘');
  }

  actionBtn.addEventListener('pointerdown', (event) => {
    if (locked) return;
    event.preventDefault();
    resetAction();
    actionDownAt = Date.now();
    actionFired = false;

    if (gameKind === 'pong') {
      // 沙狐球：对局中右半屏是「出手打」（另有监听），这里只管一局结束后的「再来」
      if (roundOver) {
        send({ t: 'again' });
        vibrate(18);
      }
      return;
    }

    if (isAxisGame()) {
      if (roundOver) {
        send({ t: 'again' });
        vibrate(18);
        return;
      }
      actionBtn.classList.add('holding');
      send({ t: 'btn', down: 1 });
      vibrate(12);
      return;
    }

    if (myStatus === 2) {
      fireRestart();
      return;
    }
    actionBtn.classList.add('holding');
    const start = Date.now();
    const tick = () => {
      const percent = Math.min(100, (Date.now() - start) / 650 * 100);
      ring.style.setProperty('--p', percent + '%');
      if (percent >= 100) {
        fireRestart();
        resetAction();
        return;
      }
      actionHoldTimer = requestAnimationFrame(tick);
    };
    actionHoldTimer = requestAnimationFrame(tick);
  });

  function actionRelease() {
    if (gameKind === 'pong') {
      resetAction();
      return;
    }
    if (isAxisGame()) {
      if (!roundOver) send({ t: 'btn', down: 0 });
      resetAction();
      return;
    }
    const elapsed = Date.now() - actionDownAt;
    if (!actionFired && elapsed < 650 && myStatus !== 2) {
      toast('长按 0.65 秒重开棋盘');
    }
    resetAction();
  }

  function actionCancel() {
    if (gameKind === 'pong') {
      resetAction();
      return;
    }
    if (isAxisGame() && !roundOver) send({ t: 'btn', down: 0 });
    resetAction();
  }

  actionBtn.addEventListener('pointerup', actionRelease);
  actionBtn.addEventListener('pointercancel', actionCancel);
  actionBtn.addEventListener('contextmenu', (event) => event.preventDefault());

  // ---- 退出 ----
  $('exitBtn').addEventListener('click', () => {
    if (role === 'guest') {
      leaving = true;
      send({ t: 'exit' });
      closeSocket();
      location.href = '/';
      return;
    }
    send({ t: 'exit' });
    closeSocket();
    role = null;
    playerNo = 0;
    myStatus = 0;
    myBoard = new Array(BOARD_SIZE).fill(0);
    myScore = 0;
    hpValues = [0, 0];
    setHud();
    renderBoard();
    renderHp();
    showPick();
    toast('已退出游戏');
  });

  // ---- 键盘（电脑上也能试玩） ----
  // 键盘只用方向键：↑↓←→（2048 走方向，坦克按住方向移动）
  const keyDirs = { ArrowUp: 0, ArrowRight: 1, ArrowDown: 2, ArrowLeft: 3 };
  const heldKeys = new Set();
  let keyAxisX = 0;
  let keyAxisY = 0;
  let lastKeyAt = 0;

  function updateKeyAxis() {
    let x = 0;
    let y = 0;
    if (heldKeys.has('ArrowLeft')) x -= 1;
    if (heldKeys.has('ArrowRight')) x += 1;
    if (heldKeys.has('ArrowUp')) y -= 1;
    if (heldKeys.has('ArrowDown')) y += 1;
    if (x === keyAxisX && y === keyAxisY) return;
    keyAxisX = x;
    keyAxisY = y;
    send({ t: 'axis', x: x, y: y });
  }

  window.addEventListener('keydown', (event) => {
    if (!padOpen || locked || roundOver) return;

    if (isAxisGame()) {
      if (event.key === ' ') {
        event.preventDefault();
        send({ t: 'btn', down: 1 });
        return;
      }
      if (keyDirs[event.key] !== undefined) {
        event.preventDefault();
        heldKeys.add(event.key);
        updateKeyAxis();
      }
      return;
    }

    const dir = keyDirs[event.key];
    if (dir === undefined) return;
    event.preventDefault();
    if (Date.now() - lastKeyAt < 90) return;
    lastKeyAt = Date.now();
    send({ t: 'move', d: dir });
  });

  window.addEventListener('keyup', (event) => {
    if (!isAxisGame()) return;
    if (event.key === ' ') {
      send({ t: 'btn', down: 0 });
      return;
    }
    if (keyDirs[event.key] !== undefined) {
      heldKeys.delete(event.key);
      updateKeyAxis();
    }
  });

  window.addEventListener('gamepadconnected', () => toast('已连接外接手柄'));

  bindPadCfg();
  loadPadCfg();
  buildBoard();
  setHud();
  renderBoard();
  renderHp();
  applyGameMode();
</script>
</body>
</html>
)GAMEPAGE";
