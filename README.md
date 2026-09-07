# ESP32 灯光 + 白噪音 Demo

ESP32-S3 从板载 Flash 的 LittleFS 分区读取 4 个 MP3，通过 MAX98357A 和
8 Ω / 3 W 扬声器循环播放。每按一次按键，切换一组板载 RGB 颜色和环境音。
本版本不再依赖 microSD 卡。

## 四种组合

| 模式 | 板载 RGB | Flash 文件 |
| --- | --- | --- |
| 1（开机默认） | 橙色 | `/cloud.mp3` |
| 2 | 蓝色 | `/lake.mp3` |
| 3 | 绿色 | `/meadow.mp3` |
| 4 | 紫色 | `/stillbay.mp3` |

- 按键使用内部上拉和 40 ms 非阻塞消抖，长按不会连续切换。
- 每个 MP3 播放结束后自动从头循环。
- LittleFS 挂载、文件缺失或解码启动失败时停止播放并闪烁红灯。
- 固定软件增益为 70%，由 `src/main.cpp` 中的 `AUDIO_GAIN` 控制。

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

### 按键与板载 RGB

| 部件 | 接法 |
| --- | --- |
| 四脚轻触按键 | 开关一侧接 `GPIO4`，对侧接 `GND` |
| 板载 RGB | 无需外接，本版使用 `GPIO48` |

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
| 固件构建 | `passed` | RAM 19,204 B；程序 448,237 B |
| LittleFS 镜像构建与烧录 | `passed` | 12,451,840 B 写入并通过哈希校验 |
| 实机挂载与首曲解码启动 | `passed` | 串口输出 `LittleFS: 9322496 / 12451840 bytes used` 和 `Mode 1: /cloud.mp3` |
| 实际扬声器声音 | `not run` | 烧录时只连接ESP32，未连接MAX98357A与扬声器 |
| 70%软件增益实机听感 | `not run` | 当前仅更新代码，需重新烧录并连接功放后验证 |
| 按键切换、四曲循环、故障灯 | `not run` | 需连接完整测试电路后验证 |

目标板由用户确认是 ESP32-S3 N16R8；当前 PlatformIO 使用
`esp32-s3-devkitc-1` 兼容定义、16 MB Flash与8 MB PSRAM配置。MP3解码使用固定
的官方 ESP8266Audio `2.0.0` 标签，以兼容 Arduino-ESP32 2.0.17 的旧I²S驱动。
