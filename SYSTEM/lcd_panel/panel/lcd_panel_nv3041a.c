#include "lcd_panel_nv3041a.h"

#define NV3041A_OP_WRITE_REG    0x02
#define NV3041A_OP_WRITE_GRAM   0x32
#define NV3041A_OP_READ_REG     0x03
#define NV3041A_MAX_LINE_PIXELS 480
#define ARRAY_LEN(a)            (sizeof(a) / sizeof((a)[0]))

typedef struct {
    lcd_panel_t     base;
    lcd_panel_cfg_t cfg;
} nv3041a_panel_t;

typedef struct {
    uint8_t reg;
    uint8_t val;
} nv3041a_reg_pair_t;

static nv3041a_panel_t s_nv3041a_panel;
static uint8_t s_nv3041a_line_buf[NV3041A_MAX_LINE_PIXELS * 2];

static const nv3041a_reg_pair_t k_seq_init[] = {
    {0xFF, 0xA5}, {0xE7, 0x10}, {0x35, 0x01}, {0x40, 0x01},
    {0x41, 0x01}, {0x43, 0x01}, {0x55, 0x01}, {0x44, 0x15},
    {0x45, 0x15}, {0x7D, 0x03}, {0xC1, 0xAB}, {0xC2, 0x17},
    {0xC3, 0x10}, {0xC6, 0x3A}, {0xC7, 0x25}, {0xC8, 0x11},
    {0x7A, 0x49}, {0x6F, 0x2F}, {0x78, 0x4B}, {0x73, 0x08},
    {0x74, 0x12}, {0xC9, 0x00}, {0x67, 0x11},
    /* gate & source timing */
    {0x51, 0x20}, {0x52, 0x7C}, {0x53, 0x1C}, {0x54, 0x77},
    {0x46, 0x0A}, {0x47, 0x2A}, {0x48, 0x0A}, {0x49, 0x1A},
    {0x56, 0x43}, {0x57, 0x42}, {0x58, 0x3C}, {0x59, 0x64},
    {0x5A, 0x41}, {0x5B, 0x3C}, {0x5C, 0x02}, {0x5D, 0x3C},
    {0x5E, 0x1F}, {0x60, 0x80}, {0x61, 0x3F}, {0x62, 0x21},
    {0x63, 0x07}, {0x64, 0xE0}, {0x65, 0x01},
    /* mux & power */
    {0xCA, 0x20}, {0xCB, 0x52}, {0xCC, 0x10}, {0xCD, 0x42},
    {0xD0, 0x20}, {0xD1, 0x52}, {0xD2, 0x10}, {0xD3, 0x42},
    {0xD4, 0x0A}, {0xD5, 0x32}, {0xE5, 0x06}, {0xE6, 0x00},
    {0x6E, 0x14},
    /* gamma */
    {0x80, 0x04}, {0xA0, 0x00}, {0x81, 0x07}, {0xA1, 0x05},
    {0x82, 0x06}, {0xA2, 0x04}, {0x83, 0x39}, {0xA3, 0x39},
    {0x84, 0x3A}, {0xA4, 0x3A}, {0x85, 0x3F}, {0xA5, 0x3F},
    {0x86, 0x2C}, {0xA6, 0x2A}, {0x87, 0x43}, {0xA7, 0x47},
    {0x88, 0x08}, {0xA8, 0x08}, {0x89, 0x0F}, {0xA9, 0x0F},
    {0x8A, 0x17}, {0xAA, 0x17}, {0x8B, 0x10}, {0xAB, 0x10},
    {0x8C, 0x16}, {0xAC, 0x16}, {0x8D, 0x14}, {0xAD, 0x14},
    {0x8E, 0x11}, {0xAE, 0x11}, {0x8F, 0x14}, {0xAF, 0x14},
    {0x90, 0x06}, {0xB0, 0x06}, {0x91, 0x0F}, {0xB1, 0x0F},
    {0x92, 0x16}, {0xB2, 0x16},
    {0xFF, 0x00},
};

static lcd_err_t write_reg_buf(lcd_bus_t *bus, uint8_t reg, const uint8_t *data, uint32_t len)
{
    lcd_bus_cmd_t cmd = {
        .opcode       = NV3041A_OP_WRITE_REG,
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

static lcd_err_t nv3041a_init(lcd_panel_t *panel)
{
    nv3041a_panel_t *_self = CONTAINER_OF(panel, nv3041a_panel_t, base);
    lcd_bus_t *_bus = panel->bus;
    lcd_err_t err;

    err = lcd_bus_init(_bus);
    if (err != LCD_OK) return err;

    if (_bus->ops->set_rst && _bus->ops->delay_ms) {
        _bus->ops->set_rst(_bus, 1);
        _bus->ops->delay_ms(20);
        _bus->ops->set_rst(_bus, 0);
        _bus->ops->delay_ms(200);
        _bus->ops->set_rst(_bus, 1);
        _bus->ops->delay_ms(120);
    }

    for (size_t i = 0; i < ARRAY_LEN(k_seq_init); i++) {
        err = write_reg1(_bus, k_seq_init[i].reg, k_seq_init[i].val);
        if (err != LCD_OK) return err;
        if (k_seq_init[i].reg == 0x35) {
            /* NV3041A 0x3A: 0x01=RGB565, 0x00=RGB666 */
            err = write_reg1(_bus, 0x3A, _self->cfg.colmod);
            if (err != LCD_OK) return err;
        }
    }

    write_reg1(_bus, 0x11, 0x00);
    if (_bus->ops->delay_ms) _bus->ops->delay_ms(120);
    write_reg1(_bus, 0x29, 0x00);
    if (_bus->ops->delay_ms) _bus->ops->delay_ms(20);

    if (_bus->ops->set_bl) _bus->ops->set_bl(_bus, 1);
    return LCD_OK;
}

static lcd_err_t nv3041a_flush(lcd_panel_t *panel, uint16_t x, uint16_t y,
                               uint16_t w, uint16_t h, const void *pixels)
{
    nv3041a_panel_t *_self = CONTAINER_OF(panel, nv3041a_panel_t, base);
    const lcd_panel_info_t *_info = &_self->cfg.info;
    lcd_bus_t *_bus = panel->bus;

    if (!pixels || w == 0 || h == 0) return LCD_ERR_INVALID_ARG;
    if ((uint32_t)x + w > _info->width || (uint32_t)y + h > _info->height) {
        return LCD_ERR_INVALID_ARG;
    }

    lcd_err_t err = set_window(_bus, _info, x, y, w, h);
    if (err != LCD_OK) return err;

    lcd_bus_cmd_t gram_cmd = {
        .opcode       = NV3041A_OP_WRITE_GRAM,
        .addr_bits    = 24,
        .addr         = 0x002C00,
        .lines_mode   = LCD_LINES_MODE_1C_1A_4D,
        .dummy_cycles = 0,
    };
    uint32_t bytes = (uint32_t)w * (uint32_t)h * (_info->bpp / 8);
    return lcd_bus_send(_bus, &gram_cmd, pixels, bytes);
}

static lcd_err_t nv3041a_fill(lcd_panel_t *panel, uint16_t x, uint16_t y,
                              uint16_t w, uint16_t h, uint16_t color)
{
    nv3041a_panel_t *_self = CONTAINER_OF(panel, nv3041a_panel_t, base);
    const lcd_panel_info_t *_info = &_self->cfg.info;
    lcd_bus_t *_bus = panel->bus;

    if (w == 0 || h == 0 || w > NV3041A_MAX_LINE_PIXELS) return LCD_ERR_INVALID_ARG;
    if ((uint32_t)x + w > _info->width || (uint32_t)y + h > _info->height) {
        return LCD_ERR_INVALID_ARG;
    }

    lcd_err_t err = set_window(_bus, _info, x, y, w, h);
    if (err != LCD_OK) return err;

    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFF);
    for (uint16_t i = 0; i < w; i++) {
        s_nv3041a_line_buf[i * 2]     = hi;
        s_nv3041a_line_buf[i * 2 + 1] = lo;
    }

    lcd_bus_cmd_t gram_cmd = {
        .opcode       = NV3041A_OP_WRITE_GRAM,
        .addr_bits    = 24,
        .addr         = 0x002C00,
        .lines_mode   = LCD_LINES_MODE_1C_1A_4D,
        .dummy_cycles = 0,
    };
    return lcd_bus_send_repeat(_bus, &gram_cmd, s_nv3041a_line_buf, (uint16_t)(w * 2), h);
}

static lcd_err_t nv3041a_read_id(lcd_panel_t *panel, uint8_t *id, uint8_t len)
{
    lcd_bus_cmd_t cmd = {
        .opcode       = NV3041A_OP_READ_REG,
        .addr_bits    = 24,
        .addr         = 0x000400,
        .lines_mode   = LCD_LINES_MODE_1C_1A_1D,
        .dummy_cycles = 0,
    };
    return lcd_bus_recv(panel->bus, &cmd, id, len);
}

static lcd_err_t nv3041a_display_on(lcd_panel_t *panel, bool on)
{
    return write_reg1(panel->bus, on ? 0x29 : 0x28, 0x00);
}

static const lcd_panel_ops_t g_nv3041a_ops = {
    .lcd_init       = nv3041a_init,
    .lcd_flush      = nv3041a_flush,
    .lcd_fill       = nv3041a_fill,
    .lcd_read_id    = nv3041a_read_id,
    .lcd_display_on = nv3041a_display_on,
};

static const lcd_panel_cfg_t g_nv3041a_default_cfg = {
    .info       = { .width = 480, .height = 272, .x_offset = 0, .y_offset = 0, .bpp = 16 },
    .colmod     = 0x01,
    .madctl     = 0x00,
    .invert     = false,
    .vendor_cfg = NULL,
};

lcd_panel_t *lcd_panel_create_nv3041a(lcd_bus_t *bus, const lcd_panel_cfg_t *cfg)
{
    if (!bus) return NULL;
    s_nv3041a_panel.cfg       = cfg ? *cfg : g_nv3041a_default_cfg;
    s_nv3041a_panel.base.ops  = &g_nv3041a_ops;
    s_nv3041a_panel.base.info = &s_nv3041a_panel.cfg.info;
    s_nv3041a_panel.base.bus  = bus;
    return &s_nv3041a_panel.base;
}
