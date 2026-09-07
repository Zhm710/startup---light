# 版本变更记录

## 当前最终版（2026-09-07）

- 移除运行时对 microSD 读卡器和 SPI SD 初始化的依赖。
- 保留原始 WAV 作为 Git LFS 源文件，不直接写入ESP32。
- 将四段 WAV 转换为单声道、32 kHz、96 kbit/s MP3。
- 将 `cloud.mp3`、`lake.mp3`、`meadow.mp3`、`stillbay.mp3` 写入板载
  Flash 的 LittleFS 分区。
- 使用4 MiB程序分区和约11.88 MiB LittleFS分区；取消OTA双程序分区，
  后续通过USB更新固件。
- 使用 ESP8266Audio 2.0.0 解码MP3，通过 GPIO5、GPIO6、GPIO7连接
  MAX98357A的 BCLK、LRC、DIN。
- 开机默认播放第一组；GPIO4按键每按一次切换下一组，第四组后回到第一组。
- 读取、文件或解码启动失败时停止音频并闪烁红灯。
- 软件输出增益由25%提高到70%。MAX98357A模块的硬件GAIN脚仍保持不接。

## 验证状态

- 四个MP3合计9,293,184字节，LittleFS实机报告已用9,322,496 / 12,451,840字节。
- LittleFS镜像、分区表和25%增益固件已在ESP32-S3 N16R8上成功烧录并通过哈希校验。
- 实机串口已确认LittleFS挂载和 `/cloud.mp3` 解码启动。
- 70%增益代码需要重新烧录后验证；功放、扬声器、按键及四曲完整循环尚未实测。
