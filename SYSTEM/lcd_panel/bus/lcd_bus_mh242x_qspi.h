#ifndef __LCD_BUS_MH242X_H
#define __LCD_BUS_MH242X_H

#ifdef __cplusplus
    #extern "C" {
#endif

#include "lcd_if.h"
#include "lcd_bus_mh242x_pin.h"

typedef struct {
    mh242x_af_pin_t    cs;
    mh242x_af_pin_t    clk;
    mh242x_af_pin_t    data0;
    mh242x_af_pin_t    data1;
    mh242x_af_pin_t    data2;
    mh242x_af_pin_t    data3;

    /* 复位脚（不用时 port 置 NULL） */
    mh242x_out_pin_t    rst;

    /* 背光使能脚（不用时 port 置 NULL） */
    mh242x_out_pin_t    bl;

    /* MH2429 QSPI 对应 DMA2_Stream4/5 + DMA_Channel_2 */
    uint32_t            dma_rcc_ahb1_clk;
    DMA_Stream_TypeDef *dma_stream;
    uint32_t            dma_channel;
    uint32_t            dma_flag_tc;

    /* F_qspi = HCLK / (qspi_prescaler + 1) */
    uint8_t             qspi_prescaler;
} mh242x_qspi_bus_cfg_t;

/* 返回不透明基类句柄，子类实现隐藏在 .c 内 */
lcd_bus_t *lcd_bus_create_mh242x_qspi(const mh242x_qspi_bus_cfg_t *cfg);

#ifdef __cplusplus
    }
#endif

#endif
