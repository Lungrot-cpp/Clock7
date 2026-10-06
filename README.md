# Clock7

四位七段机械时钟，包含 ESP32 原版固件、MSPM0G3519 移植工程，以及 Fusion 360 和 3MF 打印模型。

本仓库基于 [CidVonHighwind/Clock7](https://github.com/CidVonHighwind/Clock7)，保留原始固件、模型和许可证，并收录四位机构修配模型、导轨间隙变体及 MSPM0 固件。下面的英文介绍与照片来自原项目。

## 文件导航

| 路径 | 内容 |
| --- | --- |
| `src/`、`platformio.ini` | 原版 ESP32 / PlatformIO 固件 |
| `fusion 360 files/` | 原项目 Fusion 360 模型 |
| [Clock7_MSPM0_Keil](Clock7_MSPM0_Keil/README_烧录与校准.md) | MSPM0G3519 Keil 工程、接线、烧录与校准说明 |
| [output](output/使用说明.md) | 四位机构修配模型、86 件零件、256 mm 分盘与验证记录 |
| [0.15 mm 导轨](output/Guide_Clearance_015/README_重打说明.md) | 导轨间隙变体与重打说明 |
| [0.20 mm 导轨](output/Guide_Clearance_020/README_重打说明.md) | 导轨间隙变体与重打说明 |
| `Clock7_3MF_Prototype.zip` | 3MF 修配原型打包文件 |
| `Clock7_Guides_015_Reprint.zip`、`Clock7_Guides_020_Reprint.zip` | 导轨重打包 |

打印前请阅读对应说明。修配模型仍是试制版本，尚未完成实物打印、磁力回位和长期走时验证；MSPM0 工程的烧录、接线与校准以其独立说明为准。

## 许可证与来源

原项目使用 [Apache License 2.0](LICENSE)，本仓库保留该许可证。`output/SOURCE_LICENSE` 和 `Clock7_MSPM0_Keil/Original_Clock7_LICENSE` 保留原许可证副本；`Vendor/` 内的 TI 与 Arm/CMSIS 文件保留各自许可证和版权声明。

## 原项目介绍

ESP32-based seven segment clock using stepper motor.

![Clock Image 4](img/20260111_182323.jpg)

## Hardware

- ESP32
- 4x 28BYJ-48 stepper motors with ULN2003 drivers
- Rotary encoder for calibrating and setting the time

## Building

This is a PlatformIO project. Use the following commands:

```bash
pio run                     # Build
pio run --target upload     # Upload to ESP32
pio device monitor          # Serial monitor
```

## Video

[![Clock7 Video](https://img.youtube.com/vi/xVwXEVpJpaA/0.jpg)](https://www.youtube.com/watch?v=xVwXEVpJpaA&t=1s)

## Images

![Clock Image 4](img/IMG_0498.jpg)
![Clock Image 7](img/IMG_0505.jpg)
![Clock Image 2](img/20250722_111409.jpg)
![Clock Image 5](img/IMG_0501.jpg)
![Clock Image 3](img/20250722_114047.jpg)
![Clock Image 6](img/IMG_0503.jpg)
![Clock Image 1](img/20250722_110830.jpg)
