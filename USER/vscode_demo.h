#ifndef VSCODE_DEMO_H
#define VSCODE_DEMO_H

#include "lcd_if.h"

/* 466x466 RGB565 demo. Uses one 466x16 pixel buffer, no heap. */
lcd_err_t vscode_demo_start(lcd_panel_t *lcd);

/* Call periodically; elapsed_ms is the time since the previous call. */
lcd_err_t vscode_demo_tick(uint16_t elapsed_ms);

#endif
