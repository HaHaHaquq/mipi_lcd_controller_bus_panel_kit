#include "board_lcd.h"
#include "lcd_bus_mh242x.h"
#include "lcd_panel_co5300.h"

static const mh242x_qspi_bus_cfg_t g_board_qspi_cfg = {
    .cs    = { GPIOA, RCC_AHB1Periph_GPIOA, GPIO_Pin_6, GPIO_PinSource6, GPIO_AF25_QUADSPI },
    .clk   = { GPIOA, RCC_AHB1Periph_GPIOA, GPIO_Pin_7, GPIO_PinSource7, GPIO_AF25_QUADSPI },
    .data0 = { GPIOC, RCC_AHB1Periph_GPIOC, GPIO_Pin_4, GPIO_PinSource4, GPIO_AF25_QUADSPI },
    .data1 = { GPIOC, RCC_AHB1Periph_GPIOC, GPIO_Pin_5, GPIO_PinSource5, GPIO_AF25_QUADSPI },
    .data2 = { GPIOB, RCC_AHB1Periph_GPIOB, GPIO_Pin_0, GPIO_PinSource0, GPIO_AF25_QUADSPI },
    .data3 = { GPIOB, RCC_AHB1Periph_GPIOB, GPIO_Pin_1, GPIO_PinSource1, GPIO_AF25_QUADSPI },

    .rst_port         = GPIOC,
    .rst_rcc_ahb1_clk = RCC_AHB1Periph_GPIOC,
    .rst_pin          = GPIO_Pin_13,

    .de_port          = NULL,
    .de_rcc_ahb1_clk  = 0,
    .de_pin           = 0,

    .dma_rcc_ahb1_clk = RCC_AHB1Periph_DMA2,
    .dma_stream       = DMA2_Stream4,
    .dma_channel      = DMA_Channel_2,
    .dma_flag_tc      = DMA_FLAG_TCIF4,

    .qspi_prescaler   = 15,
};

lcd_panel_t *board_lcd_open(void)
{
    lcd_bus_t *_bus = lcd_bus_create_mh242x_qspi(&g_board_qspi_cfg);
    return lcd_panel_create_co5300(_bus, NULL);
}
