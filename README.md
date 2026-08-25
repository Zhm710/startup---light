# ESP32-S3 WS2812B Light Project

这是一个 VS Code + PlatformIO 工程。目前只包含安全的编译/串口骨架，外接灯带输出尚未启用，也没有执行过固件烧录。

## 当前识别结果

| ID | 物品 | 状态 | 已知信息 | 尚待确认 |
| --- | --- | --- | --- | --- |
| `MOD-ESP32-01` | ESP32-S3 开发板 | `inferred` | 模组外壳可见 `ESP32-S3-N16R8`；外形和排针与 ESP32-S3-DevKitC-1 类兼容板相符 | 开发板背面、精确品牌/型号、USB 接口用途、实际 COM 口 |
| `MOD-LED-01` | BTF-LIGHTING WS2812B 灯带 | `confirmed-inspection` | 5 V、1 米、30 灯/米、9 W、IP30；红线 VCC、白线 GND、绿线 DATA | 灯带输入端方向标记、接头/裸线照片、外置 5 V 电源规格 |

## 当前工程边界

- 成熟度：可行性准备阶段。
- 编译环境：暂用 `esp32-s3-devkitc-1`，并按 N16R8 配置 16 MB Flash 与 8 MB OPI PSRAM。
- 固件行为：只输出串口状态，不驱动外接灯带。
- 上传状态：`not run`。没有确认串口和接线前不得烧录。
- 物理测试：`not run`。

## 编译

在 VS Code 左侧打开 PlatformIO，选择 `Project Tasks` → `esp32-s3-n16r8-provisional` → `General` → `Build`。

也可以在项目终端运行：

```powershell
& 'C:\Users\hengm\.platformio\penv\Scripts\platformio.exe' run
```

## 供电安全

灯带标签标称 9 W，因此满载电流约为 `9 W / 5 V = 1.8 A`。不要从 ESP32 开发板的 3.3 V 引脚或 USB 供电路径给整条灯带供电。最终连接前需要确认独立、稳压的 5 V 电源容量，并让灯带电源地与 ESP32 地共地。

数据线引脚、电平转换、串联电阻和电源端电容将在开发板及电源信息确认后确定；当前文档不构成最终接线图。

## 下一步确认

1. 提供开发板背面正对、清晰照片，或购买链接/精确型号。
2. 提供灯带接头和箭头/`DIN` 标记的清晰照片。
3. 说明现有 5 V 电源的铭牌输出（例如 `5 V 2 A`、`5 V 3 A`）。
4. 说明期望灯效：常亮颜色、流水、渐变，还是由按键/电脑控制。

