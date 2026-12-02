# Mega-Hunt LCD Panel Kit

STM32F4 系列 LCD 面板驱动套件，支持多种 LCD 面板通过 QSPI 总线驱动。

## 简介

Mega-Hunt LCD Panel Kit 是一个基于 STM32F4xx 微控制器的 LCD 面板驱动库，支持多种常见 LCD 面板（包括 CO5300、NV3041A、ST77916），通过 MH242X QSPI 总线进行通信。

## 项目结构

```
├── SYSTEM/
│   ├── delay/              # 延时函数模块
│   │   ├── delay.c
│   │   └── delay.h
│   ├── lcd_panel/          # LCD 面板驱动
│   │   ├── bus/            # 总线驱动
│   │   │   └── lcd_bus_mh242x.c    # MH242X QSPI 总线
│   │   ├── panel/          # 面板驱动
│   │   │   ├── lcd_panel_co5300.c  # CO5300 面板
│   │   │   ├── lcd_panel_nv3041a.c # NV3041A 面板
│   │   │   └── lcd_panel_st77916.c # ST77916 面板
│   │   └── lcd_if.h        # LCD 接口定义
│   └── sysclk/             # 系统时钟计算
│       ├── syscalc.c
│       └── syscalc.h
├── USER/                   # 用户应用代码
│   ├── board_lcd.c/h       # 板级 LCD 初始化
│   ├── main.c              # 主程序
│   ├── MH242x_it.c/h       # 中断处理
│   └── MH242x_conf.h       # 配置文件
└── LICENSE
```

## 支持的 LCD 面板

- **CO5300** - 2.8 寸 TFT LCD 面板
- **NV3041A** - TFT LCD 面板驱动
- **ST77916** - TFT LCD 面板驱动

## 功能特性

- 支持 QSPI 总线通信
- 多面板驱动支持
- 硬件 DMA 传输支持
- 窗口设置和像素填充
- 显示开关控制
- 面板 ID 读取

## 硬件要求

- STM32F4xx 系列微控制器
- MH242X QSPI LCD 模块
- 支持的 LCD 面板（CO5300/NV3041A/ST77916）

## 快速开始

### 1. 初始化 LCD 总线

```c
// 创建 QSPI 总线
mh242x_qspi_bus_cfg_t qspi_cfg = {
    // 配置参数
};
lcd_bus_t *bus = lcd_bus_create_mh242x_qspi(&qspi_cfg);
```

### 2. 创建面板实例

```c
// 创建 CO5300 面板
lcd_panel_t *panel = lcd_panel_create_co5300(bus, NULL);
```

### 3. 初始化并使用

```c
// 初始化面板
lcd_panel_init(panel);

// 开启显示
lcd_panel_display_on(panel, true);

// 填充颜色
lcd_panel_fill(panel, 0, 0, 320, 240, 0xFFFF);
```

## API 概览

### 面板操作

| 函数 | 描述 |
|------|------|
| `lcd_panel_create_co5300()` | 创建 CO5300 面板实例 |
| `lcd_panel_create_nv3041a()` | 创建 NV3041A 面板实例 |
| `lcd_panel_create_st77916()` | 创建 ST77916 面板实例 |
| `lcd_panel_init()` | 初始化面板 |
| `lcd_panel_flush()` | 刷新像素数据 |
| `lcd_panel_fill()` | 填充区域颜色 |
| `lcd_panel_display_on()` | 控制显示开关 |

### 总线操作

| 函数 | 描述 |
|------|------|
| `lcd_bus_create_mh242x_qspi()` | 创建 MH242X QSPI 总线 |

## 延时函数

```c
// 微秒延时
Delay_Us(100);

// 毫秒延时
Delay_Ms(100);
```

## 时钟计算

```c
// 初始化计时器
Calc_TimerInit();

// 启动计时
Calc_TimerStart();

// 获取运行时间（毫秒）
float time_ms = Calc_TimerGetTime(TIME_MS);

// 获取运行时间（秒）
float time_s = Calc_TimerGetTime(TIME_SEC);
```

## 配置文件

在 `USER/MH242x_conf.h` 中配置系统参数，包括引脚定义、时钟配置等。

## 许可证

本项目遵循 MIT 许可证。参见 LICENSE 文件了解详情。

## 技术支持

如有问题或建议，请提交 Issue 或 Pull Request。