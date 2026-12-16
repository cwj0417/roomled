// Variables used by Scriptable.
// These must be at the very top of the file. Do not edit.
// icon-color: orange; icon-glyph: thermometer-half;

/**
 * 环境 + 控制小组件（主推 4×4 大号；4×2 中号保留原样式）
 *
 * 数据源：
 *   roomled GET /api/env       温度 t / 湿度 h / 气压 p
 *   roomled GET /api/settings  亮度 brightness / 主题 theme
 *   roomled GET /api/status    屏幕状态 screenOff / screenContent
 *
 * 4×4 布局（自上而下）：
 *   温度 / 湿度 / 气压
 *   小号时间（时分）+ 小刷新按钮
 *   亮度 −  [当前亮度]  +   （交互按钮）
 *   换主题 / 关屏·开屏     （交互按钮）
 *   底部日期色块：月份方块 + 本周日期条，周末淡线，今天高亮
 *
 * 4×2 布局：只有指标 + 底部日期色块。
 * 日期色块贴底贴边，下方圆角由小组件自身裁出；读不到数据时显示 "--"。
 * 空白处点击打开 http://roomled.local；交互按钮依赖 iOS 17+ 新版 Scriptable。
 */

// 在 App 内运行时用假数据预览（方便调布局），桌面运行时始终走真实数据
const PREVIEW_SAMPLE = false;

// ── 配置 ────────────────────────────────────────────────
const ROOMLED_HOSTS = [
  "http://roomled.local",
  "http://192.168.0.100",   // 固定 IP 兜底
];

const TIMEOUT_SEC = 3;     // 单个地址的请求超时（秒）
const OPEN_URL = "http://roomled.local";

// 与 WebPage.h 的 BRIGHT 档位保持一致
const BRIGHT = [0, 2, 6, 10, 14, 18, 22, 30, 34, 38, 42, 50, 60, 72, 86, 102, 120];
// 与 Settings.h::ROOM_THEME_COUNT / WebPage.h 主题下拉保持一致
const THEME_NAMES = ["蓝天白云", "Minecraft", "大耳狗", "汪汪队", "空屁"];

// ── 配色 ────────────────────────────────────────────────
const C = {
  text: new Color("#ffffff"),
  dim: new Color("#8b95a7"),
  temp: new Color("#ffa94d"),
  hum: new Color("#4cc9f0"),
  pres: new Color("#b28dff"),
  bright: new Color("#ffd166"),
  bgA: new Color("#161d2b"),
  bgB: new Color("#0a0e16"),
};

// ── 数据 ────────────────────────────────────────────────

async function getJson(hosts, path) {
  for (const host of hosts) {
    try {
      const req = new Request(host + path);
      req.timeoutInterval = TIMEOUT_SEC;
      req.headers = { Accept: "application/json", "Cache-Control": "no-cache" };
      const data = await req.loadJSON();
      if (data) return data;
    } catch (e) {
      // 当前地址不可用，换下一个
    }
  }
  return null;
}

async function postJson(hosts, path, body) {
  for (const host of hosts) {
    try {
      const req = new Request(host + path);
      req.method = "POST";
      req.timeoutInterval = TIMEOUT_SEC;
      req.headers = {
        Accept: "application/json",
        "Content-Type": "application/json",
      };
      req.body = JSON.stringify(body);
      const data = await req.loadJSON();
      if (data) return data;
    } catch (e) {
      // 当前地址不可用，换下一个
    }
  }
  return null;
}

async function fetchEnv() {
  for (const host of ROOMLED_HOSTS) {
    try {
      const req = new Request(host + "/api/env");
      req.timeoutInterval = TIMEOUT_SEC;
      req.headers = { Accept: "application/json", "Cache-Control": "no-cache" };
      const data = await req.loadJSON();
      if (!data) continue;
      const env =
        data.ok && data.valid
          ? { t: Number(data.t), h: Number(data.h), p: Number(data.p) }
          : null;
      return { env, host };
    } catch (e) {
      // 当前地址不可用，换下一个
    }
  }
  return { env: null, host: null };
}

async function fetchSettings(hosts) {
  const data = await getJson(hosts, "/api/settings");
  if (!data) return null;
  return {
    brightness: Number(data.brightness),
    theme: Number(data.theme),
    randomTheme: data.randomTheme !== false,
  };
}

async function fetchStatus(hosts) {
  const data = await getJson(hosts, "/api/status");
  if (!data) return null;
  return {
    manualOff: data.screenOff === true,
    powered: data.screenPowered === true,
    contentOn: data.screenContent === true,
    offIn: Number(data.screenOffIn || 0),
  };
}

function nearestBrightIndex(value) {
  let best = 0;
  for (let i = 1; i < BRIGHT.length; i++) {
    if (Math.abs(BRIGHT[i] - value) < Math.abs(BRIGHT[best] - value)) best = i;
  }
  return best;
}

// 交互按钮触发的动作；返回可复用的最新状态，减少后续请求
async function runAction(id) {
  if (id === "refresh") return null;

  if (id === "brightness-down" || id === "brightness-up") {
    const s = await fetchSettings(ROOMLED_HOSTS);
    if (!s || !Number.isFinite(s.brightness)) return null;
    const idx = nearestBrightIndex(s.brightness);
    const delta = id === "brightness-up" ? 1 : -1;
    const next = Math.max(0, Math.min(BRIGHT.length - 1, idx + delta));
    if (next === idx) return { settings: s };
    await postJson(ROOMLED_HOSTS, "/api/settings", { brightness: BRIGHT[next] });
    return { settings: { ...s, brightness: BRIGHT[next] } };
  }

  if (id === "theme-next") {
    const s = await fetchSettings(ROOMLED_HOSTS);
    const current = s && Number.isFinite(s.theme) ? s.theme : -1;
    let next;
    if (current >= 0 && current < THEME_NAMES.length) {
      // 优先随机挑一个非当前主题；算不出来就顺序取下一个
      next = Math.floor(Math.random() * (THEME_NAMES.length - 1));
      if (next >= current) next++;
      if (!(next >= 0 && next < THEME_NAMES.length)) {
        next = (current + 1) % THEME_NAMES.length;
      }
    } else {
      next = Math.floor(Math.random() * THEME_NAMES.length);
    }
    await postJson(ROOMLED_HOSTS, "/api/settings", { theme: next });
    return s ? { settings: { ...s, theme: next } } : null;
  }

  if (id === "screen-toggle") {
    const st = await fetchStatus(ROOMLED_HOSTS);
    if (!st) return null;
    const isOn = st.contentOn && !st.manualOff;
    // on:false 走普通关屏：主循环 30 秒迟滞后再断电；on:true 恢复显示
    await postJson(ROOMLED_HOSTS, "/api/screen", { on: !isOn });
    return null;
  }
  return null;
}

// ── 小工具 ──────────────────────────────────────────────

// 兼容不同 Scriptable 版本：等宽数字字体不一定存在，逐级降级
function monoFont(size, weight) {
  if (typeof Font.monospacedDigitSystemFont === "function") {
    return Font.monospacedDigitSystemFont(size, weight);
  }
  if (typeof Font.monospacedSystemFont === "function") {
    return Font.monospacedSystemFont(size, weight);
  }
  return weight === "bold" ? Font.boldSystemFont(size) : Font.systemFont(size);
}

// ── 布局（4×2 中号）─────────────────────────────────────

function addMetrics(root, env, colW, k) {
  const row = root.addStack();
  row.layoutHorizontally();
  row.setPadding(0, 14, 0, 14);

  const items = [
    { text: env ? env.t.toFixed(1) + "°C" : "--", color: C.temp },
    { text: env ? String(Math.round(env.h)) + "%" : "--", color: C.hum },
    { text: env ? String(Math.round(env.p)) + "hPa" : "--", color: C.pres },
  ];

  items.forEach((item) => {
    const col = row.addStack();
    col.layoutVertically();
    col.size = new Size(colW, 0);

    const valueRow = col.addStack();
    valueRow.layoutHorizontally();
    valueRow.size = new Size(colW, 0);
    valueRow.addSpacer();

    const value = valueRow.addText(item.text);
    value.font = monoFont(Math.round(24 * k), "bold");
    value.textColor = item.color;
    value.lineLimit = 1;
    value.minimumScaleFactor = 0.7;
    valueRow.addSpacer();
  });
}

function addDateStrip(root, now, width, k) {
  const stripH = Math.round(40 * k);
  const dateSize = Math.round(13 * k);

  // 贴底矩形色块，圆角由小组件自身裁出
  const strip = root.addStack();
  strip.layoutHorizontally();
  strip.centerAlignContent();
  strip.size = new Size(width, stripH);
  strip.backgroundColor = new Color("#ffffff", 0.07);
  strip.setPadding(0, 12, 0, 18);

  // 月份独立方块（直角）
  const monthBox = strip.addStack();
  monthBox.layoutHorizontally();
  monthBox.centerAlignContent();
  monthBox.setPadding(4, 8, 4, 8);
  monthBox.backgroundColor = new Color("#ffffff", 0.12);

  const month = monthBox.addText(`${now.getMonth() + 1}月`);
  month.font = Font.boldSystemFont(Math.round(12 * k));
  month.textColor = C.text;

  strip.addSpacer();

  const days = strip.addStack();
  days.layoutHorizontally();
  days.centerAlignContent();

  const addGap = (w) => {
    const s = days.addStack();
    s.size = new Size(w, 0);
  };

  // 本周日期条：周日为一周起点，今天高亮
  const weekStart = new Date(
    now.getFullYear(),
    now.getMonth(),
    now.getDate() - now.getDay()
  );

  for (let i = 0; i < 7; i++) {
    // 周日右侧、周六左侧各一条淡线，围出周末
    if (i === 1 || i === 6) {
      addGap(12);
      const line = days.addStack();
      line.size = new Size(1, Math.round(14 * k));
      line.backgroundColor = new Color("#ffffff", 0.16);
      addGap(12);
    } else if (i > 0) {
      addGap(i === 2 || i === 5 ? 18 : 12);
    }

    const date = new Date(weekStart);
    date.setDate(weekStart.getDate() + i);

    const isToday =
      date.getFullYear() === now.getFullYear() &&
      date.getMonth() === now.getMonth() &&
      date.getDate() === now.getDate();

    // 日期不使用固定宽度容器，文字保持自身宽度，避免被 spacer 挤成省略号
    if (isToday) {
      const box = days.addStack();
      box.layoutHorizontally();
      box.centerAlignContent();
      box.setPadding(3, 6, 3, 6);
      box.backgroundColor = C.temp;

      const t = box.addText(String(date.getDate()));
      t.font = monoFont(dateSize, "bold");
      t.textColor = new Color("#141b28");
      t.lineLimit = 1;
    } else {
      const t = days.addText(String(date.getDate()));
      t.font = monoFont(dateSize, "regular");
      t.textColor = C.dim;
      t.lineLimit = 1;
    }
  }
}

// ── 4×4 控制区 ──────────────────────────────────────────

function pad2(n) {
  return n < 10 ? "0" + n : String(n);
}

function formatTime(d) {
  return `${pad2(d.getHours())}:${pad2(d.getMinutes())}`;
}

function addTimeRow(root, now, k) {
  const row = root.addStack();
  row.layoutHorizontally();
  row.centerAlignContent();
  row.setPadding(0, 16, 0, 14);

  row.addSpacer();

  const time = row.addText(formatTime(now));
  time.font = monoFont(Math.round(12 * k), "regular");
  time.textColor = C.dim;
  time.lineLimit = 1;

  const gap = row.addStack();
  gap.size = new Size(Math.round(8 * k), 0);

  addRoundButton(row, Math.round(26 * k), "arrow.clockwise", "刷新数据", "refresh");
}

function addRoundButton(parent, size, symbolName, label, actionId) {
  const b = parent.addStack();
  b.size = new Size(size, size);
  b.cornerRadius = size / 2;
  b.backgroundColor = new Color("#ffffff", 0.10);
  b.layoutHorizontally();
  b.centerAlignContent();
  b.addSpacer();

  const sym = SFSymbol.named(symbolName);
  if (sym && typeof sym.applySemiboldWeight === "function") {
    sym.applySemiboldWeight();
  }
  const icon = b.addImage(sym.image);
  icon.imageSize = new Size(Math.round(size * 0.38), Math.round(size * 0.38));
  icon.tintColor = C.text;
  b.addSpacer();

  if (typeof b.setAction === "function") b.setAction(label, { id: actionId });
  return b;
}

function addBrightnessRow(root, settings, k) {
  const row = root.addStack();
  row.layoutHorizontally();
  row.centerAlignContent();
  row.setPadding(0, 22, 0, 22);

  const btn = Math.round(52 * k);
  addRoundButton(row, btn, "minus", "降低屏幕亮度", "brightness-down");
  row.addSpacer();

  const center = row.addStack();
  center.layoutVertically();

  const capRow = center.addStack();
  capRow.layoutHorizontally();
  capRow.addSpacer();
  const cap = capRow.addText("亮度");
  cap.font = Font.systemFont(Math.round(11 * k));
  cap.textColor = C.dim;
  capRow.addSpacer();

  const valRow = center.addStack();
  valRow.layoutHorizontally();
  valRow.addSpacer();
  const val = valRow.addText(
    settings && Number.isFinite(settings.brightness)
      ? String(Math.round(settings.brightness))
      : "--"
  );
  val.font = monoFont(Math.round(26 * k), "bold");
  val.textColor = C.bright;
  val.lineLimit = 1;
  valRow.addSpacer();

  row.addSpacer();
  addRoundButton(row, btn, "plus", "提高屏幕亮度", "brightness-up");
}

function addTileRow(root, settings, status, innerW, k) {
  const row = root.addStack();
  row.layoutHorizontally();
  row.centerAlignContent();
  row.setPadding(0, 14, 0, 14);

  const tileW = Math.floor((innerW - 14) / 2);
  const tileH = Math.round(70 * k);

  const addTile = (symbolName, title, subtitle, label, actionId) => {
    const tile = row.addStack();
    tile.layoutHorizontally();
    tile.centerAlignContent();
    tile.size = new Size(tileW, tileH);
    tile.cornerRadius = 14;
    tile.backgroundColor = new Color("#ffffff", 0.08);
    tile.setPadding(0, 14, 0, 14);

    const sym = SFSymbol.named(symbolName);
    if (sym && typeof sym.applySemiboldWeight === "function") {
      sym.applySemiboldWeight();
    }
    const icon = tile.addImage(sym.image);
    icon.imageSize = new Size(22, 22);
    icon.tintColor = C.text;

    const gap = tile.addStack();
    gap.size = new Size(10, 0);

    const texts = tile.addStack();
    texts.layoutVertically();

    const t = texts.addText(title);
    t.font = Font.semiboldSystemFont(15);
    t.textColor = C.text;
    t.lineLimit = 1;

    const sub = texts.addText(subtitle);
    sub.font = Font.systemFont(10);
    sub.textColor = C.dim;
    sub.lineLimit = 1;

    if (typeof tile.setAction === "function") {
      tile.setAction(label, { id: actionId });
    }
  };

  const themeSub =
    settings && Number.isFinite(settings.theme)
      ? THEME_NAMES[settings.theme] || `主题 ${settings.theme}`
      : "--";
  addTile("arrow.triangle.2.circlepath", "换主题", themeSub, "切换主题", "theme-next");

  row.addSpacer();

  let screenTitle = "开关屏";
  let screenSub = "状态未知";
  let screenLabel = "切换屏幕开关";
  if (status) {
    const on = status.contentOn && !status.manualOff;
    if (on) {
      screenTitle = "关屏";
      screenSub = "30 秒后断电";
      screenLabel = "关闭屏幕";
    } else {
      screenTitle = "开屏";
      screenSub = status.manualOff ? "手动已关" : "屏幕未亮";
      screenLabel = "打开屏幕";
    }
  }
  addTile("power", screenTitle, screenSub, screenLabel, "screen-toggle");
}

function buildWidget(env, settings, status, now, large) {
  const w = new ListWidget();
  const bg = new LinearGradient();
  bg.colors = [C.bgA, C.bgB];
  bg.locations = [0, 1];
  w.backgroundGradient = bg;
  w.setPadding(0, 0, 0, 0);
  w.url = OPEN_URL;

  // 按真实小组件尺寸排版：色块要铺到边缘，尺寸必须精确
  // 小组件预览/构建时 w.size 可能为 0：
  // 中号实测 341×162；大号按同比例取 341×357
  const width = w.size && w.size.width > 0 ? w.size.width : 341;
  const height =
    w.size && w.size.height > 0 ? w.size.height : large ? 357 : 162;
  const innerW = width - 28;
  const k = innerW / 301;
  const colW = Math.floor(innerW / 3);

  const root = w.addStack();
  root.layoutVertically();
  root.spacing = 0;
  root.size = new Size(width, height);

  if (large) {
    root.addSpacer(16);
    addMetrics(root, env, colW, k);
    root.addSpacer(8);
    addTimeRow(root, now, k);
    root.addSpacer();
    addBrightnessRow(root, settings, k);
    root.addSpacer(20);
    addTileRow(root, settings, status, innerW, k);
    root.addSpacer();
  } else {
    root.addSpacer();
    addMetrics(root, env, colW, k);
    root.addSpacer();
  }
  addDateStrip(root, now, width, k);

  w.refreshAfterDate = new Date(Date.now() + 60 * 1000);
  return w;
}

const ACTION_TEXT = {
  refresh: "正在刷新数据…",
  "brightness-down": "正在降低亮度…",
  "brightness-up": "正在提高亮度…",
  "theme-next": "正在切换主题…",
  "screen-toggle": "正在切换屏幕…",
};

function buildLoadingWidget(actionId, large) {
  const w = new ListWidget();
  const bg = new LinearGradient();
  bg.colors = [C.bgA, C.bgB];
  bg.locations = [0, 1];
  w.backgroundGradient = bg;
  w.setPadding(0, 0, 0, 0);

  const width = w.size && w.size.width > 0 ? w.size.width : 341;
  const height =
    w.size && w.size.height > 0 ? w.size.height : large ? 357 : 162;
  const innerW = width - 28;
  const k = innerW / 301;

  const root = w.addStack();
  root.layoutVertically();
  root.spacing = 0;
  root.size = new Size(width, height);

  root.addSpacer();

  const iconRow = root.addStack();
  iconRow.layoutHorizontally();
  iconRow.size = new Size(width, 0);
  iconRow.addSpacer();
  const sym = SFSymbol.named("arrow.triangle.2.circlepath");
  if (sym && typeof sym.applySemiboldWeight === "function") {
    sym.applySemiboldWeight();
  }
  const icon = iconRow.addImage(sym.image);
  icon.imageSize = new Size(30, 30);
  icon.tintColor = C.hum;
  iconRow.addSpacer();

  root.addSpacer(12);

  const textRow = root.addStack();
  textRow.layoutHorizontally();
  textRow.size = new Size(width, 0);
  textRow.addSpacer();
  const t = textRow.addText("加载中…");
  t.font = Font.semiboldSystemFont(Math.round(17 * k));
  t.textColor = C.text;
  t.lineLimit = 1;
  textRow.addSpacer();

  root.addSpacer(6);

  const subRow = root.addStack();
  subRow.layoutHorizontally();
  subRow.size = new Size(width, 0);
  subRow.addSpacer();
  const sub = subRow.addText(ACTION_TEXT[actionId] || "正在处理…");
  sub.font = Font.systemFont(Math.round(12 * k));
  sub.textColor = C.dim;
  sub.lineLimit = 1;
  subRow.addSpacer();

  root.addSpacer();

  w.refreshAfterDate = new Date(Date.now() + 60 * 1000);
  return w;
}

// ── 入口 ────────────────────────────────────────────────

async function main() {
  const large =
    !config.runsInWidget ||
    config.widgetFamily === "large" ||
    config.widgetFamily === "extraLarge";

  // 交互按钮回调：先显示加载中，动作完成后重新拉数据并渲染最终画面
  const actionId = args.widgetAction && args.widgetAction.id;
  if (actionId) {
    try {
      Script.setWidget(buildLoadingWidget(actionId, large));
    } catch (e) {
      // 某些上下文不支持中途刷新，忽略
    }

    const updated = await runAction(actionId);

    let env = null;
    let settings = null;
    let status = null;
    const res = await fetchEnv();
    env = res.env;
    if (res.host) {
      settings =
        updated && updated.settings
          ? updated.settings
          : await fetchSettings([res.host]);
      status = await fetchStatus([res.host]);
    }

    const finalWidget = buildWidget(env, settings, status, new Date(), large);
    try {
      Script.setWidget(finalWidget);
    } catch (e) {
      // 忽略，交由系统后续刷新
    }
    Script.complete();
    return;
  }

  let env = null;
  let settings = null;
  let status = null;
  if (PREVIEW_SAMPLE) {
    env = { t: 22.6, h: 63, p: 1012 };
    settings = { brightness: 10, theme: 2, randomTheme: true };
    status = { manualOff: false, powered: true, contentOn: true, offIn: 0 };
  } else {
    const res = await fetchEnv();
    env = res.env;
    if (res.host) {
      settings = await fetchSettings([res.host]);
      status = await fetchStatus([res.host]);
    }
  }

  const now = new Date();
  const widget = buildWidget(env, settings, status, now, large);

  if (!config.runsInWidget) {
    await widget.presentLarge();
  }

  Script.setWidget(widget);
  Script.complete();
}

await main();
