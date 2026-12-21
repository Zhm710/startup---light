# Startup Light 第一代固件

当前工程对应 ESP32-S3 单触摸主板。请先看 [第一代固件与测试说明](docs/testing/GEN1_CN.md) 和 [参数配置](include/ProductConfig.h)。sample2 是全功能样机版。**短触开机或低电停机后接入 USB 会驱动马达，工厂马达测试也会产生实际输出。** USB 接入后解除低电衰减和停机限制，充电由硬件管理。电池参数是试验初值，尚未上板校准。独立供电复核、实物安全与功能测试完成前不作量产交付。

## 代码入口

在 VS Code 左侧展开 **include** 查看六个头文件。各模块直接在头文件中定义，主程序负责初始化硬件并调用这些模块。

| 文件 | 主要内容 |
| --- | --- |
| [src/main.cpp](src/main.cpp) | 从 setup 和 loop 开始看。这里连接触摸采样、串口、灯光、马达输出与设置保存 |
| [include/ProductConfig.h](include/ProductConfig.h) | 引脚、四首音乐及灯色、手势时长、实测参数和输出限制 |
| [include/Controls.h](include/Controls.h) | 触摸识别、情景切换、亮度音量、渐变和记忆编码 |
| [include/Playback.h](include/Playback.h) | 双声道 I²S 输出、曲目循环和左右声道测试音 |
| [include/Power.h](include/Power.h) | 电压滤波、低电停机与恢复、USB 和指示灯 |
| [include/Motor.h](include/Motor.h) | 正常模式和工厂测试的马达输出条件 |
| [include/Factory.h](include/Factory.h) | 串口诊断命令、测试时限和退出条件 |

[platformio.ini](platformio.ini) 指定 Arduino 框架和 ESP8266Audio 依赖。MP3 解码由 ESP8266Audio 提供。LittleFS、Preferences 和底层外设驱动随开发框架提供。

## 测试、音乐与硬件

- [台架测试说明](docs/testing/GEN1_CN.md) 记录构建命令、工厂测试入口和未验证事项。[本机测试](test/host.cpp) 可离线验证控制逻辑。
- [原曲清单](audio/README.md) 对应 audio/source-wav 下的 WAV。[音频转换工具](tools/encode_audio.py) 生成 data 下的四首 MP3。应用和音频分区分别构建，见 [分区表](partitions.csv)。
- 两板 Gerber、BOM、坐标表和原理图 PDF 见 [硬件存档（主板Gerber更新至2026-12-22）](hardware/gen1/2026-12-21/README.md)。主板CN2位置发生变化，旧坐标表待重新导出；副板未变。可编辑 EDA 工程尚未纳入该存档。本地交接记录位于 `work/pcb-design-handoff.md`，最新修订在最前面。
- VS Code 的[项目设置](.vscode/settings.json)隐藏 .pio 构建缓存和 tmp 临时目录。它们仍保留在本地。

## 旧版资料

旧三触摸 Demo 可在 Git 历史的 `e99a354` 中查看。本地历史说明位于 `docs/project/LEGACY_THREE_TOUCH_CN.md`，早期 KiCad 资料位于 `hardware/startup-light-controller/archive/`。旧版接线、供电和验证结果不适用于第一代单触摸主板。
