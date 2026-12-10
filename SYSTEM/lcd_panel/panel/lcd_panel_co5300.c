#include "lcd_panel_co5300.h"
#include "lcd_mipi_dcs.h"

typedef struct {
    mipi_dcs_panel_t dcs;
    uint8_t         brightness;
    uint8_t         hbm_brightness;
} co5300_panel_t;

static co5300_panel_t s_co5300_panel;

static lcd_err_t co5300_vendor_init(mipi_dcs_panel_t *self)
{
    co5300_panel_t *priv = CONTAINER_OF(self, co5300_panel_t, dcs);
    const lcd_panel_info_t *info = &self->cfg.info;
    lcd_bus_t *bus = self->base.bus;

    lcd_mipi_dcs_write_reg_single(self, 0xFE, 0x00);
    lcd_mipi_dcs_write_reg_single(self, 0xC4, 0x80);
    lcd_mipi_dcs_write_reg_single(self, MIPI_DCS_SET_PIXEL_FORMAT, self->cfg.colmod);
    lcd_mipi_dcs_write_reg_single(self, MIPI_DCS_SET_TEAR_ON, 0x00);
    lcd_mipi_dcs_write_reg_single(self, 0x53, 0x20);
    lcd_mipi_dcs_write_reg_single(self, 0x51, priv->brightness);
    lcd_mipi_dcs_write_reg_single(self, 0x63, priv->hbm_brightness);

    lcd_err_t err = lcd_mipi_dcs_set_window(self, 0, 0, info->width, info->height);
    if (err != LCD_OK) return err;

    lcd_mipi_dcs_write_cmd(self, MIPI_DCS_EXIT_SLEEP_MODE);
    if (bus->ops->delay_ms) bus->ops->delay_ms(120);
    lcd_mipi_dcs_write_cmd(self, MIPI_DCS_SET_DISPLAY_ON);
    if (bus->ops->delay_ms) bus->ops->delay_ms(20);

    return LCD_OK;
}

static const mipi_dcs_desc_t k_co5300_desc = {
    .op_write_reg          = 0x02,
    .op_write_gram         = 0x32,
    .op_read_reg           = 0x03,
    .read_dummy_cycles     = 0,
    .single_cmd_zero_param = true,
    .rst_pre_ms            = 0,
    .rst_low_ms            = 100,
    .rst_post_ms           = 100,
    .vendor_init           = co5300_vendor_init,
};

static const lcd_panel_cfg_t g_co5300_default_cfg = {
    .info       = { .width = 466, .height = 466, .x_offset = 6, .y_offset = 0,
                    .bpp = 16, .alignx = 2, .aligny = 2 },
    .colmod     = 0x55,
    .madctl     = 0x00,
    .invert     = false,
    .vendor_cfg = NULL,
};

lcd_panel_t *lcd_panel_create_co5300(lcd_bus_t *bus, const lcd_panel_cfg_t *cfg)
{
    s_co5300_panel.brightness     = 0xFF;
    s_co5300_panel.hbm_brightness = 0xFF;
    return lcd_mipi_dcs_panel_init_inst(&s_co5300_panel.dcs, bus,
                                        &k_co5300_desc, cfg, &g_co5300_default_cfg);
}