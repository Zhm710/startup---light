# ESP32-S3 WS2812B Light Project

这是一个 VS Code + PlatformIO 工程。目前包含一个最小化的 WS2812B 可行性测试：GPIO18 只控制第 1 颗灯，每秒依次切换红、绿、蓝，其余 29 颗保持熄灭。

## 当前识别结果

| ID | 物品 | 状态 | 已知信息 | 尚待确认 |
| --- | --- | --- | --- | --- |
| `MOD-ESP32-01` | ESP32-S3 开发板 | `inferred` | 模组外壳可见 `ESP32-S3-N16R8`；外形和排针与 ESP32-S3-DevKitC-1 类兼容板相符 | 开发板背面、精确品牌/型号、USB 接口用途、实际 COM 口 |
| `MOD-LED-01` | BTF-LIGHTING WS2812B 灯带 | `confirmed-inspection` | 5 V、1 米、30 灯/米、9 W、IP30；红线 VCC、白线 GND、绿线 DATA | 确认当前接头确为 `DIN` 输入端、确认 5 V 供电路径 |

## 当前工程边界

- 成熟度：可行性准备阶段。
- 编译环境：暂用 `esp32-s3-devkitc-1`，并按 N16R8 配置 16 MB Flash 与 8 MB OPI PSRAM。
- 固件行为：第 1 颗灯以低亮度每秒切换红、绿、蓝；GPIO18；其余灯保持熄灭。
- 上一版上传状态：`passed`。2026-08-25 通过 CH343 `COM17` 烧录提交 `0bd7245` 对应固件；esptool 写入后哈希校验通过并完成硬复位。
- 当前最小化源码：尚未烧录。
- 目标识别：`confirmed-inspection`。esptool 识别到 ESP32-S3 rev 0.2 与 8 MB 嵌入式 PSRAM。
- 串口观察：`inconclusive`。CH343 `COM17` 未收到日志；当前构建启用了原生 USB CDC，不能据此判定程序未运行。
- 灯带物理测试：`failed`。2026-08-25 烧录后用户观察为“完全不亮”；当前优先排查灯带 5 V 供电、共地和 `DIN` 端接线，尚不能归因于代码。

## 可行性测试验收标准

- `TEST-LED-01`：只有最靠近 `DIN` 的第 1 颗灯点亮，其余灯保持熄灭。
- `TEST-LED-02`：第 1 颗灯每秒依次切换为红、绿、蓝。
- `TEST-LED-03`：开发板不反复重启，电线、接头和开发板不明显发热。
- 停止条件：出现异味、异常发热、USB 反复断开、开发板重启或灯带随机闪烁时立即断电。

## 编译

在 VS Code 左侧打开 PlatformIO，选择 `Project Tasks` → `esp32-s3-n16r8-provisional` → `General` → `Build`。

也可以在项目终端运行：

```powershell
& 'C:\Users\hengm\.platformio\penv\Scripts\platformio.exe' run
```

## 供电安全

灯带标签标称 9 W，因此整条满载电流约为 `9 W / 5 V = 1.8 A`。不要从 ESP32 的 3.3 V 引脚给灯带供电。当前测试通过软件限制为低亮度、一次仅一颗灯，但开发板 5 V 引脚是否能由 USB 安全输出仍取决于精确板型和电源路径。

GPIO18 数据线必须接灯带的 `DIN` 输入端，并且灯带 GND 与 ESP32 GND 必须共地。建议在 GPIO18 与绿色数据线之间串联 330–470 Ω 电阻；若出现随机颜色或闪烁，再增加 5 V 逻辑电平转换器。当前文档仅用于受限测试，不构成最终接线图。

## 下一步确认

1. 确认绿色数据线连接的是箭头起点/`DIN` 端，而不是 `DO` 端。
2. 确认红线和白线当前分别接到哪里。
3. 用 USB 连接开发板后重新识别串口，再明确授权烧录。
