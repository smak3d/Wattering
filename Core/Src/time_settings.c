/*
 * time_settings.c
 *
 *  Модуль настройки даты и времени (RTC DS1302).
 */

#include "time_settings.h"
#include "encoder.h"
#include "I2C_LCD.h"
#include <stdio.h>

const char* const WEEKDAY_ABBR[8] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun", "Mon"};

static const uint8_t week = 7;
static DateSettings currentDateSettings = DATE_SETTINGS_HOUR;
static DateTime_t timeShadow;
static uint8_t timeDirty = 0;
static uint32_t lastBlinkTimestampMs = 0;
static uint8_t isBlinkOn = 1;

static void printTwoDigit(uint8_t val)
{
	char b[3];
	snprintf(b, sizeof(b), "%02d", val);
	I2C_LCD_WriteString(I2C_LCD_1, b);
}

static void TimeSettings_Draw(void)
{
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	I2C_LCD_WriteString(I2C_LCD_1, "Time ");
	printTwoDigit(timeShadow.hour);
	I2C_LCD_WriteString(I2C_LCD_1, ":");
	printTwoDigit(timeShadow.min);
	I2C_LCD_WriteString(I2C_LCD_1, ":");
	printTwoDigit(timeShadow.sec);

	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, "           ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);

	printTwoDigit(timeShadow.date);
	I2C_LCD_WriteString(I2C_LCD_1, "/");
	printTwoDigit(timeShadow.month);
	I2C_LCD_WriteString(I2C_LCD_1, "/");
	printTwoDigit(timeShadow.year);
	I2C_LCD_WriteString(I2C_LCD_1, " ");

	const char* wd = WEEKDAY_ABBR[timeShadow.weekday];
	I2C_LCD_WriteString(I2C_LCD_1, (char*)wd);
}

static void blinkCursor(uint32_t periodMs)
{
	uint32_t now = HAL_GetTick();
	if(now - lastBlinkTimestampMs < periodMs)
		return;

	lastBlinkTimestampMs = now;
	isBlinkOn = !isBlinkOn;

	uint8_t col = 5;
	uint8_t row = 0;

	switch(currentDateSettings)
	{
	case DATE_SETTINGS_HOUR: col = 5; row = 0; break;
	case DATE_SETTINGS_MINUTE: col = 8; row = 0; break;
	case DATE_SETTINGS_SECOND: col = 11; row = 0; break;
	case DATE_SETTINGS_DAY: col = 0; row = 1; break;
	case DATE_SETTINGS_MONTH: col = 3; row = 1; break;
	case DATE_SETTINGS_YEAR: col = 6; row = 1; break;
	case DATE_SETTINGS_WEEKDAY: col = 9; row = 1; break;
	}

	I2C_LCD_SetCursor(I2C_LCD_1, col, row);

	if(isBlinkOn)
	{
		if(currentDateSettings == DATE_SETTINGS_WEEKDAY)
		{
			const char* wd = (timeShadow.weekday >= 1 && timeShadow.weekday <= 7) ?
					WEEKDAY_ABBR[timeShadow.weekday] : " ";
			I2C_LCD_WriteString(I2C_LCD_1, (char*)wd);
		}
		else
		{
			char buf[3];
			uint8_t val = 0;
			switch(currentDateSettings)
			{
			case DATE_SETTINGS_HOUR: val = timeShadow.hour; break;
			case DATE_SETTINGS_MINUTE: val = timeShadow.min; break;
			case DATE_SETTINGS_SECOND: val = timeShadow.sec; break;
			case DATE_SETTINGS_DAY: val = timeShadow.date; break;
			case DATE_SETTINGS_MONTH: val = timeShadow.month; break;
			case DATE_SETTINGS_YEAR: val = timeShadow.year; break;
			case DATE_SETTINGS_WEEKDAY: val = timeShadow.weekday; break;
			}
			snprintf(buf, sizeof(buf), "%02d", val);
			I2C_LCD_WriteString(I2C_LCD_1, buf);
		}
	}
	else
	{
		if(currentDateSettings == DATE_SETTINGS_WEEKDAY)
		{
			I2C_LCD_WriteString(I2C_LCD_1, "   ");
		}
		else
		{
			I2C_LCD_WriteString(I2C_LCD_1, "  ");
		}
	}
}

static void clampTimeField(DateSettings field)
{
	switch(field)
	{
	case DATE_SETTINGS_HOUR:    timeShadow.hour   %= 24; break;
	case DATE_SETTINGS_MINUTE:  timeShadow.min = (timeShadow.min + 60) % 60; break;
	case DATE_SETTINGS_SECOND:  timeShadow.sec    %= 60; break;
	case DATE_SETTINGS_DAY:     timeShadow.date %= 32; break;
	case DATE_SETTINGS_MONTH:   timeShadow.month %= 13; break;
	case DATE_SETTINGS_WEEKDAY: timeShadow.weekday = (timeShadow.weekday + week) % week; break;
	default: break;
	}
}

void TimeSettings_Enter(void)
{
	currentDateSettings = DATE_SETTINGS_HOUR;
	timeDirty = 0;
	DS1302_GetTime(&timeShadow);
	I2C_LCD_Clear(I2C_LCD_1);
	TimeSettings_Draw();
}

TimeSettingsResult TimeSettings_Handle(int delta, uint8_t buttonPressed, uint8_t longPressed)
{
	if(delta != 0)
	{
		switch(currentDateSettings)
		{
		case DATE_SETTINGS_HOUR:    timeShadow.hour  += delta; break;
		case DATE_SETTINGS_MINUTE:  timeShadow.min   += delta; break;
		case DATE_SETTINGS_SECOND:  timeShadow.sec   += delta; break;
		case DATE_SETTINGS_DAY:     timeShadow.date  += delta; break;
		case DATE_SETTINGS_MONTH:   timeShadow.month += delta; break;
		case DATE_SETTINGS_YEAR:    timeShadow.year  += delta; break;
		case DATE_SETTINGS_WEEKDAY: timeShadow.weekday += delta; break;
		}
		clampTimeField(currentDateSettings);
		timeDirty = 1;
		TimeSettings_Draw();
		EncoderResetState();
	}

	if(buttonPressed)
	{
		EncoderResetState();
		if(currentDateSettings == DATE_SETTINGS_WEEKDAY)
		{
			if(timeDirty)
			{
				DS1302_SetTime(&timeShadow);
				DS1302_SetTimeValid();
				timeDirty = 0;
			}
			return TIME_SETTINGS_DONE;
		}
		else
		{
			currentDateSettings = (DateSettings)((int)currentDateSettings + 1);
			TimeSettings_Draw();
		}
	}

	if(longPressed)
	{
		if(timeDirty)
		{
			DS1302_SetTime(&timeShadow);
			DS1302_GetTime(&timeShadow);
			DS1302_SetTimeValid();
			timeDirty = 0;
		}
		return TIME_SETTINGS_DONE;
	}

	blinkCursor(BLINK_PERIOD_MS);
	return TIME_SETTINGS_ACTIVE;
}
