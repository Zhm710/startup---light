# 第一代硬件文件存档

2026-12-21 用户导出的圆形主板与 USB-C 副板资料，与 GEN1 sample2 样机固件一同保存。文件内容保持原样，原理图另从用户提供的 ZIP 中取出，便于直接查看。

| 板卡 | EDA 名称 | 文件目录 |
| --- | --- | --- |
| 圆形主板 | Board1 / Schematic1 / PCB1 | [mainboard](mainboard/) |
| USB-C 副板 | Board2 / Schematic2 / PCB1_1 | [daughterboard](daughterboard/) |

每个板卡目录均包含原理图 PDF、Gerber ZIP、BOM XLSX 和坐标 XLSX。主板原理图的两个图页属于 Schematic1。原始原理图压缩包保存在 [schematics](schematics/)。[manifest.json](manifest.json) 记录每个文件的字节数、SHA-256 和来源，可用来核对文件是否变化。

## 本次核对

- 七份输入文件均已复制，复制后逐字节一致。三个 ZIP 的 CRC 校验通过。
- 两份 BOM 及两份坐标 XLSX 均可读取。主板坐标有 100 条，副板有 12 条，包含焊盘等非贴装对象，不等同于实装数量。
- 最新原理图 ZIP 内含 Schematic1 与 Schematic2 两份 PDF，均已保留。
- sample2 固件通过 142 项主机断言和 ESP32-S3 编译。软件验证不代表实板功能验证。

## 使用范围

这是用户导出资料的版本存档，尚未完成新原理图 PDF 与所有制造文件的逐项电气一致性复核。原理图属于可阅读 PDF，未包含嘉立创 EDA 可编辑工程，因此本目录不能代替完整设计源文件备份。硬件供电、充电与切换测试尚未执行，具体状态见 [固件与测试说明](../../../docs/testing/GEN1_CN.md)。

副板 U20 的坐标标记为 SMD=No。下单匹配与装配预览时，确认每块副板包含一件 U20（C7507406），并确认 Type-C 触点和四个固定脚的焊接。
