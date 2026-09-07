# SD 卡诊断记录（2026-09-06）

范围：USB 供电、SD-only 可行性测试；沿用现有模块与引脚。采用轻量固件调试及电路证据审查。
用户已授权测试分支与故障排查。目标是找出初始化失败的阶段；根因尚未确认，不能作为成品验证通过。

## 已执行检查

- `confirmed-inspection`：当前分支 `codex/sd-card-test`，源码基线提交 `d2b0f4d`。
- `confirmed-inspection`：COM7 是原有 CH343 设备；esptool 确认 MCU 为 ESP32-S3 rev 0.2，内置 8 MB PSRAM。
- `confirmed-inspection`：esptool `verify_flash` 对比 0x10000 处 329920 字节与原 SD 测试固件，返回 `digest matched`。操作只校验 Flash 并复位，未烧录新固件。
- `confirmed-inspection`：COM7 / 115200 在复位后再次捕获：

```text
[  1601][E][sd_diskio.cpp:806] sdcard_mount(): f_mount failed: (3) The physical drive cannot work
[  2110][E][sd_diskio.cpp:126] sdSelectCard(): Select Failed
```

## 代码检查与限制

- 当前映射 CS=10、MOSI=11、SCK=12、MISO=13，`SPI.begin(SCK, MISO, MOSI, CS)` 参数顺序正确。
- 本机 Arduino-ESP32 2.0.17 的 `sd_diskio.cpp` 已有 500 ms 选卡等待及 CMD0 前首次等待失败的兼容处理；卡初始化阶段固定使用 400 kHz。
- `(3)` 表示物理驱动器未就绪，`Select Failed` 表示选卡后的就绪检查失败。不能由这两个日志单独区分供电、线路、卡、模块或驱动时序，也不能证明文件系统正常。
- 发现诊断配置问题：原配置 `ARDUINO_USB_CDC_ON_BOOT=1` 将应用 `Serial` 输出路由至原生 USB，而连接的是 CH343 UART。库错误可以出现在 COM7，应用日志却不可见。
- 原配置也未启用详细日志，因此首次失败阶段的 `log_w` 等信息未显示。串口路由问题不是已确认的 SD 故障根因。

## 已运行的诊断配置

`platformio.ini` 新增 `sd-diagnostic`，沿用引脚与 SPI 频率，将 USB CDC 设为 0、日志等级设为 5。诊断模式还在 SPI 初始化前启用 MISO 弱上拉，分别采样 CS 高/低时的输入，再恢复原配置。默认环境不执行这段检查。

- 构建：`platformio run -e sd-diagnostic`，SUCCESS。
- 最新 RAM 19408 字节；Flash 程序 348921 字节。
- 用户确认后烧录到 COM7：SUCCESS，写入哈希校验通过。复位后采集 UART0 日志，应用日志恢复可见。
- 验收：COM7 出现 `Starting SD card test...` 和驱动的早期警告/错误；成功时绿灯与容量输出，失败时红闪及首个失败阶段日志。
- 不写测试文件、不格式化卡、不启用音频或网络。写入耐久、音频及电池测试不适用于本次诊断。

实际日志（GPIO 输入为逻辑电平采样，不是万用表电压测量）：

```text
SD pins: CS=10 SCK=12 MOSI=11 MISO=13
MISO with pull-up, CS HIGH: 0
MISO with pull-up, CS LOW: 0
Starting SD card test...
[  1639][W][sd_diskio.cpp:104] sdWait(): Wait Failed
[  1643][W][sd_diskio.cpp:512] ff_sd_initialize(): sdWait fail ignored, card initialize continues
[  1652][W][sd_diskio.cpp:516] ff_sd_initialize(): GO_IDLE_STATE failed
[  1659][E][sd_diskio.cpp:806] sdcard_mount(): f_mount failed: (3) The physical drive cannot work
[  2167][W][sd_diskio.cpp:104] sdWait(): Wait Failed
[  2171][E][sd_diskio.cpp:126] sdSelectCard(): Select Failed
SD card test FAILED
```

定位：失败在最初的 CMD0（GO_IDLE_STATE），尚未进入后续卡识别和 FAT 挂载读取。MISO 在两种 CS 状态下即使启用 ESP32 弱上拉也采样为低；不能据此单独断言模块损坏。

## 仍缺少的电路证据

模块输入要求为 5 V 是商家说明（`user-stated`）；实际 VCC、电平转换芯片型号、稳压输出、ESP32 端接线和导通均未测量。电路信息门为 `conditional`，不据此发布改板或旁路稳压器指示。

## MISO 断开对照：已执行

用户确认已按要求拔掉模块端 MISO；同一 COM7、固件与其他连接条件下复位采集：

```text
MISO with pull-up, CS HIGH: 1
MISO with pull-up, CS LOW: 1
[  1139][W][sd_diskio.cpp:174] sdCommand(): no token received
[  1252][W][sd_diskio.cpp:174] sdCommand(): no token received
[  1358][W][sd_diskio.cpp:174] sdCommand(): no token received
[  1463][E][sd_diskio.cpp:199] sdCommand(): Card Failed! cmd: 0x00
[  1469][W][sd_diskio.cpp:516] ff_sd_initialize(): GO_IDLE_STATE failed
[  1476][E][sd_diskio.cpp:806] sdcard_mount(): f_mount failed: (3) The physical drive cannot work
SD card test FAILED
```

`confirmed-inspection`：GPIO13 在外部路径断开后可以被内部弱上拉读为高；错误也从等待就绪失败转为收不到 CMD0 响应。这是断开数据回传后的预期现象。

`inferred`：先前低电平与接入的模块/线路路径有关；尚不能区分模块供电不足、缓冲器或卡输出状态、接错针脚、短路等。也不能仅由这次测试证明全部 GPIO、杜邦线或模块正常/损坏。

下一步补齐 ESP32 端实际针脚与六根线的照片证据，核对供电、CS、SCK、MOSI；拍照前断电并恢复 MISO。两种 CS 状态指软件驱动 GPIO10 的电平，模块 CS 引脚是否实际收到该电平仍未测量。

参考：[乐鑫故障排查（SD card mount fail / Serial not printing）](https://docs.espressif.com/projects/arduino-esp32/en/latest/troubleshooting.html)；本机 Arduino core 的 `HardwareSerial.h`、`esp32-hal-log.h`、`libraries/SD/src/sd_diskio.cpp`。

## 原始 SPI 命令诊断（2026-09-07）

目的：绕过 `SD.begin()` 和文件系统，按顺序发送只读初始化命令 `CMD0`、`CMD8`、`CMD58`、`CMD55`、`ACMD41`，记录每一步原始 R1/R7/OCR 响应，定位卡片与模块的 SPI 握手失败点。

验收值：`CMD0=0x01`；`CMD8=0x01` 且 R7 回显 `000001AA`；`CMD58<=0x01`；`CMD55=0x01`；`ACMD41` 在 100 次、约 1 秒内从 `0x01` 变为 `0x00`。任一步不符合即停止并闪烁红灯；全部通过亮绿灯。

- 固定引脚：CS=10、SCK=12、MOSI=11、MISO=13。
- 初始化时钟：400 kHz、SPI mode 0、MSB first。
- 安全边界：仅发送初始化和状态命令，不读取数据块、不写卡、不格式化。
- 构建：`platformio run -e sd-diagnostic`，SUCCESS；最终版本 RAM 19172 字节，Flash 292929 字节。
- 上传：CH343 恢复枚举为 COM7 后，`platformio run -e sd-diagnostic -t upload --upload-port COM7` 返回 SUCCESS，所有写入段哈希校验通过。

首次原始测试将选卡后的持续低电平误认为 CMD0 响应；增加“等待 0xFF”后发现卡在 CMD0 前持续忙。根据本机 Arduino-ESP32 驱动对同类情况的处理，最终版本在 CMD0 前忽略等待失败、有限重试 5 次，后续命令仍要求卡先返回 0xFF。

最终实机日志：

```text
SPI pins: CS=10 SCK=12 MOSI=11 MISO=13, clock=400000 Hz
Read-only raw SD SPI handshake
CMD0 attempt 1: R1=0x00 (expected 0x01)
CMD0 attempt 2: R1=0x00 (expected 0x01)
CMD0 attempt 3: R1=0x00 (expected 0x01)
CMD0 attempt 4: R1=0x00 (expected 0x01)
CMD0 attempt 5: R1=0x00 (expected 0x01)
RAW SD TEST FAILED
```

`confirmed-inspection`：最终诊断固件已在 ESP32-S3 rev 0.2 / COM7 实机运行；卡在 400 kHz 下连续五次未对 CMD0 返回规定的空闲状态 `0x01`，因此测试尚未进入 CMD8、CMD58、CMD55 或 ACMD41。

`inferred`：故障位于卡进入 SPI 模式的最早阶段，优先怀疑卡端实际 CS/MOSI/SCK、模块电平转换或 MISO 在片选有效时的返回路径。该结果不涉及 FAT32、分配单元大小或文件内容，也不能单独区分具体是哪一根线或哪颗器件。

`conflict`：此前 Arduino SD 库日志曾运行到 CMD55 并得到 `0x05`，而当前原始握手稳定停在 CMD0。两次测试的上电/复位状态及软件序列不同，现阶段不能把任一结果扩展为“卡损坏”或“模块损坏”的确定结论。

## SPI 兼容性矩阵（2026-09-07）

目的：验证 `CMD55=0x05` 是否由初始化时钟、命令 CRC 或命令之间释放片选造成。测试程序全程保持只读，不读取数据块、不写卡、不格式化。

变化：

- 对所有命令计算完整 CRC7；串口自检得到 CMD0=`0x95`、CMD8=`0x87`，与规定值一致。
- 分别在 400 kHz、200 kHz、100 kHz 下重新执行初始化。
- 每轮从 CMD0 开始，并在 CMD0、CMD8、CMD58、CMD55/ACMD41 期间持续保持 CS 为低。
- SD 路径均失败后，以 100 kHz 发送 CMD1 十次作为 MMC 行为提示；该项不替代 SD 初始化验收。

构建和上传：`sd-diagnostic` 构建 SUCCESS，RAM 19172 字节，Flash 293441 字节；上传 COM7 SUCCESS，所有写入段哈希校验通过。

实机结果：

```text
CRC self-check: CMD0=0x95 (95), CMD8=0x87 (87)

[SD init at 400000 Hz, CS held LOW]
CMD0=0x01, CMD8=0x01/R7=000001AA, CMD58=0x01/OCR=40FF8000
CMD55=0x05

[SD init at 200000 Hz, CS held LOW]
CMD0=0x01, CMD8=0x01/R7=000001AA, CMD58=0x01/OCR=40FF8000
CMD55=0x05

[SD init at 100000 Hz, CS held LOW]
CMD0=0x01, CMD8=0x01/R7=000001AA, CMD58=0x01/OCR=40FF8000
CMD55=0x05

[CMD1 fallback at 100000 Hz]
CMD0=0x01
CMD1 #1..#10=0x01

COMPATIBILITY TEST FAILED
```

`confirmed-inspection`：CMD0、CMD8、CMD58 在三档频率均正确；CMD55 在三档频率均稳定返回 `0x05`。降低时钟、保持片选以及为全部命令提供正确 CRC 都未改变故障。CMD1 在约 100 ms 内保持空闲状态，未完成 MMC 初始化。

`confirmed-primary`：本机 Arduino-ESP32 2.0.17 的 `sd_diskio.cpp` 初始化顺序同样是 CMD0、CMD59、CMD8、CMD58、CMD55/ACMD41；因此 CMD58 位于 CMD55 前不是本诊断程序独有的异常顺序。

`inferred`：现有证据更偏向卡片 SPI 模式兼容性或 SD 模块信号路径问题，而非 FAT32、文件内容、SPI 初始化频率或当前片选时序。电脑能读卡仅验证电脑所用接口路径，不能单独验证该卡的 SPI 模式。

下一步最小隔离测试：保持 ESP32、代码和接线不变，只换一张已知正常且不超过 32 GB 的不同品牌 microSD 卡；若仍在 CMD55 返回 `0x05`，再换 3.3 V 原生 SD 模块。未经替换对照，根因仍为 `unknown`。
