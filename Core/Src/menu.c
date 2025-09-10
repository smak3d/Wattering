/*
 * menu.c
 */

#include "menu.h"

// Состояние
static MenuState currentMenu = MENU_CLOCK;
static uint8_t isEditingField = 0;
static DateSettings currentDateSetting = DATE_HOUR;
static uint32_t lastBlinkTimestampMs = 0;
static uint8_t isBlinkOn = 1;
static Ds1302Time timeShadow;
static uint8_t rtcTimeValid = 0;
static uint8_t timeDirty = 0;

// Главное меню
static uint8_t mainMenuIndex = 0; // 0-Date,1-Plant1,2-Exit
static const char* mainMenuItems[] = {"Date Settings", "Plant1", "Exit"};
static const uint8_t mainMenuItemsCount = 3;

// День недели (1..7)
static const char* WEEKDAY_ABBR[8] = {"", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};

// Кнопка (для длинного нажатия)
static uint8_t lastBtnPhysical = 0;
static uint32_t btnPressStartMs = 0;
static uint8_t btnLongReported = 0;
static const uint32_t longPressMs = 1000;

// Прототипы
static void MenuDrawClock(void);
static void MenuDrawDateSettings(void);
static void MenuDrawMainMenu(void);
static void MenuDrawPlant1(void);
static void MenuBlinkCursor(uint32_t periodMs);
static void clampTimeField(DateSettings field);
static void handleButtonLongShort(void);
static uint8_t CheckRtcTimeValid(void);
static void TryFixRtcIfTimeLooksValid(void);

void MenuInit(void)
{
	DS1302_GetTime(&timeShadow);
	rtcTimeValid = CheckRtcTimeValid();
	if(!rtcTimeValid)
	{
		TryFixRtcIfTimeLooksValid();
	}
	I2C_LCD_Clear(I2C_LCD_1);
	currentMenu = MENU_CLOCK;
	isEditingField = 0;
	currentDateSetting = DATE_HOUR;
	lastBlinkTimestampMs = HAL_GetTick();
	isBlinkOn = 1;
	timeDirty = 0;
	MenuDrawClock();
}

void MenuUpdate(void)
{
	EncoderUpdate();
	EncoderState_t s = EncoderGetState();
	handleButtonLongShort();

	if(currentMenu == MENU_CLOCK)
	{
		if(s == BUTTON_PRESSED)
		{
			currentMenu = MENU_MAIN;
			I2C_LCD_Clear(I2C_LCD_1);
			MenuDrawMainMenu();
			EncoderResetState();
			return;
		}

		static uint32_t lastRefresh = 0;
		uint32_t now = HAL_GetTick();
		if(now - lastRefresh >= 1000)
		{
			lastRefresh = now;
			MenuDrawClock();
		}
	}
	else if(currentMenu == MENU_MAIN)
	{
		// Вращение: выбор пункта
		if(s == CLOCKWISE || s == COUNTERCLOCKWISE)
		{
			int delta = (s == CLOCKWISE) ? 1 : -1;
			int idx = (int)mainMenuIndex + delta;
			if(idx < 0) idx = mainMenuItemsCount - 1;
			if(idx >= mainMenuItemsCount) idx = 0;
			mainMenuIndex = (uint8_t)idx;
			MenuDrawMainMenu();
			EncoderResetState(); // шаг строго по одному
		}

		if(s == BUTTON_PRESSED)
		{
			// Вход в выбранный пункт
			if(mainMenuIndex == 0)
			{
				currentMenu = MENU_DATE_SETTINGS;
				// Новый поток: сразу в редактирование часов
				isEditingField = 1;
				currentDateSetting = DATE_HOUR;
				DS1302_GetTime(&timeShadow);
				timeDirty = 0;
				I2C_LCD_Clear(I2C_LCD_1);
				MenuDrawDateSettings();
			}
			else if(mainMenuIndex == 1)
			{
				currentMenu = MENU_PLANT_1;
				I2C_LCD_Clear(I2C_LCD_1);
				MenuDrawPlant1();
			}
			else
			{
				currentMenu = MENU_CLOCK; // Exit -> часы
				I2C_LCD_Clear(I2C_LCD_1);
				MenuDrawClock();
			}
			EncoderResetState();
			return;
		}
	}
	else if(currentMenu == MENU_DATE_SETTINGS)
	{
		int delta = 0;
		if(s == CLOCKWISE || s == COUNTERCLOCKWISE)
		{
			delta = (s == CLOCKWISE) ? 1 : -1;
		}

		// Вращение меняет только значение текущего поля
		if(delta != 0)
		{
			switch(currentDateSetting)
			{
			case DATE_HOUR:     timeShadow.hour  = (uint8_t)((int)timeShadow.hour + delta); break;
			case DATE_MINUTE:   timeShadow.min   = (uint8_t)((int)timeShadow.min + delta); break;
			case DATE_SECOND:   timeShadow.sec   = (uint8_t)((int)timeShadow.sec + delta); break;
			case DATE_DAY:      timeShadow.date  = (uint8_t)((int)timeShadow.date + delta); break;
			case DATE_MONTH:    timeShadow.month = (uint8_t)((int)timeShadow.month + delta); break;
			case DATE_YEAR:     timeShadow.year  = (uint8_t)((int)timeShadow.year + delta); break;
			case DATE_WEEKDAY:  timeShadow.day   = (uint8_t)((int)timeShadow.day + delta); break;
			}
			clampTimeField(currentDateSetting);
			timeDirty = 1;
			MenuDrawDateSettings();
			EncoderResetState();
		}

		// Нажатие подтверждает и двигает к следующему полю; после WEEKDAY сохраняем и выходим на часы
		if(s == BUTTON_PRESSED)
		{
			EncoderResetState();
			// Переключатель по порядку
			if(currentDateSetting == DATE_WEEKDAY)
			{
				if(timeDirty)
				{
					DS1302_SetTime(&timeShadow);
					rtcTimeValid = CheckRtcTimeValid();
					DS1302_GetTime(&timeShadow);
					timeDirty = 0;
				}
				currentMenu = MENU_CLOCK;
				I2C_LCD_Clear(I2C_LCD_1);
				MenuDrawClock();
				return;
			}
			else
			{
				// к следующему полю
				currentDateSetting = (DateSettings)((int)currentDateSetting + 1);
				MenuDrawDateSettings();
			}
		}

		// Длинное нажатие: выход в часы с сохранением при наличии изменений
		if(btnLongReported)
		{
			btnLongReported = 0;
			if(timeDirty)
			{
				DS1302_SetTime(&timeShadow);
				rtcTimeValid = CheckRtcTimeValid();
				DS1302_GetTime(&timeShadow);
				timeDirty = 0;
			}
			currentMenu = MENU_CLOCK;
			I2C_LCD_Clear(I2C_LCD_1);
			MenuDrawClock();
			return;
		}

		uint32_t period = BLINK_EDIT_PERIOD_MS; // всегда редактируем, мигаем быстрее
		MenuBlinkCursor(period);
	}
	else if(currentMenu == MENU_PLANT_1)
	{
		// Заглушка: нажатие возвращает в главное меню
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

// Рисование экранов
static void MenuDrawClock(void)
{
	Ds1302Time now;
	if(!rtcTimeValid)
	{
		// Показываем нули вместо предупреждений
		now.hour = 0; now.min = 0; now.sec = 0;
		now.date = 0; now.month = 0; now.year = 0;
		now.day = 0;
	}
	else
	{
		DS1302_GetTime(&now);
	}

	char buf[17];
	snprintf(buf, sizeof(buf), "%02d:%02d:%02d", now.hour, now.min, now.sec);
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	I2C_LCD_WriteString(I2C_LCD_1, "                ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	I2C_LCD_WriteString(I2C_LCD_1, buf);

	snprintf(buf, sizeof(buf), "%02d/%02d/20%02d", now.date, now.month, now.year);
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, "                ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, buf);

	// Добавим пробел и короткую аббревиатуру дня недели (если валиден)
	I2C_LCD_SetCursor(I2C_LCD_1, 10, 1); // позиция после "DD/MM/20YY" (10 символов)
	I2C_LCD_WriteString(I2C_LCD_1, " ");
	const char* wd = (now.day>=1 && now.day<=7) ? WEEKDAY_ABBR[now.day] : "   ";
	I2C_LCD_SetCursor(I2C_LCD_1, 11, 1);
	I2C_LCD_WriteString(I2C_LCD_1, (char*)wd);
}

static void printTwoDigit(uint8_t val)
{
	char b[3];
	snprintf(b, sizeof(b), "%02d", val);
	I2C_LCD_WriteString(I2C_LCD_1, b);
}

static void MenuDrawDateSettings(void)
{
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	I2C_LCD_WriteString(I2C_LCD_1, "Time ");
	printTwoDigit(timeShadow.hour);
	I2C_LCD_WriteString(I2C_LCD_1, ":");
	printTwoDigit(timeShadow.min);
	I2C_LCD_WriteString(I2C_LCD_1, ":");
	printTwoDigit(timeShadow.sec);

	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, "                ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	// Показать дату и короткую аббревиатуру (всегда)
	printTwoDigit(timeShadow.date);
	I2C_LCD_WriteString(I2C_LCD_1, "/");
	printTwoDigit(timeShadow.month);
	I2C_LCD_WriteString(I2C_LCD_1, "/");
	printTwoDigit(timeShadow.year);
	I2C_LCD_WriteString(I2C_LCD_1, " ");
	const char* wd = (timeShadow.day>=1 && timeShadow.day<=7) ? WEEKDAY_ABBR[timeShadow.day] : "   ";
	I2C_LCD_WriteString(I2C_LCD_1, (char*)wd);
}

static void MenuDrawMainMenu(void)
{
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	I2C_LCD_WriteString(I2C_LCD_1, "Select:         ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, "                ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, (char*)mainMenuItems[mainMenuIndex]);
}

static void MenuDrawPlant1(void)
{
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	I2C_LCD_WriteString(I2C_LCD_1, "Plant1 settings ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, "Press=Back      ");
}

// Моргание активного поля
static void MenuBlinkCursor(uint32_t periodMs)
{
	uint32_t now = HAL_GetTick();
	if(now - lastBlinkTimestampMs < periodMs) return;
	lastBlinkTimestampMs = now;
	isBlinkOn = !isBlinkOn;

	if(currentMenu != MENU_DATE_SETTINGS) return;

	// ДОЛЖНО мигать до входа в редактирование
	uint8_t col = 5; // после "Time "
	uint8_t row = 0;
	switch(currentDateSetting)
	{
		case DATE_HOUR:    col = 5;  row = 0; break;
		case DATE_MINUTE:  col = 8;  row = 0; break;
		case DATE_SECOND:  col = 11; row = 0; break;
		case DATE_DAY:     col = 0;  row = 1; break;
		case DATE_MONTH:   col = 3;  row = 1; break;
		case DATE_YEAR:    col = 6;  row = 1; break;
		case DATE_WEEKDAY: col = 9;  row = 1; break; // позиция аббревиатуры после даты и пробела
	}

	I2C_LCD_SetCursor(I2C_LCD_1, col, row);
	if(isBlinkOn)
	{
		if(currentDateSetting == DATE_WEEKDAY)
		{
			const char* wd = (timeShadow.day>=1 && timeShadow.day<=7) ? WEEKDAY_ABBR[timeShadow.day] : "   ";
			I2C_LCD_WriteString(I2C_LCD_1, (char*)wd);
		}
		else
		{
			uint8_t val = 0;
			switch(currentDateSetting)
			{
				case DATE_HOUR:   val = timeShadow.hour; break;
				case DATE_MINUTE: val = timeShadow.min; break;
				case DATE_SECOND: val = timeShadow.sec; break;
				case DATE_DAY:    val = timeShadow.date; break;
				case DATE_MONTH:  val = timeShadow.month; break;
				case DATE_YEAR:   val = timeShadow.year; break;
				default: break;
			}
			printTwoDigit(val);
		}
	}
	else
	{
		if(currentDateSetting == DATE_WEEKDAY)
		{
			I2C_LCD_WriteString(I2C_LCD_1, "   ");
		}
		else
		{
			I2C_LCD_WriteString(I2C_LCD_1, "  ");
		}
	}
}

// Кнопка: длинное нажатие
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

static uint8_t CheckRtcTimeValid(void)
{
	// Проверка бита CH (останова) в регистре секунд и валидности диапазонов
	uint8_t secReg = DS1302_ReadReg(DS1302_SECONDS);
	if(secReg & 0x80) // CH бит установлен — часы остановлены
	{
		return 0;
	}
	Ds1302Time t;
	DS1302_GetTime(&t);
	if(t.month < 1 || t.month > 12) return 0;
	if(t.date < 1 || t.date > 31) return 0;
	if(t.hour > 23) return 0;
	if(t.min > 59) return 0;
	if(t.sec > 59) return 0;
	// год 0..99 допустим
	return 1;
}

static void clampTimeField(DateSettings field)
{
	switch(field)
	{
	case DATE_HOUR:
		if((int)timeShadow.hour < 0) timeShadow.hour = 23;
		if(timeShadow.hour > 23) timeShadow.hour = 0;
		break;
	case DATE_MINUTE:
		if((int)timeShadow.min < 0) timeShadow.min = 59;
		if(timeShadow.min > 59) timeShadow.min = 0;
		break;
	case DATE_SECOND:
		if((int)timeShadow.sec < 0) timeShadow.sec = 59;
		if(timeShadow.sec > 59) timeShadow.sec = 0;
		break;
	case DATE_DAY:
		if((int)timeShadow.date < 1) timeShadow.date = 31;
		if(timeShadow.date > 31) timeShadow.date = 1;
		break;
	case DATE_MONTH:
		if((int)timeShadow.month < 1) timeShadow.month = 12;
		if(timeShadow.month > 12) timeShadow.month = 1;
		break;
	case DATE_YEAR:
		// 00..99
		break;
	case DATE_WEEKDAY:
		if((int)timeShadow.day < 1) timeShadow.day = 7;
		if(timeShadow.day > 7) timeShadow.day = 1;
		break;
	}
}

static void TryFixRtcIfTimeLooksValid(void)
{
	// Если CH установлен, но поля времени выглядят валидно — сбросим CH и считаем время валидным
	uint8_t secReg = DS1302_ReadReg(DS1302_SECONDS);
	Ds1302Time t;
	DS1302_GetTime(&t);
	if((secReg & 0x80) && t.month>=1 && t.month<=12 && t.date>=1 && t.date<=31 && t.hour<=23 && t.min<=59 && t.sec<=59)
	{
		uint8_t sec = (uint8_t)((t.sec/10)<<4 | (t.sec%10));
		sec &= 0x7F; // CH=0
		DS1302_WriteReg(DS1302_SECONDS, sec);
		rtcTimeValid = 1;
	}
}


