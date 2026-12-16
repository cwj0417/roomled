# AGENTS.md — 开发指南

本仓库包含两个独立的 ESP32-S3 固件工程（`epaper`、`roomled`）和一个共用底层库（`common`），全部使用 PlatformIO + Arduino 框架、C++11/14。

---

## 1. 目录结构

```text
esp-app/
├── common/                  # 共用底层（两工程 symlink 引用）
│   ├── WiFiService.h        # STA 连接 / AP 配网回退 / mDNS
│   ├── TimeService.h        # ezTime 封装，NTP
│   ├── HttpServer.h         # Web 服务
│   └── CommonSettings.h     # NVS 封装
├── epaper/
│   ├── src/main.cpp         # 启动流程与主循环
│   └── lib/epaper-core/     # Display(墨水屏) / Oled / WeatherClient / EnvClient / Web
├── roomled/
│   ├── src/main.cpp
│   └── lib/roomled-core/    # Display / themes / PresenceSensor / EnvSensor / SleepMode / Web
└── LICENSE                  # MIT
```

---

## 2. 强制规则

1. **改完必须编译验证**，不能只改代码不编译。
2. **未经明确指令不得 commit / push**，改动留在工作区。
3. **烧录需用户明确要求**，不要自动烧录。
4. 两工程互不依赖，**不要在 `epaper` 里引用 `roomled` 的代码**；共用能力一律下沉到 `common/`。

---

## 3. 常用命令

```bash
# pio 不在 PATH，统一用 python3 -m platformio

# 编译
python3 -m platformio run -d epaper  -e esp32s3
python3 -m platformio run -d roomled -e esp32s3

# USB 烧录
python3 -m platformio run -d epaper  -e esp32s3 -t upload
python3 -m platformio run -d roomled -e esp32s3 -t upload

# WiFi OTA（设备需先经 USB 烧录过一次带 OTA 的固件，走 esp32s3-ota 环境）
python3 -m platformio run -d epaper  -e esp32s3-ota -t upload
python3 -m platformio run -d roomled -e esp32s3-ota -t upload

# mDNS 解析不稳时改用 IP
python3 -m platformio run -d roomled -e esp32s3-ota -t upload --upload-port 192.168.1.50
```

设备地址：`epaper.local` / `roomled.local`（mDNS）。若 curl 超时，优先试 `curl -4`。

---

## 4. epaper 关键实现

- **墨水屏**：`GxEPD2_420c_Z21`（SSD1683 三色，400×300）。整屏刷新约 9.4 秒且**阻塞主循环**，刷新后必须 `hibernate()`。
- **布局常量**：`Display.h` 顶部 `kTitleY / kWeekdayY / kGridTop / kForecastY`，改动时注意 300px 高度已排满。
- **行数自适应**：按当月实际周数分行；6 行月份只显示 5 行（今天在第 1 行则砍最后一行，否则砍第一行）。
- **天气**：Open-Meteo HTTPS，跑在独立 FreeRTOS 任务里（TLS 握手不能阻塞主循环），15 分钟拉一次，内容变化才重绘。
- **雨图标**：只要天气码含雨就只画雨条、不带云；1/2/3 条对应小/中/大雨，每条断成两截、5px 粗。
- **OLED**：一块屏，I2C `SDA=6 / SCL=7`；每秒刷新。温湿度来自 roomled `/api/env`（30 秒轮询，mDNS 解析失败回退固定 IP）。
- **自动刷新时机**：开机、联网、跨天（0 点）、天气变化、网页 `/api/refresh`。
- **睡觉时间**：默认 22:00~07:00（跨零点，网页可改），窗口内只关 OLED 面板（SSD1306 DISPLAYOFF），水墨屏保持 hibernate，设备不深睡、WiFi 不断开，网页 / OTA / 环境数据整晚可用；到起床时间自动点亮 OLED。开机先等 NTP（≤15 秒）才能判断是否在窗口内。

## 5. roomled 关键实现

- **面板**：128×64 HUB75E，1/32 扫描，**E 线必接**；必须独立 5V 供电。
- **雷达**：LD2410，兼容 `F4F3F2F1` 与 `FDFCFBFA` 两种帧头，同时监听 UART 与 OUT 引脚。
- **亮度**：时间亮度曲线按档位映射，未同步时间时禁用，配置持久化到 NVS。
- **亮度硬上限 120**：`Settings.h` 的 `MAX_BRIGHTNESS = 120` 是唯一常量，`Settings::load()`、`Display::begin()/setBrightness()`、`WebService` 的 `/api/settings` 与时间表解析都在此处夹紧；网页滑杆与爆闪亮度最大档也只到 120。实测整机亮度 120 ≈ 5W、255 ≈ 10W，功率与发热都与亮度近似线性，**不要为了"更亮"把这个值调回 255**。
- **睡眠提醒**：静止 3 秒闭眼 → 30 秒进入稻草人计时 → 120 秒关屏，移动即重置。

## 6. 功耗要点（改动前先看这条）

整机功耗有两个大头，**WiFi 最大**，改动这两处会直接影响待机功耗：

| 因素 | 高功耗状态 | 优化后 | 差值 |
|---|---|---|---|
| **WiFi 射频** | `setSleep(false)`，射频常开 90~130mA | `setSleep(true)`，25~40mA | **−60~90mA** |
| **CPU** | 主循环空转，240MHz 满载 40~60mA | `loop` 末尾 `delay(5)`，10~15mA | −30~45mA |
| OLED（epaper） | 常亮 15~25mA | — | 显示常亮的功耗下限 |
| 墨水屏 | hibernate ≈0 | — | 仅刷新 9 秒时耗电 |
| **HUB75 亮度**（roomled） | 255 ≈ **10W** | 上限 120 ≈ **5W** | 常用 2 / 10 档约 0.1 / 0.2W |

- 两项都做完，实测从 **1.1W 降到约 0.3W**。
- `WiFiService::begin()` 的 `allowPowerSave` **默认 true**；只有对时序敏感的工程才显式传 `false`。
- 开启省电后单次 TCP 往返会增加 0~300ms（DTIM 周期），网页请求会略慢；**OTA 期间必须在 `onStart` 里临时 `setSleep(false)`，否则传输会慢 2~3 倍**，两个工程都已实现。
- 每个 `loop()` 末尾都要留 `delay(5)`，否则 CPU 空转，功耗和发热都会上升。
- roomled 的亮度是最直接的功耗旋钮：**亮度上限已固定为 120（约 5W）**，见 `Settings.h::MAX_BRIGHTNESS`；日常用 2~10 档只有 0.1~0.2W，全天全亮也建议按时间表压到低档。

## 7. 嵌入式注意事项

- ESP32-S3 可用 SRAM 有限，**禁止整屏 framebuffer** 与热路径动态分配。
- 避免使用 GPIO 19/20（USB）、43/44（UART0）、0/45/46（strapping）、26~37（Flash/PSRAM）。
- 3.3V 器件**严禁接 5V**：曾因 VCC/GND 接反击穿一块 OLED 面板。
- I2C 模块并联时注意地址冲突（常见 `0x3C`），必要时分总线。
- 主循环必须留 `delay()`，否则 CPU 满载、功耗与发热明显上升。
