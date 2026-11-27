#ifndef __LCD_PANEL_CO5300_H
#define __LCD_PANEL_CO5300_H

#include "lcd_if.h"

/* cfg 传 NULL 使用默认 466x466 (x_offset=6) RGB565 配置 */
lcd_panel_t *lcd_panel_create_co5300(lcd_bus_t *bus, const lcd_panel_cfg_t *cfg);

#endif
