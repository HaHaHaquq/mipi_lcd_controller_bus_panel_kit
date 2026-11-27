/**
 * @file    syscalc.c
 * @brief   SysTick-based high-precision timing measurement module
 *
 * @note    When the processor is paused during debugging (e.g. breakpoint hit),
 *          the SysTick timer stops counting. Timing measurements that span a
 *          debug halt will therefore report inflated elapsed times.
 *
 * This module repurposes the 24-bit SysTick down-counter as a free-running
 * monotonic timer. Overflow events are tracked in software via the
 * SysTick_Handler ISR, and a 64-bit accumulator is built by combining the
 * software overflow count with the current hardware counter value.
 *
 * A double-read with PendSV boundary compensation ensures race-free reads
 * from non-interrupt context.
 */

#include "syscalc.h"

/* --------------------------------------------------------------------------
 * Private Variables
 * -------------------------------------------------------------------------- */

/** @brief Module state: calibration factors and software overflow counter */
static Systick_Calc_t Systick_Calc;

/* --------------------------------------------------------------------------
 * Public API
 * -------------------------------------------------------------------------- */

/**
 * @brief  Initialize the timing module by reading the system clock frequency
 *         and pre-computing the ticks-per-us and ticks-per-ms calibration
 *         factors.
 *
 * @note   Must be called once after system clock configuration and before any
 *         other Calc_Timer* function.
 *
 * @note   RCC_GetClocksFreq() is expected to return the current HCLK value;
 *         if the clock tree is reconfigured at runtime this function must be
 *         called again.
 */
void Calc_TimerInit(void)
{
    RCC_ClocksTypeDef clocks;
    RCC_GetClocksFreq(&clocks);

    Systick_Calc.systick_osc     = clocks.HCLK_Frequency;
    Systick_Calc.systick_per_us  = clocks.HCLK_Frequency / US_PER_SEC;
    Systick_Calc.systick_per_ms  = clocks.HCLK_Frequency / MS_PER_SEC;
}

/**
 * @brief  Arm the SysTick timer and start a new measurement window.
 *
 * The SysTick is configured as a 24-bit free-running down-counter:
 * - LOAD is set to the maximum value (0xFFFFFF)
 * - VAL is cleared to start counting from the top
 * - The software overflow counter is reset to zero
 *
 * @note   The operation is performed inside a critical section
 *         (__disable_irq / __enable_irq) to prevent interrupt-induced
 *         inconsistencies during register writes.
 *
 * @note   The SysTick interrupt (TICKINT) is enabled so that each rollover
 *         increments the software overflow counter via
 *         Calc_TimerOverflowHandler().
 */
void Calc_TimerStart(void)
{
    __disable_irq();
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
    SysTick->LOAD  = SYSTICK_MAX_VALUE;
    SysTick->VAL   = 0;                          /* Clear current value and COUNTFLAG */
    Systick_Calc.systick_overflow_count = 0;     /* Reset software overflow counter */
    SysTick->CTRL |= SysTick_CTRL_CLKSOURCE_Msk
                   | SysTick_CTRL_TICKINT_Msk
                   | SysTick_CTRL_ENABLE_Msk;
    __enable_irq();
}

/**
 * @brief  Halt the SysTick timer without resetting internal state.
 *
 * After calling this function the accumulated tick count is preserved,
 * allowing Calc_TimerGetTime() to still return the elapsed time since
 * Calc_TimerStart() was called.
 *
 * @note   The overflow counter is NOT reset — successive Start/Stop/Start
 *         sequences are not natively supported without an intervening reset.
 */
void Calc_TimerStop(void)
{
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
}

/**
 * @brief  SysTick overflow interrupt handler.
 *
 * Increments the software overflow counter. Must be called from
 * SysTick_Handler() in the interrupt vector table:
 *
 * @code
 * void SysTick_Handler(void)
 * {
 *     Calc_TimerOverflowHandler();
 * }
 * @endcode
 *
 * @note   This function runs in ISR context; keep it short.
 */
void Calc_TimerOverflowHandler(void)
{
    Systick_Calc.systick_overflow_count++;
}

/* --------------------------------------------------------------------------
 * Private Helpers
 * -------------------------------------------------------------------------- */

/**
 * @brief  Atomically read the 64-bit total tick count since Calc_TimerStart().
 *
 * Implements a double-read (Lamport's bakery style) to safely sample the
 * software overflow counter and the hardware down-counter from non-interrupt
 * context:
 *
 *   1. Read overflow_count → count1
 *   2. Read SysTick->VAL
 *   3. Read overflow_count → count2
 *   4. If count1 != count2, an overflow interrupt fired between steps 1–3;
 *      retry the entire sequence.
 *
 * After a consistent pair is captured, a boundary-condition fix is applied:
 * if the SysTick has rolled over (VAL close to max) AND the PendSV flag is
 * set in the ICSR, the overflow interrupt is still pending and we manually
 * account for the missed overflow tick.
 *
 * The final total is:
 * @f[
 *   total = \text{overflow\_count} \times (\text{SYSTICK\_MAX\_VALUE} + 1)
 *         + (\text{SYSTICK\_MAX\_VALUE} - \text{VAL})
 * @f]
 *
 * @return  Total elapsed SysTick counts as a 64-bit unsigned integer.
 *
 * @note    This function is static — external callers should use
 *          Calc_TimerGetTime() to obtain human-readable time values.
 */
static uint64_t Calc_TimerGetTotalCnt(void)
{
    uint32_t _count1 = 0, _count2 = 0, _val = 0;

    /*
     * Phase 1 — Double-read: re-sample if an overflow interrupt
     * arrived between reading the software counter and the hardware
     * down-counter value.
     */
    do {
        _count1 = Systick_Calc.systick_overflow_count;
        _val    = SysTick->VAL;
        _count2 = Systick_Calc.systick_overflow_count;
    } while (_count1 != _count2);

    /*
     * Phase 2 — PendSV boundary compensation:
     * If VAL has wrapped around (close to max, i.e. a new reload just
     * happened) AND the SysTick exception is still pending in the ICSR,
     * the overflow handler hasn't run yet. We manually add one overflow
     * period to keep the total consistent.
     *
     * The heuristic (VAL > MAX/2) discriminates a real rollover
     * (VAL ≈ MAX) from a genuinely early read (VAL ≪ MAX).
     */
    if ((SCB->ICSR & SCB_ICSR_PENDSTSET_Msk) && (_val > (SYSTICK_MAX_VALUE / 2))) {
        _count1++;
    }

    /*
     * Phase 3 — Compute total ticks:
     *   total = overflow_cycles + ticks_in_current_cycle
     * where:
     *   overflow_cycles        = count * (MAX + 1)
     *   ticks_in_current_cycle = MAX - VAL
     * (SysTick counts MAX → 0, so MAX - VAL gives elapsed ticks.)
     */
    uint64_t _total_ticks = ((uint64_t)_count1 * (SYSTICK_MAX_VALUE + 1))
                          + (SYSTICK_MAX_VALUE - _val);
    return _total_ticks;
}

/**
 * @brief  Convert the total tick count into a human-readable time value.
 *
 * @param  Time_Type  Unit selector:
 *                    - ::TIME_TYPE_US — microseconds
 *                    - ::TIME_TYPE_MS — milliseconds
 *                    - ::TIME_TYPE_S  — seconds
 *
 * @return  Elapsed time in the requested unit as a float.
 * @retval  0.0f if @p Time_Type does not match any defined unit.
 *
 * @note    The return type is float (~7 significant digits). For long
 *          measurement windows at high clock rates, consider switching to
 *          double or using raw ticks via the internal total-count function.
 */
float Calc_TimerGetTime(uint8_t Time_Type)
{
    uint64_t total_ticks = Calc_TimerGetTotalCnt();

    if (Time_Type == TIME_TYPE_US) {
        return (float)total_ticks / Systick_Calc.systick_per_us;
    } else if (Time_Type == TIME_TYPE_MS) {
        return (float)total_ticks / Systick_Calc.systick_per_ms;
    } else if (Time_Type == TIME_TYPE_S) {
        return (float)total_ticks / Systick_Calc.systick_osc;
    }
    return 0.0f;
}
/* 本demo采用了双读法来确保在读取SysTick计数时没有发生异常，以及确保了边界条件下systick溢出仍能确保计时准确 */