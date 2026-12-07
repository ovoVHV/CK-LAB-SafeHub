# SafeHub Companion Firmware (`CH32V003F4P6`)

> [!CAUTION]
> **⚠️ 未实测声明**：本固件已使用 `riscv32-esp-elf-gcc 14.2.0`（`-march=rv32ec_zicsr -mabi=ilp32e -Wall -Wextra -Werror -nostdlib`）零警告编译通过，并已完成反汇编指令集核验（纯 RV32EC，无非法 `M/F/A` 扩展指令、无 `x16–x31` 寄存器），但 **作者尚未在真实 `CH32V003F4P6` 硬件上烧录实测**。首板上电请务必使用限流台式电源，并用逻辑分析仪/示波器抽查 `WS2812B` 与 `I2C` 波形。

---

## 1. 支持的板型与编译目标

三款硬件板共享完全一致的 `CH32V003F4P6`（`TSSOP-20`）引脚映射，但底层功率开关与故障信号存在差异，**烧录时务必选择与板卡对应的固件**：

| 目标宏 | 对应硬件 | `PORTx_EN` 驱动模式 | `/PORTx_FLT_N` 语义 | `U7 (0x41) CH3` | Flash / RAM 占用 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `BOARD_SAFEHUB_5G` | [`SafeHub-5G`](../../hardware/SafeHub-5G/) | **Open-Drain**（与 `TUSB8041A` 共用） | `TPS25947 + TPD2S703` 线与低有效 | `+3V3` 母线电压 | `5,768 B` / `256 B` |
| `BOARD_SAFEHUB_ISO480` | [`SafeHub-Iso480`](../../hardware/SafeHub-Iso480/) | **Open-Drain**（与 `USB2514B` 共用） | `TPS25947 + TPD2S703` 线与低有效 | `/EXT_VIN_MON`（自动识别 2W 应急模式） | `5,948 B` / `256 B` |
| `BOARD_SAFEHUB_ISO480_CN` | [`SafeHub-Iso480-CN`](../../hardware/SafeHub-Iso480-CN/) | **Push-Pull**（直驱 `SY6280AAAC`） | `LM66100.ST`（关断/防倒灌时为低） | `/EXT_VIN_MON`（自动识别 2W 应急模式） | `5,900 B` / `256 B` |

### 可选编译宏
- `-DDISABLE_IWDG`：禁用 `2.0 s` 独立看门狗（方便 GDB 单步调试）。
- `-DFORCE_BENCH_PUSH_PULL`：仅用于**不接 PC 的纯台式电源空板调试** `SafeHub-5G` / `SafeHub-Iso480` 时，强制推挽拉高 `PORTx_EN`（经板载 `10kΩ` 限流电阻 `R101..R401` 约 `0.33 mA`，**正常接 PC 使用请勿开启此宏**）。

---

## 2. 编译方式（零外部 SDK 依赖）

固件仅使用标准 C11 + 极简启动汇编，不依赖 `ch32fun` / WCH EVT / `libc` / `libgcc`，任意支持 `rv32ec_zicsr / ilp32e` 的 RISC-V GCC 均可直接编译：

### Windows（PowerShell）
```powershell
cd firmware\safehub_ch32v003
.\build.ps1                              # 编译全部 3 个目标
.\build.ps1 -Board SAFEHUB_ISO480_CN     # 仅编译国产隔离版
.\build.ps1 -GccPath "C:\path\to\riscv-none-elf-gcc.exe"
```

### Linux / macOS / MSYS2（Make）
```bash
cd firmware/safehub_ch32v003
make all                                 # 编译全部 3 个目标
make single BOARD=SAFEHUB_ISO480         # 仅编译旗舰隔离版
make single PREFIX=riscv64-unknown-elf-  # 指定工具链前缀
```

### PlatformIO
```bash
cd firmware/safehub_ch32v003
pio run                                  # 编译全部环境
pio run -e safehub_iso480_cn -t upload   # 烧录国产隔离版
```

### 预编译文件（`prebuilt/`）
- [`prebuilt/safehub_5g.bin`](prebuilt/safehub_5g.bin) / [`.hex`](prebuilt/safehub_5g.hex)
- [`prebuilt/safehub_iso480.bin`](prebuilt/safehub_iso480.bin) / [`.hex`](prebuilt/safehub_iso480.hex)
- [`prebuilt/safehub_iso480_cn.bin`](prebuilt/safehub_iso480_cn.bin) / [`.hex`](prebuilt/safehub_iso480_cn.hex)

> `.hex` 文件已通过 `--change-addresses 0x08000000` 偏移至 `CH32V003` 物理 Flash 基址，可直接用 **WCH-LinkUtility** 或 **MounRiver Studio** 导入烧录；`.bin` 文件可直接用 `minichlink` 烧录。

---

## 3. 硬件接线与烧录（`J3` 4-Pin 排针）

正面丝印从左至右：`3V3  GND  SWIO  TX`

| `J3` 引脚 | 丝印 | MCU 引脚 | 连接 WCH-LinkE | 说明 |
| :---: | :---: | :---: | :--- | :--- |
| 1 | `3V3` | `VDD` | `3V3` | 参考电源（板卡已接外部 5V 时建议仅接 GND/SWIO/RX，勿双电源冲突） |
| 2 | `GND` | `VSS` | `GND` | 隔离次级地（**切勿与高压地环路测试同时连接非隔离烧录器**） |
| 3 | `SWIO` | `PD1` (Pin 18) | `SWDIO` | 单线调试/烧录口（固件绝不修改 `PD1` 与 `PD7/NRST` 复用，并保留 `200ms` 上电宽限期） |
| 4 | `TX` | `PD5` (Pin 2) | `RX` | `USART1_TX` 遥测输出，`115200 8N1` |

使用 `minichlink` 烧录示例：
```bash
minichlink -w prebuilt/safehub_iso480_cn.bin flash -b
```

---

## 4. 按键交互与 WS2812B 指示灯定义

### 按键操作（`B1–B4` / `SW101–SW401`）
- **短按（`< 0.8 s`）**：
  - 正常 / 倒灌预警状态：切换该口 **VBUS 开启 ↔ 仅数据模式（Data-Only）**；
  - 故障红灯锁存状态：拉低 `PORTx_EN` `80 ms` 清除 eFuse 锁存，随后软启动恢复供电。
- **长按（`≥ 1.5 s`）**：强制立即关断该口 VBUS，进入仅数据模式。
- **组合键 `B1 + B4` 同按（`≥ 2.0 s`）**：紧急 **ALL-PORTS-OFF**，一键切断全部 4 口 VBUS。

### LED 颜色图例（`D5=SYS` → `D103..D403=P1..P4`）
| 位置 | 颜色 / 动效 | 含义 |
| :--- | :--- | :--- |
| **端口灯 `P1–P4`** | 绿色常亮（暗绿） | 正常供电（暗绿表示 `5G`/`Iso480` 未连 PC、Hub 主控尚未开启 VBUS） |
| **端口灯 `P1–P4`** | 蓝色常亮 | 仅数据模式（VBUS 已断开，数据线保持连通，无外部倒灌） |
| **端口灯 `P1–P4`** | 黄色常亮 / 慢闪 | 检测到外部电压（断电时 `VBUS > 0.8V`）或反向倒灌电流（`I < -20mA` / `RCB` 动作） |
| **端口灯 `P1–P4`** | 红色快闪 | 过流 / 短路 / 过压故障锁存关断（排除故障后短按对应按键恢复） |
| **系统灯 `D5`** | 绿色呼吸 | 外部 `5V/5A` 全功率实验室模式，整机正常 |
| **系统灯 `D5`** | 青色呼吸 | 无外部 DC，处于 `2W` 隔离辅助总线供电模式（注意总电流余量 ~200mA） |
| **系统灯 `D5`** | 黄色呼吸 / 红色慢闪 | 有端口处于倒灌预警（黄）或故障锁存（红） |
| **系统灯 `D5`** | 橙红色快闪 | 主 `+5V` 总线欠压（`<4.35V`）、过压（`>5.55V`）或总电流超限 |

---

## 5. UART 串口遥测协议（`115200 8N1`）

每 `500 ms` 输出一行结构化数据：
```text
$SH,ms=12500,board=SafeHub-Iso480-CN,mode=LAB5V,vmain=5016,imain=380,vext=5080,p1=ON:5008:220:H,p2=DATA:0:0:L,p3=WARN:4968:-2:L,p4=ON:5004:85:H
```
- `pX=<STATE>:<VBUS_mV>:<I_mA>:<FLT_PIN>`（`H`=高电平，`L`=低电平；若 `INA3221` 空贴则 `VBUS_mV = -1`）。
- 状态变化时立即输出事件行：`#EVT,ms=...,p=1,evt=FAULT_LATCH,code=3`（`code` 位掩码：`1=HW_FLT`, `2=SW_OC`, `4=UV_SHORT`）。
- 配套 Python 实时终端工具见 [`../../tools/safehub_monitor.py`](../../tools/safehub_monitor.py)。

---

## 6. 首板实测时重点校准项

1. **WS2812B-2020 时序**：`src/drivers.c` 中 `WS_T0H_TICKS = 11` / `WS_T1H_TICKS = 32` 按 `48 MHz` `SysTick`（1 tick = 20.83 ns）及反汇编循环开销估算（`T0H ≈ 250–333 ns`, `T1H ≈ 667–771 ns`）。若出现灯色错乱，请用逻辑分析仪抓取 `PC0`（与 `U9` 输出）波形并微调这 4 个宏。
2. **INA3221 兼容性**：启动时打印 `MFR/DIE` ID（原厂 TI 为 `0x5449 / 0x3220`）。国产兼容片即便 ID 不同也不会被拒收，但建议用万用表/电子负载实测校核电流偏置与线性度。
3. **无外接 `INA3221` 降级**：若 `SafeHub-Iso480-CN` 空贴 `U6/U7`，串口会提示 `NOT_FOUND (DNP/degraded mode)`，按键开关 VBUS 与 `LM66100.ST` 基础告警仍正常工作（但无法做精确软件过流锁存与 `AUX2W` 模式识别）。
