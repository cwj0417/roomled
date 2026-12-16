#include <Arduino.h>
#include <ArduinoOTA.h>
#include <Preferences.h>
#include <ezTime.h>

#include "Settings.h"
#include "Countdown.h"
#include "Display.h"
#include "EnvHistory.h"
#include "EnvSensor.h"
#include "GameServer.h"
#include "PresenceSensor.h"
#include "SleepMode.h"
#include "WiFiService.h"
#include "TimeService.h"
#include "WebService.h"

Display display;
WiFiService wifi;
TimeService timeService;
WebService web;
EnvSensor envSensor;
EnvHistory envHistory;
PresenceSensor presence;
SleepMode sleepMode;
CountdownTimer countdownTimer;
GameServer game;
Settings* settings = nullptr;

// 雷达 5V 高边开关（AO3401 + S8050 倒相）：GPIO 高 = 供电，低 = 断电
// 用 GPIO9：17 被排针挤住插不进，9 是普通 IO，无 strapping / 外设冲突
static constexpr uint8_t RADAR_POWER_PIN = 9;

unsigned long lastRender = 0;
int lastScheduleMinute = -1;
int lastThemeHour = -1;
uint8_t appliedBrightness = 0xFF;
bool otaStarted = false;
int otaShownPercent = -1;
bool otaScreenVisible = false;  // 升级开始那一刻屏幕是否本来就亮着
int lastSceneMinute = -100;   // 静态主题上次绘制的分钟，-100 表示需要重绘
uint8_t lastSceneTheme = 0xFF;  // 上次绘制的主题，0xFF 表示需要重绘

// 每次启动把复位原因记进 NVS 环形队列。设备失联、断电重启之后，
// 还能从 /api/status 的 boots 看出上一轮到底是崩溃 / 看门狗，还是单纯掉电。
static void recordBootReason() {
  Preferences prefs;
  if (!prefs.begin("bootlog", false)) return;
  const uint8_t head = prefs.getUChar("head", 0);
  char key[6];
  snprintf(key, sizeof(key), "r%u", static_cast<unsigned>(head & 7));
  prefs.putUChar(key, static_cast<uint8_t>(esp_reset_reason()));
  prefs.putUChar("head", static_cast<uint8_t>((head + 1) & 7));
  prefs.end();
}

// ArduinoOTA：走 espota 协议（UDP 3232），仅局域网内可用。
// 固件分区为 app0/app1 双槽，升级失败会回落到旧固件。
// 整个传输在 ArduinoOTA.handle() 内阻塞完成，进度只能靠回调刷新屏幕。
static void startOta() {
  ArduinoOTA.setHostname(wifi.hostname().c_str());
  ArduinoOTA.setPort(3232);
  ArduinoOTA.onStart([] {
    // OTA 期间必须临时关掉 modem sleep，否则传输会慢 2~3 倍
    WiFi.setSleep(false);
    Serial.println("\n[ota] update started");
    otaShownPercent = 0;
    // 屏幕本来关着就静默升级，不为升级特意点亮面板；
    // 亮着的时候才接管画面显示进度。亮度保持当前值，不额外调亮。
    otaScreenVisible = display.powered() && display.contentOn();
    if (otaScreenVisible) display.renderOta(0);
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    if (!otaScreenVisible || !total) return;
    const int percent = static_cast<int>(progress * 100 / total);
    if (percent == otaShownPercent) return;
    otaShownPercent = percent;
    Serial.printf("\r[ota] %d%%", percent);
    display.renderOta(percent);
  });
  ArduinoOTA.onEnd([] {
    WiFi.setSleep(true);
    Serial.println("\n[ota] finished, rebooting");
    if (otaScreenVisible) display.renderOta(100);
  });
  ArduinoOTA.onError([](ota_error_t error) {
    WiFi.setSleep(true);
    Serial.printf("\n[ota] error %u\n", static_cast<unsigned>(error));
    // 升级失败后强制重绘当前主题，避免静态主题停留在升级画面
    lastSceneTheme = 0xFF;
  });
  ArduinoOTA.begin();
  Serial.printf("[ota] ready at %s.local:3232\n", wifi.hostname().c_str());
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nRoomLED booting...");
  // 复位原因 + 堆：卡死重启后靠这两个数判断是 panic / 看门狗 / 掉电
  Serial.printf("[boot] reset=%d heap=%u psram=%u\n",
                static_cast<int>(esp_reset_reason()), ESP.getFreeHeap(),
                ESP.getFreePsram());
  recordBootReason();

  settings = &Settings::instance();
  settings->load();

  // 板载 RGB 灯（WS2812）会保持最后一次收到的颜色。之前 TFT 的 SPI 数据
  // 被它当成颜色数据点亮后，仅仅移除代码不会熄灭，这里补发一帧全黑。
  // v1.0 板在 GPIO48，v1.1 板在 GPIO38，两个都发一遍后拉低保持空闲。
  rgbLedWrite(48, 0, 0, 0);
  rgbLedWrite(38, 0, 0, 0);
  pinMode(48, OUTPUT);
  digitalWrite(48, LOW);
  pinMode(38, OUTPUT);
  digitalWrite(38, LOW);

  if (!display.begin(settings->data())) {
    Serial.println("[display] init failed, check panel wiring / driver settings");
  }

  // AHT20 + BMP280 环境传感器：SDA=10，SCL=11
  envSensor.begin(10, 11);
  // 环境历史（每小时最高/最低）环形文件，存 LittleFS
  envHistory.begin();

  // LD2410 人体存在雷达：RX=12，TX=13，OUT=14，5V 由 GPIO17 高边开关控制
  presence.begin(12, 13, 14, RADAR_POWER_PIN);

  // 开启 modem sleep 省电（25~40mA，关闭时 90~130mA）：实测游戏手柄的
  // 25Hz WebSocket 不受影响。省电模式只在开机设定一次，运行期间不再切换 ——
  // 实测在手柄刚连上时切省电会让射频整块挂死，只能断电恢复。
  // 唯一例外是 OTA：onStart 里临时 setSleep(false) 保证传输速度。
  wifi.begin(settings->data(), "roomled", "RoomLED-", true);
}

void loop() {
  wifi.update();
  envSensor.update();
  envHistory.update(envSensor.data(), envSensor.ahtOk(), envSensor.bmpOk(),
                    timeService);
  presence.update();

  if (wifi.consumeNetworkUp()) {
    web.begin(settings, &display, &timeService, &envSensor, &presence,
              &countdownTimer, &game, &envHistory);
    game.begin(&display);
    timeService.begin(settings->data(), [] { Settings::instance().save(); });
    if (!otaStarted) {
      otaStarted = true;
      startOta();
    }
  }

  ArduinoOTA.handle();

  // 每小时随机切换主题（开启时启动后先随机一次）
  if (settings->data().randomTheme && timeService.synced()) {
    const int hour = timeService.hour();
    if (hour != lastThemeHour) {
      lastThemeHour = hour;
      const uint8_t next = randomOtherTheme(settings->data().theme);
      settings->data().theme = next;
      settings->save();
      display.setTheme(next);
    }
  }

  web.handle();
  game.update(millis());
  // 屏幕坏点测试：无人操作超时后自动退出，避免关掉网页后整屏停在测试色
  display.tickPanelTest(millis());
  // 上电缓起：面板上电后先最暗保持 500ms，到点再由这里恢复设定亮度
  display.tickPower(millis());
  ezt::events();

  // 时间亮度表只在到达设定时刻时执行一次，之后手动亮度仍然有效
  const int nowMinute = timeService.synced()
                            ? timeService.hour() * 60 + timeService.minute()
                            : -1;
  if (nowMinute >= 0 && nowMinute != lastScheduleMinute) {
    lastScheduleMinute = nowMinute;
    const SettingsData& d = settings->data();
    for (uint8_t i = 0; i < d.brightnessSlotCount; i++) {
      if (d.brightnessSlots[i].minute == nowMinute) {
        const uint8_t level = d.brightnessSlots[i].brightness;
        settings->data().brightness = level;
        settings->save();
        display.setBrightness(level);
        break;
      }
    }
  }

  // 睡觉提醒：到点后由雷达接管屏幕；雷达掉线时退回普通显示，避免整夜黑屏
  const SettingsData& cfg = settings->data();

  // 起床时刻：屏幕若仍是 0 亮度（原来的定时亮度已删除），自动切到微弱亮度
  if (cfg.sleepReminderEnabled && nowMinute == cfg.sleepEndMinute &&
      cfg.wakeBrightness > 0 && cfg.brightness == 0) {
    settings->data().brightness = cfg.wakeBrightness;
    settings->save();
    display.setBrightness(cfg.wakeBrightness);
    appliedBrightness = cfg.wakeBrightness;
  }

  const bool inSleepTime =
      cfg.sleepReminderEnabled && nowMinute >= 0 &&
      SleepMode::inWindow(nowMinute, cfg.sleepStartMinute, cfg.sleepEndMinute);
  // 起床提醒窗口：睡醒后这段时间内屏幕无条件真实上电（下面爆闪也用同一个窗口），
  // 不再依赖雷达检测到人，否则早上没人动就一直黑屏
  const bool inWakeWindow =
      nowMinute >= 0 &&
      static_cast<int>((nowMinute - cfg.sleepEndMinute + 1440) % 1440) <
          cfg.alarmWindowMinutes;
  const bool inAlarmTime = cfg.wakeAlarmEnabled && inWakeWindow;
  // 到强制关屏时间点后一直关屏，直到睡觉窗口结束
  const bool forceOffNow =
      inSleepTime &&
      (nowMinute >= cfg.sleepForceOffMinute || nowMinute < cfg.sleepEndMinute);

  // 雷达按需供电：只有“有人才亮屏 / 睡觉提醒进行中 / 起床提醒时段”才需要检测，
  // 其余时间停掉雷达串口（模块功耗 0.5W，彻底断电需外加电源开关）
  const bool sleepDone = sleepMode.latchedOff() || forceOffNow;
  const bool needRadar =
      cfg.presenceEnabled || (inSleepTime && !sleepDone) || inAlarmTime;
  presence.setEnabled(needRadar);

  const bool sleepActive = inSleepTime;

  // 移动去抖：连续运动达到设定时长才算真的在动，
  // 避免翻身、呼吸等瞬时抖动把睡觉计时不断重置
  static uint32_t movingSince = 0;
  static bool movingConfirmed = false;
  if (presence.moving()) {
    if (movingSince == 0) movingSince = millis();
    if (!movingConfirmed && millis() - movingSince >= cfg.moveDebounceMs) {
      movingConfirmed = true;
    }
  } else {
    movingSince = 0;
    movingConfirmed = false;
  }

  const SleepMode::Phase sleepPhase =
      sleepMode.update(sleepActive, presence.present(), movingConfirmed,
                       millis());
  // 连续静止 3 秒后闭眼并出现 zzz；用去抖后的时长，短暂抖动不会睁眼
  const bool asleep = sleepMode.stationaryMs(millis()) >= 3000;

  // 起床爆闪：睡醒时段结束后用板载 RGB 灯 1Hz 慢闪（远低于癫痫风险频率），
  // 检测到持续运动超过 alarmDebounceMs 后停止；房间没人或雷达掉线时不闪
  const bool inAlarmWindow =
      inAlarmTime && presence.alive() && presence.present();
  static bool alarmDone = false;
  static uint32_t alarmMoveSince = 0;
  static bool alarmLedOn = false;
  static uint32_t alarmToggleAt = 0;

  if (!inAlarmWindow) {
    alarmDone = false;
    alarmMoveSince = 0;
  } else if (!alarmDone) {
    if (presence.moving()) {
      if (alarmMoveSince == 0) alarmMoveSince = millis();
      if (millis() - alarmMoveSince >= cfg.alarmDebounceMs) alarmDone = true;
    } else {
      alarmMoveSince = 0;
    }
  }

  // 设置页倒计时：到点后与起床爆闪共用同一套 1Hz 慢闪逻辑
  countdownTimer.update(millis());
  const bool countdownFlashing = countdownTimer.flashing();
  const bool alarmFlashing = inAlarmWindow && !alarmDone && !countdownFlashing;
  if (countdownFlashing || alarmFlashing) {
    if (millis() - alarmToggleAt >= 500) {
      alarmToggleAt = millis();
      alarmLedOn = !alarmLedOn;
      const uint8_t level = alarmLedOn ? cfg.alarmBrightness : 0;
      rgbLedWrite(48, level, level, level);
      rgbLedWrite(38, level, level, level);
    }
  } else if (alarmLedOn) {
    alarmLedOn = false;
    rgbLedWrite(48, 0, 0, 0);
    rgbLedWrite(38, 0, 0, 0);
  }

  // 倒计时页面优先：运行或爆闪期间不受雷达 / 睡觉逻辑影响，保证页面可见
  const bool countdownActive = countdownTimer.running();

  // 游戏进行时由游戏接管屏幕，忽略雷达与睡觉提醒（强制关机时间点仍然生效）
  const bool gameActive = game.active();

  // 游戏或倒计时开始时退出坏点测试，避免测试色盖住其它画面
  if ((gameActive || countdownActive) && display.panelTestActive()) {
    display.stopPanelTest();
  }

  // 雷达优先：开启后只有检测到有人才点亮屏幕；
  // 长时间收不到雷达数据（没接或没工作）时不关屏，避免永远黑屏。
  // 倒计时结束锁定后一律关屏；网页手动关屏优先级最高
  const bool screenOn =
      display.manualOff()
          ? false
          : (gameActive
                 ? !forceOffNow
                 : (countdownActive ||
                    (sleepActive
                         ? (sleepPhase != SleepMode::Phase::Off && !forceOffNow)
                         : (inWakeWindow || !cfg.presenceEnabled ||
                            presence.present() || !presence.alive()))));

  // 面板 5V 开关：熄灭持续 30 秒才断电，避免有人/无人频繁切换导致面板反复通断电；
  // 重新上电后强制重绘一帧，防止停在断电前的旧画面
  static uint32_t panelOffSince = 0;
  const bool wantPanelOn = screenOn || display.panelTestActive();
  display.setContentOn(wantPanelOn);
  if (wantPanelOn) {
    panelOffSince = 0;
    if (!display.powered()) {
      display.screenOn();
      lastSceneTheme = 0xFF;
      lastSceneMinute = -100;
      appliedBrightness = 0xFF;
    }
  } else if (display.powered()) {
    if (panelOffSince == 0) {
      panelOffSince = millis() ? millis() : 1;
    } else if (millis() - panelOffSince >= 30000) {
      display.screenOff();
      appliedBrightness = 0;
      panelOffSince = 0;
    }
  } else {
    // 面板已断电（含网页「直接关屏」），清掉迟滞计时，下次点开屏重新计数
    panelOffSince = 0;
  }

  // 网页据此在「直接关屏」旁显示倒数：通电但已无画面时，等满 30 秒自动断电
  uint8_t offCountdown = 0;
  if (panelOffSince && display.powered()) {
    const uint32_t elapsed = millis() - panelOffSince;
    if (elapsed < 30000) {
      offCountdown = static_cast<uint8_t>((30000 - elapsed + 999) / 1000);
    }
  }
  display.setOffCountdown(offCountdown);

  // 只在目标亮度变化时写 OE，避免每帧重写 DMA 消隐位。
  // 亮度 0 一律表示关屏，睡眠场景也不例外，保证亮度调节始终单调
  const uint8_t targetBrightness = !screenOn ? 0 : cfg.brightness;
  if (display.panelTestActive()) {
    // 测试期间由测试逻辑接管亮度，这里置脏，退出后按当前配置重新写入
    appliedBrightness = 0xFF;
  } else if (targetBrightness != appliedBrightness) {
    display.setBrightness(targetBrightness);
    appliedBrightness = targetBrightness;
  }

  // 倒计时页面内容每秒才变一次，只在秒数变化时重绘，避免整屏 25fps 刷新拖慢系统；
  // "时间到"是动画，仍按约 25fps 刷新
  static uint32_t lastCountdownSecond = 0xFFFFFFFF;
  if (!countdownActive) lastCountdownSecond = 0xFFFFFFFF;

  const uint32_t nowMs = millis();
  if (display.panelTestActive()) {
    // 坏点测试期间保持测试色不重绘，并让退出后的第一帧强制重绘
    lastSceneTheme = 0xFF;
    lastSceneMinute = -100;
  } else if (gameActive) {
    if (screenOn && nowMs - lastRender >= 40) {
      lastRender = nowMs;
      // 游戏结束后强制主题重绘，避免停留在游戏画面
      lastSceneTheme = 0xFF;
      lastSceneMinute = -100;
      game.render(nowMs);
    }
  } else if (countdownActive && !countdownFlashing) {
    const uint32_t remaining = countdownTimer.remainingSeconds(nowMs);
    if (screenOn && remaining != lastCountdownSecond) {
      lastCountdownSecond = remaining;
      lastSceneTheme = 0xFF;
      display.renderCountdown(remaining, countdownTimer.totalSeconds(),
                              timeService.hour(), timeService.minute(),
                              timeService.synced(), envSensor.data());
    }
  } else if (screenOn && nowMs - lastRender >= 40) {
    lastRender = nowMs;
    if (countdownFlashing) {
      lastSceneTheme = 0xFF;
      display.renderTimeUp(nowMs);
    } else if (sleepActive) {
      lastSceneTheme = 0xFF;
      const int countdown =
          sleepPhase == SleepMode::Phase::Countdown
              ? sleepMode.countdownSeconds(nowMs)
              : -1;
      display.renderSleep(nowMs, countdown, asleep);
    } else {
      // "空屁"主题没有动效，只在分钟变化或切换主题时重绘
      const uint8_t theme = cfg.theme;
      const int minuteKey = timeService.synced()
                                ? timeService.hour() * 60 + timeService.minute()
                                : -1;
      if (theme != ROOM_THEME_BARE || theme != lastSceneTheme ||
          minuteKey != lastSceneMinute) {
        lastSceneTheme = theme;
        lastSceneMinute = minuteKey;
        display.renderScene(timeService.hour(), timeService.minute(),
                            timeService.synced(), cfg.use24h, envSensor.data(),
                            timeService.month(), timeService.day());
      }
    }
  }

  // 每轮让出 CPU 5ms：动画已由 40ms 帧间隔限速，5ms 延迟不影响观感，
  // 但能避免 loop 空转把 CPU 锁在满载（约省 40~60mA）
  delay(5);
}
