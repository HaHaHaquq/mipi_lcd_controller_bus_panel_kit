#ifndef __LCD_PANEL_NV3041A_H
#define __LCD_PANEL_NV3041A_H

#include "lcd_if.h"

/* 创建 NV3041A 面板实例（cfg 为 NULL 时使用默认 480x272 RGB565 配置） */
lcd_panel_t *lcd_panel_create_nv3041a(lcd_bus_t *bus, const lcd_panel_cfg_t *cfg);

#endif
