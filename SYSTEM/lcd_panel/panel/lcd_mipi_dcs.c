#include "lcd_mipi_dcs.h"
#include "lcd_if.h"
#include <stdint.h>

static uint8_t dcs_line_buf[MIPI_DCS_MAX_LINE_PIXELS * 4];

lcd_err_t lcd_mipi_dcs_write_reg(mipi_dcs_panel_t *self, uint8_t reg, const uint8_t *data, uint32_t len)
{
    lcd_bus_cmd_t cmd = {
        .opcode = self->desc->op_write_reg,
        .addr_bits = 24,
        .addr = ((uint32_t)reg << 8)&0x0000FF00,
        .lines_mode = (len > 0) ? LCD_LINES_MODE_1C_1A_1D : LCD_LINES_MODE_1C_1A_0D,
        .dummy_cycles = 0,
    };
    return lcd_bus_send(self->base.bus, &cmd, data, len);
}

lcd_err_t lcd_mipi_dcs_write_reg_single(mipi_dcs_panel_t *self, uint8_t reg, uint8_t value)
{
    return lcd_mipi_dcs_write_reg(self, reg, &value, 1);
} 

lcd_err_t lcd_mipi_dcs_write_cmd(mipi_dcs_panel_t *self, uint8_t reg)
{
    if (self->desc->single_cmd_zero_param) {
        return lcd_mipi_dcs_write_reg_single(self, reg, 0x00);
    }
    return lcd_mipi_dcs_write_reg(self, reg, NULL, 0);
}

lcd_err_t lcd_mipi_dcs_set_window(mipi_dcs_panel_t *self, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    const lcd_panel_info_t *info = &self->cfg.info;
    uint16_t xs = x + info->x_offset;
    uint16_t xe = xs + w - 1;
    uint16_t ys = y + info->y_offset;
    uint16_t ye = ys + h - 1;

    uint8_t col[4] = { (uint8_t)(xs >> 8), (uint8_t)xs, (uint8_t)(xe >> 8), (uint8_t)xe };
    uint8_t row[4] = { (uint8_t)(ys >> 8), (uint8_t)ys, (uint8_t)(ye >> 8), (uint8_t)ye };

    lcd_err_t err = lcd_mipi_dcs_write_reg(self, MIPI_DCS_SET_COLUMN_ADDRESS, col, 4);
    if (err != LCD_OK) return err;
    return lcd_mipi_dcs_write_reg(self, MIPI_DCS_SET_PAGE_ADDRESS, row, 4);
}

static bool check_rect(const lcd_panel_info_t *info,
                       uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    if (w == 0 || h == 0) return false;
    if ((uint32_t)x + w > info->width || (uint32_t)y + h > info->height) return false;
    if (info->alignx > 1 && ((x % info->alignx) || (w % info->alignx))) return false;
    if (info->aligny > 1 && ((y % info->aligny) || (h % info->aligny))) return false;
    return true;
}

lcd_err_t dcs_init(lcd_panel_t *panel)
{
    mipi_dcs_panel_t *self = CONTAINER_OF(panel, mipi_dcs_panel_t, base);
    const mipi_dcs_desc_t *desc = self->desc;
    lcd_bus_t *bus = panel->bus;

    /* 初始化通信总线 */
    lcd_err_t err = lcd_bus_init(bus); 
    if(err != LCD_OK) return err;

    if(bus->ops->set_rst && bus->ops->delay_ms){
        bus->ops->set_rst(bus, 1);
        if (desc->rst_pre_ms)  bus->ops->delay_ms(desc->rst_pre_ms);
        bus->ops->set_rst(bus, 0);
        if (desc->rst_low_ms)  bus->ops->delay_ms(desc->rst_low_ms);
        bus->ops->set_rst(bus, 1);
        if (desc->rst_post_ms) bus->ops->delay_ms(desc->rst_post_ms);
    }
    if(desc->vendor_init){
        return desc->vendor_init(self);
    }
    return LCD_OK;
}

static lcd_err_t dcs_flush(lcd_panel_t *panel, uint16_t x, uint16_t y, uint16_t w, uint16_t h, const void *pixels)
{
    mipi_dcs_panel_t *self = CONTAINER_OF(panel, mipi_dcs_panel_t, base);
    const lcd_panel_info_t *info = &self->cfg.info;

    if (!pixels || !check_rect(info, x, y, w, h)) return LCD_ERR_INVALID_ARG;

    lcd_err_t err = lcd_mipi_dcs_set_window(self, x, y, w, h);
    if (err != LCD_OK) return err;

    lcd_bus_cmd_t gram_cmd = {
        .opcode       = self->desc->op_write_gram,
        .addr_bits    = 24,
        .addr         = ((uint32_t)MIPI_DCS_WRITE_MEMORY_START << 8),
        .lines_mode   = LCD_LINES_MODE_1C_1A_4D,
        .dummy_cycles = 0,
    };
    uint32_t bytes = (uint32_t)w * (uint32_t)h * (info->bpp / 8);
    return lcd_bus_send(panel->bus, &gram_cmd, pixels, bytes);
}

static lcd_err_t dcs_fill(lcd_panel_t *panel, uint16_t x, uint16_t y,
                          uint16_t w, uint16_t h, uint16_t color)
{
    mipi_dcs_panel_t *self = CONTAINER_OF(panel, mipi_dcs_panel_t, base);
    const lcd_panel_info_t *info = &self->cfg.info;

    if (w > MIPI_DCS_MAX_LINE_PIXELS || !check_rect(info, x, y, w, h)) {
        return LCD_ERR_INVALID_ARG;
    }

    lcd_err_t err = lcd_mipi_dcs_set_window(self, x, y, w, h);
    if (err != LCD_OK) return err;

    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFF);
    for (uint16_t i = 0; i < w; i++) {
        dcs_line_buf[i * 2]     = hi;
        dcs_line_buf[i * 2 + 1] = lo;
    }

    lcd_bus_cmd_t gram_cmd = {
        .opcode       = self->desc->op_write_gram,
        .addr_bits    = 24,
        .addr         = ((uint32_t)MIPI_DCS_WRITE_MEMORY_START << 8)&0x0000FF00,
        .lines_mode   = LCD_LINES_MODE_1C_1A_4D,
        .dummy_cycles = 0,
    };
    return lcd_bus_send_repeat(panel->bus, &gram_cmd, dcs_line_buf, (uint16_t)(w * 2), h);
}

static lcd_err_t dcs_read_id(lcd_panel_t *panel, uint8_t *id, uint8_t len)
{
    mipi_dcs_panel_t *self = CONTAINER_OF(panel, mipi_dcs_panel_t, base);
    lcd_bus_cmd_t cmd = {
        .opcode       = self->desc->op_read_reg,
        .addr_bits    = 24,
        .addr         = ((uint32_t)MIPI_DCS_GET_DISPLAY_ID << 8)&0x0000FF00,
        .lines_mode   = LCD_LINES_MODE_1C_1A_1D,
        .dummy_cycles = self->desc->read_dummy_cycles,
    };
    return lcd_bus_recv(panel->bus, &cmd, id, len);
}

static lcd_err_t dcs_display_on(lcd_panel_t *panel, bool on)
{
    mipi_dcs_panel_t *self = CONTAINER_OF(panel, mipi_dcs_panel_t, base);
    return lcd_mipi_dcs_write_cmd(self, on ? MIPI_DCS_SET_DISPLAY_ON : MIPI_DCS_SET_DISPLAY_OFF);
}

/* 所有 MIPI DCS 屏共用这唯一一套 ops */
static const lcd_panel_ops_t g_mipi_dcs_ops = {
    .lcd_init       = dcs_init,
    .lcd_flush      = dcs_flush,
    .lcd_fill       = dcs_fill,
    .lcd_read_id    = dcs_read_id,
    .lcd_display_on = dcs_display_on,
};

lcd_panel_t *lcd_mipi_dcs_panel_init_inst(mipi_dcs_panel_t *inst, lcd_bus_t *bus,
                                          const mipi_dcs_desc_t *desc,
                                          const lcd_panel_cfg_t *cfg,
                                          const lcd_panel_cfg_t *default_cfg)
{
    if (!inst || !bus || !desc || !default_cfg) return NULL;
    inst->cfg       = cfg ? *cfg : *default_cfg;
    inst->desc      = desc;
    inst->base.ops  = &g_mipi_dcs_ops;
    inst->base.info = &inst->cfg.info;
    inst->base.bus  = bus;
    return &inst->base;
}

