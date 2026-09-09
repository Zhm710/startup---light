---
title: Startup Light 工程文档索引
updated: 2026-09-07
---

# Startup Light 工程文档索引

本项目的工程总结按“项目事实”和“可复用方法”分开维护，避免具体故障记录与通用经验相互混淆。

## 项目复盘

[Startup Light 项目工程复盘](docs/project/STARTUP_LIGHT_PROJECT_RETROSPECTIVE_CN.md)

包含：

- 产品目标、当前边界和四组灯光/白噪音；
- ESP32-S3 N16R8、WS2812 灯环、MAX98357A、8 Ω / 3 W 扬声器等参数；
- 引脚、软件依赖、Flash 分区和音频容量；
- VIN 虚电压、D26 和 `IN-OUT` 0 Ω 路径；
- SD 卡 SPI 初始化测试、原始命令响应和证据边界；
- 从 SD + WAV 改为 LittleFS + MP3 的架构决策；
- 当前验证状态、风险与产品化待办。

## 通用方法

[ESP32 供电与 SD/SPI 分层排障方法](docs/methodology/ESP32_POWER_AND_SD_DEBUGGING_CN.md)

包含：

- 证据等级与工程结论写法；
- 空载电压、源阻抗、带载坍塌与 0 Ω 配置件；
- SD 的供电 → 物理 → SPI → 命令 → 块设备 → FAT → 文件分层；
- CMD0、CMD8、CMD58、CMD55、ACMD41 的作用；
- SPI 频率、CRC、上电时钟、MISO 隔离和 A/B 测试；
- 何时继续查根因，何时通过架构简化止损。

## 原理图证据

- [YD-ESP32-S3-SCH-V1.4 原理图 PDF](docs/hardware/YD-ESP32-S3-SCH-V1.4.pdf)
- [完整原理图 PNG](docs/images/yd-esp32-s3-sch-v1.4-full.png)
- [VIN、D26 与 IN-OUT 0Ω 局部图](docs/images/vin-d26-in-out-detail.png)

## 阅读顺序

第一次了解本项目时先读“项目复盘”；遇到相似 ESP32 供电或 SD 初始化问题时直接查“通用方法”。原理图文件作为一手证据保留，不用文字转述替代。
