#include "encoder.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "stm32f1xx_hal.h"
#include "main.h"
#include "I2C_LCD.h"

extern UART_HandleTypeDef huart1;
static TIM_HandleTypeDef *encoderTim;
static int32_t lastCount = 0;
static int32_t lastButtonState = 0;
static EncoderState_t currentState = NO_ACTION;
static uint32_t lastDebounceTime = 0;
static const uint32_t debounceDelay = 10;

// Длительное нажатие кнопки (мс)
static uint32_t btnPressStartMs = 0;
static uint8_t btnLongReported = 0;
static const uint32_t longPressMs = 1000;

// Фильтр вращения
static int32_t accumulatedTicks = 0;
static uint32_t lastRotateEventMs = 0;

void EncoderInit(TIM_HandleTypeDef *htim)
{
	encoderTim = htim;
	HAL_TIM_Encoder_Start(encoderTim, TIM_CHANNEL_ALL);
	__HAL_TIM_SET_COUNTER(encoderTim, 0x7FFF);
	lastCount = 0x7FFF;
	accumulatedTicks = 0;
	lastRotateEventMs = 0;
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
	lastCount = currentCount;

	// аккумулируем тики
	accumulatedTicks += delta;

	uint32_t nowMs = HAL_GetTick();
	if((nowMs - lastRotateEventMs) >= ENCODER_ROTATE_DEBOUNCE_MS)
	{
		if(accumulatedTicks >= ENCODER_COUNTS_PER_STEP)
		{
			currentState = CLOCKWISE;
			lastRotateEventMs = nowMs;
			accumulatedTicks = 0; // сбрасываем после события
			// Отладка по UART (опц.)
			// char msg[] = "Encoder CW\r\n"; HAL_UART_Transmit(&huart1,(uint8_t*)msg,strlen(msg),HAL_MAX_DELAY);
		}
		else if(accumulatedTicks <= -ENCODER_COUNTS_PER_STEP)
		{
			currentState = COUNTERCLOCKWISE;
			lastRotateEventMs = nowMs;
			accumulatedTicks = 0;
			// char msg[] = "Encoder CCW\r\n"; HAL_UART_Transmit(&huart1,(uint8_t*)msg,strlen(msg),HAL_MAX_DELAY);
		}
	}

	int buttonState = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_5)
			== GPIO_PIN_RESET ?1:0;
	uint32_t currentTime = HAL_GetTick();

	if(buttonState != lastButtonState && (currentTime - lastDebounceTime)>debounceDelay)
	{
		if(buttonState)
		{
			currentState = BUTTON_PRESSED;
			btnPressStartMs = currentTime;
			btnLongReported = 0;
			char msg[] = "Button pressed\r\n";
			HAL_UART_Transmit(&huart1, (uint8_t*)msg,
					strlen(msg), HAL_MAX_DELAY);
		}
		else
		{
			btnPressStartMs = 0;
			btnLongReported = 0;
		}
		lastDebounceTime = currentTime;
		lastButtonState = buttonState;
	}

	if(buttonState && btnPressStartMs != 0 && !btnLongReported)
	{
		if(currentTime - btnPressStartMs >= longPressMs)
		{
			currentState = BUTTON_LONG_PRESSED;
			btnLongReported = 1;
		}
	}
}

EncoderState_t EncoderGetState(void)
{
	return currentState;
}

int EncoderGetDelta(void)
{
	// Нормализуем до -1/0/1 на основе аккумулятора
	int step = 0;
	if(accumulatedTicks >= ENCODER_COUNTS_PER_STEP)
	{
		step = 1;
		accumulatedTicks = 0;
	}
	else if(accumulatedTicks <= -ENCODER_COUNTS_PER_STEP)
	{
		step = -1;
		accumulatedTicks = 0;
	}
	return step;
}

int EncoderGetButtonState(void)
{
	return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_5) == GPIO_PIN_RESET ? 1:0;
}

void EncoderResetState(void)
{
	currentState = NO_ACTION;
}

void EncoderLCD_Test(void)
{
    EncoderUpdate();
    EncoderState_t s = EncoderGetState();

    if (s == CLOCKWISE)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "ENC: CW");
        EncoderResetState();
    }
    else if (s == COUNTERCLOCKWISE)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "ENC: CCW");
        EncoderResetState();
    }
    else if (s == BUTTON_PRESSED)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "BTN Pressed");
        EncoderResetState();
    }
}
