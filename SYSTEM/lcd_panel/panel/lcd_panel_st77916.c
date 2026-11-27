#include "lcd_panel_st77916.h"

#define ST77916_OP_WRITE_REG    0x02
#define ST77916_OP_WRITE_GRAM   0x32
#define ST77916_OP_READ_REG     0x0B
#define ARRAY_LEN(a)            (sizeof(a) / sizeof((a)[0]))

typedef struct {
    lcd_panel_t     base;
    lcd_panel_cfg_t cfg;
} st77916_panel_t;

typedef struct {
    uint8_t reg;
    uint8_t val;
} st77916_reg_pair_t;

static st77916_panel_t s_st77916_panel;

static const st77916_reg_pair_t k_seq_power[] = {
    {0xF0, 0x28}, {0xF2, 0x28}, {0x73, 0xF0}, {0x7C, 0xD1},
    {0x83, 0xE0}, {0x84, 0x61}, {0xF2, 0x82}, {0xF0, 0x00},
    {0xF0, 0x01}, {0xF1, 0x01}, {0xB0, 0x69}, {0xB1, 0x4A},
    {0xB2, 0x2F}, {0xB3, 0x01}, {0xB4, 0x69}, {0xB5, 0x45},
    {0xB6, 0xAB}, {0xB7, 0x41}, {0xB8, 0x86}, {0xB9, 0x15},
    {0xBA, 0x00}, {0xBB, 0x08}, {0xBC, 0x08}, {0xBD, 0x00},
    {0xBE, 0x00}, {0xBF, 0x07}, {0xC0, 0x80}, {0xC1, 0x10},
    {0xC2, 0x37}, {0xC3, 0x80}, {0xC4, 0x10}, {0xC5, 0x37},
    {0xC6, 0xA9}, {0xC7, 0x41}, {0xC8, 0x01}, {0xC9, 0xA9},
    {0xCA, 0x41}, {0xCB, 0x01}, {0xCC, 0x7F}, {0xCD, 0x7F},
    {0xCE, 0xFF}, {0xD0, 0x91}, {0xD1, 0x68}, {0xD2, 0x68},
};

static const uint8_t k_f5_key[2] = { 0x00, 0xA5 };

static const st77916_reg_pair_t k_seq_gamma_page[] = {
    {0xF1, 0x10}, {0xF0, 0x00}, {0xF0, 0x02},
};

static const uint8_t k_gamma_pos[14] = {
    0xF0, 0x10, 0x18, 0x0D, 0x0C, 0x38, 0x3E,
    0x44, 0x51, 0x39, 0x15, 0x15, 0x30, 0x34,
};

static const uint8_t k_gamma_neg[14] = {
    0xF0, 0x0F, 0x17, 0x0D, 0x0B, 0x07, 0x3E,
    0x33, 0x51, 0x39, 0x15, 0x15, 0x30, 0x34,
};

static const st77916_reg_pair_t k_seq_gate[] = {
    {0xF0, 0x10}, {0xF3, 0x10}, {0xE0, 0x08}, {0xE1, 0x00},
    {0xE2, 0x00}, {0xE3, 0x00}, {0xE4, 0xE0}, {0xE5, 0x06},
    {0xE6, 0x21}, {0xE7, 0x03}, {0xE8, 0x05}, {0xE9, 0x02},
    {0xEA, 0xE9}, {0xEB, 0x00}, {0xEC, 0x00}, {0xED, 0x14},
    {0xEE, 0xFF}, {0xEF, 0x00}, {0xF8, 0xFF}, {0xF9, 0x00},
    {0xFA, 0x00}, {0xFB, 0x30}, {0xFC, 0x00}, {0xFD, 0x00},
    {0xFE, 0x00}, {0xFF, 0x00}, {0x60, 0x40}, {0x61, 0x05},
    {0x62, 0x00}, {0x63, 0x42}, {0x64, 0xDA}, {0x65, 0x00},
    {0x66, 0x00}, {0x67, 0x00}, {0x68, 0x00}, {0x69, 0x00},
    {0x6A, 0x00}, {0x6B, 0x00}, {0x70, 0x40}, {0x71, 0x04},
    {0x72, 0x00}, {0x73, 0x42}, {0x74, 0xD9}, {0x75, 0x00},
    {0x76, 0x00}, {0x77, 0x00}, {0x78, 0x00}, {0x79, 0x00},
    {0x7A, 0x00}, {0x7B, 0x00}, {0x80, 0x48}, {0x81, 0x00},
    {0x82, 0x07}, {0x83, 0x02}, {0x84, 0xD7}, {0x85, 0x04},
    {0x86, 0x00}, {0x87, 0x00}, {0x88, 0x48}, {0x89, 0x00},
    {0x8A, 0x09}, {0x8B, 0x02}, {0x8C, 0xD9}, {0x8D, 0x04},
    {0x8E, 0x00}, {0x8F, 0x00}, {0x90, 0x48}, {0x91, 0x00},
    {0x92, 0x0B}, {0x93, 0x02}, {0x94, 0xDB}, {0x95, 0x04},
    {0x96, 0x00}, {0x97, 0x00}, {0x98, 0x48}, {0x99, 0x00},
    {0x9A, 0x0D}, {0x9B, 0x02}, {0x9C, 0xDD}, {0x9D, 0x04},
    {0x9E, 0x00}, {0x9F, 0x00}, {0xA0, 0x48}, {0xA1, 0x00},
    {0xA2, 0x06}, {0xA3, 0x02}, {0xA4, 0xD6}, {0xA5, 0x04},
    {0xA6, 0x00}, {0xA7, 0x00}, {0xA8, 0x48}, {0xA9, 0x00},
    {0xAA, 0x08}, {0xAB, 0x02}, {0xAC, 0xD8}, {0xAD, 0x04},
    {0xAE, 0x00}, {0xAF, 0x00}, {0xB0, 0x48}, {0xB1, 0x00},
    {0xB2, 0x0A}, {0xB3, 0x02}, {0xB4, 0xDA}, {0xB5, 0x04},
    {0xB6, 0x00}, {0xB7, 0x00}, {0xB8, 0x48}, {0xB9, 0x00},
    {0xBA, 0x0C}, {0xBB, 0x02}, {0xBC, 0xDC}, {0xBD, 0x04},
    {0xBE, 0x00}, {0xBF, 0x00}, {0xC0, 0x10}, {0xC1, 0x47},
    {0xC2, 0x56}, {0xC3, 0x65}, {0xC4, 0x74}, {0xC5, 0x88},
    {0xC6, 0x99}, {0xC7, 0x01}, {0xC8, 0xBB}, {0xC9, 0xAA},
    {0xD0, 0x10}, {0xD1, 0x47}, {0xD2, 0x56}, {0xD3, 0x65},
    {0xD4, 0x74}, {0xD5, 0x88}, {0xD6, 0x99}, {0xD7, 0x01},
    {0xD8, 0xBB}, {0xD9, 0xAA}, {0xF3, 0x01}, {0xF0, 0x00},
};

/* ST77916 QSPI 协议：24 位地址中间字节放寄存器号 (0x00_REG_00) */
static lcd_err_t write_reg_buf(lcd_bus_t *bus, uint8_t reg, const uint8_t *data, uint32_t len)
{
    lcd_bus_cmd_t cmd = {
        .opcode       = ST77916_OP_WRITE_REG,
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

static inline lcd_err_t write_single_cmd(lcd_bus_t *bus, uint8_t reg)
{
    return write_reg_buf(bus, reg, NULL, 0);
}

static lcd_err_t write_pairs(lcd_bus_t *bus, const st77916_reg_pair_t *tbl, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        lcd_err_t err = write_reg1(bus, tbl[i].reg, tbl[i].val);
        if (err != LCD_OK) return err;
    }
    return LCD_OK;
}

static lcd_err_t st77916_init(lcd_panel_t *panel)
{
    st77916_panel_t *_self = CONTAINER_OF(panel, st77916_panel_t, base);
    lcd_bus_t *_bus = panel->bus;
    lcd_err_t err;

    err = lcd_bus_init(_bus);
    if (err != LCD_OK) return err;

    if (_bus->ops->set_rst && _bus->ops->delay_ms) {
        _bus->ops->set_rst(_bus, 1);
        _bus->ops->delay_ms(20);
        _bus->ops->set_rst(_bus, 0);
        _bus->ops->delay_ms(50);
        _bus->ops->set_rst(_bus, 1);
        _bus->ops->delay_ms(80);
    }

    if ((err = write_pairs(_bus, k_seq_power, ARRAY_LEN(k_seq_power))) != LCD_OK) return err;
    if ((err = write_reg_buf(_bus, 0xF5, k_f5_key, sizeof(k_f5_key))) != LCD_OK) return err;
    if ((err = write_pairs(_bus, k_seq_gamma_page, ARRAY_LEN(k_seq_gamma_page))) != LCD_OK) return err;
    if ((err = write_reg_buf(_bus, 0xE0, k_gamma_pos, sizeof(k_gamma_pos))) != LCD_OK) return err;
    if ((err = write_reg_buf(_bus, 0xE1, k_gamma_neg, sizeof(k_gamma_neg))) != LCD_OK) return err;
    if ((err = write_pairs(_bus, k_seq_gate, ARRAY_LEN(k_seq_gate))) != LCD_OK) return err;

    write_reg1(_bus, 0x3A, _self->cfg.colmod);
    write_reg1(_bus, 0x35, 0x00);
    write_single_cmd(_bus, _self->cfg.invert ? 0x21 : 0x20);
    write_single_cmd(_bus, 0x11);
    if (_bus->ops->delay_ms) _bus->ops->delay_ms(120);
    write_single_cmd(_bus, 0x29);
    write_single_cmd(_bus, 0x2C);

    return LCD_OK;
}

static lcd_err_t st77916_flush(lcd_panel_t *panel, uint16_t x, uint16_t y,
                               uint16_t w, uint16_t h, const void *pixels)
{
    st77916_panel_t *_self = CONTAINER_OF(panel, st77916_panel_t, base);
    const lcd_panel_info_t *_info = &_self->cfg.info;
    lcd_bus_t *_bus = panel->bus;

    if (!pixels || w == 0 || h == 0) return LCD_ERR_INVALID_ARG;
    if ((uint32_t)x + w > _info->width || (uint32_t)y + h > _info->height) {
        return LCD_ERR_INVALID_ARG;
    }

    uint16_t xs = x + _info->x_offset;
    uint16_t xe = xs + w - 1;
    uint16_t ys = y + _info->y_offset;
    uint16_t ye = ys + h - 1;

    uint8_t col[4] = { (uint8_t)(xs >> 8), (uint8_t)xs, (uint8_t)(xe >> 8), (uint8_t)xe };
    uint8_t row[4] = { (uint8_t)(ys >> 8), (uint8_t)ys, (uint8_t)(ye >> 8), (uint8_t)ye };

    lcd_err_t err = write_reg_buf(_bus, 0x2A, col, 4);
    if (err != LCD_OK) return err;
    err = write_reg_buf(_bus, 0x2B, row, 4);
    if (err != LCD_OK) return err;

    lcd_bus_cmd_t gram_cmd = {
        .opcode       = ST77916_OP_WRITE_GRAM,
        .addr_bits    = 24,
        .addr         = 0x002C00,
        .lines_mode   = LCD_LINES_MODE_1C_1A_4D,
        .dummy_cycles = 0,
    };
    uint32_t bytes = (uint32_t)w * (uint32_t)h * (_info->bpp / 8);
    return lcd_bus_send(_bus, &gram_cmd, pixels, bytes);
}

static lcd_err_t st77916_read_id(lcd_panel_t *panel, uint8_t *id, uint8_t len)
{
    lcd_bus_cmd_t cmd = {
        .opcode       = ST77916_OP_READ_REG,
        .addr_bits    = 24,
        .addr         = 0x000400,
        .lines_mode   = LCD_LINES_MODE_1C_1A_1D,
        .dummy_cycles = 8,
    };
    return lcd_bus_recv(panel->bus, &cmd, id, len);
}

static lcd_err_t st77916_display_on(lcd_panel_t *panel, bool on)
{
    return write_single_cmd(panel->bus, on ? 0x29 : 0x28);
}

static uint8_t s_st77916_line_buf[360 * 2];

static lcd_err_t st77916_fill(lcd_panel_t *panel, uint16_t x, uint16_t y,
                              uint16_t w, uint16_t h, uint16_t color)
{
    st77916_panel_t *_self = CONTAINER_OF(panel, st77916_panel_t, base);
    const lcd_panel_info_t *_info = &_self->cfg.info;
    lcd_bus_t *_bus = panel->bus;

    if (w == 0 || h == 0 || w > 360) return LCD_ERR_INVALID_ARG;
    if ((uint32_t)x + w > _info->width || (uint32_t)y + h > _info->height) {
        return LCD_ERR_INVALID_ARG;
    }

    uint16_t xs = x + _info->x_offset;
    uint16_t xe = xs + w - 1;
    uint16_t ys = y + _info->y_offset;
    uint16_t ye = ys + h - 1;

    uint8_t col[4] = { (uint8_t)(xs >> 8), (uint8_t)xs, (uint8_t)(xe >> 8), (uint8_t)xe };
    uint8_t row[4] = { (uint8_t)(ys >> 8), (uint8_t)ys, (uint8_t)(ye >> 8), (uint8_t)ye };

    lcd_err_t err = write_reg_buf(_bus, 0x2A, col, 4);
    if (err != LCD_OK) return err;
    err = write_reg_buf(_bus, 0x2B, row, 4);
    if (err != LCD_OK) return err;

    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFF);
    for (uint16_t i = 0; i < w; i++) {
        s_st77916_line_buf[i * 2]     = hi;
        s_st77916_line_buf[i * 2 + 1] = lo;
    }

    lcd_bus_cmd_t gram_cmd = {
        .opcode       = ST77916_OP_WRITE_GRAM,
        .addr_bits    = 24,
        .addr         = 0x002C00,
        .lines_mode   = LCD_LINES_MODE_1C_1A_4D,
        .dummy_cycles = 0,
    };
    return lcd_bus_send_repeat(_bus, &gram_cmd, s_st77916_line_buf, (uint16_t)(w * 2), h);
}

static const lcd_panel_ops_t g_st77916_ops = {
    .lcd_init       = st77916_init,
    .lcd_flush      = st77916_flush,
    .lcd_fill       = st77916_fill,
    .lcd_read_id    = st77916_read_id,
    .lcd_display_on = st77916_display_on,
};

static const lcd_panel_cfg_t g_st77916_default_cfg = {
    .info       = { .width = 360, .height = 360, .x_offset = 0, .y_offset = 0, .bpp = 16 },
    .colmod     = 0x05,
    .madctl     = 0x00,
    .invert     = true,
    .vendor_cfg = NULL,
};

lcd_panel_t *lcd_panel_create_st77916(lcd_bus_t *bus, const lcd_panel_cfg_t *cfg)
{
    if (!bus) return NULL;
    s_st77916_panel.cfg       = cfg ? *cfg : g_st77916_default_cfg;
    s_st77916_panel.base.ops  = &g_st77916_ops;
    s_st77916_panel.base.info = &s_st77916_panel.cfg.info;
    s_st77916_panel.base.bus  = bus;
    return &s_st77916_panel.base;
}
