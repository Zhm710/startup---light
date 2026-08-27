# ESP32 灯光 + 白噪音 Demo

第一版可行性原型：ESP32-S3 从 microSD 卡流式读取 4 个 PCM WAV 文件，通过 MAX98357A 和 8 Ω / 3 W 扬声器循环播放；每按一次按键，切换一组板载 RGB 颜色和白噪音。

## 固件行为

| 模式 | 板载 RGB | SD 卡根目录文件 |
| --- | --- | --- |
| 1（开机默认） | 橙色 | `/01_fire.wav` |
| 2 | 蓝色 | `/02_rain.wav` |
| 3 | 绿色 | `/03_forest.wav` |
| 4 | 紫色 | `/04_white.wav` |

- 每次确认到一次按键按下，模式前进一档；第 4 档后回到第 1 档。
- 按键采用内部上拉和 40 ms 非阻塞消抖，长按不会连续切换。
- 音频在对应 WAV 的 `data` 区域内循环，不会把文件尾部元数据当作声音。
- 固定数字音量为 25%，在 `src/main.cpp` 的 `Audio::kVolumePercent` 修改。
- SD 挂载、文件打开、WAV 格式、读取或 I2S 输出失败时停止声音，板载灯以红色闪烁。此时按键仍可切换下一档并重新尝试。

## 接线

以下 GPIO 分配是本 Demo 的固定配置：

### MAX98357A

| MAX98357A | ESP32-S3 | 说明 |
| --- | --- | --- |
| `VCC` | `5V` / `VBUS` | 仅在开发板由 USB 供电时使用其 5 V 引脚 |
| `GND` | `GND` | 所有模块必须共地 |
| `BCLK` | `GPIO5` | I2S 位时钟 |
| `LRC` | `GPIO6` | I2S 左右声道时钟，也可能标为 `WS` |
| `DIN` | `GPIO7` | I2S 音频数据 |
| `SD` | 不接 | 这是功放关断/声道选择脚，不是 SD 卡接口；图中模块默认 `(L+R)/2` |
| `GAIN` | 不接 | 使用图中模块标注的默认 9 dB 增益 |
| `SPK+`、`SPK-` | 扬声器两端 | 8 Ω / 3 W 扬声器直接接这两端 |

`SPK-` 不是地，扬声器任何一端都不能接 ESP32 的 `GND`。

### microSD SPI 模块

| microSD 模块 | ESP32-S3 |
| --- | --- |
| `CS` | `GPIO10` |
| `MOSI` | `GPIO11` |
| `SCK` | `GPIO12` |
| `MISO` | `GPIO13` |
| `GND` | `GND` |
| `VCC` | 见下方电压确认 |

用户照片只显示了蓝色模块背面，因此 `VCC` 电压仍是 `unknown`，上电前必须看正面元件：

- 正面有 `AMS1117-3.3` 等 3.3 V 稳压器、且商品说明写明支持 5 V：`VCC` 接开发板 `5V`。
- 没有稳压器的裸 microSD 转接板：`VCC` 只能接 `3V3`。
- 不确定时先拍正面或查商品规格，不能试错接 5 V；microSD 卡本体只承受 3.3 V。

固件把 SPI 时钟限制为 4 MHz，以提高面包板和杜邦线测试时的稳定性。

### 四脚轻触按键与板载 RGB

| 部件 | 接法 |
| --- | --- |
| 四脚轻触按键 | 一侧的任一脚接 `GPIO4`，对侧的任一脚接 `GND` |
| 板载 RGB | 无需外接；本版按 `GPIO48` 的 WS2812/NeoPixel 使用 |

四脚轻触按键同一侧的两个脚通常永久相通，应使用开关两侧的脚。固件使用 `INPUT_PULLUP`，无需外接上拉电阻。

`GPIO48` 仅对应 DevKitC-1 v1.0 类板；官方 v1.1 板载 RGB 改为 `GPIO38`。如果上电后只有声音、板载灯不亮，先确认开发板版本，再只修改 `src/main.cpp` 中的 `Pins::kRgb`，不要盲目改其他接线。

## SD 卡与音频准备

1. 建议使用 4–32 GB microSD 卡并格式化为 FAT32。
2. 把 4 个文件直接放在根目录，文件名必须与表格完全一致。
3. 文件统一为：`PCM WAV`、单声道、16-bit、32000 Hz。
4. 文件名只用英文、数字和下划线。

用 FFmpeg 转换示例：

```powershell
ffmpeg -i input.mp3 -ac 1 -ar 32000 -c:a pcm_s16le 01_fire.wav
```

其余三个文件只需替换输出文件名。该格式无需解码库，音频从 SD 流式读取。固件自有的采样缓冲为 1.5 KB，I2S 驱动另有约 8 KB DMA 缓冲。文件大小约为 3.84 MB/分钟。若素材首尾本身不连续，循环点仍可能发出轻微跳变，应预先把素材做成可循环音频。

## 编译

当前环境为 PlatformIO，目标暂按照片及既有工程推定为 ESP32-S3-N16R8 / DevKitC-1 兼容板：

```powershell
& 'C:\Users\hengm\.platformio\penv\Scripts\platformio.exe' run
```

2026-08-28 已使用 PlatformIO 6.1.19、espressif32 7.0.1、Arduino-ESP32 2.0.17 编译通过。精简版编译占用：RAM 20,816 B（6.4%），Flash 346,153 B（5.3%）。

本次没有烧录开发板，也没有执行实机测试。

## 建议上电顺序与验收

1. 断电完成接线，确认 MAX98357A 扬声器输出没有接地，确认 SD 模块 `VCC` 电压。
2. 只用 USB 给开发板供电；不要同时接另一路 5 V 电源。
3. 插入准备好的 SD 卡后再上电。
4. 先确认开机为橙灯并播放 `/01_fire.wav`。
5. 连续按动 20 次，每次必须只前进一档，颜色和声音保持一一对应。
6. 每个模式至少播放到一次文件末尾，确认能重新循环。
7. 删除或改名一个文件再上电，确认声音停止且红灯闪烁；恢复文件后重启复测。
8. 若出现异味、明显发热、USB 反复断开或开发板重启，立即断电检查。

## 当前证据与限制

| 项目 | 状态 | 说明 |
| --- | --- | --- |
| ESP32-S3-N16R8 标记 | `confirmed-inspection` | 来自此前开发板实物照片 |
| 板载 RGB 位于 GPIO48 | `inferred` | 与 DevKitC-1 v1.0 官方设计及现有最小测试代码一致，尚未在本固件实测 |
| MAX98357A 2.5–5.5 V、I2S、4–8 Ω | `confirmed-primary` / `confirmed-inspection` | 厂商资料与用户模块丝印一致 |
| microSD 模块 SPI 引脚 | `confirmed-inspection` | 背面丝印可见 `CS/SCK/MOSI/MISO/VCC/GND` |
| microSD 模块供电电压 | `unknown` | 缺少模块正面和具体商品规格 |
| 固件编译 | `passed` | 目标环境编译成功 |
| 实机声音、按键、循环和错误状态 | `not run` | 需要接线、烧录后验证 |

参考：[ESP32-S3-DevKitC-1 v1.0 用户指南](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.0.html)、[v1.1 用户指南](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)、[ESP32-S3 GPIO 资料](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-reference/peripherals/gpio.html)、[MAX98357A 官方产品页](https://www.analog.com/en/products/MAX98357A.html)。
