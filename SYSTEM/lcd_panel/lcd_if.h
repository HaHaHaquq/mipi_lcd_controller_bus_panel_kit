#ifndef __LCD_IF_H
#define __LCD_IF_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LCD_OK              =  0,
    LCD_ERR_INVALID_ARG = -1,
    LCD_ERR_UNSUPPORTED = -2,
    LCD_ERR_BUS         = -3,
    LCD_ERR_TIMEOUT     = -4,
} lcd_err_t;

#define CONTAINER_OF(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))

/* ---------- Bus Interface ---------- */
typedef struct lcd_bus lcd_bus_t;

typedef enum {
    LCD_LINES_MODE_1C_1A_0D = 0, /* 1 Command + 1 Address + 0 Data */
    LCD_LINES_MODE_1C_1A_1D = 1, /* 1 Command + 1 Address + 1 Data */
    LCD_LINES_MODE_1C_1A_4D = 2, /* 1 Command + 1 Address + 4 Data */
    LCD_LINES_MODE_1C_4A_4D = 3, /* 1 Command + 4 Address + 4 Data */
} lcd_lines_mode_t;

typedef struct {
    uint8_t          opcode;
    uint8_t          addr_bits;     /* 8 / 16 / 24 / 32 */
    uint32_t         addr;
    lcd_lines_mode_t lines_mode;
    uint8_t          dummy_cycles;
} lcd_bus_cmd_t;

/* 预留：非阻塞 DMA 传输完成回调 */
typedef void (*lcd_bus_done_cb_t)(void *user_ctx, lcd_err_t status);

typedef struct {
    lcd_err_t (*init)(lcd_bus_t *bus);
    lcd_err_t (*send)(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd, const void *data, uint32_t len);
    lcd_err_t (*send_repeat)(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                             const void *pattern, uint16_t pattern_len, uint32_t repeat_cnt);
    lcd_err_t (*recv)(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd, void *data, uint32_t len);
    void      (*set_rst)(lcd_bus_t *bus, uint8_t level);
    void      (*set_bl)(lcd_bus_t *bus, uint8_t level);
    void      (*delay_ms)(uint32_t ms);
    lcd_err_t (*tx_async)(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                          const void *buf, uint32_t len,
                          lcd_bus_done_cb_t done_cb, void *user_ctx);
} lcd_bus_ops_t;

struct lcd_bus {
    const lcd_bus_ops_t *ops;
};

static inline lcd_err_t lcd_bus_init(lcd_bus_t *bus)
{
    if (!bus || !bus->ops || !bus->ops->init) return LCD_ERR_INVALID_ARG;
    return bus->ops->init(bus);
}

static inline lcd_err_t lcd_bus_send(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                                     const void *data, uint32_t len)
{
    if (!bus || !bus->ops || !bus->ops->send) return LCD_ERR_INVALID_ARG;
    return bus->ops->send(bus, cmd, data, len);
}

static inline lcd_err_t lcd_bus_send_repeat(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                                            const void *pattern, uint16_t pattern_len,
                                            uint32_t repeat_cnt)
{
    if (!bus || !bus->ops) return LCD_ERR_INVALID_ARG;
    if (!bus->ops->send_repeat) return LCD_ERR_UNSUPPORTED;
    return bus->ops->send_repeat(bus, cmd, pattern, pattern_len, repeat_cnt);
}

static inline lcd_err_t lcd_bus_recv(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                                     void *data, uint32_t len)
{
    if (!bus || !bus->ops || !bus->ops->recv) return LCD_ERR_INVALID_ARG;
    return bus->ops->recv(bus, cmd, data, len);
}

/* ---------- Panel Interface ---------- */
typedef struct lcd_panel lcd_panel_t;

typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t x_offset;
    uint16_t y_offset;
    uint8_t  bpp;
    uint8_t  alignx;
	uint8_t  aligny;//用来对齐开窗大小，CO5300类似的AMOLED要求开窗位置以及宽高都是偶数
} lcd_panel_info_t;

typedef struct {
    lcd_panel_info_t info;
    uint8_t          colmod;
    uint8_t          madctl;
    bool             invert;
    const void      *vendor_cfg;
} lcd_panel_cfg_t;

typedef struct {
    lcd_err_t (*lcd_init)(lcd_panel_t *panel);
    lcd_err_t (*lcd_flush)(lcd_panel_t *panel, uint16_t x, uint16_t y,
                           uint16_t w, uint16_t h, const void *pixels);
    lcd_err_t (*lcd_fill)(lcd_panel_t *panel, uint16_t x, uint16_t y,
                          uint16_t w, uint16_t h, uint16_t color);
    lcd_err_t (*lcd_read_id)(lcd_panel_t *panel, uint8_t *id, uint8_t len);
    lcd_err_t (*lcd_display_on)(lcd_panel_t *panel, bool on);
} lcd_panel_ops_t;

struct lcd_panel {
    const lcd_panel_ops_t  *ops;
    const lcd_panel_info_t *info;
    lcd_bus_t              *bus;
};

static inline lcd_err_t lcd_init(lcd_panel_t *p)
{
    if (!p || !p->ops || !p->ops->lcd_init) return LCD_ERR_INVALID_ARG;
    return p->ops->lcd_init(p);
}

static inline lcd_err_t lcd_draw_bitmap(lcd_panel_t *p, uint16_t x, uint16_t y,
                                        uint16_t w, uint16_t h, const void *pixels)
{
    if (!p || !p->ops || !p->ops->lcd_flush) return LCD_ERR_INVALID_ARG;
    return p->ops->lcd_flush(p, x, y, w, h, pixels);
}

static inline lcd_err_t lcd_fill_rect(lcd_panel_t *p, uint16_t x, uint16_t y,
                                      uint16_t w, uint16_t h, uint16_t color)
{
    if (!p || !p->ops) return LCD_ERR_INVALID_ARG;
    if (!p->ops->lcd_fill) return LCD_ERR_UNSUPPORTED;
    return p->ops->lcd_fill(p, x, y, w, h, color);
}

static inline lcd_err_t lcd_display_on(lcd_panel_t *p, bool on)
{
    if (!p || !p->ops) return LCD_ERR_INVALID_ARG;
    if (!p->ops->lcd_display_on) return LCD_ERR_UNSUPPORTED;
    return p->ops->lcd_display_on(p, on);
}

static inline lcd_err_t lcd_read_id(lcd_panel_t *p, uint8_t *id, uint8_t len)
{
    if (!p || !p->ops) return LCD_ERR_INVALID_ARG;
    if (!p->ops->lcd_read_id) return LCD_ERR_UNSUPPORTED;
    return p->ops->lcd_read_id(p, id, len);
}

#ifdef __cplusplus
}
#endif

#endif
