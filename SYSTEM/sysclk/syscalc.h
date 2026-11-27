/**
 * @file    syscalc.h
 * @brief   SysTick-based high-precision timing measurement module — public interface
 *
 * @note    When the processor is paused during debugging, the SysTick counter
 *          halts; measurements spanning a debug pause will be inflated.
 *
 * ## Usage example
 *
 * @code
 * #include "syscalc.h"
 *
 * void main(void)
 * {
 *     Calc_TimerInit();
 *
 *     Calc_TimerStart();
 *     FunctionUnderTest();
 *     Calc_TimerStop();
 *
 *     float elapsed_us = Calc_TimerGetTime(TIME_TYPE_US);
 *     printf("Elapsed: %.2f us\n", elapsed_us);
 * }
 * @endcode
 *
 * Don't forget to wire the SysTick ISR:
 *
 * @code
 * void SysTick_Handler(void)
 * {
 *     Calc_TimerOverflowHandler();
 * }
 * @endcode
 */

#ifndef __SYSCALC_H
#define __SYSCALC_H

#include <stdint.h>
#include "mh242x.h"

/* --------------------------------------------------------------------------
 * Private Defines
 * -------------------------------------------------------------------------- */

/** @brief Time unit selector: microseconds */
#define TIME_TYPE_US    1

/** @brief Time unit selector: milliseconds */
#define TIME_TYPE_MS    2

/** @brief Time unit selector: seconds */
#define TIME_TYPE_S     3

/** @brief Maximum value loaded into the SysTick 24-bit down-counter */
#define SYSTICK_MAX_VALUE   0xFFFFFFUL

/** @brief Conversion constant: microseconds per second */
#define US_PER_SEC          1000000UL

/** @brief Conversion constant: milliseconds per second */
#define MS_PER_SEC          1000UL

/* --------------------------------------------------------------------------
 * Public Types
 * -------------------------------------------------------------------------- */

/**
 * @brief  Module calibration and state structure
 *
 * Holds the per-clock calibration factors (derived from HCLK) and the
 * software overflow counter incremented by the SysTick ISR.
 *
 * @note   All members are declared @c __IO (volatile) because
 *         @c systick_overflow_count is modified in ISR context while the
 *         remaining fields are read from non-interrupt context.
 */
#pragma pack(4)
typedef struct
{
    __IO uint32_t systick_overflow_count;   /**< Software overflow counter (ISR context)        */
    __IO uint32_t systick_per_us;           /**< SysTick ticks per microsecond                   */
    __IO uint32_t systick_per_ms;           /**< SysTick ticks per millisecond                   */
    __IO uint32_t systick_osc;              /**< System clock (HCLK) frequency, in Hz            */
} Systick_Calc_t;
#pragma pack()

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/**
 * @brief  Initialize the timing module.
 *
 * Reads the HCLK frequency via @c RCC_GetClocksFreq() and pre-computes
 * ticks-per-us / ticks-per-ms calibration factors.
 *
 * @note   Call once after the system clock tree has been configured.
 */
void Calc_TimerInit(void);

/**
 * @brief  Start a new measurement window.
 *
 * Configures the SysTick as a free-running 24-bit down-counter with maximum
 * reload value, resets the software overflow counter, and enables the
 * SysTick interrupt.
 *
 * @note   This is a destructive start — any prior accumulated tick count
 *         is discarded.
 */
void Calc_TimerStart(void);

/**
 * @brief  Halt measurement without destroying accumulated state.
 *
 * Disables the SysTick counter. The tick count up to this point is
 * preserved and can still be read via Calc_TimerGetTime().
 */
void Calc_TimerStop(void);

/**
 * @brief  Feed the software overflow counter (ISR entry point).
 *
 * Call this from the Cortex-M @c SysTick_Handler:
 *
 * @code
 * void SysTick_Handler(void) { Calc_TimerOverflowHandler(); }
 * @endcode
 *
 * @note   Runs in ISR context; execution time is a single 32-bit increment.
 */
void Calc_TimerOverflowHandler(void);

/**
 * @brief  Read elapsed time since the last Calc_TimerStart().
 *
 * @param  Time_Type  Unit selector:
 *                    - @ref TIME_TYPE_US — microseconds
 *                    - @ref TIME_TYPE_MS — milliseconds
 *                    - @ref TIME_TYPE_S  — seconds
 *
 * @return  Elapsed time in the requested unit.
 * @retval  0.0f if @p Time_Type is invalid.
 *
 * @note    The return type is @c float (~7 significant digits). For
 *          multi-second measurements at high clock rates, precision may
 *          degrade; consider switching to @c double if needed.
 */
float Calc_TimerGetTime(uint8_t Time_Type);

#endif /* __SYSCALC_H */
