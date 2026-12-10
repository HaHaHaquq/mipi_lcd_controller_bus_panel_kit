#ifndef __LCD_MIPI_DCS_H
#define __LCD_MIPI_DCS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lcd_if.h"

/* MIPI DCS 标准命令 */
#define MIPI_DCS_GET_DISPLAY_ID     0x04
#define MIPI_DCS_ENTER_SLEEP_MODE   0x10
#define MIPI_DCS_EXIT_SLEEP_MODE    0x11
#define MIPI_DCS_EXIT_INVERT_MODE   0x20
#define MIPI_DCS_ENTER_INVERT_MODE  0x21
#define MIPI_DCS_SET_DISPLAY_OFF    0x28
#define MIPI_DCS_SET_DISPLAY_ON     0x29
#define MIPI_DCS_SET_COLUMN_ADDRESS 0x2A
#define MIPI_DCS_SET_PAGE_ADDRESS   0x2B
#define MIPI_DCS_WRITE_MEMORY_START 0x2C
#define MIPI_DCS_SET_TEAR_ON        0x35
#define MIPI_DCS_SET_ADDRESS_MODE   0x36
#define MIPI_DCS_SET_PIXEL_FORMAT   0x3A

#define MIPI_DCS_MAX_LINE_PIXELS    480

typedef struct mipi_dcs_panel mipi_dcs_panel_t;

typedef struct {
    uint8_t    op_write_reg;
    uint8_t    op_write_gram;
    uint8_t    op_read_reg;
    uint8_t    read_dummy_cycles;
    bool       single_cmd_zero_param;//无参数命令附带一字节0x00
    uint16_t    rst_pre_ms; //reset前延时，高电平
    uint16_t    rst_low_ms; //reset低电平保持时间
    uint16_t    rst_post_ms; //reset恢复高电平之后等待时间
    lcd_err_t (*vendor_init)(mipi_dcs_panel_t *self);
}mipi_dcs_desc_t;

struct mipi_dcs_panel {
    lcd_panel_t         base;
    lcd_panel_cfg_t    cfg;
    const mipi_dcs_desc_t *desc;
};

/* MIPI DCS 公共helper，非vendor自定义 */
lcd_err_t lcd_mipi_dcs_write_reg(mipi_dcs_panel_t *self, uint8_t reg, const uint8_t *data, uint32_t len);
lcd_err_t lcd_mipi_dcs_write_reg_single(mipi_dcs_panel_t *self, uint8_t reg, uint8_t value);
lcd_err_t lcd_mipi_dcs_write_cmd(mipi_dcs_panel_t *self, uint8_t reg);
lcd_err_t lcd_mipi_dcs_set_window(mipi_dcs_panel_t *self, uint16_t x, uint16_t y, uint16_t w, uint16_t h);

/* 公共实例化装配函数 */
lcd_panel_t *lcd_mipi_dcs_panel_init_inst(mipi_dcs_panel_t *inst, lcd_bus_t *bus, const mipi_dcs_desc_t *desc,
                                          const lcd_panel_cfg_t *cfg, const lcd_panel_cfg_t *default_cfg);

#ifdef __cplusplus
}
#endif

#endif

