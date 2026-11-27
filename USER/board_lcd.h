#ifndef __BOARD_LCD_H
#define __BOARD_LCD_H

#include "lcd_if.h"

/* 装配底层 bus 与目标屏 panel，对外只返回统一基类句柄 */
lcd_panel_t *board_lcd_open(void);

#endif
