# esp-app

基于 ESP32-S3 的两个桌面设备固件，共用一套底层服务库。

```
esp-app/
├── common/      # 共用底层：WiFi 配网、时间同步、HTTP 服务、设置持久化
├── epaper/      # 墨水屏日历 + 天气 + OLED 时间/环境显示
└── roomled/     # 128x64 HUB75 点阵屏氛围灯
```

两个工程都通过 PlatformIO 的 `symlink://../common` 引用底层库，互不依赖。

---

## epaper — 墨水屏日历

- **主屏**：4.2 寸黑白红三色墨水屏（YMC400300-042EABMFGN / SSD1683，400×300，驱动类 `GDEY042Z98`）
- **副屏**：0.96 寸 SSD1306 OLED（128×64，I2C）
- **主屏内容**：月历（今天红色胶囊）+ 底部三天天气预报（Open-Meteo，晴/云/雨/雪图标，雨用条数表示强度）
- **副屏内容**：时:分:秒 一行 + 温度/湿度（温湿度来自 roomled 的 `/api/env`）

| 功能 | 说明 |
|---|---|
| 整屏刷新 | 三色屏约 9.4 秒，刷新后自动 hibernate |
| 自动刷新 | 开机、联网、跨天 0 点、天气变化（15 分钟轮询）、网页手动 |
| OTA | ArduinoOTA，主机名 `epaper`，端口 3232 |

**接线**

| 信号 | 引脚 |
|---|---|
| EPD CS / DC / RST / BUSY | 15 / 16 / 17 / 18 |
| EPD SCK / MOSI | 13 / 14 |
| OLED SDA / SCL | 6 / 7 |
| 供电 | 3V3（**不可接 5V**） |

**命令**

```bash
# 编译
python3 -m platformio run -d epaper -e esp32s3

# USB 烧录（首次必须）
python3 -m platformio run -d epaper -e esp32s3 -t upload

# WiFi OTA（后续升级）
python3 -m platformio run -d epaper -e esp32s3-ota -t upload
```

---

## roomled — 点阵屏氛围灯

- **屏幕**：128×64 HUB75E 单板，1/32 扫描（需要 E 线）
- **传感器**：LD2410 人体存在雷达（UART + OUT 双通道）、AHT20+BMP280 温湿度气压（I2C）
- **功能**：多主题、时间亮度曲线、人体感应熄屏、睡眠提醒场景

| 信号 | 引脚 |
|---|---|
| HUB75 R1/G1/B1/R2/G2/B2 | 4 / 5 / 6 / 7 / 15 / 16 |
| HUB75 A/B/C/D/E | 18 / 8 / 3 / 42 / 21 |
| HUB75 CLK/LAT/OE | 41 / 40 / 2 |
| I2C SDA / SCL | 10 / 11 |
| LD2410 TX/RX | 见 `roomled/src/main.cpp` |

```bash
python3 -m platformio run -d roomled -e esp32s3 -t upload
```

> HUB75 面板必须使用独立 5V 电源（1.5~4A），**禁止**从 ESP32-S3 的 5V 引脚或 USB 取电。

> 亮度上限为 **120**（实测整机 120 ≈ 5W、255 ≈ 10W）。软件在配置解析、显示驱动、Web API 三处夹紧，网页滑杆与爆闪亮度最大档也只到 120；常用 2 / 10 档功耗约 0.1 / 0.2W。

---

## 共用层（common/）

| 文件 | 职责 |
|---|---|
| `WiFiService.h` | STA 连接 + 失败回退 AP 配网，mDNS |
| `TimeService.h` | ezTime 封装，NTP 同步与时区 |
| `HttpServer.h` | 统一 Web 服务与路由注册 |
| `CommonSettings.h` | NVS 读写封装 |

### 功耗要点

两项对整机功耗影响最大，**WiFi 排第一**：

| 因素 | 未优化 | 优化后 |
|---|---|---|
| WiFi 射频 | `setSleep(false)`，90~130mA | 默认 `setSleep(true)`，25~40mA |
| CPU | 主循环空转 40~60mA | `loop` 末尾 `delay(5)`，10~15mA |
| HUB75 亮度（roomled） | 255 ≈ 10W | 上限 120 ≈ 5W |

两项都做完，epaper 实测从 1.1W 降到约 0.3W。开启 WiFi 省电后请求会多 0~300ms，所以 OTA 期间会临时关闭省电。

## 许可证

MIT，见 [LICENSE](LICENSE)。
