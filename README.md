# STM32 Control V2 系统板

一块基于 **STM32F103C8T6** 的四层实验板，用于练习板级供电、SWD 下载、GPIO、ADC 和外设通信。板上带 USB-C 供电、CH340X 转串口、状态灯、用户按键和 ADC 旋钮，可外接 SPI OLED 显示旋钮的实时曲线。

![STM32 Control V2 首板焊接后上电实物](images/stm32-board-assembled.jpg)

## 样板实测

已完成手工装配和基础调试。通过 SWD 下载点灯程序，验证 LED2、外部 8 MHz 晶体起振与时钟切换，以及 R9 旋钮在 SPI OLED 上的滚动曲线。电脑已识别 CH340X 串口设备。[实测记录](tests/bring-up.md)附有 OLED 初次显示棋盘格的实拍和各项验证结果。

## 硬件设计

```mermaid
flowchart LR
    USB["USB-C"] --> LDO["5 V → 3.3 V LDO"]
    LDO --> MCU["STM32F103C8T6"]
    USB --> CH["CH340X"]
    CH <-->|USART1| MCU
    IO["按键 SW2 · 旋钮 R9"] --> MCU
    MCU --> LED["状态灯 LED2"]
    MCU --> SPI["SPI OLED 或排针外设"]
    SWD["ST-Link"] <-->|SWD| MCU
```

| 接口与功能 | 连接 |
| --- | --- |
| USB-C | 5 V 供电。USB 数据线连接 CH340X，CH340X 接 MCU 的 USART1（PA9/PA10）。 |
| SWD（H1） | PA13 SWDIO、PA14 SWCLK、NRST、GND、3.3 V 参考。 |
| UART2（U8） | PA2 TX、PA3 RX，3.3 V 逻辑。OLED 演示占用 PA2 作屏幕复位。 |
| SPI（H2） | PA5 SCK、PA7 MOSI、PA6 MISO、PA4 CS。OLED 演示将 PA6 用作 D/C。 |
| I²C（U7） | PB6 SCL、PB7 SDA。 |
| 板载交互 | SW2 接 PA0，R9 接 PA1 ADC，LED2 接 PB0，按键与状态灯均为低有效。 |
| 负载实验端子（CN1） | 一端接 5 V，另一端是由 PB1 控制的低侧开关回路。首板该支路待排查和验证。 |

## 下载与复现

| 文件 | 用途 |
| --- | --- |
| [嘉立创 EDA 专业版工程快照](hardware/STM32_Control_V2_2026-10-30-17-01.epro2) | 可在专业版中导入，查看原理图和 PCB。 |
| [首批投板 Gerber](fabrication/Gerber_PCB1_2026-10-30.zip) | 四层制造文件，板框约 **69.98 × 69.09 mm**。两内层为 GND。 |
| [单板 BOM](hardware/BOM.md) | 包含设计料号及 LDO1 的实装替代说明。 |
| [顶层 PCB](images/pcb-top.png) · [底层 PCB](images/pcb-bottom.png) | 首批 Gerber 生成的预览。 |
| [演示固件](firmware/README.md) | STM32CubeIDE 工程、OLED 接线和烧录说明。 |
| [实测记录](tests/bring-up.md) | 上电、下载和功能验证结果。 |

Gerber 与 BOM 为首批制造时的导出件。可编辑工程是同日 17:01 保存的快照，三份文件来自不同导出时间。复刻首批板可用仓库里的原 Gerber。修改硬件后，应从同一次工程保存重新导出 Gerber 和 BOM。
