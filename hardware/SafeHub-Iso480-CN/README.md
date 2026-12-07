# SafeHub-Iso480-CN Rev 1.0（CK-LAB 极致低价国产隔离版）

> [!CAUTION]
> **⚠️ 作者未打板 / 未实测声明**：本工程仅通过 KiCad 10 严格 ERC（`0` 违规）与 DRC（`0` 违规、`0` 一致性差异、`0` 隔离栅栏违规）静态校验，**作者从未打板制造或通电实测实物**。复刻前请自行核对封装、BOM 与耐压间距，首次上电严禁直连主力电脑！配套固件（目标 `BOARD_SAFEHUB_ISO480_CN`，支持 `INA3221` 空贴降级，同样未真机实测）见 [`../../firmware/safehub_ch32v003/`](../../firmware/safehub_ch32v003/)，淘宝实时核价记录见 [`../../docs/bom_audit/SafeHub_Iso480_CN_Taobao_Cost_Audit.md`](../../docs/bom_audit/SafeHub_Iso480_CN_Taobao_Cost_Audit.md)，总项目说明见 [根目录 README](../../README.md)。

面向嵌入式开发者、PCB 工程师、创客及高校实验室的 **4 口 USB 2.0（480Mbps 高速）电气隔离安全型 Hub —— 极致低价国产方案**。

在保留**完整 480Mbps 电气隔离、2W 辅助隔离供电、独立 VBUS 断开（仅保留数据通信）、真防电源倒灌、单口独立限流、双 `INA3221` 实时电流/电压遥测、`CH32V003` 故障锁存与 `WS2812B` RGB 状态灯**等核心卖点的前提下，采用全国产/高性价比易焊封装（`TSSOP-20 / SSOP-28 / SOT-23 / SC-70 / SO-8`，告别 `2×2mm` HotRod QFN），**将单板 BOM 物料成本从旗舰版 ~¥195–210 压降至 ~¥60–68（若选配不贴 `2× INA3221` 更可低至 ~¥52！）**。

---

## 1. 整板物理尺寸与机械参数

| 参数项 | 数值 | 说明 |
| :--- | :--- | :--- |
| **PCB 外形尺寸** | **`138.0 × 96.0 × 1.6 mm`** | 四角圆角 `R = 3.0 mm`，与旗舰版 `SafeHub-Iso480` 共用同一外壳孔位 |
| **整板装配最大高度** | **`~14.5 – 15.0 mm`** | PCB `1.6 mm` + 最高件 `J2` USB-B（`~10.9 mm`）/ `PS1` `B0505S-2WR3`（`10.16 mm`）+ 背面 THT 焊脚余量 `~2.0 mm` |
| **层数与工艺** | **4 层板（JLCPCB `JLC04161H-3313` 1.6mm）** | 沉金（ENIG）或无铅喷锡（HASL-LF）均可，**100% 单面顶层贴片（Top SMD = 196 颗，Bottom SMD = 0 颗）** |
| **安装孔** | **4× M3 非金属化隔离孔（NPTH `Ø3.2 mm`）** | 位于 `(5, 5)`、`(133, 5)`、`(5, 91)`、`(133, 91)` mm，**不接 `GND1` 也不接 `GND`**，杜绝螺丝桥接隔离障 |
| **隔离槽与铜面净距** | **3 条 `2.0 mm` 铣槽 + `7.4 mm` 铜面隔离带** | 跨障仅 `T1`（`H1102N`，焊盘净距 `7.25 mm`）与 `PS1`（`B0505S-2WR3`，Pin 2–4 焊盘净距 `3.58 mm`） |

---

## 2. 旗舰版 vs 国产低价版核心对比

| 模块 | 旗舰版 `SafeHub-Iso480` | **国产低价版 `SafeHub-Iso480-CN`（本工程）** | 成本/性能差异说明 |
| :--- | :--- | :--- | :--- |
| **480M USB 隔离** | `TI ISOUSB211DPR`（5.7kVrms 加强隔离，8.2mm） | **`2× 沁恒 WCH CH318T` + `1× H1102N` 网变** | **1.5kVrms 基本/功能隔离**，7.25mm 焊盘净距，内置 20MHz 晶振，BOM 省 ~¥18 |
| **2W 辅助隔离电源** | `H0505S-2WR3`（6kVDC，SIP-7） | **`Mornsun B0505S-2WR3`**（1.5kVDC，SIP-7） | 含 `BZT52C5V6` 稳压管 + `470Ω` 预载防止空载飘高，BOM 省 ~¥8 |
| **4 口 USB 2.0 Hub** | `Microchip USB2514B-AEZC`（Multi-TT，QFN-36） | **`汤铭 Terminus FE1.1S`**（STT，SSOP-28） | 极易手工焊接，内置 5V→3.3V / 1.8V LDO，12MHz 晶振，BOM 省 ~¥10 |
| **主输入 5V/5A 切换** | `TPS259470LRPWR`（HotRod QFN） | **`AO4407A`（13mΩ SO-8 PMOS）+ `2N7002` + `5A` 保险丝 + `SMBJ6.0A`** | 4A 压降仅 `~52mV`（远优于肖特基），外接 DC 插入自动关断辅助 2W |
| **单口限流 + 防倒灌** | `4× TPS259470LRPWR`（28V 耐压 OVP） | **`4× SY6280AAAC`（1.45A 限流）+ `4× LM66100DCKR`（理想二极管防倒灌）** | `LM66100` `2µs` 关断、`<0.5µA` 反漏电流 + `ST` 状态脚；**注意耐压限制见下方安全声明** |
| **数据线保护** | `4× TPD2S703-Q1`（18V 直流 OVP） | **`5× USBLC6-2SC6` + `4× ACM2012-900` + `10Ω` 串联阻尼** | 15kV IEC ESD + 90Ω 共模滤波；**注意无 18V 持续直流耐压** |
| **遥测与主控** | `2× INA3221` + `CH32V003F4P6` + `5× WS2812B` | **完整保留！**（可按需 DNP `INA3221` 再省 ¥15） | 支持实时电压/电流监控、软件过流锁存、按键恢复与 RGB 指示 |
| **估算单板 BOM** | ~¥195–210 | **~¥67.75（全贴） / ~¥52.75（省去 INA3221）** | **降本约 65%–74%** |

> [!WARNING]
> **诚实工程与安全边界声明（必读）**
> 1. **隔离耐压等级**：本版为 **1.5kVrms（`H1102N`）/ 1.5kVDC（`B0505S-2WR3`）基本/功能电气隔离**，适用于消除开发板地环路、电机/电源共地干扰、常规 5V–48V 直流实验保护；**严禁用于 220VAC 市电/医疗人身安全加强隔离场景**（此类场景请选用旗舰版 `SafeHub-Iso480` 或专业认证设备）。
> 2. **端口过压上限**：`LM66100DCKR` 与 `SY6280AAAC` 工作电压上限为 **5.5V（绝对最大 6.0V）**，每口已配 `SMAJ5.0A` 400W TVS 抑制瞬态浪涌，但**不具备持续 12V/24V 误接耐压**；`USBLC6-2SC6` 为高速 ESD 阵列，**不能承受 12V/24V 直流长期反灌到 D+/D-**。
> 3. **首次故障验证规范**：首次上电及短路/倒灌测试务必使用**限流台式电源（先限流 0.5A）与测试夹具**，确认正常后再连接主力电脑。

---

## 3. 已验证的关键芯片与电路亮点

全部核心器件引脚与外围均对照官方原厂 PDF 逐脚核实：

- **`WCH CH318T`（`U11` 上位机 / `U12` 下位机，`TSSOP-20`，LCSC `C42387966`）**
  - 原厂 `CH318DS1 V1.1` 明确要求 **`20 MHz` 晶振**（`Y2`/`Y3`）+ `4.7MΩ` 并联反馈电阻 + `XO` 端 `30pF` 负载电容。
  - 原边 `U11`：`Pin 13 (LED/MODE)` 通过 `5.1kΩ` 上拉至 `PRI_3V3`（上位机模式），并带 `HOST_LINK_GRN`（`D7`）绿色联机灯；由 `U10` **`AMS1117-3.3`（1A SOT-223）** 独立供电（满足 WCH 手册 `≥500mA` 建议）。
  - 副边 `U12`：`Pin 13 (LED/MODE)` 通过 `5.1kΩ` 下拉至 `GND`（下位机模式）；由 `U3` **`TLV62569DBVR`（2A 3.318V Buck）** 供电；其 1# 下行口（`Pin 6 DMU / Pin 7 DPU`）直连 `FE1.1S` 上行口。
  - 单网变隔离：按 WCH 手册第 8 页同板隔离说明，仅需 **1 颗 `H1102N`（`T1`，绕组 1：`Pin 1/3 ↔ Pin 16/14`）**，中心抽头与闲置绕组 2 全部悬空。
- **`Terminus FE1.1S`（`U4`，`SSOP-28`，LCSC `C9359`）**
  - `BUSJ (Pin 19) = 1`（`10kΩ` 上拉至 `HUB_3V3`，**自供电模式**），`REXT (Pin 14) = 2.7kΩ ±1%`，`12 MHz` 晶振（`Y1`）。
  - 内部 `VD33_O (Pin 21) ↔ VD33 (Pin 13)` 与 `VD18_O (Pin 12) ↔ VD18 (Pin 28)` 各自独立 `10µF + 100nF` 退耦，**严禁与外部 `TLV62569` `+3V3` 短接**。
- **`SY6280AAAC` + `LM66100DCKR` 双级保护（每口 + Aux 辅助路共 5 组）**
  - 下行端口：`R_SET = 4.7kΩ 1%` → **`I_LIM = 6800 / 4700 ≈ 1.45A`**（安全低于 `LM66100` `1.5A` 连续额定值）。
  - 辅助 2W 路：`R_SET = 18.0kΩ 1%` → **`I_LIM ≈ 378mA`**（保护 `B0505S-2WR3` `400mA` 上限）。
  - 针对 `SY6280AAAC` 关断无内部泄放的特性，中间节点 `V_LIM` 增加 **`10kΩ` 泄放电阻（`R{p}08` / `R8`）**，确保按下 VBUS 断开键后 `<30ms` 跌至 `0V`，使 `LM66100`（`~CE` 直连 `VOUT`，TI 图 13 反向阻断接法）可靠关断并拉低 `ST` 报警脚。
- **零压降双电源自动优先切换（`J1` 5V/5A vs `PS1` 2W）**
  - 插入外部 5V DC 时，`R1 (4.7k) / R2 (10k)` 分压得 `3.4V`，同时导通 `Q3`（拉低 `AO4407A` 栅极 → `13mΩ` 低阻导通）与 `Q1`（拉低 `U5 SY6280` `EN` → 切断辅助 2W）。
  - 拔掉外部 DC 时，`Q3` 截止、`AO4407A` 栅极被 `R3` 上拉关断（体二极管方向 `J1 → BUS`，**零电流倒灌出空载 DC 座**），`Q1` 截止、自动无缝切回 `B0505S-2WR3` 隔离 2W 供电。

---

## 4. `CH32V003F4P6` 引脚分配与 SWIO 烧录口

**烧录/调试排针 `J3`（4-Pin 2.54mm，正面丝印自左向右已核验）：**

| 引脚 | 丝印 | 网络 | 说明 |
| :---: | :---: | :--- | :--- |
| **1** | **`3V3`** | `+3V3` | 副边隔离 3.3V 参考电源 |
| **2** | **`GND`** | `GND` | 副边隔离地（**使用 WCH-LinkE 烧录时请勿同时带高压地环路测试**） |
| **3** | **`SWIO`** | `MCU_SWIO` | `CH32V003` Pin 18（`PD1`）单线调试烧录 |
| **4** | **`TX`** | `MCU_UART_TX` | `CH32V003` Pin 2（`PD5`）串口遥测日志输出 |

**`CH32V003F4P6`（`U8`，`TSSOP-20`）完整引脚表：**
- **I2C 遥测总线**：`PC1 (Pin 11) = SDA`，`PC2 (Pin 12) = SCL`（接 `U6 INA3221 @ 0x40` [Port 1–3] 与 `U7 INA3221 @ 0x41` [Port 4 / 总线 `20mΩ` 分流 / 外部 DC 电压检测]）
- **WS2812B 灯链**：`PC0 (Pin 10) = LED_DATA_3V3` → `U9 (74AHCT1G125)` 升压 5V → `330Ω` → `D5 (SYS)` → `D103..D403 (P1..P4)`
- **4 路 VBUS 开关控制（高有效，默认 `100kΩ` 下拉关闭）**：`PC3 (13)=EN1`、`PC4 (14)=EN2`、`PC5 (15)=EN3`、`PC6 (16)=EN4`
- **4 路独立按键（低有效，带 `10kΩ` + `100nF` RC 消抖）**：`PC7 (17)=BTN1`、`PD2 (19)=BTN2`、`PD3 (20)=BTN3`、`PD0 (8)=BTN4`
- **4 路 `LM66100.ST` 倒灌/关断硬件标志（低有效开漏）**：`PD4 (1)=FLT1`、`PD6 (3)=FLT2`、`PA1 (5)=FLT3`、`PA2 (6)=FLT4`

**建议固件 LED 配色（已印在背面丝印）：**
- **绿灯（GRN）**：正常供电工作
- **蓝灯（BLU）**：独立 VBUS 断开模式（仅保留数据通信，无外接倒灌）
- **黄灯（YEL）**：检测到外部电源电压或倒灌（`LM66100.ST = LOW` 或 `EN=0` 时 `INA3221` 读得 `VBUS > 1.0V`）
- **红灯（RED）**：过流/短路故障锁存（按对应口按键手动恢复）
- **青灯（CYN，SYS 灯）**：无外接 DC，当前处于 2W 隔离辅助供电模式

---

## 5. 验证结果摘要（KiCad 10.0.6 实测）

| 检查项 | 命令/规则 | 结果 |
| :--- | :--- | :--- |
| **原理图严格 ERC** | `kicad-cli sch erc --severity-all --exit-code-violations` | **`0` 违规（Exit 0）** |
| **BFS 电气隔离网表审计** | 断开 `T1`/`PS1` 跨障边后从 `GND1` 全图 BFS | **原边 24 节点 / 0 跨障泄漏 / 0 悬空单脚网络** |
| **PCB 全量严格 DRC** | `kicad-cli pcb drc --schematic-parity --severity-all --exit-code-violations` | **`0` 违规 / `0` 未连接 / `0` 一致性错误（Exit 0）** |
| **自定义 4 层隔离 DRU** | `Galvanic_Isolation_Barrier_3.2mm`（全 4 层原副边最小间距 ≥ 3.2mm） | **`0` 违规（实测 `PS1` 3.58mm / `T1` 7.25mm / 铜面 7.40mm）** |
| **USB 2.0 480M 差分等长** | `DN1..DN4` 全程 `F.Cu` 零过孔 Nested-V 90Ω 差分 | **`dL = 0.000 mm`（全部 4 口完全等长）** |

---

## 6. 嘉立创（JLCPCB）打板下单参数

- 直接上传 [`production/SafeHub_Iso480_CN_Rev1.0_JLCPCB_Gerbers.zip`](production/SafeHub_Iso480_CN_Rev1.0_JLCPCB_Gerbers.zip)
- **层数**：4 层 | **尺寸**：`138.0 × 96.0 mm` | **板厚**：`1.6 mm`
- **层压结构**：**`JLC04161H-3313`**（如做阻抗控制：外层 `90Ω` 差分线宽 `0.136 mm` / 线距 `0.150 mm`，参考 `In1.Cu` 完整地平面）
- **阻焊/表面处理**：绿色阻焊 + 白色丝印 + 沉金（ENIG）或无铅喷锡（HASL-LF）
- **过孔盖油**：阻焊盖油（Tented）
- **最小过孔**：`0.45 / 0.20 mm` | **最小线宽/线距**：`0.136 / 0.135 mm`（均在嘉立创免费/常规 4 层工艺范围内）
- **SMT 贴片文件**：[`SafeHub_Iso480_CN_BOM.csv`](production/SafeHub_Iso480_CN_BOM.csv)（59 种 / 204 颗，估算 **¥67.75**）+ [`SafeHub_Iso480_CN_CPL_Top.csv`](production/SafeHub_Iso480_CN_CPL_Top.csv)（196 颗单面顶层贴片）

---

## 7. 工程目录结构

```text
SafeHub_Iso480_CN_KiCad/
├── SafeHub_Iso480_CN.kicad_pro       # KiCad 10 工程配置与 JLCPCB 4L 网络类规则
├── SafeHub_Iso480_CN.kicad_dru       # 自定义 4 层 3.2mm 电气隔离 DRU 硬约束
├── SafeHub_Iso480_CN.kicad_sch       # 顶层原理图（共 9 页 A3 层次化图纸）
├── Host_Isolation.kicad_sch          # 原边接口 + 双 CH318T + H1102N + B0505S-2WR3
├── Power_Input.kicad_sch             # 5V/5A AO4407A 自动切换 + Aux 2W + 3.3V Buck
├── USB_Hub_Core.kicad_sch            # Terminus FE1.1S 4 口 Hub 核心
├── Port_Channel.kicad_sch            # 4× 复用单口保护通道（SY6280 + LM66100 + USBLC6）
├── MCU_Monitor.kicad_sch             # 双 INA3221 + CH32V003 + RGB 驱动 + SWIO + NPTH
├── SafeHub_Iso480_CN.kicad_pcb       # 已布线 4 层 PCB（208 封装 / 2210 线段 / 447 过孔）
├── libs/
│   └── SafeHub_Iso480_CN_Custom.kicad_sym  # CH318T / H1102N / B0505S_2WR3 / SY6280AAAC
├── docs/
│   ├── SafeHub_Iso480_CN_Schematics.pdf    # 9 页完整原理图 PDF
│   ├── SafeHub_Iso480_CN_PCB.pdf           # 4 层 PCB 各层 PDF
│   ├── SafeHub_Iso480_CN_3D_Top.png        # 顶面光追 3D 渲染
│   ├── SafeHub_Iso480_CN_3D_Bottom.png     # 底面光追 3D 渲染
│   └── SafeHub_Iso480_CN_3D_Iso.png        # 等轴测光追 3D 渲染
└── production/
    ├── SafeHub_Iso480_CN_Rev1.0_JLCPCB_Gerbers.zip
    ├── SafeHub_Iso480_CN_BOM.csv
    ├── SafeHub_Iso480_CN_CPL_Top.csv
    └── gerbers/
```
