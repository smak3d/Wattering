/*
 * encoder.h
 *
 *  Created on: Jul 4, 2025
 *      Author: DELL
 */

#ifndef INC_ENCODER_H_
#define INC_ENCODER_H_


#include "stm32f1xx_hal.h"

/* Настройки фильтрации энкодера */
#ifndef ENCODER_COUNTS_PER_STEP
#define ENCODER_COUNTS_PER_STEP	2	/* тиков энкодера на один логический шаг */
#endif
#ifndef ENCODER_ROTATE_DEBOUNCE_MS
#define ENCODER_ROTATE_DEBOUNCE_MS	30	/* минимальный интервал между событиями поворота */
#endif

typedef enum 
{
	NO_ACTION,
    CLOCKWISE,
    COUNTERCLOCKWISE,
    BUTTON_PRESSED,
	BUTTON_RELEASED,
}EncoderState_t;

void EncoderInit(TIM_HandleTypeDef *htim);
void EncoderUpdate(void);
EncoderState_t EncoderGetState(void);
int EncoderGetDelta(void);
int EncoderGetButtonState(void);
void EncoderResetState(void);

#endif /* INC_ENCODER_H_ */
