# LCD Panel Kit 驱动架构设计

同一份应用代码通过 `lcd_panel_t *` 绘图。换 LCD controller 时，板级代码选择另一份 Panel 驱动；保留屏幕、换 MCU 或总线（QSPI / FSMC 8080 / SPI）时，板级代码为同一份 Panel 驱动绑定新的设备 IO。

现有工程已实现两级 `ops` 分发，并抽离出 **MIPI DCS 公共基类（`lcd_mipi_dcs`）**：所有遵守 MIPI DCS 的屏（CO5300、ST77916、NV3041A）共用唯一一套 `g_mipi_dcs_ops` 与公共 helper，各自只保留协议描述表 `mipi_dcs_desc_t`、默认配置 `lcd_panel_cfg_t` 和私有 `vendor_init()`。默认组合是 CO5300 与 MH242x QSPI。当前入口见 [lcd_if.h](SYSTEM/lcd_panel/lcd_if.h) 和 [board_lcd.c](USER/board_lcd.c)。

## 层次与调用关系

```mermaid
flowchart LR
    App["应用 · lcd_draw_bitmap()"] -->|lcd_panel_ops_t| DCS["MIPI DCS 公共层 · g_mipi_dcs_ops"]
    DCS -->|vendor_init 钩子 / desc 描述表| Panel["Controller 配置 · CO5300 / ST77916 / NV3041A"]
    DCS -->|lcd_bus_ops_t| IO["设备 IO (MIPI DBI) · MH242x QSPI / FSMC"]
    IO --> HW["QSPI / FSMC 外设与 DMA"]
    Board["板级装配 · board_lcd_open()"] -.->|选择并装配| Panel
    Board -.->|注入 bus 实例与引脚配置| IO
```

| 层次 | 对应 MIPI 概念 | 职责 | 工程落点 |
| --- | --- | --- | --- |
| 板级装配 | Board / 类 DTS 绑定 | 为每块屏提供实例存储，选择 controller、IO、引脚和模组配置，向应用返回 `lcd_panel_t *` | [board_lcd.c](USER/board_lcd.c) |
| 统一接口 | 抽象契约 | 定义 `lcd_bus_t`、`lcd_panel_t`、错误码及 `static inline` 判空入口，上层只依赖此头 | [lcd_if.h](SYSTEM/lcd_panel/lcd_if.h) |
| MIPI DCS 公共基类 | **MIPI DCS**（标准指令集） | 提供唯一一套 `g_mipi_dcs_ops`、共享行缓冲与公共 helper，统一处理边界/对齐校验、偏移开窗（`0x2A/0x2B`）、写显存（`0x2C`）、复位流程、开关显示与读 ID | `SYSTEM/lcd_panel/panel/lcd_mipi_dcs.c/.h` |
| Controller 驱动 | 芯片私有配置（CMD2） | 填写 `mipi_dcs_desc_t` 与默认 `lcd_panel_cfg_t`，只实现芯片独有的 `vendor_init()`（如 MTP 屏简洁命令或 TFT 私有初始化表） | [panel](SYSTEM/lcd_panel/panel) |
| 设备 IO | **MIPI DBI**（8080/SPI/QSPI） | 执行一笔传输，处理线宽、片选时序、DMA 分段和传输完成，并提供板上复位、背光控制 | `SYSTEM/lcd_panel/bus/lcd_bus_mh242x_qspi.c`、`lcd_bus_mh242x_pin.h` |

> **设计模式落点：** Panel/DCS 持有设备 IO 接口且互不依赖具体实现，这是**桥接模式** + **依赖倒置**；`lcd_mipi_dcs.c` 统一执行总线初始化、复位与标准命令，通过 `desc->vendor_init` 回调芯片私有初始化，这是**模板方法 + 数据驱动（类静态 DTS）**；MH242x 后端把统一的 `lcd_bus_cmd_t` 映射到 QSPI/DMA 或 FSMC 操作，承担**适配器**角色。未来接入无 GRAM 的 **MIPI DPI（RGB/LTDC）** 屏时，可绕过 `lcd_mipi_dcs` 直接实现 `lcd_panel_ops_t`，上层应用代码保持不变。

以 CO5300 默认配置（466×466，`x_offset = 6`，`alignx = aligny = 2`）为例，应用调用 `lcd_draw_bitmap(lcd, 0, 0, 2, 1, pixels)`（或满足 2 像素对齐的 `2×2` 区域）：

1. 公共入口通过 `lcd->ops->lcd_flush` 进入 `lcd_mipi_dcs.c` 中的共享实现 `dcs_flush()`。回调拿到的是 `base` 成员地址，通过 `CONTAINER_OF(panel, mipi_dcs_panel_t, base)` 取回该屏的 `cfg` 和 `desc`，并执行边界与 `alignx / aligny` 对齐检查。
2. `lcd_mipi_dcs_set_window()` 叠加 `x_offset = 6`，写 `0x2A` 设置列范围 `6..7`，写 `0x2B` 设置行范围，再按 `desc->op_write_gram`（`0x32`）提交写显存事务，地址为 `0x002C00`，线宽为 `1C_1A_4D`。
3. `lcd_bus_send()` 通过 `bus->ops->send` 进入 MH242x QSPI 后端，DMA 发送 RGB565 字节流，完成后逐层返回状态。实现见 [CO5300 驱动](SYSTEM/lcd_panel/panel/lcd_panel_co5300.c)。

## 对象归属、三层内嵌继承与板级装配

**所有 MIPI DCS 屏共用唯一一张 `static const lcd_panel_ops_t g_mipi_dcs_ops`，每块物理屏拥有自己的可变实例状态。** 以 CO5300 为例，内存采用三层连续结构体嵌套：

```c
/* co5300_panel_t ⊃ mipi_dcs_panel_t ⊃ lcd_panel_t */
typedef struct {
    mipi_dcs_panel_t dcs;        /* 内嵌 MIPI DCS 基类（内含 lcd_panel_t base） */
    uint8_t          brightness;
    uint8_t          hbm_brightness;
} co5300_panel_t;
```

- **为什么使用 `CONTAINER_OF`：** 单块连续静态内存，无动态分配和额外 `void *priv` 指针跳转；编译期通过 `offsetof` 计算常量偏移（偏移为 0 时零额外指令）；不强依赖基类位于首成员，支持安全扩展与同型号多实例并发，同时对外仅暴露极简的 `lcd_panel_t *` 隐藏私有字段。
- **多实例与板级持有（演进方向）：** 当前各 Panel factory 与 MH242x bus factory 各自复用单个静态对象，连续创建两块同型号屏时会互相覆盖。建议在装配头文件中暴露具体对象类型，由板级代码静态分配实例并通过 `*_bind()` / `lcd_mipi_dcs_panel_init_inst()` 绑定：

```c
static mh242x_qspi_io_t lcd0_io;
static co5300_panel_t lcd0;

lcd_panel_t *board_lcd_open(void)
{
    if (mh242x_qspi_io_bind(&lcd0_io, &g_board_qspi_cfg) != LCD_OK) {
        return NULL;
    }
    if (co5300_panel_bind(&lcd0, &lcd0_io.base, NULL) != LCD_OK) {
        return NULL;
    }
    return &lcd0.base;
}
```

- **绑定与初始化：** `lcd_mipi_dcs_panel_init_inst()` 复制 `cfg`（缺省用 `default_cfg`），保存 `desc`，将 `base.ops` 指向共享的 `g_mipi_dcs_ops`，将 `base.info` 指向实例自身的 `cfg.info`，并写入 `base.bus`。应用拿到有效句柄后调用 `lcd_init()`，由公共 `dcs_init()` 统一初始化总线、按 `desc->rst_*_ms` 复位屏幕并回调 `desc->vendor_init()`。
- **对象与配置的寿命：** Panel 实例持有配置副本，共享只读的 `mipi_dcs_desc_t` 与厂商寄存器表（存 Flash）。应用必须传递原始句柄指针；单独值拷贝 `*lcd` 会破坏 `base` 与外层对象的偏移关系。
- **两块屏共用 QSPI 时：** 当前 `lcd_bus_t` 同时包含传输、复位和背光，逻辑上对应一块屏的设备 IO。多屏共享同一 QSPI 外设时，可再拆分 `qspi_host_t` 持有外设、DMA 与仲裁状态，各设备 IO 独立持有 CS、RST、BL；同一块屏并发绘制时，需把“设列窗口、设行窗口、写像素”作为原子操作串行化。

## 公共接口约定

| 操作 / 字段 | 约定与行为 |
| --- | --- |
| `lcd_draw_bitmap()` | 使用可见区逻辑坐标，偏移（`x_offset / y_offset`）由 `lcd_mipi_dcs_set_window()` 自动叠加。接收紧密排列的 RGB565（高字节在前）。空指针、零尺寸、越界或不满足 `alignx / aligny` 对齐（如 CO5300 要求 2 像素对齐）时返回 `LCD_ERR_INVALID_ARG`。 |
| `lcd_panel_cfg_t` | `info` 描述物理几何属性（`width/height/x_offset/y_offset/bpp/alignx/aligny`）；外层描述寄存器行为（`colmod` 对应 `0x3A`，`madctl` 对应 `0x36`，`invert` 对应 `0x21/0x20`，`vendor_cfg` 预留私有扩展）。例如 RGB565 下 CO5300 `colmod = 0x55`，ST77916 为 `0x05`，NV3041A 为 `0x01`。 |
| `mipi_dcs_desc_t` | 参数化芯片协议细节：`op_write_reg` / `op_write_gram`、`op_read_reg` 与 `read_dummy_cycles`（CO5300/NV3041A 为 `0x03/0`，ST77916 为 `0x0B/8`）、`single_cmd_zero_param`（`0x11/0x29/0x28` 是否附带 1 字节 `0x00`）以及三段复位延时。 |
| `lcd_fill_rect()` | 颜色为 RGB565 数值（如 `0xF800`）。`lcd_mipi_dcs.c` 维护唯一一份共享行缓冲 `dcs_line_buf`（按最大宽 480 像素配置，避免多屏各占一份 RAM），有 `send_repeat` 时按行重复 DMA 发送，中途出错立即返回。 |
| 同步与错误 | 阻塞绘图返回 `LCD_OK` 时，总线事务与 DMA 已结束，调用方可复用像素缓冲区。初始化或绘图遇首个错误即透传原始错误码；IO 等待应设超时，超时或总线异常分别返回 `LCD_ERR_TIMEOUT` 和 `LCD_ERR_BUS`。 |
| 可选操作 | 不支持的接口（如只写 IO 的 `lcd_read_id()`）返回 `LCD_ERR_UNSUPPORTED`。后续接入异步刷新时通过 `tx_async` 完成回调交还缓冲区。 |

## 从当前 demo 迁移与后续演进

1. **已完成公共化收口：** `lcd_mipi_dcs.c` 统一收口矩形与对齐校验、偏移开窗、共享行缓冲、`flush / fill / read_id / display_on` 及复位流程；各 controller 驱动（CO5300 / ST77916 / NV3041A）仅保留描述表与 `vendor_init()`；`bus/` 层拆分 `lcd_bus_mh242x_pin.h` 与 `lcd_bus_mh242x_qspi.c`（数据脚建议使用 50MHz/100MHz 速度以支持 36MHz QSPI），为 FSMC 8080 总线复用引脚定义铺路。
2. **下一步：板级持有实例（多屏支持）：** 引入 `*_bind()` 替代驱动内部单静态对象，在模拟 IO 上同时绑定两块 CO5300 验证句柄隔离；在模拟 IO 上注入 `0x29` 写失败，验证 `lcd_init()` 准确透传错误码。
3. **切屏与回归验证：** 换屏时仅修改 [board_lcd.c](USER/board_lcd.c) 的创建调用，并在 [Keil 工程](USER/Project.uvprojx) 中确保 `lcd_mipi_dcs.c` 与对应 bus/panel `.c` 文件已加入 target；上层示例（[应用入口](USER/main.c)）按 `lcd->info` 尺寸和对齐要求绘制，无需改动任何业务代码。
