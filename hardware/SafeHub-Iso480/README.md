# CK-LAB SafeHub-Iso480 (Rev 1.0)
## 4 口 480Mbps 实验室超安全电气隔离 USB 2.0 扩展坞（KiCad 10 完整工程）

> [!CAUTION]
> **⚠️ 作者未打板 / 未实测声明**：本工程仅通过 KiCad 10 严格 ERC（`0` 违规）与 DRC（`0` 违规、`0` 一致性差异、`0` 隔离栅栏违规）静态校验，**作者从未打板制造或通电实测实物**。复刻前请自行核对封装、BOM 与耐压间距，首次上电严禁直连主力电脑！配套固件（目标 `BOARD_SAFEHUB_ISO480`，同样未真机实测）见 [`../../firmware/safehub_ch32v003/`](../../firmware/safehub_ch32v003/)，总项目说明见 [根目录 README](../../README.md)。

**SafeHub-Iso480** 是面向嵌入式硬件开发、电源/电机/机器人调试、PCB 首次上电及高校实验室机房设计的 **480Mbps USB 2.0 High-Speed 电气隔离安全型扩展坞**。

相比普通扩展坞或仅做防倒灌的 5Gbps 保护版（`SafeHub-5G`），本工程在 **上位机（PC 初级侧 `GND1`）** 与 **实验开发板（隔离次级侧 `GND`）** 之间构建了完整的 **5.7kVrms / 6kVDC 强化电气隔离屏障（全板 4 层无铜隔离带 + 3 条 2.0mm PCB 铣槽 + 4 个 NPTH 非金属化隔离安装孔 + KiCad DRU 6.0mm 硬性校验）**，同时在隔离次级侧保留完整的 **4 路独立防电源倒灌、单口 1.49A 精确限流、18V DC 数据线过压切断、独立 VBUS 断开（仅通信）模式、双路 INA3221 遥测与 CH32V003 故障状态机**。

---

## 一、核心指标与电气隔离边界

| 项目 | 设计指标 / 器件方案 |
| :--- | :--- |
| **USB 传输速率** | 完整 USB 2.0 High-Speed **480Mbps** / Full-Speed 12Mbps / Low-Speed 1.5Mbps（Microchip `USB2514B-AEZC` Multi-TT 4 口主控） |
| **数据电气隔离** | **TI `ISOUSB211DPR`**（28-SSOP 宽体封装，**8.20mm** 焊盘爬电距离 / 电气间隙；UL 1577 5.7kVrms、VDE 0884-17 1500Vrms 强化绝缘） |
| **辅助隔离供电（应急模式）** | **SIP-7 2W 5V→5V 高隔离 DC-DC**（兼容 **Mornsun `H0505S-2WR3` 6kVDC** / **Murata `MEJ2S0505SC` 5.2kVDC** / **RECOM `R05P205S`**，引脚间距 7.62mm、焊盘净空 6.12mm） |
| **主实验室供电（全功率模式）** | 外部独立 **DC 5V / 5A**（`J1` 5.5×2.1mm 电源座，`SMBJ22CA` TVS + `SS34` 防反接 + `U1` `TPS259470LRPWR` 4.85A 总限流，UVLO=4.37V / OVLO=5.71V） |
| **双源自动优先切换** | 硬件自动 OR-ing：`Q1`（`2N7002`）检测外部 `EXT_5V_RAW` 自动拉低辅助 eFuse `U10` 使能；双 `TPS25947` 内部背靠背 MOSFET 实现零压降真防倒灌 |
| **单口功率与防倒灌保护** | 每口独立 **`TPS259470LRPWR`**（导通/关断双向真反向电流阻断，单口限流 **1.49A**，`R{p}05=2.21kΩ 1%`；过压保护 **OVLO=5.73V**） |
| **单口数据线过压与 ESD** | 每口独立 **`TPD2S703QDGSRQ1`**（USB 2.0 D+/D− 承受最高 **18V DC 持续误接过压**自动切断 + ±15kV ESD）+ `ACM2012-900` 90Ω 共模电感 |
| **独立 VBUS 断开（仅通信）** | 4 颗独立实体按键 `B1–B4`（`SW101–SW401`）控制对应端口 eFuse 使能，外接供电开发板可关断 VBUS 避免双电源冲突，同时保留 USB 数据通信 |
| **实时电压/电流/倒灌监测** | 2 颗 **TI `INA3221AIRGVR`**（I2C 地址 `0x40` / `0x41`，6 通道监测 4 个下游口电流电压 + 主总线总电流 + 外部 DC 原始输入电压） |
| **状态管理与灯效** | **WCH `CH32V003F4P6`**（预留 4-Pin SWIO 烧录与串口调试口 `J3`）+ `74AHCT1G125` 5V 电平转换 + 5 颗 `WS2812B-2020`（1 颗系统灯 + 4 颗端口灯） |
| **PCB 物理隔离设计** | **4 层板 `138 × 96 mm`**（JLCPCB `JLC04161H-3313`，1.6mm ENIG 沉金），初级侧与次级侧四层全宽无铜隔离带 **≥ 6.0mm**（主体 **7.7mm**），含 **3 条 2.0mm 铣槽**与 **4 个非金属化（NPTH）M3 隔离安装孔** |

> **安全边界重要说明（务必阅读）：**
> 1. **端口间隔离关系**：本板采用 **“PC 上游 ↔ 实验次级侧”** 隔离架构。**Port 1 – Port 4 共用隔离次级地 `GND`**（与 PC 初级地 `GND1` 之间具备完整的 5.7kVrms/6kVDC 电气隔离），但 **Port 1 – Port 4 彼此之间不共地隔离**，仅做单口独立防倒灌、限流、18V 数据线过压与短路切断保护。若同时连接两个不同地电位的被测高压系统，请勿接入同一台 Hub 的不同端口。
> 2. **整机耐压短板原则**：跨越隔离带仅有两个器件：`U11`（`ISOUSB211DPR`，5.7kVrms / 8.20mm）与 `PS1`（2W SIP-7 DC-DC，焊盘间隙 6.12mm）。整机实际耐压与工作绝缘等级以所焊接 `PS1` 型号规格（如 `H0505S-2WR3` 6kVDC / `MEJ2S0505SC` 5.2kVDC）及外部电源适配器隔离等级中的较低者为准；若需最高绝缘等级，可选择不焊 `PS1`（纯外置隔离 5V 供电模式）。

---

## 二、双电源自动优先架构（外部 5V/5A vs 板载 2W 应急模式）

| 运行模式 | 外部 DC 5V (`J1`) | 辅助隔离 DC-DC (`PS1` + `U10`) | 次级侧可用总电流 | `SYS_LED (D5)` 建议指示 |
| :--- | :--- | :--- | :--- | :--- |
| **实验室全功率模式** | 已接入（4.37V – 5.71V）→ `U1` 导通（上限 **4.85A**） | `Q1`（2N7002）导通拉低 `U10.EN`，**自动关断**，PC 仅负担 `ISOUSB211` Side 1 约 25mA | **高达 4.85A**（4 口可同时带载，单口限流 1.49A） | 绿色常亮（正常） |
| **免外接电源应急模式** | 未接入（`EXT_5V_RAW ≈ 0V`）→ `U1` 关断防倒灌 | `Q1` 截止 → `U10` 导通，硬限流 **`303mA`**（`R25=11.0kΩ 1%`），确保 PC USB 2.0 上游总取电 `< 465mA < 500mA` | 扣除 Hub/MCU 约 90mA 后，可供 **~200mA** 给 ST-Link / 串口 / 逻辑分析仪或外供电开发板通信 | **青色（Cyan）** 呼吸/常亮提示“应急总线供电模式” |

- **固件自动识别电源模式**：`U7`（`INA3221 @ 0x41`）的 **CH3**（`IN3+` / `IN3−` 均接 `/EXT_VIN_MON`）直接读取外部 DC 插口原始电压 `0–26V`：
  - 当 `V_BUS(U7, CH3) > 4.2V`：判定为 **外部 5V/5A 实验室模式**；
  - 当 `V_BUS(U7, CH3) < 2.0V`：判定为 **板载 2W 应急总线供电模式**（软件可限制单口告警阈值，提示用户高功耗负载需插 5V 电源）。

---

## 三、KiCad 10 设计验证指标（100% 严格零违规）

| 验收项 | 检查命令 / 规则 | 实测结果 |
| :--- | :--- | :--- |
| **原理图 ERC** | `kicad-cli sch erc --severity-all --exit-code-violations` | **0 错误，0 警告**（Exit Code `0`） |
| **电气隔离网表审计** | 全图 BFS 连通域检查 + `.kicad_dru` 初级侧网络覆盖检查 | **13/13 初级网络 100% 覆盖**，**0 跨隔离桥接泄漏** |
| **PCB 严格 DRC** | `kicad-cli pcb drc --severity-all --schematic-parity --exit-code-violations` | **0 DRC 违规，0 未连接焊盘，0 原理图一致性差异**（Exit Code `0`） |
| **6.0mm 隔离栅栏 DRU** | 自定义规则 `Galvanic_Isolation_Barrier_6mm`（全 4 层初级 vs 次级 ≥ 6.0mm） | **0 违规**（`GND1` 与 `GND/+5V/+3V3` 实测最小跨带距 > 6.1mm，铜箔带距 7.7mm） |
| **USB 2.0 480M 差分走线** | 全部 6 对差分线（`J2→D6→U11→U4→U102..402→L101..401→J101..401`） | **100% 顶层 `F.Cu` 平面布线，0 过孔，0 极性交叉**，下游 4 口 `ΔL = 0.000mm` |
| **整板统计** | 226 个封装 / 158 个网络 / 8 个双域覆铜区 | 2,820 段走线，620 个过孔，214 颗 Top SMD（单面贴片，大幅降低 SMT 成本） |

---

## 四、CH32V003F4P6 固件接口与外设映射

### 4.1 烧录与串口调试口 `J3`（2.54mm 4-Pin 排针）

顶层丝印从左至右与实际焊盘顺序 **100% 一致**：`3V3  GND  SWIO  TX`

| 引脚 | 网络名 | 功能说明 | 连接 WCH-LinkE |
| :---: | :--- | :--- | :--- |
| **Pin 1** | `+3V3` | 隔离次级侧 +3.3V 参考电源 | `3V3`（仅单向参考/板卡断电时可短时供电） |
| **Pin 2** | `GND` | 隔离次级侧地（**严禁与 PC 初级 `GND1` 短接**） | `GND` |
| **Pin 3** | `/MCU_Monitor/MCU_SWIO` | `CH32V003` 单线调试/烧录口（`PD1 / Pin 18`） | `SWDIO` |
| **Pin 4** | `/MCU_Monitor/MCU_UART_TX` | 调试日志串口发送（`PD5 / Pin 2`，115200bps） | `RX` |

> 烧录代码提示：使用 **WCH-LinkE** + **MounRiver Studio / `minichlink`** 直接连接 `J3` 即可烧录；烧录时建议拔掉主机 USB 线或使用独立隔离供电，避免烧录器地线临时旁路隔离沟。

### 4.2 `CH32V003F4P6`（TSSOP-20）完整引脚表

| Pin | GPIO | 连接网络 | 方向 / 功能 |
| :---: | :--- | :--- | :--- |
| 1 | `PD4` | `/PORT1_FLT_N` | 输入（开漏低有效：Port 1 eFuse/OVP 故障告警） |
| 2 | `PD5` | `/MCU_Monitor/MCU_UART_TX` | 输出（UART1 TX 遥测调试输出 → `J3.4`） |
| 3 | `PD6` | `/PORT2_FLT_N` | 输入（Port 2 故障告警，低有效） |
| 4 | `PD7` | `/MCU_Monitor/MCU_NRST` | 复位输入（10kΩ 上拉 + 100nF 电容） |
| 5 | `PA1` | `/PORT3_FLT_N` | 输入（Port 3 故障告警，低有效） |
| 6 | `PA2` | `/PORT4_FLT_N` | 输入（Port 4 故障告警，低有效） |
| 7 | `VSS` | `GND` | 隔离次级地 |
| 8 | `PD0` | `/PORT4_BTN` | 输入（Port 4 按键，低有效，硬件 RC 消抖） |
| 9 | `VDD` | `+3V3` | 3.3V 电源（4.7µF + 100nF 就近去耦） |
| 10 | `PC0` | `/MCU_Monitor/LED_DATA_3V3` | 输出（经 `U9 74AHCT1G125` 升至 5V 驱动 5 颗 WS2812B 菊花链） |
| 11 | `PC1` | `/MCU_Monitor/I2C_SDA` | I2C1 SDA（4.7kΩ 上拉，接 `U6@0x40` & `U7@0x41`） |
| 12 | `PC2` | `/MCU_Monitor/I2C_SCL` | I2C1 SCL（4.7kΩ 上拉，400kHz） |
| 13 | `PC3` | `/PORT1_EN` | 输出（高电平使能 Port 1 VBUS；低电平强制关闭 VBUS 保留数据） |
| 14 | `PC4` | `/PORT2_EN` | 输出（Port 2 VBUS 控制） |
| 15 | `PC5` | `/PORT3_EN` | 输出（Port 3 VBUS 控制） |
| 16 | `PC6` | `/PORT4_EN` | 输出（Port 4 VBUS 控制） |
| 17 | `PC7` | `/PORT1_BTN` | 输入（Port 1 按键，低有效） |
| 18 | `PD1` | `/MCU_Monitor/MCU_SWIO` | SWIO 单线编程口 → `J3.3` |
| 19 | `PD2` | `/PORT2_BTN` | 输入（Port 2 按键，低有效） |
| 20 | `PD3` | `/PORT3_BTN` | 输入（Port 3 按键，低有效） |

### 4.3 双路 `INA3221` 遥测通道分配

| 芯片 / 地址 | 通道 | 采样电阻 | 监测对象 | 典型用途 |
| :--- | :---: | :---: | :--- | :--- |
| **`U6` (`0x40`)** | CH1 | `R107` 50mΩ 1% | **Port 1** (`/P1_SHUNT_P/N`) | 电流（正向/反向负值）、端口电压、外部倒灌检测 |
| **`U6` (`0x40`)** | CH2 | `R207` 50mΩ 1% | **Port 2** (`/P2_SHUNT_P/N`) | 电流、端口电压、外部倒灌检测 |
| **`U6` (`0x40`)** | CH3 | `R307` 50mΩ 1% | **Port 3** (`/P3_SHUNT_P/N`) | 电流、端口电压、外部倒灌检测 |
| **`U7` (`0x41`)** | CH1 | `R407` 50mΩ 1% | **Port 4** (`/P4_SHUNT_P/N`) | 电流、端口电压、外部倒灌检测 |
| **`U7` (`0x41`)** | CH2 | `R6` 20mΩ 1% | **隔离 5V 主总线** (`/MAIN_SHUNT_P` → `+5V`) | 整机总功耗监测（4.85A 上限 / 303mA 应急上限） |
| **`U7` (`0x41`)** | CH3 | 直采电压（0Ω） | **外部 DC 原始输入** (`/EXT_VIN_MON`) | 实时监测外部 DC 电压（0–26V），自动识别全功率 / 应急供电模式 |

### 4.4 WS2812B 指示灯链与按键状态机

- **LED 菊花链顺序（共 5 颗）**：`Index 0 = D5 (SYS_LED)` → `Index 1 = D103 (PORT 1)` → `Index 2 = D203 (PORT 2)` → `Index 3 = D303 (PORT 3)` → `Index 4 = D403 (PORT 4)`。
- **推荐端口指示灯颜色规范**：
  - **绿色常亮**：正常供电与通信（VBUS 开启，无故障，无外部倒灌）。
  - **蓝色常亮**：**仅数据模式（Data-Only / VBUS 关闭）**，外部已独立供电的开发板安全通信状态。
  - **黄色常亮 / 闪烁**：检测到**外部电压或电源倒灌**（VBUS 关断时 `V_BUS > 0.8V`，或导通时采样电流为负值 / 反向阻断触发）。
  - **红色常亮 / 快闪**：**过流、短路或过压故障**（`PORTx_FLT_N` 拉低，端口自动锁存切断）。
  - **青色常亮（仅 `D5 SYS_LED`）**：未插外部 DC 电源，处于 **2W 应急总线供电模式**（总可用电流 ~200mA）。
- **独立按键交互（`B1–B4`）**：
  - **短按（< 0.8s）**：正常模式下切换该口 **VBUS 开 / 关（仅数据模式）**；故障锁存状态下执行**手动复位重启**（先拉低 `PORTx_EN` ≥ 50ms 清零 eFuse 锁存再恢复）。
  - **长按（≥ 1.5s）**：强制关断该口 VBUS 进入仅数据模式。

---

## 五、JLCPCB 4 层板打样与 SMT 工艺要求

直接上传压缩包 [`production/SafeHub_Iso480_Gerbers_JLCPCB.zip`](production/SafeHub_Iso480_Gerbers_JLCPCB.zip) 下单即可，推荐工艺参数：

- **板子尺寸**：`138.0 × 96.0 mm`（R3.0mm 圆角，含 3 条 2.0mm 内部铣槽）
- **层数与叠层**：**4 层板**，指定叠层编号 **`JLC04161H-3313`**（L1 `F.Cu` 1oz / PP 3313 0.0994mm / L2 `In1.Cu` 0.5oz GND / Core 1.265mm / L3 `In2.Cu` 0.5oz PWR / PP 3313 0.0994mm / L4 `B.Cu` 1oz）
- **阻抗控制**：勾选阻抗控制，顶层 USB 2.0 差分对 **90Ω ±10%**（`W = 0.136mm / S = 0.156mm`，参考 L2 完整地平面）
- **板厚 / 表面工艺 / 过孔**：`1.6 mm` / **ENIG 沉金（无铅）**（强烈推荐，保证 `TPS25947` 2×2mm HotRod QFN 与 `USB2514B` QFN-36 焊盘平整度）/ **过孔盖油（Tented Vias）**
- **单面 SMT**：全部 214 颗贴片元件均在 **Top 面（`F.Cu`）**，提供 [`SafeHub_Iso480_BOM.csv`](production/SafeHub_Iso480_BOM.csv) 与 [`SafeHub_Iso480_CPL_Top.csv`](production/SafeHub_Iso480_CPL_Top.csv)；插件件仅 7 颗（`J1`, `J2`, `J3`, `PS1`, `J101–J401`），可手焊或波峰焊。

---

## 六、首次上电调测与故障注入安全 SOP

> **严格警告：首次通电、隔离测试及过压/短路故障验证，严禁直接连接真实电脑！必须使用带限流保护的台式可调电源与专用测试夹具。**

1. **上电前静态绝缘与短路排查**：
   - 万用表通断档确认：`GND1` 与 `GND` 之间 **完全开路（> 20MΩ）**；`PRI_VBUS` 与 `GND1`、`+5V` 与 `GND`、`+3V3` 与 `GND` 均无短路。
   - 若有绝缘电阻测试仪（兆欧表），在未插外部器件时可在 `GND1` 与 `GND` 间加 500VDC–1000VDC 验证绝缘电阻 > 1GΩ。
2. **隔离次级侧独立上电（外部 DC 5V）**：
   - 台式电源设为 **5.00V / 限流 0.50A** 接入 `J1`；
   - 核对 `PWR_OK_GRN (D3)` 点亮，实测 `+5V ≈ 5.00V`、`+3V3 ≈ 3.30V`（TLV62569 输出），空载静态电流约 45–80mA；
   - 用 WCH-LinkE 经 `J3` 烧录 `CH32V003F4P6` 固件，确认 I2C 扫描到 `0x40`（U6）与 `0x41`（U7），且 `U7 CH3` 读出 `EXT_VIN ≈ 5.0V`、`D5` 呈绿色。
3. **初级侧上电与免外接电源应急模式验证**：
   - 断开 `J1`，用 **5.00V / 限流 0.50A** 电源接入 `J2`（USB-B 上游 VBUS/GND1）；
   - 确认 `PS1` 正常输出次级 5V、`U10` 导通、`D3` 点亮、`D7 (ISO_LINK_GRN)` 点亮，且 `U7 CH3 < 1V` 触发 `D5` 切换为 **青色（应急模式）**；
   - 重新接入 `J1` 5.0V，确认 `Q1` 立刻关断 `U10`，`J2` 上游取电骤降至 ~25mA。
4. **单口防护与 480Mbps 高速通信验证**：
   - 使用电子负载测试每个端口限流点（应精确在 **~1.49A** 触发关断并拉低 `PORTx_FLT_N`，对应 RGB 变红）；
   - 断开该口 VBUS（短按 `Bx` 变蓝），在下游 VBUS 施加 5V 外部电源测试防倒灌（确认次级主 `+5V` 总线无抬升，且该口 RGB 变黄报警）；
   - 经测试夹具在下游 D+/D− 注入 12V/15V（≤18V）限流测试电压，验证 `TPD2S703-Q1` 快速切断保护 `USB2514B`；
   - 全部硬件验证无误后，接入真实 PC，测试 U 盘 / 逻辑分析仪 / ESP32 / ST-Link 480Mbps 高速读写与独立供电断开模式通信。

---

## 七、工程文件目录

```text
SafeHub_Iso480_KiCad/
├── SafeHub_Iso480.kicad_pro          # KiCad 10 工程配置与完整网络类规则
├── SafeHub_Iso480.kicad_dru          # 自定义 6.0mm 四层电气隔离栅栏 DRC 规则
├── SafeHub_Iso480.kicad_sch          # 顶层原理图（含全部 9 页层次连接）
├── Host_Isolation.kicad_sch          # USB-B 上游、USBLC6、ISOUSB211、隔离边界
├── Power_Input.kicad_sch             # 双电源自动优先切换（DC 5V/5A + PS1 2W + TLV62569）
├── USB_Hub_Core.kicad_sch            # USB2514B-AEZC 480Mbps 核心与 24MHz 晶振
├── Port_Channel.kicad_sch            # 单口保护通道模板（4× 复用：TPS25947 + TPD2S703 + 按键/RGB）
├── MCU_Monitor.kicad_sch             # CH32V003F4P6 + 双 INA3221 + 74AHCT1G125 + J3 SWIO
├── SafeHub_Iso480.kicad_pcb          # 4 层电气隔离 PCB（0 DRC / 0 未连接 / 0 隔离违规）
├── libs/                             # 自定义高精度符号库与封装库（ISOUSB211 8.2mm / TPS25947 HotRod）
├── production/
│   ├── SafeHub_Iso480_Gerbers_JLCPCB.zip  # 可直接发 JLCPCB 打样的完整 Gerber + 钻孔包
│   ├── SafeHub_Iso480_BOM.csv             # 分组物料清单（含关键器件官方 MPN）
│   └── SafeHub_Iso480_CPL_Top.csv         # 顶层单面 SMT 贴片坐标文件（214 颗贴片）
└── docs/
    ├── SafeHub_Iso480_Schematic.pdf       # 9 页层次化原理图 PDF
    ├── SafeHub_Iso480_PCB_Top.pdf         # PCB 顶层装配/丝印 PDF
    ├── SafeHub_Iso480_PCB_Layers.pdf      # PCB 4 层逐层检查 PDF
    ├── SafeHub_Iso480_ERC_Report.rpt      # 严格 ERC 报告（0 违规）
    ├── SafeHub_Iso480_DRC_Report.rpt      # 严格 DRC 报告（0 违规 / 0 未连接 / 0 差异）
    ├── SafeHub_Iso480_3D_Top.png          # 3D 顶视光追渲染图
    ├── SafeHub_Iso480_3D_Bottom.png       # 3D 底视光追渲染图（清晰呈现双域隔离沟与丝印图例）
    └── SafeHub_Iso480_3D_Iso.png          # 3D 等轴测光追渲染图
```
