# Mega-Hunt LCD Panel Kit

STM32F4 Series LCD Panel Driver Kit, supporting multiple LCD panels driven via QSPI bus.

## Introduction

Mega-Hunt LCD Panel Kit is an LCD panel driver library based on STM32F4xx microcontrollers, supporting various common LCD panels (including CO5300, NV3041A, ST77916) communicating via the MH242X QSPI bus.

## Project Structure

```
├── SYSTEM/
│   ├── delay/              # Delay Function Module
│   │   ├── delay.c
│   │   └── delay.h
│   ├── lcd_panel/          # LCD Panel Driver
│   │   ├── bus/            # Bus Driver
│   │   │   └── lcd_bus_mh242x.c    # MH242X QSPI Bus
│   │   ├── panel/          # Panel Driver
│   │   │   ├── lcd_panel_co5300.c  # CO5300 Panel
│   │   │   ├── lcd_panel_nv3041a.c # NV3041A Panel
│   │   │   └── lcd_panel_st77916.c # ST77916 Panel
│   │   └── lcd_if.h        # LCD Interface Definition
│   └── sysclk/             # System Clock Calculation
│       ├── syscalc.c
│       └── syscalc.h
├── USER/                   # User Application Code
│   ├── board_lcd.c/h       # Board-level LCD Initialization
│   ├── main.c              # Main Program
│   ├── MH242x_it.c/h       # Interrupt Handling
│   └── MH242x_conf.h       # Configuration File
└── LICENSE
```

## Supported LCD Panels

- **CO5300** - 2.8 inch TFT LCD Panel
- **NV3041A** - TFT LCD Panel Driver
- **ST77916** - TFT LCD Panel Driver

## Features

- Supports QSPI bus communication
- Multi-panel driver support
- Hardware DMA transfer support
- Window setting and pixel filling
- Display on/off control
- Panel ID reading

## Hardware Requirements

- STM32F4xx series microcontroller
- MH242X QSPI LCD module
- Supported LCD panels (CO5300/NV3041A/ST77916)

## Quick Start

### 1. Initialize LCD Bus

```c
// Create QSPI bus
mh242x_qspi_bus_cfg_t qspi_cfg = {
    // Configuration parameters
};
lcd_bus_t *bus = lcd_bus_create_mh242x_qspi(&qspi_cfg);
```

### 2. Create Panel Instance

```c
// Create CO5300 panel
lcd_panel_t *panel = lcd_panel_create_co5300(bus, NULL);
```

### 3. Initialize and Use

```c
// Initialize panel
lcd_panel_init(panel);

// Turn on display
lcd_panel_display_on(panel, true);

// Fill color
lcd_panel_fill(panel, 0, 0, 320, 240, 0xFFFF);
```

## API Overview

### Panel Operations

| Function | Description |
|------|------|
| `lcd_panel_create_co5300()` | Create CO5300 panel instance |
| `lcd_panel_create_nv3041a()` | Create NV3041A panel instance |
| `lcd_panel_create_st77916()` | Create ST77916 panel instance |
| `lcd_panel_init()` | Initialize panel |
| `lcd_panel_flush()` | Flush pixel data |
| `lcd_panel_fill()` | Fill area with color |
| `lcd_panel_display_on()` | Control display on/off |

### Bus Operations

| Function | Description |
|------|------|
| `lcd_bus_create_mh242x_qspi()` | Create MH242X QSPI bus |

## Delay Functions

```c
// Microsecond delay
Delay_Us(100);

// Millisecond delay
Delay_Ms(100);
```

## Clock Calculation

```c
// Initialize timer
Calc_TimerInit();

// Start timing
Calc_TimerStart();

// Get runtime (milliseconds)
float time_ms = Calc_TimerGetTime(TIME_MS);

// Get runtime (seconds)
float time_s = Calc_TimerGetTime(TIME_SEC);
```

## Configuration File

Configure system parameters in `USER/MH242x_conf.h`, including pin definitions, clock configuration, etc.

## License

This project follows the MIT License. See the LICENSE file for details.

## Technical Support

If you have any questions or suggestions, please submit an Issue or Pull Request.