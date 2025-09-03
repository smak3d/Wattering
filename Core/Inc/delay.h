#ifndef DELAY_H
#define DELAY_H

#include "stm32f1xx_hal.h"

/**
 * @brief Initialize the delay module
 * @retval None
 */
void Delay_Init(void);

/**
 * @brief Delay for specified number of microseconds
 * @param us: Number of microseconds to delay
 * @retval None
 */
void Delay_us(uint32_t us);

/**
 * @brief Delay for specified number of milliseconds
 * @param ms: Number of milliseconds to delay
 * @retval None
 */
void Delay_ms(uint32_t ms);

#endif /* DELAY_H */