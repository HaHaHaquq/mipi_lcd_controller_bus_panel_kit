#ifndef __LCD_BUS_MH242X_PIN_H
#define __LCD_BUS_MH242X_PIN_H

/* include header */
#include <stdint.h>
#include "mh242x.h"

typedef struct {
    GPIO_TypeDef *port;
    uint32_t      pin_clk;
    uint16_t      pin;
    uint8_t       pinsource;
    uint8_t       af;
} mh242x_af_pin_t;

/* 背光BL、reset引脚 */
typedef struct{
    GPIO_TypeDef *port;
    uint32_t      pin_clk;
    uint16_t      pin;
}mh242x_out_pin_t;

#endif

