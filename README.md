# CK-LAB SafeHub — 面向嵌入式开发者的安全防护 / 电气隔离 USB Hub 开源总项目

> [!CAUTION]
> **⚠️ 重要声明：作者未打板、未实测！（UNTESTED ON REAL HARDWARE）**
>
> 由于**单块样板**的 4 层超尺寸 PCB 打样与代焊/SMT 成本超出个人预算，本项目已停止推进并**全套完整开源**。
> - **硬件未实测**：三套 KiCad 10 工程均已通过 `kicad-cli` 严格 ERC（`0` 违规）与 DRC + 原理图一致性检查（`0` 违规、`0` 未连接），但**作者从未打板制造或通电实测过任何一块实物**。
> - **固件未实测**：配套 `CH32V003F4P6` 裸机固件与上位机 Python 遥测脚本均已完成 RISC-V (`rv32ec_zicsr/ilp32e`) 实编译与静态校验，但**未在真实芯片/板卡上烧录验证**（如 `WS2812B-2020` 脉冲宽度、I2C 波形、过流阈值等可能需在首板调测时微调）。
> - **自担风险与安全操作**：复刻前请务必自行复核原理图、BOM 封装、极性与隔离间距；**首次上电及短路/倒灌/过压验证严禁直接连接主力电脑**，请务必使用带限流保护的台式可调电源！本项目按 MIT 协议以“现状（AS-IS）”提供，不附带任何明示或暗示担保。

**一句话定位**：**一块放在电脑和实验开发板之间的“USB 保险丝 + 隔离盾 + 电流表”**——专门防止调电路时一次手滑，把几千上万块的主力笔记本 USB 口甚至主板直接带走。

---

## 为什么要做 SafeHub？它有什么用？

做嵌入式、画 PCB、玩机器人/电机/电源调试的人，几乎都踩过普通几十块钱 USB Hub 的坑：**普通 Hub 内部 4 个口的 5V 电源和地线往往直接并联到电脑主板**，既没有防倒灌，也没有独立限流和电气隔离，平时接 U 盘没问题，一上实验台就容易翻车：

| 常见翻车现场 | 普通 USB Hub 会怎样 | **SafeHub 怎么解决** |
| :--- | :--- | :--- |
| **开发板外接 5V/电池，又插着 USB 调串口** | 外部电源直接**反向倒灌**进电脑 USB 口，轻则电脑无法关机/重启，重则烧主板供电 | **硬件真防倒灌**（`TPS25947` 背靠背 MOS / `LM66100` 理想二极管）+ **黄灯预警** |
| **新焊接的 PCB 首次上电短路 / 过流** | 整台 Hub 拉死，同 hub 上的调试器、逻辑分析仪全掉线，甚至电脑黑屏保护 | **单口独立精准限流 + 故障红灯锁存**（`1.45A–1.49A`），**只断故障那一口，另外 3 口照常工作**，排障后按一下对应按键恢复 |
| **只想传串口/烧录数据，不想给外供电板卡再供 5V** | 只能自己剪 USB 线里的红线（或贴胶带遮 VBUS 引脚），非常折腾 | **每口独立实体按键一键切「仅数据模式」（蓝灯）**：切断 VBUS 供电，保留 USB 数据通信；支持 **`B1+B4` 同按 2 秒一键全口断电** |
| **手滑把 12V/15V 搭到板子电源或 `D+/D−` 上** | 高压顺着数据线直冲电脑 CPU/PCH | `SafeHub-5G` / `SafeHub-Iso480` 配备 `TPD2S703-Q1`，支持 **`D+/D−` 最高 18V 直流过压切断** *(注：低价版 `-CN` 仅含 ESD，无 18V 持续直流耐压)* |
| **调电机驱动 / 开关电源 / 示波器共地干扰** | PC 地线与实验地线形成**地环路**，串口乱码、ADC 狂抖、逻辑分析仪断连，严重时炸机 | **隔离版（`Iso480` / `Iso480-CN`）在 PC 与 4 个下行口之间完全电气隔离**（全 4 层无铜隔离沟 + 铣槽），彻底切断地环路，还支持**480Mbps 高速**（普通 `ADuM3160` 隔离棒只有 12Mbps，带不动高速逻辑分析仪/摄像头） |
| **想知道板子待机/满载吃多少电流** | 还得额外串 USB 电流表，4 个口插满根本看不过来 | **双 `INA3221` 6 通道实时遥测**（4 口电压/双向电流 + 总输入 + 外部 DC），接 `J3` 串口运行 [`safehub_monitor.py`](tools/safehub_monitor.py) 直接在终端看表并录 CSV |

### 典型适用人群与场景
- **嵌入式 / 单片机开发者**（ESP32 / STM32 / Linux 开发板同时外接供电 + USB 串口/下载器调试）
- **硬件 / PCB 工程师**（新打样板卡首轮通电防短路连坐、高速 480M 逻辑分析仪/调试器隔离防干扰）
- **电机 / 机器人 / 电源玩家**（消除大电流地弹与地环路噪声，保护主力笔记本）
- **高校电子实验室 / 创客空间**（防止学生接错线烧毁机房电脑，一眼通过 RGB 灯判断各口状态）

### 一句话选型（三款怎么选）
1. **[`SafeHub-5G`](hardware/SafeHub-5G/)** — 要接 **USB 3.0 移动硬盘 / 高速采集卡（5Gbps）**、只需防倒灌 + 18V 过压保护、不需要隔离地 → 选它。
2. **[`SafeHub-Iso480`](hardware/SafeHub-Iso480/)** — 预算充足、调 **高压电源/电机/机器人**、需要 **5.7kVrms 加强隔离 + 18V `D+/D−` 过压保护** → 选它。
3. **[`SafeHub-Iso480-CN`](hardware/SafeHub-Iso480-CN/)** — 想用 **最低物料成本（净 BOM ~¥38–48）** 获得 **480Mbps 基本隔离（1.5kVrms）+ 4 口独立断电/防倒灌/电流监测**，用于日常 5V 嵌入式开发 → 选它（易焊封装为主，支持空贴 `INA3221`）。

> *(补充：隔离版为 **PC 初级侧 ↔ 实验次级侧** 隔离，Port 1–4 彼此共用隔离次级地 `GND`，不是 4 口互相隔离。)*

**本项目配套内容**：三套同系列、共引脚映射的 **KiCad 10.0.6** 完整工程，外加一套统一的 **`CH32V003F4P6` 裸机管控固件** 与 **Python 串口实时遥测工具**。

---

## 3D 渲染预览

| SafeHub-5G（5Gbps 保护版） | SafeHub-Iso480（旗舰隔离版） | SafeHub-Iso480-CN（国产低价隔离版） |
| :---: | :---: | :---: |
| ![SafeHub-5G](docs/images/SafeHub_5G_3D_Iso.png) | ![SafeHub-Iso480](docs/images/SafeHub_Iso480_3D_Iso.png) | ![SafeHub-Iso480-CN](docs/images/SafeHub_Iso480_CN_3D_Iso.png) |
| [工程与制造文件](hardware/SafeHub-5G/) | [工程与制造文件](hardware/SafeHub-Iso480/) | [工程与制造文件](hardware/SafeHub-Iso480-CN/) |

---

## 一、三款硬件版本核心对比

| 对比项 | `SafeHub-5G` | `SafeHub-Iso480`（旗舰） | `SafeHub-Iso480-CN`（国产降本） |
| :--- | :--- | :--- | :--- |
| **目录** | [`hardware/SafeHub-5G`](hardware/SafeHub-5G/) | [`hardware/SafeHub-Iso480`](hardware/SafeHub-Iso480/) | [`hardware/SafeHub-Iso480-CN`](hardware/SafeHub-Iso480-CN/) |
| **USB 速率 / 主控** | 5Gbps USB 3.2 Gen 1<br>`TUSB8041ARGCR` (VQFN-64) | 480Mbps USB 2.0 MTT<br>`USB2514B-AEZC` (QFN-36) | 480Mbps USB 2.0 STT<br>`Terminus FE1.1S` (SSOP-28) |
| **电气隔离方案** | ❌ 无（共地保护架构） | `TI ISOUSB211DPR` (`5.7kVrms`)<br>+ `H0505S-2WR3` (`6kVDC`) | `2× WCH CH318T` + `H1102N` (`1.5kVrms`)<br>+ `B0505S-2WR3` (`1.5kVDC`) |
| **隔离耐压等级** | 不隔离（仅防倒灌/过压） | **强化隔离**（铜面 ≥7.7mm，DRU 6.0mm） | **基本/功能隔离**（铜面 7.4mm，DRU 3.2mm）<br>严禁用于 220VAC 市电/医疗安全隔离 |
| **免外接 2W 应急模式** | ❌（需 DC 5V/5A） | ✅（`U10` 硬限流 `303mA`） | ✅（`U5` 硬限流 `378mA`） |
| **单口限流 / 防倒灌** | `TPS259470L` (`1.49A`, 真 RCB) | `TPS259470L` (`1.49A`, 真 RCB) | `SY6280AAAC` (`1.45A`) + `LM66100` 理想二极管 |
| **端口 VBUS 耐压上限** | OVLO `~5.69V`（芯片高耐压） | OVLO `~5.73V`（芯片高耐压） | **5.5V 工作 / 6.0V 绝对最大**（配 `SMAJ5.0A`） |
| **D+/D− 数据线保护** | `TPD2S703-Q1` (**18V DC OVP**)<br>+ `TPD4E05U06` (SS ESD) | `TPD2S703-Q1` (**18V DC OVP**)<br>+ `ACM2012-900` | `USBLC6-2SC6` (仅 ESD，**无 18V 直流 OVP**)<br>+ `ACM2012-900` + `10Ω` 阻尼 |
| **遥测与 MCU** | `2× INA3221` + `CH32V003F4P6` | `2× INA3221` + `CH32V003F4P6` | `2× INA3221`（可 DNP）+ `CH32V003F4P6` |
| **PCB 尺寸 / 层数** | `138 × 86 × 1.6 mm` / 4 层 | `138 × 96 × 1.6 mm` / 4 层 | `138 × 96 × 1.6 mm` / 4 层 |
| **封装 / 贴片面** | 230 封装 / 100% 单面顶贴 | 226 封装 / 100% 单面顶贴 | 208 封装（204 BOM）/ 100% 单面顶贴 |
| **KiCad 10 ERC / DRC** | **`0` / `0`**（含一致性） | **`0` / `0`**（含一致性） | **`0` / `0`**（含一致性） |
| **单板净 BOM 估算** | 较高（TI 全套进口方案） | ~¥195–210 | **~¥38–48（国产件） / ~¥75–83（原厂品牌件）** |
| **实物测试状态** | **❌ 未打板 / 未实测** | **❌ 未打板 / 未实测** | **❌ 未打板 / 未实测** |

> 所有三款板子的 `hardware/*/` 均已包含可直接发嘉立创（JLCPCB）下单的 `Gerber + Excellon` 压缩包、`BOM.csv`、`CPL_Top.csv`、矢量原理图/PCB PDF、3D 渲染图以及 **ERC/DRC 严格校验报告**。同时已修复此前脚本生成原理图导致的子图纸跨文件重复 UUID 问题（KiCad 10 打开不再触发 UUID 冲突）。

---

## 二、为什么搁置并开源？（真实成本拆解与社区降本建议）

针对最便宜的 `SafeHub-Iso480-CN`，作者于 2026-12-06 在淘宝逐项核价（完整明细见 [`docs/bom_audit/SafeHub_Iso480_CN_Taobao_Cost_Audit.md`](docs/bom_audit/SafeHub_Iso480_CN_Taobao_Cost_Audit.md)）：

- **单板纯物料净价其实很低**：国产/兼容件仅 **`¥38.0 – ¥48.3`**，原厂品牌件（金升阳 + TI + ST + TDK）约 **`¥75 – ¥83`**。
- **真正拉爆单板原型价格的是门槛费**：
  - PCB 尺寸 **`138 × 96 mm`** 超出了嘉立创 `100 × 100 mm` 免费 4 层打样券，光 5 块 PCB 约 **¥150–250**；
  - 单块代焊费（淘宝人工 ~¥80–180）或嘉立创经济型 SMT 扩展库换料费（~¥300–440）。
  - 导致 **仅做 1 块样板** 的总花费高达：**自焊 ~¥230–370** / **淘宝代焊 ~¥295–525** / **嘉立创全贴 ~¥570–830**。

### 💡 给社区二次开发 / 降本复刻的建议
1. **拼单摊薄**：5 个人拼 `SafeHub-Iso480-CN` 自焊，人均成本可直接降到 **~¥80–100 / 块**。
2. **缩板到 `≤ 100 × 100 mm`（最大降本点）**：重新紧凑布局吃进嘉立创免费 4 层券，立省 ¥150–250 PCB 费。
3. **不焊 `2× INA3221`（DNP）**：固件已内置自动探测与降级逻辑，不贴 `U6/U7` 也能正常开关 VBUS 与按键交互。
4. **极简纯手焊版**：砍掉 `CH32V003` + `INA3221` + `WS2812B`，改 4 颗物理拨动开关 + `0805` 阻容；或只截取 `CH318T ×2 + H1102N + B0505S` 做成 **单口 USB 480M 隔离棒**（总成本可压至 ~¥25）。

---

## 三、配套软件（固件 + 上位机遥测）

### 3.1 `CH32V003F4P6` 裸机固件（[`firmware/safehub_ch32v003/`](firmware/safehub_ch32v003/)）

一份零依赖纯 C11 + RV32EC 汇编源码（无外部 SDK / 无 `libc` / 无 `libgcc`），通过宏切换编译全部三款板子，正确处理各板型底层硬件差异：
- `SafeHub-5G` / `SafeHub-Iso480`：`PORTx_EN` (`PC3–PC6`) 自动配置为 **开漏输出（Open-Drain）**，避免与 Hub 主控 `PWRCTLx`（经 `10kΩ` 电阻）推挽冲突；`/PORTx_FLT_N` 解析为 `TPS25947 + TPD2S703` 线与故障信号。
- `SafeHub-Iso480-CN`：`PORTx_EN` 自动配置为 **推挽输出（Push-Pull）**（驱动带 `100kΩ` 下拉的 `SY6280AAAC`）；`/PORTx_FLT_N` 正确按 `LM66100.ST` 逻辑处理（避免主动关断 VBUS 时误报红灯锁存！），过流/短路结合 `INA3221` 遥测判定，并支持 `INA3221` 空贴（DNP）降级运行。
- **核心功能**：48 MHz HSI×2 PLL、抗总线锁死软件 I2C（自动 9 脉冲恢复）、双 `INA3221` 纯整数精确采样（`0.8 mA/LSB` 端口 / `2.0 mA/LSB` 总线，启动打印 `MFR/DIE` ID 自动识别 TI 原厂 vs 国产兼容片）、`WS2812B-2020` 状态灯、独立按键（短按切换/故障复位、长按 `1.5s` 强制断电、`B1+B4` 同时按 `2s` 一键全口断电）、`2.0s` 独立看门狗（`IWDG`）、`115200bps` 结构化串口遥测。
- **已验证编译占用**（`riscv32-esp-elf-gcc 14.2.0`，`-Wall -Wextra -Werror`）：`~5.8–5.9 KB` Flash（约 **36%** / 16 KB），`256 B` RAM（**12.5%** / 2 KB）。预编译 `.bin` / `.hex` 位于 [`firmware/safehub_ch32v003/prebuilt/`](firmware/safehub_ch32v003/prebuilt/)（⚠️ **同样未经真机实测**）。

快速编译与烧录（详见 [固件 README](firmware/safehub_ch32v003/README.md)）：
```powershell
# Windows PowerShell（自动搜索本机 RISC-V GCC）
.\firmware\safehub_ch32v003\build.ps1
```
```bash
# Linux / macOS / MSYS2
make -C firmware/safehub_ch32v003 all
make -C firmware/safehub_ch32v003 flash BOARD=SAFEHUB_ISO480_CN
```

### 3.2 Python 上位机串口遥测监视器（[`tools/safehub_monitor.py`](tools/safehub_monitor.py)）

将 USB 转串口（或 WCH-LinkE 的 `RX`）接到板载 `J3` 排针（`Pin 2=GND`, `Pin 4=TX`，注意高压隔离测试时切勿用非隔离串口线旁路隔离沟！）：

```bash
# 无硬件模拟预览模式（零第三方依赖）
python tools/safehub_monitor.py --demo

# 连接真实串口并录制 CSV 功耗日志（需 pip install pyserial）
python tools/safehub_monitor.py --port COM5 --baud 115200 --csv safehub_log.csv
```

---

## 四、仓库目录结构

```text
CK-LAB-SafeHub/
├── README.md                                  # 本总览文档
├── LICENSE                                    # MIT 开源许可证
├── .gitignore                                 # 忽略 KiCad 锁文件/备份与临时构建产物
├── .github/workflows/build-firmware.yml       # GitHub Actions 固件自动编译 & RV32EC 校验
├── hardware/
│   ├── SafeHub-5G/                            # 5Gbps USB 3.2 防护版（KiCad 10 + Gerber + BOM + CPL + PDF + 报告）
│   ├── SafeHub-Iso480/                        # 480Mbps 旗舰 5.7kVrms 隔离版
│   └── SafeHub-Iso480-CN/                     # 480Mbps 国产低成本 1.5kVrms 隔离版
├── firmware/
│   └── safehub_ch32v003/                      # 统一 CH32V003F4P6 裸机固件（含 Makefile / build.ps1 / platformio.ini）
│       ├── include/                           # 寄存器定义、三板配置与驱动头文件
│       ├── src/                               # startup_ch32v003.S, drivers.c, main.c
│       ├── ld/ch32v003f4p6.ld                 # 16KB Flash / 2KB RAM 链接脚本
│       └── prebuilt/                          # 预编译 .bin / .hex（未真机实测）
├── tools/
│   └── safehub_monitor.py                     # 串口实时终端仪表盘 & CSV 日志记录器
└── docs/
    ├── images/                                # 3D 渲染预览图
    └── bom_audit/
        └── SafeHub_Iso480_CN_Taobao_Cost_Audit.md  # 2026-12-06 淘宝实时核价与打样成本明细
```

---

## 五、复刻前建议自查清单（给准备打板的朋友）

- [ ] 用 **KiCad 10.0+** 打开对应工程，按个人工艺核对最小线宽/线距、过孔盖油与叠层（`JLC04161H-3313`）。
- [ ] **对照实物器件逐一核对封装与 Pin 1 方向**，尤其是：`USB2514B` / `TUSB8041A` / `TPS25947` / `ISOUSB211` / `CH318T` / `H1102N` / `B0505S-2WR3`（`SIP-7` 脚位 `1:+Vin, 2:GND, 4:0V, 6:+Vo`）/ `FE1.1S` / `WS2812B-2020`。
- [ ] 检查淘宝低价 `INA3221` 是否为原厂 TI（固件启动日志会打印 `MFR/DIE` ID；若需精确限流建议买正规渠道）。
- [ ] **首次上电严格按各子目录 `README.md` 中的 SOP**：先万用表测阻值（隔离版确认 `GND1` 与 `GND` 开路 `>20MΩ`），再用 **5.0V / 0.3–0.5A 限流可调电源** 上电，确认正常并烧录固件后再接电脑。
- [ ] 如你成功打板并实测了其中任意一款，欢迎提交 Issue / PR 反馈实测波形、Bug 修复或缩板改版！

---

## English Summary

**CK-LAB SafeHub** is a family of three open-source, 4-port protected / galvanically isolated USB hubs designed in **KiCad 10**, built to sit between your laptop and embedded hardware under test so a single wiring mistake, shorted prototype PCB, external power backfeed, or ground loop doesn't fry your host USB port or knock all other debuggers offline.

- **What it does**: Per-port current limiting & fault latch (1.45–1.49 A), true reverse-current blocking (backfeed protection), one-button **Data-Only mode** (cuts VBUS while keeping USB data connected — no more taped pins or cut red wires), up to **18 V DC D+/D− OVP** (`5G` / `Iso480`), **480 Mbps galvanic isolation** (`Iso480` / `Iso480-CN` — 40× faster than classic 12 Mbps `ADuM3160` isolators), dual `INA3221` voltage/current telemetry, WS2812B per-port status LEDs, and a unified zero-dependency **CH32V003F4P6** RISC-V firmware + Python serial dashboard.

> **⚠️ DISCLAIMER — UNTESTED ON REAL HARDWARE:** Due to high single-unit prototyping costs (4-layer `>100×100 mm` PCB + low-volume assembly), this project was shelved and released open-source **as-is**. While all three KiCad designs pass strict `0` ERC / `0` DRC (with `--schematic-parity`) checks and all three firmware targets compile cleanly (`-Wall -Wextra -Werror`, pure RV32EC), **the author has NOT fabricated or tested any physical boards or run the firmware on silicon**. Verify everything carefully and use a current-limited bench power supply before connecting any real computer.

- **License**: [MIT License](LICENSE)
- **Hardware variants**: `SafeHub-5G` (5Gbps protected, non-isolated) · `SafeHub-Iso480` (480Mbps, 5.7kVrms reinforced) · `SafeHub-Iso480-CN` (480Mbps, 1.5kVrms low-cost domestic)
- **Firmware**: `firmware/safehub_ch32v003/` (supports `make`, `build.ps1`, and PlatformIO)
- **Host Monitor**: `python tools/safehub_monitor.py --demo` (or `--port <PORT> --csv out.csv`)
