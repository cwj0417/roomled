#pragma once

#include <Arduino.h>

// 设置页：单文件、无外部依赖，离线局域网也能正常显示
const char WEB_PAGE[] PROGMEM = R"ROOMLED(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
<title>RoomLED 控制台</title>
<style>
  :root {
    --bg: #080c11;
    --panel: #0f151d;
    --panel2: #131b25;
    --line: #1e2836;
    --text: #e6ebf2;
    --muted: #8b9bb0;
    --accent: #22d3ee;
    --accent2: #34d399;
    --danger: #f87171;
  }
  * { box-sizing: border-box; }
  html {
    -webkit-text-size-adjust: 100%;
    text-size-adjust: 100%;
  }
  body {
    margin: 0;
    min-height: 100vh;
    color: var(--text);
    -webkit-user-select: none;
    user-select: none;
    -webkit-touch-callout: none;
    -webkit-tap-highlight-color: transparent;
    touch-action: manipulation;
    background:
      radial-gradient(1100px 520px at 85% -10%, #0e2a33 0%, transparent 60%),
      radial-gradient(800px 420px at -10% 10%, #10202b 0%, transparent 55%),
      var(--bg);
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", "PingFang SC", "Microsoft YaHei", sans-serif;
    -webkit-font-smoothing: antialiased;
  }
  input, select, textarea {
    -webkit-user-select: text;
    user-select: text;
  }
  header {
    max-width: 1080px;
    margin: 0 auto;
    padding: 30px 22px 8px;
    display: flex;
    align-items: center;
    justify-content: space-between;
    gap: 12px;
  }
  .brand { font-size: 22px; font-weight: 700; letter-spacing: .3px; }
  .brand span { color: var(--muted); font-size: 13px; font-weight: 400; margin-left: 8px; }
  .pill {
    font-size: 12px;
    padding: 7px 13px;
    border-radius: 999px;
    border: 1px solid var(--line);
    background: #0d131b;
    color: var(--muted);
    white-space: nowrap;
  }
  .pill.on { color: #052e24; background: linear-gradient(135deg, #22d3ee, #34d399); border-color: transparent; font-weight: 700; }
  .pill.ap { color: #3b2406; background: #fbbf24; border-color: transparent; font-weight: 700; }
  main {
    max-width: 1080px;
    margin: 0 auto;
    padding: 16px 22px 64px;
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 18px;
  }
  .card {
    background: linear-gradient(180deg, var(--panel2), var(--panel));
    border: 1px solid var(--line);
    border-radius: 18px;
    padding: 22px;
    box-shadow: 0 18px 40px -30px rgba(0, 0, 0, .9);
  }
  .wide { grid-column: 1 / -1; }
  .card-h { display: flex; align-items: center; gap: 10px; margin-bottom: 8px; }
  .dot { width: 8px; height: 8px; border-radius: 50%; background: linear-gradient(135deg, var(--accent), var(--accent2)); flex: none; }
  h2 { margin: 0; font-size: 15px; letter-spacing: .3px; color: #d3dce8; }
  .hint { margin: 0 0 18px; font-size: 12px; color: var(--muted); line-height: 1.7; }
  .clock {
    font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace;
    font-size: clamp(30px, 6vw, 44px);
    font-variant-numeric: tabular-nums;
    letter-spacing: 1px;
  }
  .meta { margin-top: 10px; font-size: 13px; color: var(--muted); display: flex; flex-wrap: wrap; gap: 8px 18px; }
  .status-grid { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 12px; margin-top: 18px; }
  .metric { background: #0b1118; border: 1px solid var(--line); border-radius: 14px; padding: 14px 16px; }
  .metric .k { font-size: 12px; color: var(--muted); letter-spacing: .2px; }
  .metric .v { margin-top: 6px; font-size: 24px; font-weight: 700; font-variant-numeric: tabular-nums; }
  .metric .v small { font-size: 12px; font-weight: 500; color: var(--muted); margin-left: 4px; }
  .metric .s { margin-top: 4px; font-size: 11px; color: var(--muted); min-height: 15px; }
  .metric.bad .v { color: var(--danger); }
  .warn {
    display: none;
    margin: 0 0 14px;
    padding: 10px 14px;
    border-radius: 11px;
    border: 1px solid #7f1d1d;
    background: #2a1215;
    color: #fca5a5;
    font-size: 13px;
    line-height: 1.6;
  }
  .warn.show { display: block; }
  .grid2 { display: grid; grid-template-columns: 1fr 1fr; gap: 14px; margin-top: 18px; }
  .field { display: block; font-size: 12px; color: var(--muted); margin: 16px 0 7px; letter-spacing: .2px; }
  .field:first-child { margin-top: 0; }
  input, select, textarea { min-width: 0; max-width: 100%; font-family: inherit; }
  input[type=text], input[type=password], input[type=number], input[type=time], select {
    width: 100%;
    max-width: 100%;
    min-width: 0;
    font-family: inherit;
    background: #0b1118;
    border: 1px solid var(--line);
    color: var(--text);
    border-radius: 11px;
    padding: 11px 12px;
    font-size: 14px;
    outline: none;
    touch-action: manipulation;
    transition: border-color .15s, box-shadow .15s;
  }
  input:focus, select:focus { border-color: var(--accent); box-shadow: 0 0 0 3px rgba(34, 211, 238, .12); }
  /*
   * iOS Safari 专属修复：time/date 控件被 WebKit 当作 MenulistButton 处理，
   * 会强制 content-box 并叠加 padding，导致 width:100% 仍比卡片宽出一截。
   * appearance:none 可跳过该处理，点按仍会正常弹出系统时间选择器。
   */
  @supports (-webkit-touch-callout: none) {
    input[type=time], input[type=date], input[type=datetime-local], input[type=month], input[type=week] {
      -webkit-appearance: none;
      appearance: none;
      display: block;
      box-sizing: border-box;
      width: 100%;
      max-width: 100%;
      min-width: 0;
      text-align: left;
    }
    input[type=time]::-webkit-date-and-time-value,
    input[type=date]::-webkit-date-and-time-value {
      margin: 0;
      text-align: left;
      min-height: 1.2em;
      min-height: 1lh;
    }
    input::-webkit-datetime-edit { padding: 0; }
    input::-webkit-datetime-edit-fields-wrapper { padding: 0; }
    input[type=time]::-webkit-calendar-picker-indicator { padding: 0; margin: 0; }
  }
  input[type=range] {
    width: 100%;
    accent-color: var(--accent);
    margin: 6px 0 0;
  }
  .bright-head { display: flex; align-items: center; justify-content: space-between; gap: 12px; }
  .bright-head .label { font-size: 12px; color: var(--muted); }
  .brightctl { display: flex; align-items: center; gap: 8px; }
  .brightctl output {
    font-family: ui-monospace, Menlo, monospace;
    color: var(--accent);
    min-width: 42px;
    text-align: center;
    font-size: 15px;
  }
  button.step {
    width: 34px;
    height: 34px;
    padding: 0;
    font-size: 17px;
    line-height: 1;
    border-radius: 10px;
    background: #16202c;
  }
  .scale { display: flex; justify-content: space-between; font-size: 11px; color: var(--muted); margin-top: 2px; }
  .toggles { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; margin-top: 16px; }
  .check {
    display: flex;
    align-items: center;
    gap: 10px;
    font-size: 13px;
    color: #cbd5e1;
    padding: 10px 12px;
    border: 1px solid var(--line);
    border-radius: 11px;
    background: #0b1118;
    cursor: pointer;
  }
  .check input { width: 16px; height: 16px; accent-color: var(--accent); flex: none; }
  .slot { display: grid; grid-template-columns: 1fr auto 1fr auto; align-items: center; gap: 10px; margin: 10px 0; }
  .slot .arrow { color: var(--muted); font-size: 14px; }
  .slot-cell { min-width: 0; }
  .slot-label { display: none; }
  .slot button.del { padding: 10px 14px; }
  .actions { display: flex; flex-wrap: wrap; gap: 10px; margin-top: 20px; }
  /* 指标卡内的迷你控制条：雷达开关 / 开关屏 */
  .metric .ctl { display: flex; flex-direction: column; gap: 6px; margin-top: 10px; }
  .metric .ctl button {
    width: 100%;
    padding: 8px 6px;
    font-size: 11.5px;
    line-height: 1.25;
    border-radius: 9px;
    white-space: nowrap;
    font-variant-numeric: tabular-nums;
  }
  .metric .ctl button.main { padding: 10px 6px; font-size: 13px; }
  .screen-off { display: none; }
  .screen-off.show { display: block; }
  button {
    border: 0;
    border-radius: 11px;
    padding: 11px 16px;
    font-family: inherit;
    font-size: 14px;
    font-weight: 600;
    cursor: pointer;
    background: #1b2635;
    color: var(--text);
    transition: background .15s, transform .08s;
    touch-action: manipulation;
  }
  button:hover { background: #243347; }
  button:active { transform: scale(.98); }
  button:disabled { opacity: .5; cursor: not-allowed; }
  button.primary { background: linear-gradient(135deg, #22d3ee, #34d399); color: #06202a; }
  button.primary:hover { filter: brightness(1.06); }
  .game-entry {
    width: 100%;
    padding: 16px;
    font-size: 16px;
    letter-spacing: 2px;
    background-image:
      linear-gradient(135deg, #22d3ee, #34d399),
      repeating-linear-gradient(45deg, rgba(255,255,255,.14) 0 6px, transparent 6px 12px);
    background-blend-mode: overlay;
  }
  .game-entry:disabled { background: #1b2635; color: var(--muted); letter-spacing: 1px; }
  button.danger { background: #3b1d22; color: #fca5a5; }
  button.danger:hover { background: #4a2229; }
  details { margin-top: 18px; padding-top: 14px; border-top: 1px dashed var(--line); }
  summary { cursor: pointer; color: var(--muted); font-size: 13px; padding: 6px 0; }
  .toast {
    position: fixed;
    left: 50%;
    bottom: 26px;
    transform: translate(-50%, 20px);
    background: #0f1720;
    border: 1px solid var(--line);
    color: var(--text);
    padding: 11px 18px;
    border-radius: 999px;
    font-size: 13px;
    opacity: 0;
    pointer-events: none;
    transition: opacity .2s, transform .2s;
    max-width: 86vw;
  }
  .toast.show { opacity: 1; transform: translate(-50%, 0); }
  .toast.err { border-color: #7f1d1d; color: #fca5a5; }
  .card, .grid2 > *, .slot > *, main > * { min-width: 0; }
  .swatch {
    width: 14px;
    height: 14px;
    border-radius: 4px;
    border: 1px solid var(--line);
    background: transparent;
    display: inline-block;
    vertical-align: -2px;
    margin-right: 8px;
  }
  body { overflow-x: hidden; }
  @media (max-width: 900px) {
    main { grid-template-columns: 1fr; padding: 12px 14px 56px; gap: 14px; }
    header { padding: 18px 14px 4px; }
    .wide { grid-column: auto; }
    .status-grid { grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 10px; }
    .grid2 { grid-template-columns: 1fr; }
    .toggles { grid-template-columns: 1fr 1fr; }
    .card { padding: 18px; border-radius: 16px; }
    input[type=text], input[type=password], input[type=number], input[type=time], select {
      font-size: 16px; /* 避免 iOS 聚焦输入框时自动放大页面 */
      padding: 12px 14px;
    }
    .actions button { flex: 1 1 auto; }
  }
  @media (max-width: 520px) {
    .brand { font-size: 19px; }
    .brand span { display: none; }
    .clock { font-size: 34px; }
    .metric { padding: 12px; }
    .metric .v { font-size: 20px; }
    .toggles { grid-template-columns: 1fr; }
    .slot {
      grid-template-columns: 1fr 1fr;
      gap: 10px;
      padding: 12px;
      border: 1px solid var(--line);
      border-radius: 13px;
      background: #0b1118;
    }
    .slot .arrow { display: none; }
    .slot-label { display: block; font-size: 11px; color: var(--muted); margin-bottom: 6px; letter-spacing: .2px; }
    .slot input[type=time], .slot select { padding: 10px 10px; }
    .slot button.del { grid-column: 1 / -1; width: 100%; }
    .actions button { flex: 1 1 100%; }
    .hint { font-size: 11.5px; }
    button.step { width: 40px; height: 40px; font-size: 19px; }
    .check { padding: 12px 14px; }
    .check input { width: 18px; height: 18px; }
  }
</style>
</head>
<body>
<header>
  <div class="brand">RoomLED<span>控制台</span></div>
  <div id="netPill" class="pill">连接中</div>
</header>

<main>
  <section class="card wide">
    <div class="card-h"><span class="dot"></span><h2>设备状态</h2></div>
    <div id="sensorWarn" class="warn"></div>
    <p class="hint">时间来自 NTP；也可以用手机/电脑时间手动校准。</p>
    <div id="clock" class="clock">--:--:--</div>
    <div class="meta">
      <span id="netMeta">网络信息加载中</span>
      <span id="syncMeta">时间未同步</span>
    </div>
    <div class="status-grid">
      <div class="metric" id="mTemp">
        <div class="k">温度</div>
        <div class="v">--<small>°C</small></div>
        <div class="s">AHT20</div>
      </div>
      <div class="metric" id="mHum">
        <div class="k">湿度</div>
        <div class="v">--<small>%</small></div>
        <div class="s">AHT20</div>
      </div>
      <div class="metric" id="mPress">
        <div class="k">气压</div>
        <div class="v">--<small>hPa</small></div>
        <div class="s">BMP280</div>
      </div>
      <div class="metric" id="mPresence">
        <div class="k">人体检测</div>
        <div class="v">--</div>
        <div class="s">LD2410</div>
        <div class="ctl">
          <button class="main" id="radarToggle" type="button">关闭雷达</button>
        </div>
      </div>
      <div class="metric" id="mScreen">
        <div class="k">屏幕状态</div>
        <div class="v">--</div>
        <div class="s">HUB75</div>
        <div class="ctl">
          <button class="main" id="screenToggle" type="button" data-off="0">关屏</button>
          <div class="screen-off" id="screenOffBox">
            <button class="danger" id="screenPowerOff" type="button">直接关屏</button>
          </div>
        </div>
      </div>
    </div>

    <p class="hint" style="margin:14px 0 0">关掉雷达后屏幕不再按人体检测亮灭。关屏后熄灭满 30 秒面板自动断电，倒数期间可「直接关屏」立刻断电。</p>
  </section>

  <section class="card wide">
    <div class="card-h"><span class="dot"></span><h2>游戏</h2></div>
    <p class="hint">进入游戏后 LED 点阵屏切换为游戏画面。别人正在玩时，这里会变成「加入游戏」，直接拿起手机当手柄。</p>
    <button class="primary game-entry" id="gameBtn" type="button">游戏</button>
  </section>

  <section class="card wide">
    <div class="card-h"><span class="dot"></span><h2>倒计时</h2></div>
    <p class="hint">设定分钟数后手动开始倒计时；运行期间屏幕显示专属倒计时页面，时间到时屏幕播放「时间到」动画，同时板载 RGB 灯爆闪 30 秒并自动停止。倒计时只存在内存里，设备重启即取消。</p>
    <div class="grid2">
      <div>
        <label class="field" for="countdownMinutes" style="margin-top:0">倒计时时长（分钟）</label>
        <input id="countdownMinutes" type="number" min="1" max="1440" step="1" value="30">
      </div>
      <div>
        <span class="field" style="margin-top:0">剩余时间</span>
        <div id="countdownLeft" class="clock" style="font-size:32px">--:--:--</div>
        <div id="countdownState" class="meta" style="margin-top:4px">未开始</div>
      </div>
    </div>
    <div class="actions">
      <button class="primary" id="startCountdown" type="button">开始倒计时</button>
      <button class="danger" id="stopCountdown" type="button" style="display:none">取消倒计时</button>
    </div>
  </section>

  <section class="card">
    <div class="card-h"><span class="dot"></span><h2>显示</h2></div>
    <p class="hint">主题与亮度即时生效。驱动、时钟频率和 E 线修改后需要重启。</p>

    <label class="field" for="theme">主题</label>
    <select id="theme">
      <option value="0">蓝天白云</option>
      <option value="1">Minecraft</option>
      <option value="2">大耳狗</option>
      <option value="3">汪汪队</option>
      <option value="4">空屁</option>
    </select>

    <label class="check" style="margin-top:14px"><input id="randomTheme" type="checkbox" checked> 每小时随机切换主题</label>

    <div class="bright-head" style="margin-top:18px">
      <span class="label">亮度</span>
      <span class="brightctl">
        <button class="step" id="brightMinus" type="button">−</button>
        <output id="brightVal">6</output>
        <button class="step" id="brightPlus" type="button">+</button>
      </span>
    </div>
    <input id="brightness" type="range" min="0" max="16" step="1" value="0">
    <div class="scale"><span>关屏</span><span>上限 120（约 5W）</span></div>

    <details>
      <summary>高级设置（方向 / 颜色 / 驱动，部分需重启）</summary>

      <div class="grid2" style="margin-top:14px">
        <div>
          <label class="field" for="rotation" style="margin-top:0">屏幕方向</label>
          <select id="rotation">
            <option value="0">0°</option>
            <option value="90">90°</option>
            <option value="180">180°</option>
            <option value="270">270°</option>
          </select>
        </div>
        <div>
          <span class="field" style="margin-top:0">颜色通道交换</span>
          <div class="toggles" style="margin-top:0">
            <label class="check"><input id="swapBG" type="checkbox"> 蓝 / 绿</label>
            <label class="check"><input id="swapBR" type="checkbox"> 蓝 / 红</label>
          </div>
        </div>
      </div>

      <label class="field" for="driver">面板驱动芯片</label>
      <select id="driver">
        <option value="0">0 · SHIFTREG</option>
        <option value="1">1 · FM6124</option>
        <option value="2">2 · FM6126A</option>
        <option value="3">3 · ICN2038S</option>
        <option value="4">4 · MBI5124</option>
        <option value="5">5 · SM5266P</option>
        <option value="6">6 · DP3246 / SM5368</option>
      </select>
      <label class="field" for="i2s">I2S 时钟</label>
      <select id="i2s">
        <option value="8000000">8 MHz</option>
        <option value="16000000">16 MHz</option>
        <option value="20000000">20 MHz</option>
      </select>
      <label class="field" for="minref">刷新率下限（调高自动降色深换刷新）</label>
      <select id="minref">
        <option value="60">60 Hz · 最高色深</option>
        <option value="120">120 Hz · 均衡</option>
        <option value="180">180 Hz · 偏刷新</option>
        <option value="240">240 Hz · 最高刷新</option>
      </select>
      <label class="field" for="epin">E 线 GPIO（HUB75E，ESP32-S3 默认 21）</label>
      <input id="epin" type="number" min="0" max="255" value="21">
    </details>

    <div class="actions">
      <button class="primary" id="saveDisplay">保存显示设置</button>
    </div>
  </section>

  <section class="card">
    <div class="card-h"><span class="dot"></span><h2>屏幕测试</h2></div>
    <p class="hint">用来检查点阵屏的死灯 / 坏点：点一下换一种纯色，不会自动轮播。测试期间亮度固定为上限 120，点「退出测试」或 10 分钟不操作后自动恢复原来的画面。</p>
    <div class="meta" style="margin-top:0; align-items:center">
      <span><span id="panelTestDot" class="swatch"></span><span id="panelTestText">未开始测试</span></span>
    </div>
    <div class="actions">
      <button class="primary" id="panelTestNext" type="button">开始测试</button>
      <button class="danger" id="panelTestStop" type="button" style="display:none">退出测试</button>
    </div>
  </section>

  <section class="card">
    <div class="card-h"><span class="dot"></span><h2>睡觉提醒</h2></div>
    <p class="hint">睡觉时段内保持睡觉画面；有人静止或房间无人都会先等 30 秒，再开始 2 分钟倒计时，倒完关屏，期间有人移动则重新计时。人睡着时关屏后不再唤醒，房间无人时人回来会重新点亮。起床爆闪会在起床时间用板载 RGB 灯 1Hz 慢闪，检测到持续运动后停止。</p>
    <div class="toggles">
      <label class="check"><input id="sleepReminder" type="checkbox" checked> 开启睡觉提醒</label>
      <label class="check"><input id="wakeAlarm" type="checkbox"> 起床爆闪（板载 RGB 灯）</label>
    </div>

    <details>
      <summary>提醒参数（时间 / 亮度 / 防抖）</summary>
      <div class="grid2" style="margin-top:14px">
        <div>
          <label class="field" for="sleepStart" style="margin-top:0">睡觉开始</label>
          <input id="sleepStart" type="time" value="21:00">
        </div>
        <div>
          <label class="field" for="sleepEnd" style="margin-top:0">起床时间</label>
          <input id="sleepEnd" type="time" value="07:00">
        </div>
        <div>
          <label class="field" for="sleepOff" style="margin-top:0">强制关机（到点无条件关屏）</label>
          <input id="sleepOff" type="time" value="23:00">
        </div>
        <div>
          <label class="field" for="moveHold" style="margin-top:0">移动判定（毫秒，0 = 立即）</label>
          <input id="moveHold" type="number" min="0" max="5000" step="100" value="1000">
        </div>
        <div>
          <label class="field" for="alarmDb" style="margin-top:0">爆闪停止：持续运动（毫秒）</label>
          <input id="alarmDb" type="number" min="0" max="10000" step="500" value="3000">
        </div>
      </div>
      <div class="grid2" style="margin-top:14px">
        <div>
          <label class="field" for="wakeLevel" style="margin-top:0">起床亮度（0–120，上限约 5W）</label>
          <input id="wakeLevel" type="number" min="0" max="120" step="1" value="10">
        </div>
        <div>
          <label class="field" for="alarmLevel" style="margin-top:0">爆闪亮度（0–120，上限约 5W）</label>
          <input id="alarmLevel" type="number" min="0" max="120" step="8" value="96">
        </div>
        <div>
          <label class="field" for="alarmWindow" style="margin-top:0">爆闪最长（分钟）</label>
          <input id="alarmWindow" type="number" min="1" max="60" step="1" value="10">
        </div>
      </div>
    </details>

    <div class="actions">
      <button class="primary" id="saveSleep" type="button">保存睡觉提醒</button>
    </div>
  </section>

  <section class="card wide">
    <div class="card-h"><span class="dot"></span><h2>时间亮度</h2></div>
    <p class="hint">到达设定时间点时执行一次亮度切换，之后仍可手动调节，直到下一个时间点。例如：22:00 → 0 关屏，07:00 → 120 叫醒，08:00 → 22 正常。列表为空则不执行。</p>
    <div id="scheduleList"></div>
    <div class="actions">
      <button id="addSlot" type="button">添加时间点</button>
      <button class="primary" id="saveSchedule" type="button">保存时间亮度</button>
    </div>
  </section>

  <section class="card">
    <div class="card-h"><span class="dot"></span><h2>时间</h2></div>
    <p class="hint">时区使用 Olson 名称，例如 Asia/Shanghai、Europe/London。</p>

    <label class="field" for="tz">时区</label>
    <input id="tz" type="text" list="tzList" placeholder="Asia/Shanghai">
    <datalist id="tzList">
      <option value="Asia/Shanghai"></option>
      <option value="Asia/Hong_Kong"></option>
      <option value="Asia/Taipei"></option>
      <option value="Asia/Tokyo"></option>
      <option value="Asia/Singapore"></option>
      <option value="Europe/London"></option>
      <option value="Europe/Berlin"></option>
      <option value="America/New_York"></option>
      <option value="America/Los_Angeles"></option>
      <option value="Australia/Sydney"></option>
      <option value="UTC"></option>
    </datalist>

    <label class="field" for="ntp">NTP 服务器</label>
    <input id="ntp" type="text" placeholder="ntp.aliyun.com">

    <div class="toggles">
      <label class="check"><input id="use24h" type="checkbox"> 24 小时制</label>
    </div>

    <div class="actions">
      <button class="primary" id="saveTime">保存时间设置</button>
      <button id="syncTime">用本机时间校准</button>
    </div>
  </section>

  <section class="card">
    <div class="card-h"><span class="dot"></span><h2>系统</h2></div>
    <p class="hint" id="sysInfo">固件版本加载中</p>
    <div class="actions">
      <button class="danger" id="restartBtn">重启设备</button>
    </div>
  </section>

  <section class="card wide">
    <div class="card-h"><span class="dot"></span><h2>网络</h2></div>
    <p class="hint" id="currentNet">当前网络信息加载中</p>

    <div class="grid2">
      <div>
        <label class="field" for="ssid">WiFi 名称（SSID）</label>
        <input id="ssid" type="text" placeholder="输入要连接的 WiFi 名称">
      </div>
      <div>
        <label class="field" for="pwd">WiFi 密码</label>
        <input id="pwd" type="password" placeholder="留空则保持原密码">
      </div>
    </div>

    <div class="actions">
      <button class="primary" id="saveWifi">保存并重启</button>
    </div>
  </section>
</main>

<div id="toast" class="toast"></div>

<script>
  const $ = (id) => document.getElementById(id);
  let toastTimer = 0;
  let countdown = { active: false, flashing: false, remaining: 0 };
  let radarOn = true;

  // 面板实际能区分出差异的亮度档位（避免滑杆出现大量无效中间值）
  // 亮度档位，上限 120：实测 120≈5W、255≈10W，超出会超功率预算
  const BRIGHT = [0, 2, 6, 10, 14, 18, 22, 30, 34, 38, 42, 50, 60, 72, 86, 102, 120];

  function toast(message, isError) {
    const el = $('toast');
    el.textContent = message;
    el.className = 'toast show' + (isError ? ' err' : '');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => { el.className = 'toast'; }, 2600);
  }

  async function api(path, body) {
    const options = body === undefined ? {} : {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(body)
    };
    const response = await fetch(path, options);
    if (!response.ok) throw new Error('HTTP ' + response.status);
    return response.json();
  }

  function nearestIndex(value) {
    let best = 0;
    let diff = Infinity;
    for (let i = 0; i < BRIGHT.length; i++) {
      const d = Math.abs(BRIGHT[i] - Number(value));
      if (d < diff) { diff = d; best = i; }
    }
    return best;
  }

  function brightOptions(selected) {
    return BRIGHT.map((v, i) => {
      const label = v === 0 ? '0（关屏）' : String(v);
      return '<option value="' + i + '"' + (i === selected ? ' selected' : '') + '>' + label + '</option>';
    }).join('');
  }

  function updateBrightLabel() {
    const index = Number($('brightness').value);
    $('brightVal').textContent = BRIGHT[index];
  }

  function displayPayload() {
    return {
      brightness: BRIGHT[Number($('brightness').value)],
      rotation: Number($('rotation').value),
      theme: Number($('theme').value),
      randomTheme: $('randomTheme').checked,
      swapBlueGreen: $('swapBG').checked,
      swapBlueRed: $('swapBR').checked,
      driver: Number($('driver').value),
      i2sSpeed: Number($('i2s').value),
      minRefreshRate: Number($('minref').value),
      ePin: Number($('epin').value)
    };
  }

  function sortScheduleRows() {
    const list = $('scheduleList');
    const rows = Array.from(list.querySelectorAll('.slot'));
    rows.sort((a, b) => {
      const ta = a.querySelector('input[type=time]').value || '00:00';
      const tb = b.querySelector('input[type=time]').value || '00:00';
      return ta.localeCompare(tb);
    });
    rows.forEach((row) => list.appendChild(row));
  }

  function addScheduleRow(time, brightness) {
    const row = document.createElement('div');
    row.className = 'slot';

    const timeCell = document.createElement('div');
    timeCell.className = 'slot-cell';
    const timeLabel = document.createElement('span');
    timeLabel.className = 'slot-label';
    timeLabel.textContent = '时间';
    const timeInput = document.createElement('input');
    timeInput.type = 'time';
    timeInput.value = time || '00:00';
    timeCell.append(timeLabel, timeInput);

    const arrow = document.createElement('span');
    arrow.className = 'arrow';
    arrow.textContent = '→';

    const levelCell = document.createElement('div');
    levelCell.className = 'slot-cell';
    const levelLabel = document.createElement('span');
    levelLabel.className = 'slot-label';
    levelLabel.textContent = '亮度';
    const levelInput = document.createElement('select');
    levelInput.innerHTML = brightOptions(nearestIndex(brightness === undefined ? 0 : brightness));
    levelCell.append(levelLabel, levelInput);

    const del = document.createElement('button');
    del.type = 'button';
    del.className = 'danger del';
    del.textContent = '删除';
    del.addEventListener('click', () => row.remove());

    timeInput.addEventListener('change', sortScheduleRows);

    row.append(timeCell, arrow, levelCell, del);
    $('scheduleList').appendChild(row);
  }

  function renderSchedule(items) {
    $('scheduleList').innerHTML = '';
    const sorted = items.slice().sort((a, b) => String(a.time).localeCompare(String(b.time)));
    sorted.forEach((item) => addScheduleRow(item.time, item.brightness));
  }

  function minutesToTime(value) {
    const total = Math.max(0, Math.min(1439, Number(value) || 0));
    return String(Math.floor(total / 60)).padStart(2, '0') + ':' +
      String(total % 60).padStart(2, '0');
  }

  // 倒计时显示：HH:MM:SS，爆闪阶段固定 00:00:00
  function renderCountdown() {
    const left = $('countdownLeft');
    const state = $('countdownState');
    if (!countdown.active) {
      left.textContent = '--:--:--';
      state.textContent = '未开始';
      return;
    }
    if (countdown.flashing) {
      left.textContent = '00:00:00';
      state.textContent = '爆闪中（30 秒）';
      return;
    }
    const total = Math.max(0, Math.floor(countdown.remaining));
    const parts = [Math.floor(total / 3600), Math.floor(total % 3600 / 60), total % 60];
    left.textContent = parts.map((v) => String(v).padStart(2, '0')).join(':');
    state.textContent = '倒计时进行中';
  }

  function applyCountdown(status) {
    countdown.active = status.countdownActive === true;
    countdown.flashing = status.countdownFlashing === true;
    countdown.remaining = Number(status.countdownRemaining) || 0;
    // 开始 / 取消只保留一个按钮
    $('startCountdown').style.display = countdown.active ? 'none' : '';
    $('stopCountdown').style.display = countdown.active ? '' : 'none';
    renderCountdown();
  }

  async function loadSettings() {
    try {
      const s = await api('/api/settings');
      $('brightness').value = String(nearestIndex(s.brightness));
      updateBrightLabel();
      $('rotation').value = String(s.rotation);
      $('theme').value = String(s.theme);
      $('randomTheme').checked = s.randomTheme !== false;
      applyRadar(s.presenceEnabled !== false);
      $('sleepReminder').checked = s.sleepReminderEnabled !== false;
      $('sleepStart').value = minutesToTime(
        s.sleepStartMinute === undefined ? 21 * 60 : s.sleepStartMinute);
      $('sleepEnd').value = minutesToTime(
        s.sleepEndMinute === undefined ? 7 * 60 : s.sleepEndMinute);
      $('sleepOff').value = minutesToTime(
        s.sleepForceOffMinute === undefined ? 23 * 60 : s.sleepForceOffMinute);
      $('countdownMinutes').value =
        s.countdownMinutes === undefined ? 30 : s.countdownMinutes;
      $('moveHold').value = s.moveDebounceMs === undefined ? 1000 : s.moveDebounceMs;
      $('wakeAlarm').checked = s.wakeAlarmEnabled === true;
      $('alarmDb').value = s.alarmDebounceMs === undefined ? 3000 : s.alarmDebounceMs;
      $('wakeLevel').value = s.wakeBrightness === undefined ? 10 : s.wakeBrightness;
      $('alarmLevel').value = s.alarmBrightness === undefined ? 96 : s.alarmBrightness;
      $('alarmWindow').value = s.alarmWindowMinutes === undefined ? 10 : s.alarmWindowMinutes;
      $('swapBG').checked = s.swapBlueGreen;
      $('swapBR').checked = s.swapBlueRed;
      $('driver').value = String(s.driver);
      $('i2s').value = String(s.i2sSpeed);
      $('minref').value = String(s.minRefreshRate);
      $('epin').value = s.ePin;
      $('tz').value = s.timeZone;
      $('ntp').value = s.ntpServer;
      $('use24h').checked = s.use24h;
      $('ssid').value = s.wifiSsid || '';
      renderSchedule(Array.isArray(s.schedule) ? s.schedule : []);
    } catch (e) {
      toast('读取设置失败', true);
    }
  }

  function setPill(text, cls) {
    const pill = $('netPill');
    pill.textContent = text;
    pill.className = 'pill' + (cls ? ' ' + cls : '');
  }

  // 游戏入口：空闲 = 游戏，进行中且有空位 = 加入游戏，满员 = 禁止进入
  function applyGameStatus(s) {
    const btn = $('gameBtn');
    const playing = s.gameActive === true;
    const players = Number(s.gamePlayers) || 0;
    const max = Number(s.gameMaxPlayers) || 2;
    btn.dataset.mode = playing && players < max ? 'join' : 'start';
    if (!playing) {
      btn.textContent = '游戏';
      btn.disabled = false;
    } else if (players < max) {
      btn.textContent = '加入游戏';
      btn.disabled = false;
    } else {
      btn.textContent = '游戏已超过最大游玩人数';
      btn.disabled = true;
    }
  }

  // 坏点测试的纯色列表，顺序与固件 Display::paintPanelTest 保持一致
  const TEST_COLORS = [
    { name: '白色（全亮）', css: '#ffffff' },
    { name: '红色', css: '#ff2d2d' },
    { name: '绿色', css: '#22c55e' },
    { name: '蓝色', css: '#3b82f6' },
    { name: '黑色（全灭）', css: '#000000' },
    { name: '逐行地址扫描', css: '#22d3a7' },
    { name: '行映射分色', css: 'linear-gradient(90deg,#f00,#ff0,#0f0,#0ff,#00f,#f0f,#fff,#ff8000)' }
  ];

  function applyPanelTest(state) {
    const active = state.active === true;
    const index = active ? (Number(state.color) || 0) % TEST_COLORS.length : -1;
    $('panelTestText').textContent =
      active ? '正在显示：' + TEST_COLORS[index].name : '未开始测试';
    $('panelTestDot').style.background =
      active ? TEST_COLORS[index].css : 'transparent';
    // 未开始只有「开始测试」，进行中才有「换一个颜色」和「退出测试」
    $('panelTestNext').textContent = active ? '换一个颜色' : '开始测试';
    $('panelTestStop').style.display = active ? '' : 'none';
  }

  $('gameBtn').addEventListener('click', () => {
    const join = $('gameBtn').dataset.mode === 'join';
    location.href = join ? '/game?join=1' : '/game';
  });

  // 屏幕按钮三态：
  //   正常显示 → 只有「关屏」
  //   正在关屏 → 「开屏」（占更大宽度）+「直接关屏」+ 自动断电倒数
  //   已断电   → 只有「开屏」
  function applyScreen(state) {
    const btn = $('screenToggle');
    const manualOff = state.screenOff === true;
    const powered = state.screenPowered === true;
    const showing = state.screenContent === true;
    btn.dataset.off = manualOff ? '1' : '0';
    btn.textContent = manualOff ? '开屏' : '关屏';
    btn.className = 'main' + (manualOff ? ' primary' : '');
    // 「直接关屏」只在通电但已无画面（可以安全切断 MOS）时出现，
    // 自动断电剩余秒数直接写在按钮上
    const canCut = powered && !showing;
    $('screenOffBox').classList.toggle('show', canCut);
    if (canCut) {
      const left = Number(state.screenOffIn) || 0;
      $('screenPowerOff').textContent =
        left > 0 ? '直接关屏 ' + left + 's' : '直接关屏';
    }
  }

  $('screenToggle').addEventListener('click', async () => {
    const turnOn = $('screenToggle').dataset.off === '1';
    try {
      await api('/api/screen', { on: turnOn });
      toast(turnOn ? '屏幕已打开' : '屏幕已关闭');
      loadStatus();
    } catch (e) { toast('操作失败', true); }
  });

  // 直接关屏：跳过 30 秒迟滞，但依然走完整关屏时序（黑帧后再断电）
  $('screenPowerOff').addEventListener('click', async () => {
    try {
      await api('/api/screen', { on: false, direct: true });
      toast('已切断面板电源');
      loadStatus();
    } catch (e) { toast('操作失败', true); }
  });

  $('panelTestNext').addEventListener('click', async () => {
    try {
      applyPanelTest(await api('/api/screen-test', { action: 'next' }));
    } catch (e) { toast('切换测试颜色失败', true); }
  });

  $('panelTestStop').addEventListener('click', async () => {
    try {
      applyPanelTest(await api('/api/screen-test', { action: 'stop' }));
      toast('已退出屏幕测试');
    } catch (e) { toast('退出测试失败', true); }
  });

  async function loadStatus() {
    try {
      const s = await api('/api/status');
      $('clock').textContent = s.time;
      $('syncMeta').textContent = s.synced ? '时间已同步' : '时间未同步';
      $('sysInfo').textContent = '固件 ' + s.fw + ' · 运行 ' + s.uptime + ' 秒';
      applyCountdown(s);
      applyGameStatus(s);
      applyPanelTest({ active: s.panelTest === true, color: s.panelTestColor });
      applyScreen(s);

      // 屏幕三态：开屏 / 正在关屏（通电但无内容）/ 已关屏（面板断电）
      const powered = s.screenPowered === true;
      const showing = s.screenContent === true;
      setMetric('mScreen',
                !powered ? '已关屏' : (showing ? '开屏' : '正在关屏'),
                '',
                !powered ? '面板已断电' : (showing ? '正常显示' : '通电但无信号'),
                false);

      if (s.mode === 'sta') {
        setPill('已联网', 'on');
        $('netMeta').textContent = s.ssid + ' · ' + s.ip + ' · ' + s.rssi + ' dBm';
        $('currentNet').textContent = '已连接 ' + s.ssid + '，设备地址 http://' + s.ip + ' 或 http://roomled.local';
      } else if (s.mode === 'ap') {
        setPill('配置热点', 'ap');
        $('netMeta').textContent = 'AP 模式 · ' + s.ip;
        $('currentNet').textContent = '当前是配置热点模式，请连接 RoomLED-XXXX 后访问 http://' + s.ip + ' 填写 WiFi。';
      } else {
        setPill('连接中', '');
        $('netMeta').textContent = '正在连接 WiFi';
        $('currentNet').textContent = '正在尝试连接已保存的 WiFi...';
      }
    } catch (e) {
      setPill('界面离线', '');
      $('netMeta').textContent = '无法连接设备';
    }
  }

  function setMetric(id, value, unit, sub, bad) {
    const el = $(id);
    el.querySelector('.v').innerHTML =
      value + (unit ? '<small>' + unit + '</small>' : '');
    el.querySelector('.s').textContent = sub;
    el.classList.toggle('bad', !!bad);
  }

  async function loadSensors() {
    const warn = $('sensorWarn');
    try {
      const s = await api('/api/env');
      const ahtOk = s.ok !== false && s.ahtOk === true && s.ahtRaw === true;
      const bmpOk = s.ok !== false && s.bmpOk === true && s.bmpRaw === true;
      const radarOk = s.presenceAlive === true;

      setMetric('mTemp', ahtOk ? Number(s.t).toFixed(1) : '--', '°C',
                ahtOk ? 'AHT20 在线' : 'AHT20 离线', !ahtOk);
      setMetric('mHum', ahtOk ? String(Math.round(Number(s.h))) : '--', '%',
                ahtOk ? 'AHT20 在线' : 'AHT20 离线', !ahtOk);
      setMetric('mPress', bmpOk ? String(Math.round(Number(s.p))) : '--', 'hPa',
                bmpOk ? 'BMP280 在线' : 'BMP280 离线', !bmpOk);

      // 雷达被手动关掉时，不再把它当故障：既不报离线，也不标红
      const radarEnabled = radarOn;
      let presentText = '离线';
      let presentSub = 'LD2410 离线';
      if (!radarEnabled) {
        presentText = '手动关闭';
        presentSub = '设置中已关闭';
      } else if (radarOk) {
        presentText = s.present ? '有人' : '无人';
        if (s.present) {
          const states = [];
          if (s.moving) states.push('移动');
          if (s.stationary) states.push('静止');
          const distance = Number(s.moving ? s.moveDist : s.stillDist);
          presentSub = states.join('+') || '存在';
          if (distance > 0) presentSub += ' · ' + distance + 'cm';
        } else {
          presentSub = '雷达在线';
        }
      }
      setMetric('mPresence', presentText, '', presentSub,
                radarEnabled && !radarOk);

      const issues = [];
      if (!ahtOk) issues.push('温湿度传感器 AHT20 离线');
      if (!bmpOk) issues.push('气压传感器 BMP280 离线');
      if (radarEnabled && !radarOk) issues.push('人体雷达 LD2410 离线');
      if (issues.length) {
        warn.textContent = '警告：' + issues.join('；') + '。请检查模块接线与供电。';
        warn.classList.add('show');
      } else {
        warn.classList.remove('show');
      }
    } catch (e) {
      warn.textContent = '警告：无法读取传感器状态。';
      warn.classList.add('show');
    }
  }

  $('theme').addEventListener('change', async () => {
    try {
      await api('/api/settings', { theme: Number($('theme').value) });
      toast('主题已切换');
    } catch (e) { toast('主题切换失败', true); }
  });

  $('randomTheme').addEventListener('change', async () => {
    try {
      await api('/api/settings', { randomTheme: $('randomTheme').checked });
      if ($('randomTheme').checked) {
        const s = await api('/api/settings');
        $('theme').value = String(s.theme);
      }
      toast($('randomTheme').checked ? '已开启每小时随机主题' : '已关闭每小时随机主题');
    } catch (e) { toast('设置失败', true); }
  });

  // 雷达开关按钮：关掉后雷达断电，屏幕不再按人体检测亮灭
  function applyRadar(on) {
    radarOn = on;
    const btn = $('radarToggle');
    btn.textContent = on ? '关闭雷达' : '打开雷达';
    btn.className = 'main' + (on ? '' : ' primary');
  }

  $('radarToggle').addEventListener('click', async () => {
    const next = !radarOn;
    applyRadar(next);
    try {
      await api('/api/settings', { presenceEnabled: next });
      toast(next ? '雷达已开启' : '雷达已关闭');
      loadSensors();
    } catch (e) {
      applyRadar(!next);
      toast('设置失败', true);
    }
  });

  function setBrightnessIndex(index, persist) {
    const i = Math.max(0, Math.min(BRIGHT.length - 1, Math.round(Number(index) || 0)));
    $('brightness').value = String(i);
    updateBrightLabel();
    if (persist) {
      api('/api/settings', { brightness: BRIGHT[i] }).catch(() => toast('亮度设置失败', true));
    }
  }

  $('brightness').addEventListener('input', updateBrightLabel);
  $('brightness').addEventListener('change', () => setBrightnessIndex($('brightness').value, true));
  $('brightMinus').addEventListener('click', () => setBrightnessIndex(Number($('brightness').value) - 1, true));
  $('brightPlus').addEventListener('click', () => setBrightnessIndex(Number($('brightness').value) + 1, true));

  $('addSlot').addEventListener('click', () => {
    addScheduleRow('00:00', 0);
    sortScheduleRows();
  });

  $('saveSchedule').addEventListener('click', async () => {
    const rows = Array.from($('scheduleList').querySelectorAll('.slot'));
    const schedule = [];
    for (const row of rows) {
      const time = row.querySelector('input[type=time]').value;
      if (!time) continue;
      const index = Number(row.querySelector('select').value);
      schedule.push({ time: time, brightness: BRIGHT[index] || 0 });
    }
    schedule.sort((a, b) => a.time.localeCompare(b.time));
    try {
      await api('/api/settings', { schedule: schedule });
      toast('时间亮度已保存');
    } catch (e) { toast('保存失败', true); }
  });

  $('saveDisplay').addEventListener('click', async () => {
    try {
      await api('/api/settings', displayPayload());
      toast('显示设置已保存');
    } catch (e) { toast('保存失败', true); }
  });

  $('saveSleep').addEventListener('click', async () => {
    const toMinutes = (value, fallback) => {
      const parts = (value || fallback).split(':');
      return Number(parts[0]) * 60 + Number(parts[1]);
    };
    try {
      await api('/api/settings', {
        sleepReminderEnabled: $('sleepReminder').checked,
        sleepStartMinute: toMinutes($('sleepStart').value, '21:00'),
        sleepEndMinute: toMinutes($('sleepEnd').value, '07:00'),
        sleepForceOffMinute: toMinutes($('sleepOff').value, '23:00'),
        moveDebounceMs: Number($('moveHold').value),
        wakeAlarmEnabled: $('wakeAlarm').checked,
        alarmDebounceMs: Number($('alarmDb').value),
        wakeBrightness: Number($('wakeLevel').value),
        alarmBrightness: Number($('alarmLevel').value),
        alarmWindowMinutes: Number($('alarmWindow').value)
      });
      toast('睡觉提醒已保存');
    } catch (e) { toast('保存失败', true); }
  });

  $('saveTime').addEventListener('click', async () => {
    try {
      await api('/api/settings', {
        timeZone: $('tz').value.trim(),
        ntpServer: $('ntp').value.trim(),
        use24h: $('use24h').checked
      });
      toast('时间设置已保存');
      loadStatus();
    } catch (e) { toast('保存失败', true); }
  });

  $('syncTime').addEventListener('click', async () => {
    try {
      await api('/api/time', { epoch: Math.floor(Date.now() / 1000) });
      toast('已按本机时间校准');
      loadStatus();
    } catch (e) { toast('校准失败', true); }
  });

  $('saveWifi').addEventListener('click', async () => {
    const ssid = $('ssid').value.trim();
    if (!ssid) { toast('请填写 WiFi 名称', true); return; }
    const button = $('saveWifi');
    button.disabled = true;
    try {
      await api('/api/wifi', { ssid: ssid, password: $('pwd').value });
      toast('已保存，设备正在重启...');
    } catch (e) {
      button.disabled = false;
      toast('保存失败', true);
    }
  });

  $('restartBtn').addEventListener('click', async () => {
    if (!confirm('确定重启 RoomLED？')) return;
    try { await api('/api/restart', {}); toast('设备正在重启...'); }
    catch (e) { toast('重启失败', true); }
  });

  $('startCountdown').addEventListener('click', async () => {
    const minutes = Math.max(1, Math.min(1440,
      Math.round(Number($('countdownMinutes').value) || 30)));
    $('countdownMinutes').value = minutes;
    try {
      await api('/api/countdown', { action: 'start', minutes: minutes });
      toast('倒计时已开始');
      loadStatus();
    } catch (e) { toast('开始倒计时失败', true); }
  });

  $('stopCountdown').addEventListener('click', async () => {
    try {
      await api('/api/countdown', { action: 'stop' });
      toast('倒计时已取消');
      loadStatus();
    } catch (e) { toast('取消失败', true); }
  });

  // 本地每秒递减，避免 3 秒轮询让倒计时数字跳变
  setInterval(() => {
    if (!countdown.active || countdown.flashing) return;
    if (countdown.remaining > 0) countdown.remaining -= 1;
    renderCountdown();
    if (countdown.remaining <= 0) loadStatus();
  }, 1000);

  loadSettings();
  loadStatus();
  loadSensors();
  setInterval(loadStatus, 3000);
  setInterval(loadSensors, 3000);
</script>
</body>
</html>
)ROOMLED";
