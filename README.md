# ESP32 灯光 + 白噪音 Demo

VIN供电与SD卡SPI排障复盘见 [ENGINEERING_NOTES.md](ENGINEERING_NOTES.md)。

ESP32-S3 从板载 Flash 的 LittleFS 分区读取 4 个 MP3，通过 MAX98357A 和
8 Ω / 3 W 扬声器循环播放。三个电容触控键分别调节灯环亮度、播放音量和
声光组合；5 V 减速马达随整机上电恒速运行。本版本不再依赖 microSD 卡。

## 四种组合

| 模式 | RGB 灯环 | Flash 文件 |
| --- | --- | --- |
| 1（开机默认） | 橙色 | `/cloud.mp3` |
| 2 | 蓝色 | `/lake.mp3` |
| 3 | 绿色 | `/meadow.mp3` |
| 4 | 紫色 | `/stillbay.mp3` |

- GPIO1、GPIO2、GPIO8 使用 ESP32-S3 原生电容触摸检测；上电1秒后自动校准，校准时不要触摸感应片。
- 每个触控键只在一次触摸的按下沿切换一次，持续按住不会连续切换。
- 亮度为25/80/180（满量程255），开机默认中档80。
- 音量为35%/70%/100%，开机默认中档70%。
- 每个 MP3 播放结束后自动从头循环。
- LittleFS 挂载、文件缺失或解码启动失败时停止播放并闪烁红灯。

## 接线

### MAX98357A

| MAX98357A | ESP32-S3 |
| --- | --- |
| `VCC` | `VIN/5V` |
| `GND` | `GND` |
| `BCLK` | `GPIO5` |
| `LRC` / `WS` | `GPIO6` |
| `DIN` | `GPIO7` |
| `SD` | 不接 |
| `GAIN` | 不接，使用模块默认增益 |
| `SPK+`、`SPK-` | 8 Ω / 3 W 扬声器两端 |

`SPK-` 不是地，扬声器任何一端都不能接 ESP32 的 `GND`。VIN 作为5V输出
仅适用于开发板由USB供电且板上 `IN-OUT` 0 Ω连接已接通的当前硬件状态；不要
同时从外部向VIN输入另一路5V。

### 电容触控与 RGB 灯环

| 部件 | 接法 |
| --- | --- |
| 亮度触摸片 | `GPIO1` |
| 音量触摸片 | `GPIO2` |
| 声光组合触摸片 | `GPIO8` |
| 灯环 `S` | `GPIO18`，建议串联330–470 Ω电阻 |
| 灯环 `V` | 3.3–5.5 V电源正极；本Demo建议使用5 V |
| 灯环 `G` | `GND`，必须与ESP32共地 |

灯环为 `HS-F12PA`，共12颗WS2812RGB灯珠，使用一根串行信号线。
程序使用 `NEO_GRB + NEO_KHZ800`，全环同步显示颜色。三个感应片分别使用
一根尽量短的导线直接连接ESP32-S3；感应片之间留出间距，不要接5 V或GND。
不要在带电状态下插拔灯环。

### 5 V减速马达与电源

马达固定全速且上电即转，因此不占用GPIO，也不需要写入固件控制：

| 部件 | 接法 |
| --- | --- |
| 电源模块5 V输出 | 分别接ESP32 `VIN`、MAX98357A `VCC`、灯环 `V`、马达正极 |
| 电源模块GND | 分别接ESP32、功放、灯环和马达负极，所有模块共地 |
| 马达两端 | 并联100 nF陶瓷电容，电容无极性 |
| 马达续流二极管 | 反向并联；阴极（有色环端）接马达正极，阳极接马达负极 |
| 5 V总线附近 | 建议并联470–1000 µF、耐压不低于10 V的电解电容 |

马达和音频功放从5 V输出端分别走线，避免马达电流经过ESP32或功放的细地线。
“5 V、300 rpm”不能确定堵转电流；接入最终电源模块前必须确认马达堵转电流，
并保证马达、灯环、功放和ESP32同时工作的峰值总电流低于电源模块额定输出。

## 内部 Flash 文件

`data/` 中保存用于烧录的单声道 MP3：

```text
data/
├─ cloud.mp3
├─ lake.mp3
├─ meadow.mp3
└─ stillbay.mp3
```

四个文件合计 9,293,184 字节。`partitions.csv` 取消 OTA 双分区，分配：

- 程序分区：4,194,304 字节；
- LittleFS：12,451,840 字节；
- 当前实机挂载报告：已用 9,322,496 字节。

源 WAV 由 Git LFS 保存在 `audio/source-wav/`。运行时 MP3 建议保持单声道、
32 kHz、96 kbit/s。文件名区分大小写。

## 构建与烧录

```powershell
& 'C:\Users\hengm\.platformio\penv\Scripts\platformio.exe' run
& 'C:\Users\hengm\.platformio\penv\Scripts\platformio.exe' run --target upload --upload-port COM7
& 'C:\Users\hengm\.platformio\penv\Scripts\platformio.exe' run --target uploadfs --upload-port COM7
```

固件和音频分区分别烧录。`uploadfs` 会整体覆盖 LittleFS 音频分区；程序使用
`LittleFS.begin(false)`，挂载失败时不会自动格式化并清空音频。取消 OTA 后，
固件更新通过 USB 进行。

## 当前验证证据

| 项目 | 状态 | 证据 |
| --- | --- | --- |
| 四个 MP3 从 SD 复制 | `passed` | 源文件与工作区副本 SHA-256 一致 |
| 固件构建 | `passed` | 三触控版本：RAM 19,540 B；程序 455,157 B |
| LittleFS 镜像构建与烧录 | `passed` | 12,451,840 B 写入并通过哈希校验 |
| 实机挂载与首曲解码启动 | `passed` | 串口输出 `LittleFS: 9322496 / 12451840 bytes used` 和 `Mode 1: /cloud.mp3` |
| 实际扬声器声音 | `not run` | 烧录时只连接ESP32，未连接MAX98357A与扬声器 |
| 旧版100%软件增益固件烧录 | `passed` | 固件已写入COM7并通过哈希校验 |
| 三档音量、三档亮度、三触控 | `not run` | 需烧录并结合实际外壳校准触摸灵敏度 |
| 马达、灯环、功放同时工作 | `not run` | 需先确认堵转电流，再验证5 V压降、重启、噪声和温升 |
| 12灯灯环、四曲循环、故障灯 | `not run` | 需连接完整测试电路后验证 |

目标板由用户确认是 ESP32-S3 N16R8；当前 PlatformIO 使用
`esp32-s3-devkitc-1` 兼容定义、16 MB Flash与8 MB PSRAM配置。MP3解码使用固定
的官方 ESP8266Audio `2.0.0` 标签，以兼容 Arduino-ESP32 2.0.17 的旧I²S驱动。
