#include "delay.h"

static uint32_t fac_us = 0;
static uint32_t fac_ms = 0;

/**
 * @brief Initialize the delay module
 * @retval None
 */
void Delay_Init(void) {
    /* Configure Systick */
    fac_us = SystemCoreClock / 1000000;
    fac_ms = SystemCoreClock / 1000;
}

/**
 * @brief Delay for specified number of microseconds
 * @param us: Number of microseconds to delay
 * @retval None
 */
void Delay_us(uint32_t us) {
    uint32_t temp;
    SysTick->LOAD = us * fac_us;
    SysTick->VAL = 0x00;
    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
    do {
        temp = SysTick->CTRL;
    } while ((temp & 0x01) && !(temp & (1 << 16)));
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
    SysTick->VAL = 0x00;
}

/**
 * @brief Delay for specified number of milliseconds
 * @param ms: Number of milliseconds to delay
 * @retval None
 */
void Delay_ms(uint32_t ms) {
    uint32_t i;
    for (i = 0; i < ms; i++) {
        Delay_us(1000);
    }
}