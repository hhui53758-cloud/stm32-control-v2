# 旋钮 OLED 演示固件

板载 R9 经 PA1 的 ADC1 通道 1 采样。OLED 显示原始 ADC 值、LED 翻转间隔和滚动曲线。板载 SW2 控制 LED2 闪烁的暂停与恢复。演示程序运行在内部 HSI 8 MHz，外部晶体的单独验证见[实测记录](../tests/bring-up.md)。

## 屏幕接线

演示使用七针、四线 SPI 模式的 128 × 64 OLED 模块。屏幕为外接件。

| OLED 标记 | 系统板端 |
| --- | --- |
| D0 / SCK | H2-1，PA5 |
| D1 / MOSI | H2-2，PA7 |
| D/C | H2-3，PA6 |
| CS | H2-4，PA4 |
| GND | H2-5，GND |
| VCC | H2-6，3.3 V |
| RES | U8-3，PA2 |

## 编译与下载

1. 在 STM32CubeIDE 中选择 **File → Import → Existing Projects into Workspace**，导入 [lesson01_gpio](lesson01_gpio/)。
2. 直接构建现有工程。配置来自 STM32Cube FW_F1 v1.8.7，ADC 与 SPI OLED 的实验逻辑在 [main.c](lesson01_gpio/Core/Src/main.c)。
3. 板子用 USB-C 供电，ST-Link 接 H1 的 SWDIO、SWCLK、GND，可接 NRST。H1-6 是板端 3.3 V，下载器自带的供电输出应避免与 USB 供电并联。
4. 通过 SWD 下载并运行工程。转动 R9，观察 OLED 曲线和 LED2 闪烁间隔是否变化。

发布副本已使用 STM32CubeIDE 2.2.0 自带的 GNU Tools for STM32 14.3.rel1 从源码重新编译和链接。驱动目录保留原有授权文件。
