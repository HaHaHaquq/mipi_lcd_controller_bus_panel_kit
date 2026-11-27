#ifndef __LCD_PANEL_ST77916_H
#define __LCD_PANEL_ST77916_H

#include "lcd_if.h"

/* cfg 传 NULL 使用默认 360x360 RGB565 配置；子类实现隐藏在 .c 内 */
lcd_panel_t *lcd_panel_create_st77916(lcd_bus_t *bus, const lcd_panel_cfg_t *cfg);

#endif
