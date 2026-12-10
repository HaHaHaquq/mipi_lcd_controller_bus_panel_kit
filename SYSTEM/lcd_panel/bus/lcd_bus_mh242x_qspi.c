#include "lcd_bus_mh242x_qspi.h"
#include "delay.h"

#define MH242X_DMA_MAX_CHUNK    65535

typedef struct {
    lcd_bus_t                    base;
    const mh242x_qspi_bus_cfg_t *cfg;
    bool                         inited;
} mh242x_qspi_bus_t;

typedef struct {
    uint32_t imode;
    uint32_t amode;
    uint32_t dmode;
} qspi_lines_mode_t;

static const qspi_lines_mode_t qspi_lines_mode_table[] = {
    [LCD_LINES_MODE_1C_1A_0D] = { QSPI_ComConfig_IMode_1Line, QSPI_ComConfig_ADMode_1Line, QSPI_ComConfig_DMode_NoData },
    [LCD_LINES_MODE_1C_1A_1D] = { QSPI_ComConfig_IMode_1Line, QSPI_ComConfig_ADMode_1Line, QSPI_ComConfig_DMode_1Line  },
    [LCD_LINES_MODE_1C_1A_4D] = { QSPI_ComConfig_IMode_1Line, QSPI_ComConfig_ADMode_1Line, QSPI_ComConfig_DMode_4Line  },
    [LCD_LINES_MODE_1C_4A_4D] = { QSPI_ComConfig_IMode_1Line, QSPI_ComConfig_ADMode_4Line, QSPI_ComConfig_DMode_4Line  },
};

static const uint32_t qspi_adsize_table[4] = {
    QSPI_ComConfig_ADSize_8bit,
    QSPI_ComConfig_ADSize_16bit,
    QSPI_ComConfig_ADSize_24bit,
    QSPI_ComConfig_ADSize_32bit,
};

static mh242x_qspi_bus_t s_qspi_bus;

static void config_af_pin(const mh242x_af_pin_t *p, GPIOPuPd_TypeDef pupd,
                          GPIOSpeed_TypeDef speed)
{
    GPIO_InitTypeDef gpio;
    RCC_AHB1PeriphClockCmd(p->pin_clk, ENABLE);
    GPIO_PinAFConfig(p->port, p->pinsource, p->af);

    gpio.GPIO_Pin   = p->pin;
    gpio.GPIO_Mode  = GPIO_Mode_AF;
    gpio.GPIO_Speed = speed;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd  = pupd;
    GPIO_Init(p->port, &gpio);
}

static void config_out_pin(const mh242x_out_pin_t *p, uint8_t init_level)
{
    GPIO_InitTypeDef gpio;
    if (!p->port) return;

    RCC_AHB1PeriphClockCmd(p->pin_clk, ENABLE);
    gpio.GPIO_Pin   = p->pin;
    gpio.GPIO_Mode  = GPIO_Mode_OUT;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_PuPd  = GPIO_PuPd_UP;
    GPIO_Init(p->port, &gpio);

    if (init_level) p->port->BSRRL = p->pin;
    else            p->port->BSRRH = p->pin;
}

static lcd_err_t qspi_bus_init(lcd_bus_t *bus)
{
    mh242x_qspi_bus_t *_bsp = CONTAINER_OF(bus, mh242x_qspi_bus_t, base);
    const mh242x_qspi_bus_cfg_t *_cfg = _bsp->cfg;
    QSPI_InitTypeDef qspi;
    DMA_InitTypeDef  dma;
    NVIC_InitTypeDef nvic;

    if (!_cfg) return LCD_ERR_INVALID_ARG;
    if (_bsp->inited) return LCD_OK;

    config_out_pin(&_cfg->rst, 1);
    config_out_pin(&_cfg->bl, 1);

    config_af_pin(&_cfg->clk,   GPIO_PuPd_NOPULL, GPIO_Speed_100MHz);
    config_af_pin(&_cfg->cs,    GPIO_PuPd_UP, GPIO_Speed_100MHz);
    config_af_pin(&_cfg->data0, GPIO_PuPd_UP, GPIO_Speed_100MHz);
    config_af_pin(&_cfg->data1, GPIO_PuPd_UP, GPIO_Speed_100MHz);
    config_af_pin(&_cfg->data2, GPIO_PuPd_UP, GPIO_Speed_100MHz);
    config_af_pin(&_cfg->data3, GPIO_PuPd_UP, GPIO_Speed_100MHz);

    RCC_AHB1PeriphClockCmd(_cfg->dma_rcc_ahb1_clk, ENABLE);
    DMA_DeInit(_cfg->dma_stream);
    DMA_StructInit(&dma);
    dma.DMA_Channel            = _cfg->dma_channel;
    dma.DMA_PeripheralBaseAddr = (uint32_t)&QUADSPI->DR;
    dma.DMA_Memory0BaseAddr    = 0;
    dma.DMA_DIR                = DMA_DIR_MemoryToPeripheral;
    dma.DMA_BufferSize         = 0;
    dma.DMA_PeripheralInc      = DMA_PeripheralInc_Disable;
    dma.DMA_MemoryInc          = DMA_MemoryInc_Enable;
    dma.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
    dma.DMA_MemoryDataSize     = DMA_MemoryDataSize_Byte;
    dma.DMA_Mode               = DMA_Mode_Normal;
    dma.DMA_Priority           = DMA_Priority_Low;
    dma.DMA_FIFOMode           = DMA_FIFOMode_Disable;
    dma.DMA_FIFOThreshold      = DMA_FIFOThreshold_HalfFull;
    dma.DMA_MemoryBurst        = DMA_MemoryBurst_Single;
    dma.DMA_PeripheralBurst    = DMA_PeripheralBurst_Single;
    DMA_Init(_cfg->dma_stream, &dma);

    RCC_AHB3PeriphClockCmd(RCC_AHB3Periph_QSPI, ENABLE);
    QSPI_DeInit();
    QSPI_StructInit(&qspi);
    qspi.QSPI_SShift    = QSPI_SShift_NoShift;
    qspi.QSPI_Prescaler = _cfg->qspi_prescaler;
    qspi.QSPI_FSize     = 0x1F;
    qspi.QSPI_CKMode    = QSPI_CKMode_Mode0;
    qspi.QSPI_CSHTime   = QSPI_CSHTime_2Cycle;
    QSPI_Init(&qspi);

    QSPI_ITConfig(QSPI_IT_TO | QSPI_IT_TC | QSPI_IT_TE, DISABLE);
    nvic.NVIC_IRQChannel                   = QUADSPI_IRQn;
    nvic.NVIC_IRQChannelCmd                = DISABLE;
    nvic.NVIC_IRQChannelPreemptionPriority = 0;
    nvic.NVIC_IRQChannelSubPriority        = 0;
    NVIC_Init(&nvic);

    QSPI_SetFIFOThreshold(0);
    QSPI_Cmd(ENABLE);

    _bsp->inited = true;
    return LCD_OK;
}

static lcd_err_t qspi_bus_xfer(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                               void *buf, uint32_t len, bool is_read)
{
    mh242x_qspi_bus_t *_bsp = CONTAINER_OF(bus, mh242x_qspi_bus_t, base);
    const mh242x_qspi_bus_cfg_t *_cfg = _bsp->cfg;
    QSPI_ComConfig_InitTypeDef qspi_comconfig;
    uint8_t *_ptr = (uint8_t *)buf;
    uint32_t _dir = is_read ? DMA_DIR_PeripheralToMemory : DMA_DIR_MemoryToPeripheral;

    if (!_cfg || !cmd) return LCD_ERR_INVALID_ARG;
    if (cmd->lines_mode >= (sizeof(qspi_lines_mode_table) / sizeof(qspi_lines_mode_table[0]))) {
        return LCD_ERR_INVALID_ARG;
    }

    const qspi_lines_mode_t *_mode = &qspi_lines_mode_table[cmd->lines_mode];
    bool _has_data = (_mode->dmode != QSPI_ComConfig_DMode_NoData);
    bool _has_addr = (_mode->amode != QSPI_ComConfig_ADMode_NoAddress);

    if (_has_data && (!buf || len == 0)) return LCD_ERR_INVALID_ARG;
    if (_has_addr && (cmd->addr_bits == 0 || cmd->addr_bits > 32 || (cmd->addr_bits & 0x07) != 0)) {
        return LCD_ERR_INVALID_ARG;
    }

    while (QSPI_GetFlagStatus(QSPI_FLAG_BUSY) == SET);
    QSPI_ClearFlag(QSPI_FLAG_TC);

    QSPI_ComConfig_StructInit(&qspi_comconfig);
    qspi_comconfig.QSPI_ComConfig_DDRMode     = QSPI_ComConfig_DDRMode_Disable;
    qspi_comconfig.QSPI_ComConfig_DHHC        = QSPI_ComConfig_DHHC_Disable;
    qspi_comconfig.QSPI_ComConfig_SIOOMode    = QSPI_ComConfig_SIOOMode_Disable;
    qspi_comconfig.QSPI_ComConfig_ABMode      = QSPI_ComConfig_ABMode_NoAlternateByte;
    qspi_comconfig.QSPI_ComConfig_ABSize      = QSPI_ComConfig_ABSize_8bit;
    qspi_comconfig.QSPI_ComConfig_IMode       = _mode->imode;
    qspi_comconfig.QSPI_ComConfig_Ins         = cmd->opcode;
    qspi_comconfig.QSPI_ComConfig_ADMode      = _mode->amode;
    qspi_comconfig.QSPI_ComConfig_ADSize      = _has_addr ? qspi_adsize_table[(cmd->addr_bits >> 3) - 1]
                                                          : QSPI_ComConfig_ADSize_8bit;
    qspi_comconfig.QSPI_ComConfig_DMode       = _mode->dmode;
    qspi_comconfig.QSPI_ComConfig_DummyCycles = cmd->dummy_cycles;
    qspi_comconfig.QSPI_ComConfig_FMode       = is_read ? QSPI_ComConfig_FMode_Indirect_Read
                                                        : QSPI_ComConfig_FMode_Indirect_Write;

    if (_has_data) {
        QSPI_SetDataLength(len - 1);
    }
    QSPI_ComConfig_Init(&qspi_comconfig);
    if (_has_addr) {
        QSPI_SetAddress(cmd->addr);
    }

    if (_has_data) {
        uint32_t remaining = len;
        uint32_t offset    = 0;

        while (remaining > 0) {
            uint16_t chunk = (remaining > MH242X_DMA_MAX_CHUNK)
                             ? (uint16_t)MH242X_DMA_MAX_CHUNK
                             : (uint16_t)remaining;

            DMA_Cmd(_cfg->dma_stream, DISABLE);
            while (DMA_GetCmdStatus(_cfg->dma_stream) != DISABLE);
            DMA_ClearFlag(_cfg->dma_stream, _cfg->dma_flag_tc);

            DMA_SetCurrDataCounter(_cfg->dma_stream, chunk);
            _cfg->dma_stream->CR   = (_cfg->dma_stream->CR & ~DMA_SxCR_DIR) | _dir;
            _cfg->dma_stream->M0AR = (uint32_t)(_ptr + offset);

            DMA_Cmd(_cfg->dma_stream, ENABLE);
            QSPI_DMACmd(ENABLE);

            while (DMA_GetFlagStatus(_cfg->dma_stream, _cfg->dma_flag_tc) == RESET);
            DMA_ClearFlag(_cfg->dma_stream, _cfg->dma_flag_tc);
            DMA_Cmd(_cfg->dma_stream, DISABLE);
            while (DMA_GetCmdStatus(_cfg->dma_stream) != DISABLE);
            QSPI_DMACmd(DISABLE);

            remaining -= chunk;
            offset    += chunk;
        }
    }

    /* 等待最后一位时钟结束且 CS 拉高 */
    while (QSPI_GetFlagStatus(QSPI_FLAG_BUSY) == SET);
    return LCD_OK;
}

static lcd_err_t qspi_bus_send(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                               const void *data, uint32_t len)
{
    return qspi_bus_xfer(bus, cmd, (void *)data, len, false);
}

/* 单次 CS 事务内循环 DMA 发送 pattern，用于大面积纯色填充省 RAM */
static lcd_err_t qspi_bus_send_repeat(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                                      const void *pattern, uint16_t pattern_len,
                                      uint32_t repeat_cnt)
{
    mh242x_qspi_bus_t *_bsp = CONTAINER_OF(bus, mh242x_qspi_bus_t, base);
    const mh242x_qspi_bus_cfg_t *_cfg = _bsp->cfg;
    QSPI_ComConfig_InitTypeDef qspi_comconfig;
    uint32_t total_len;

    if (!_cfg || !cmd || !pattern || pattern_len == 0 || repeat_cnt == 0) {
        return LCD_ERR_INVALID_ARG;
    }
    if (cmd->lines_mode >= (sizeof(qspi_lines_mode_table) / sizeof(qspi_lines_mode_table[0]))) {
        return LCD_ERR_INVALID_ARG;
    }

    const qspi_lines_mode_t *_mode = &qspi_lines_mode_table[cmd->lines_mode];
    bool _has_addr = (_mode->amode != QSPI_ComConfig_ADMode_NoAddress);

    if (_mode->dmode == QSPI_ComConfig_DMode_NoData) {
        return LCD_ERR_INVALID_ARG;
    }
    if (_has_addr && (cmd->addr_bits == 0 || cmd->addr_bits > 32 || (cmd->addr_bits & 0x07) != 0)) {
        return LCD_ERR_INVALID_ARG;
    }

    total_len = (uint32_t)pattern_len * repeat_cnt;

    while (QSPI_GetFlagStatus(QSPI_FLAG_BUSY) == SET);
    QSPI_ClearFlag(QSPI_FLAG_TC);

    QSPI_ComConfig_StructInit(&qspi_comconfig);
    qspi_comconfig.QSPI_ComConfig_DDRMode     = QSPI_ComConfig_DDRMode_Disable;
    qspi_comconfig.QSPI_ComConfig_DHHC        = QSPI_ComConfig_DHHC_Disable;
    qspi_comconfig.QSPI_ComConfig_SIOOMode    = QSPI_ComConfig_SIOOMode_Disable;
    qspi_comconfig.QSPI_ComConfig_ABMode      = QSPI_ComConfig_ABMode_NoAlternateByte;
    qspi_comconfig.QSPI_ComConfig_ABSize      = QSPI_ComConfig_ABSize_8bit;
    qspi_comconfig.QSPI_ComConfig_IMode       = _mode->imode;
    qspi_comconfig.QSPI_ComConfig_Ins         = cmd->opcode;
    qspi_comconfig.QSPI_ComConfig_ADMode      = _mode->amode;
    qspi_comconfig.QSPI_ComConfig_ADSize      = _has_addr ? qspi_adsize_table[(cmd->addr_bits >> 3) - 1]
                                                          : QSPI_ComConfig_ADSize_8bit;
    qspi_comconfig.QSPI_ComConfig_DMode       = _mode->dmode;
    qspi_comconfig.QSPI_ComConfig_DummyCycles = cmd->dummy_cycles;
    qspi_comconfig.QSPI_ComConfig_FMode       = QSPI_ComConfig_FMode_Indirect_Write;

    QSPI_SetDataLength(total_len - 1);
    QSPI_ComConfig_Init(&qspi_comconfig);
    if (_has_addr) {
        QSPI_SetAddress(cmd->addr);
    }

    for (uint32_t i = 0; i < repeat_cnt; i++) {
        DMA_Cmd(_cfg->dma_stream, DISABLE);
        while (DMA_GetCmdStatus(_cfg->dma_stream) != DISABLE);
        DMA_ClearFlag(_cfg->dma_stream, _cfg->dma_flag_tc);

        DMA_SetCurrDataCounter(_cfg->dma_stream, pattern_len);
        _cfg->dma_stream->CR   = (_cfg->dma_stream->CR & ~DMA_SxCR_DIR) | DMA_DIR_MemoryToPeripheral;
        _cfg->dma_stream->M0AR = (uint32_t)pattern;

        DMA_Cmd(_cfg->dma_stream, ENABLE);
        QSPI_DMACmd(ENABLE);

        while (DMA_GetFlagStatus(_cfg->dma_stream, _cfg->dma_flag_tc) == RESET);
        DMA_ClearFlag(_cfg->dma_stream, _cfg->dma_flag_tc);
        DMA_Cmd(_cfg->dma_stream, DISABLE);
        while (DMA_GetCmdStatus(_cfg->dma_stream) != DISABLE);
        QSPI_DMACmd(DISABLE);
    }

    while (QSPI_GetFlagStatus(QSPI_FLAG_BUSY) == SET);
    return LCD_OK;
}

static lcd_err_t qspi_bus_recv(lcd_bus_t *bus, const lcd_bus_cmd_t *cmd,
                               void *data, uint32_t len)
{
    return qspi_bus_xfer(bus, cmd, data, len, true);
}

static void qspi_bus_set_rst(lcd_bus_t *bus, uint8_t level)
{
    mh242x_qspi_bus_t *_bsp = CONTAINER_OF(bus, mh242x_qspi_bus_t, base);
    if (!_bsp->cfg->rst.port) return;
    if (level) _bsp->cfg->rst.port->BSRRL = _bsp->cfg->rst.pin;
    else       _bsp->cfg->rst.port->BSRRH = _bsp->cfg->rst.pin;
}

static void qspi_bus_set_bl(lcd_bus_t *bus, uint8_t level)
{
    mh242x_qspi_bus_t *_bsp = CONTAINER_OF(bus, mh242x_qspi_bus_t, base);
    if (!_bsp->cfg->bl.port) return;
    if (level) _bsp->cfg->bl.port->BSRRL = _bsp->cfg->bl.pin;
    else       _bsp->cfg->bl.port->BSRRH = _bsp->cfg->bl.pin;
}

static void qspi_bus_delay_ms(uint32_t ms)
{
    Delay_Ms((uint16_t)ms);
}

static const lcd_bus_ops_t g_mh242x_qspi_ops = {
    .init        = qspi_bus_init,
    .send        = qspi_bus_send,
    .send_repeat = qspi_bus_send_repeat,
    .recv        = qspi_bus_recv,
    .set_rst     = qspi_bus_set_rst,
    .set_bl      = qspi_bus_set_bl,
    .delay_ms    = qspi_bus_delay_ms,
    .tx_async    = NULL,
};

lcd_bus_t *lcd_bus_create_mh242x_qspi(const mh242x_qspi_bus_cfg_t *cfg)
{
    if (!cfg) return NULL;
    s_qspi_bus.base.ops = &g_mh242x_qspi_ops;
    s_qspi_bus.cfg      = cfg;
    s_qspi_bus.inited   = false;
    return &s_qspi_bus.base;
}
