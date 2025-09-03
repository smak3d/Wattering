/*
 * encoder.c
 *
 *  Created on: Jul 4, 2025
 *      Author: DELL
 */

#include "encoder.h"
#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef huart1;
static TIM_HandleTypeDef *encoderTim;
static int32_t lastCount = 0;
static int32_t lastButtonState = 0;
static EncoderState_t currentState = NO_ACTION;
static uint32_t lastDebounceTime = 0;
static const uint32_t debounceDelay = 50;

void EncoderInit(TIM_HandleTypeDef *htim)
{
	encoderTim = htim;
	HAL_TIM_Encoder_Start(encoderTim, TIM_CHANNEL_ALL);
	__HAL_TIM_SET_COUNTER(encoderTim, 0x7FFF);
	lastCount = 0x7FFF;

}

void EncoderUpdate(void)
{
	int32_t currentCount = __HAL_TIM_GET_COUNTER(encoderTim);

	if(currentCount >= 0xFFFF || currentCount <= 0)
	{
		__HAL_TIM_SET_COUNTER(encoderTim, 0x7FFF);
		lastCount = 0x7FFF;
	}

	int32_t delta = currentCount - lastCount;

	if(delta>0)
	{
		currentState = CLOCKWISE;
		char msg[32];
		snprintf(msg, 32, "Encoder CW: %ld\r\n",delta);
		HAL_UART_Transmit(&huart1, (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);
	}
	else if(delta<0)
	{
		currentState = COUNTERCLOCKWISE;
		char msg[32];
		snprintf(msg, 32, "Encoder CCW: %ld\r\n", -delta);
		HAL_UART_Transmit(&huart1 , (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);
	}

	lastCount = currentCount;

	int buttonState = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_5)
			== GPIO_PIN_RESET ?1:0;
	uint32_t currentTime = HAL_GetTick();

	if(buttonState != lastButtonState && (currentTime - lastDebounceTime)>debounceDelay)
	{
		if(buttonState)
		{
			currentState = BUTTON_PRESSED;
			char msg[] = "Button pressed\r\n";
			HAL_UART_Transmit(&huart1, (uint8_t*)msg,
					strlen(msg), HAL_MAX_DELAY);
		}
		lastDebounceTime = currentTime;
		lastButtonState = buttonState;
	}

}

EncoderState_t EncoderGetState(void)
{
	return currentState;
}

int EncoderGetDelta(void)
{
	int32_t currentCount = __HAL_TIM_GET_COUNTER(encoderTim);
	int32_t delta = (currentCount - lastCount)/4;
	lastCount = currentCount;

	return delta;
}

int EncoderGetButtonState(void)
{
	return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_5) == GPIO_PIN_RESET ? 1:0;
}

void EncoderResetState(void)
{
	currentState = NO_ACTION;
}
