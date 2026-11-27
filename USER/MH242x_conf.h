/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MH242x_CONF_H
#define __MH242x_CONF_H

/* Includes ------------------------------------------------------------------*/
/* Uncomment the line below to enable peripheral header file inclusion */
#include "mh242x_adc.h"
#include "mh242x_crc.h"
#include "mh242x_dbgmcu.h"
#include "mh242x_dma.h"
#include "mh242x_exti.h"
#include "mh242x_flash.h"
#include "mh242x_gpio.h"
#include "mh242x_i2c.h"
#include "mh242x_iwdg.h"
#include "mh242x_pwr.h"
#include "mh242x_rcc.h"
#include "mh242x_rtc.h"
#include "mh242x_sdio.h"
#include "mh242x_spi.h"
#include "mh242x_syscfg.h"
#include "mh242x_tim.h"
#include "mh242x_usart.h"
#include "mh242x_wwdg.h"
#include "misc.h" /* High level functions for NVIC and SysTick (add-on to CMSIS functions) */

#include "mh242x_rng.h"
#include "mh242x_can.h"
#include "mh242x_dac.h"
#include "mh242x_dcmi.h"
#include "mh242x_fsmc.h"
#include "mh242x_sdram.h"
#include "mh242x_ltdc.h"
#include "mh242x_dma2d.h"
#include "mh242x_qspi.h"


/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/

/* Uncomment the line below to expanse the "assert_param" macro in the 
   Standard Peripheral Library drivers code */
/* #define USE_FULL_ASSERT    1 */

/* Exported macro ------------------------------------------------------------*/
#ifdef  USE_FULL_ASSERT

/**
  * @brief  The assert_param macro is used for function's parameters check.
  * @param  expr: If expr is false, it calls assert_failed function
  *   which reports the name of the source file and the source
  *   line number of the call that failed. 
  *   If expr is true, it returns no value.
  * @retval None
  */
  #define assert_param(expr) ((expr) ? (void)0 : assert_failed((uint8_t *)__FILE__, __LINE__))
/* Exported functions ------------------------------------------------------- */
  void assert_failed(uint8_t* file, uint32_t line);
#else
  #define assert_param(expr) ((void)0)
#endif /* USE_FULL_ASSERT */

#endif /* __MH242x_CONF_H */


