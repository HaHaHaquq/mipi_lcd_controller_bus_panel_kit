#include "lcd_panel_co5300.h"

#define CO5300_OP_WRITE_REG     0x02
#define CO5300_OP_WRITE_GRAM    0x32
#define CO5300_OP_READ_REG      0x03
#define CO5300_MAX_LINE_PIXELS  466

typedef struct {
    lcd_panel_t     base;
    lcd_panel_cfg_t cfg;
    uint8_t         brightness;
    uint8_t         hbm_brightness;
} co5300_panel_t;

static co5300_panel_t s_co5300_panel;
static uint8_t s_co5300_line_buf[CO5300_MAX_LINE_PIXELS * 2];

static lcd_err_t write_reg_buf(lcd_bus_t *bus, uint8_t reg, const uint8_t *data, uint32_t len)
{
    lcd_bus_cmd_t cmd = {
        .opcode       = CO5300_OP_WRITE_REG,
        .addr_bits    = 24,
        .addr         = ((uint32_t)reg << 8) & 0x0000FF00,
        .lines_mode   = (len > 0) ? LCD_LINES_MODE_1C_1A_1D : LCD_LINES_MODE_1C_1A_0D,
        .dummy_cycles = 0,
    };
    return lcd_bus_send(bus, &cmd, data, len);
}

static inline lcd_err_t write_reg1(lcd_bus_t *bus, uint8_t reg, uint8_t val)
{
    return write_reg_buf(bus, reg, &val, 1);
}

static lcd_err_t set_window(lcd_bus_t *bus, const lcd_panel_info_t *info,
                            uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    uint16_t xs = x + info->x_offset;
    uint16_t xe = xs + w - 1;
    uint16_t ys = y + info->y_offset;
    uint16_t ye = ys + h - 1;

    uint8_t col[4] = { (uint8_t)(xs >> 8), (uint8_t)xs, (uint8_t)(xe >> 8), (uint8_t)xe };
    uint8_t row[4] = { (uint8_t)(ys >> 8), (uint8_t)ys, (uint8_t)(ye >> 8), (uint8_t)ye };

    lcd_err_t err = write_reg_buf(bus, 0x2A, col, 4);
    if (err != LCD_OK) return err;
    return write_reg_buf(bus, 0x2B, row, 4);
}

static lcd_err_t co5300_init(lcd_panel_t *panel)
{
    co5300_panel_t *_self = CONTAINER_OF(panel, co5300_panel_t, base);
    const lcd_panel_info_t *_info = &_self->cfg.info;
    lcd_bus_t *_bus = panel->bus;
    lcd_err_t err;

    err = lcd_bus_init(_bus);
    if (err != LCD_OK) return err;

    if (_bus->ops->set_rst && _bus->ops->delay_ms) {
        _bus->ops->set_rst(_bus, 1);
        _bus->ops->set_rst(_bus, 0);
        _bus->ops->delay_ms(100);
        _bus->ops->set_rst(_bus, 1);
        _bus->ops->delay_ms(100);
    }

    write_reg1(_bus, 0xFE, 0x00);
    write_reg1(_bus, 0xC4, 0x80);
    write_reg1(_bus, 0x3A, _self->cfg.colmod);
    write_reg1(_bus, 0x35, 0x00);
    write_reg1(_bus, 0x53, 0x20);
    write_reg1(_bus, 0x51, _self->brightness);
    write_reg1(_bus, 0x63, _self->hbm_brightness);

    err = set_window(_bus, _info, 0, 0, _info->width, _info->height);
    if (err != LCD_OK) return err;

    write_reg1(_bus, 0x11, 0x00);
    if (_bus->ops->delay_ms) _bus->ops->delay_ms(60);
    write_reg1(_bus, 0x29, 0x00);

    return LCD_OK;
}

static lcd_err_t co5300_flush(lcd_panel_t *panel, uint16_t x, uint16_t y,
                              uint16_t w, uint16_t h, const void *pixels)
{
    co5300_panel_t *_self = CONTAINER_OF(panel, co5300_panel_t, base);
    const lcd_panel_info_t *_info = &_self->cfg.info;
    lcd_bus_t *_bus = panel->bus;

    if (!pixels || w == 0 || h == 0) return LCD_ERR_INVALID_ARG;
    if ((uint32_t)x + w > _info->width || (uint32_t)y + h > _info->height) {
        return LCD_ERR_INVALID_ARG;
    }

    lcd_err_t err = set_window(_bus, _info, x, y, w, h);
    if (err != LCD_OK) return err;

    lcd_bus_cmd_t gram_cmd = {
        .opcode       = CO5300_OP_WRITE_GRAM,
        .addr_bits    = 24,
        .addr         = 0x002C00,
        .lines_mode   = LCD_LINES_MODE_1C_1A_4D,
        .dummy_cycles = 0,
    };
    uint32_t bytes = (uint32_t)w * (uint32_t)h * (_info->bpp / 8);
    return lcd_bus_send(_bus, &gram_cmd, pixels, bytes);
}

static lcd_err_t co5300_fill(lcd_panel_t *panel, uint16_t x, uint16_t y,
                             uint16_t w, uint16_t h, uint16_t color)
{
    co5300_panel_t *_self = CONTAINER_OF(panel, co5300_panel_t, base);
    const lcd_panel_info_t *_info = &_self->cfg.info;
    lcd_bus_t *_bus = panel->bus;

    if (w == 0 || h == 0 || w > CO5300_MAX_LINE_PIXELS) return LCD_ERR_INVALID_ARG;
    if ((uint32_t)x + w > _info->width || (uint32_t)y + h > _info->height) {
        return LCD_ERR_INVALID_ARG;
    }

    lcd_err_t err = set_window(_bus, _info, x, y, w, h);
    if (err != LCD_OK) return err;

    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFF);
    for (uint16_t i = 0; i < w; i++) {
        s_co5300_line_buf[i * 2]     = hi;
        s_co5300_line_buf[i * 2 + 1] = lo;
    }

    lcd_bus_cmd_t gram_cmd = {
        .opcode       = CO5300_OP_WRITE_GRAM,
        .addr_bits    = 24,
        .addr         = 0x002C00,
        .lines_mode   = LCD_LINES_MODE_1C_1A_4D,
        .dummy_cycles = 0,
    };
    return lcd_bus_send_repeat(_bus, &gram_cmd, s_co5300_line_buf, (uint16_t)(w * 2), h);
}

static lcd_err_t co5300_read_id(lcd_panel_t *panel, uint8_t *id, uint8_t len)
{
    lcd_bus_cmd_t cmd = {
        .opcode       = CO5300_OP_READ_REG,
        .addr_bits    = 24,
        .addr         = 0x000400,
        .lines_mode   = LCD_LINES_MODE_1C_1A_1D,
        .dummy_cycles = 0,
    };
    return lcd_bus_recv(panel->bus, &cmd, id, len);
}

static lcd_err_t co5300_display_on(lcd_panel_t *panel, bool on)
{
    return write_reg1(panel->bus, on ? 0x29 : 0x28, 0x00);
}

static const lcd_panel_ops_t g_co5300_ops = {
    .lcd_init       = co5300_init,
    .lcd_flush      = co5300_flush,
    .lcd_fill       = co5300_fill,
    .lcd_read_id    = co5300_read_id,
    .lcd_display_on = co5300_display_on,
};

static const lcd_panel_cfg_t g_co5300_default_cfg = {
    .info       = { .width = 466, .height = 466, .x_offset = 6, .y_offset = 0, .bpp = 16 },
    .colmod     = 0x55,
    .madctl     = 0x00,
    .invert     = false,
    .vendor_cfg = NULL,
};

lcd_panel_t *lcd_panel_create_co5300(lcd_bus_t *bus, const lcd_panel_cfg_t *cfg)
{
    if (!bus) return NULL;
    s_co5300_panel.cfg            = cfg ? *cfg : g_co5300_default_cfg;
    s_co5300_panel.brightness     = 0xFF;
    s_co5300_panel.hbm_brightness = 0xFF;
    s_co5300_panel.base.ops       = &g_co5300_ops;
    s_co5300_panel.base.info      = &s_co5300_panel.cfg.info;
    s_co5300_panel.base.bus       = bus;
    return &s_co5300_panel.base;
}
