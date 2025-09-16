/*
 * menu.c
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */

#include "menu.h"

static MenuState currentMenu = MENU_CLOCK;
static DateSettings currentDateSettings = DATE_SETTINGS_HOUR;
// добавить PlantSettings
static uint32_t lastBlinkTimestampMs = 0;
static uint8_t isBlinkOn = 1;
static uint8_t isEditingField = 0;
static uint8_t isTimeWasSet;
static uint8_t timeDirty = 0;
static DateTime_t timeShadow;

static uint8_t mainMenuIndex=0;
static const char* mainMenuItems[] = {"Date settings", "Plant One", "Add plant", "Exit"};
static const uint8_t mainMenuItemsCount =  sizeof(mainMenuItems)/sizeof(mainMenuItems[0]);

static const char* WEEKDAY_ABBR[8] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};


// для фиксирования продолжительного нажатия кнопки
static uint8_t lastBtnPhysical = 0;
static uint32_t btnPressStartMs = 0;
static uint8_t btnLongReported = 0;
static const uint32_t longPressMs = 1000;

static void MenuDrawClock(void);
static void MenuDrawDateSettings(void);
static void MenuDrawMainMenu(void);
static void MenuDrawPlantOne(void);
static void MenuDrawAddPlant(void);
static void MenuDrawDeletePlant(void);
static void printTwoDigit(uint8_t val);
static void blinkCursor(uint32_t periodMs);
static void handleButtonLongShort(void);
static void clampTimeField(DateSettings field);

void MenuInit(void)
{

	if(!DS1302_IsTimeValid())
	{

		DateTime_t zeroTime = {0,0,0,0,0,0,0};
		HAL_Delay(20);
		DS1302_SetTime(&zeroTime);// всё по нолям
		DS1302_ClockHalt(STOP);
		currentMenu = MENU_CLOCK;

	}
	else
	{
		DS1302_ClockHalt(START);
		currentMenu = MENU_CLOCK;
	}
}

static void MenuDrawPlantOne(void)
{
    I2C_LCD_Clear(I2C_LCD_1);
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Plant One");
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteString(I2C_LCD_1, "TODO: details");
}

static void MenuDrawAddPlant(void)
{
    I2C_LCD_Clear(I2C_LCD_1);
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Add Plant");
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteString(I2C_LCD_1, "TODO: input");
}

static void MenuDrawDeletePlant(void)
{
    I2C_LCD_Clear(I2C_LCD_1);
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Delete Plant");
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteString(I2C_LCD_1, "TODO: select");
}

void MenuUpdate(void)
{
    EncoderUpdate();
    EncoderState_t s = EncoderGetState();
    handleButtonLongShort();

    if (currentMenu == MENU_CLOCK)
    {
        if (s == BUTTON_PRESSED)
        {
            currentMenu = MENU_MAIN;
            I2C_LCD_Clear(I2C_LCD_1);
            MenuDrawMainMenu();
            EncoderResetState();
            return;
        }

        static uint32_t lastRefresh = 0;
        uint32_t now = HAL_GetTick();
        if (now - lastRefresh >= 1000)
        {
            lastRefresh = now;
            MenuDrawClock();
        }
    }
    else if (currentMenu == MENU_MAIN)
    {
        if (s == CLOCKWISE || s == COUNTERCLOCKWISE)
        {
            int delta = (s == CLOCKWISE) ? 1 : -1;
            int idx = (int)mainMenuIndex + delta;
            if (idx < 0) idx = mainMenuItemsCount - 1;
            if (idx >= mainMenuItemsCount) idx = 0;
            mainMenuIndex = (uint8_t)idx;
            MenuDrawMainMenu();
            EncoderResetState();
        }

        if (s == BUTTON_PRESSED)
        {
            if (mainMenuIndex == 0) // Date settings
            {
                currentMenu = MENU_DATE_SETTINGS;
                isEditingField = 1;
                currentDateSettings = DATE_SETTINGS_HOUR;
                DS1302_GetTime(&timeShadow); // берём текущее время в локальную копию
                I2C_LCD_Clear(I2C_LCD_1);
                MenuDrawDateSettings();
            }
            else if (mainMenuIndex == 1) // Plant One
            {
                currentMenu = MENU_PLANT_ONE;
                I2C_LCD_Clear(I2C_LCD_1);
                MenuDrawPlantOne();
            }
            else
            {
                currentMenu = MENU_CLOCK;
                I2C_LCD_Clear(I2C_LCD_1);
                MenuDrawClock();
            }
            EncoderResetState();
            return;
        }
    }
    else if (currentMenu == MENU_DATE_SETTINGS)
    {
        int delta = 0;
        if (s == CLOCKWISE || s == COUNTERCLOCKWISE)
        {
            delta = (s == CLOCKWISE) ? 1 : -1;
        }

        if (delta != 0)
        {
            switch (currentDateSettings)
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
            MenuDrawDateSettings();
            EncoderResetState();
        }

        if (s == BUTTON_PRESSED)
        {
            EncoderResetState();
            if (currentDateSettings == DATE_SETTINGS_WEEKDAY)
            {
                if (timeDirty)
                {
                    DS1302_SetTime(&timeShadow);   // сохраняем в RTC
                    DS1302_SetTimeValid();         // помечаем, что время установлено
                    timeDirty = 0;
                }
                currentMenu = MENU_CLOCK;
                I2C_LCD_Clear(I2C_LCD_1);
                MenuDrawClock();
                return;
            }
            else
            {
                currentDateSettings = (DateSettings)((int)currentDateSettings + 1);
                MenuDrawDateSettings();
            }
        }
        // мигающий курсор (если используешь)
        blinkCursor(BLINK_PERIOD_MS);
    }

    else if (currentMenu == MENU_PLANT_ONE)
    {
    	if(s == BUTTON_PRESSED)
    	{
    		currentMenu = MENU_MAIN;
    		I2C_LCD_Clear(I2C_LCD_1);
    		MenuDrawMainMenu();
    		EncoderResetState();
    		return;
    	}
    }
}

static void MenuDrawClock(void)
{

    char buf[17];
    DS1302_GetTime(&timeShadow);
    // Первая строка: HH:MM:SS
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
             timeShadow.hour,
             timeShadow.min,
             timeShadow.sec);
    I2C_LCD_WriteString(I2C_LCD_1, buf);

    // Вторая строка: DD.MM.YY WDAY
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    const char* wd = (timeShadow.weekday >= 1 && timeShadow.weekday <= 7) ?
                     WEEKDAY_ABBR[timeShadow.weekday] : "   ";

    snprintf(buf, sizeof(buf), "%02d.%02d.%02d %s",
             timeShadow.date,
             timeShadow.month,
             timeShadow.year,
             wd);
    I2C_LCD_WriteString(I2C_LCD_1, buf);
}

static void printTwoDigit(uint8_t val)
{
	char b[3];
	snprintf(b, sizeof(b), "%02d", val);
	I2C_LCD_WriteString(I2C_LCD_1, b);
}

static void MenuDrawDateSettings(void)
{
	static DateTime_t lastTimeShadow = {0,0,0,0,0,0,0};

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
	const char* wd = (timeShadow.weekday >= 0 && timeShadow.weekday<=6)? WEEKDAY_ABBR[timeShadow.weekday]: " ";
	I2C_LCD_WriteString(I2C_LCD_1, ((char*)wd));

	if(memcmp(&timeShadow, &lastTimeShadow, sizeof(DateTime_t)) != 0)//установили дату
	{
		DS1302_SetTime(&timeShadow);
		DS1302_SetTimeValid();
		lastTimeShadow = timeShadow;
	}

}

static void MenuDrawMainMenu(void)
{
	// написать его с использованием прокрутки энкодера

	I2C_LCD_SetCursor(I2C_LCD_1, 0,0);
	I2C_LCD_WriteString(I2C_LCD_1, "Select:      ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, (char*)mainMenuItems[mainMenuIndex]);
}


static void blinkCursor(uint32_t periodMs)
{
	uint32_t now = HAL_GetTick();
	if(now - lastBlinkTimestampMs < periodMs)return;
	lastBlinkTimestampMs = now;
	isBlinkOn = !isBlinkOn;

	if(currentMenu != MENU_DATE_SETTINGS)return;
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
			const char* wd = (timeShadow.weekday>=1 && timeShadow.weekday<=7)?
					WEEKDAY_ABBR[timeShadow.weekday] : " ";
			I2C_LCD_WriteString(I2C_LCD_1, (char*)wd);
		}else
		{
			uint8_t val = 0;
			switch(currentDateSettings)
			{
			case DATE_SETTINGS_HOUR: val = timeShadow.hour; break;
			case DATE_SETTINGS_MINUTE: val = timeShadow.min; break;
			case DATE_SETTINGS_SECOND: val = timeShadow.min; break;
			case DATE_SETTINGS_MONTH: val = timeShadow.month; break;
			case DATE_SETTINGS_YEAR: val = timeShadow.year; break;
			case DATE_SETTINGS_WEEKDAY: val = timeShadow.weekday; break;
			}
		}
	}
}


static void clampTimeField(DateSettings field)
{
	switch(field)
	{
	case DATE_SETTINGS_HOUR: timeShadow.hour %=24; break;
	case DATE_SETTINGS_MINUTE: timeShadow.min %=60; break;
	case DATE_SETTINGS_SECOND: timeShadow.sec %= 60; break;
	case DATE_SETTINGS_DAY: timeShadow.date %=32; break;
	case DATE_SETTINGS_MONTH: timeShadow.month % 13; break;
	case DATE_SETTINGS_WEEKDAY: timeShadow.weekday % 8; break;
	}
}

static void handleButtonLongShort(void)
{
	uint8_t btn = EncoderGetButtonState();
	uint32_t t = HAL_GetTick();

	if(btn && !lastBtnPhysical)
	{
		btnPressStartMs = t;
		btnLongReported = 0;
	}
	else if(!btn && lastBtnPhysical)
	{
		btnPressStartMs = 0;
		btnLongReported = 0;
	}
	else if(btn && (btnPressStartMs != 0) && !btnLongReported)
	{
		if(t - btnPressStartMs >= longPressMs)
		{
			btnLongReported = 1; // будет считано в Update
		}
	}

	lastBtnPhysical = btn;
}

