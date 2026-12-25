/*
 * menu.c
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */
#include "menu.h"
#include "ds1302.h"
#include "time_settings.h"
#include "I2C_LCD.h"
#include "plant.h"
#include "plant_editor.h"
#include "plant_store.h"
#include "watering.h"
#include <stdio.h>
#include <string.h>
#include <stddef.h>

MenuState currentMenu = MENU_CLOCK;

static uint8_t newPlantCreated = 0;
static uint8_t plantListId = 0; // индекс активной структуры
static uint8_t plantIsSelected = 0; // растение в листе выбрано ?
static uint8_t editedPlantId = 0;// индекс редактируемой структуры
static uint8_t editDelta = 0;
static uint8_t deleteConfirm = 0;  // 0 = выбор растения, 1 = подтверждение
static uint8_t deleteYes = 1;      // 1 = Yes выбран, 0 = No


static uint8_t mainMenuIndex=0;
static uint8_t listMenuIndex=0;
static const char* mainMenuItems[] = {"Date settings", "Create plant", "Plant list", "Delete Plant","Exit"};
static const char* listMenuItems[] = {"Settings editor", "Delete Plant", "Exit" };
static const uint8_t mainMenuItemsCount =  sizeof(mainMenuItems)/sizeof(mainMenuItems[0]);
static const uint8_t listMenuItemsCount = sizeof(listMenuItems)/sizeof(listMenuItems[0]);

/* --- Состояние инициализации TIMER-полива --- */
static uint8_t  s_wateringPlantIndex = 0;
static uint8_t  s_wateringInitOption = 0;   /* 0 = Сейчас, 1 = В... */
static uint8_t  s_wateringSetHour = 8;
static uint8_t  s_wateringSetMin = 0;
/* Зафиксированное время In: отдельно от положения курсора.
 * Установленное время сохраняется при перемещении курсора на Now. */
static uint8_t  s_wateringInSet = 0;
static uint32_t s_wateringInEpoch = 0;
static Plant_t  s_plantBeforeEdit;

static void MenuDrawWateringInit(void);
static void MenuDrawWateringSetTime(void);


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

void MenuUpdate(void)
{
    EncoderUpdate();
    EncoderState_t s = EncoderGetState();

    switch(currentMenu)
    {
    	case MENU_CLOCK:			MenuHandleClock(s); break;
    	case MENU_MAIN: 			MenuHandleMain(s); break;
     case MENU_DATE_SETTINGS:
     {
         if (TimeSettings_Handle((s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0,
                                 (s == BUTTON_PRESSED),
                                 (s == BUTTON_LONG_PRESSED)) == TIME_SETTINGS_DONE)
         {
             currentMenu = MENU_CLOCK;
             I2C_LCD_Clear(I2C_LCD_1);
             MenuDrawClock();
         }
         break;
     }
    	case MENU_ADD_PLANT:		MenuHandleAddPlant(s); break;
    	case MENU_PLANT_LIST: 		MenuHandlePlantList(s); break;
    	case MENU_DELETE_PLANT: 	MenuHandleDeletePlant(s); break;
	case MENU_PLANT_SETTINGS: 	MenuHandlePlantSettings(s); break;
    case MENU_WATERING_INIT:    MenuHandleWateringInit(s); break;
    case MENU_WATERING_SET_HOUR: MenuHandleWateringSetHour(s); break;
    case MENU_WATERING_SET_MIN: MenuHandleWateringSetMin(s); break;
	case MENU_EXIT: 			MenuHandleClock(s); break;
    }

}

void MenuDrawClock(void)
{

    char buf[17];
    DateTime_t t;
    DS1302_GetTime(&t);
    // Первая строка: HH:MM:SS
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
             t.hour,
             t.min,
             t.sec);
    I2C_LCD_WriteString(I2C_LCD_1, buf);

    // Вторая строка: DD.MM.YY WDAY
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);

    const char* wd = WEEKDAY_ABBR[t.weekday];

    snprintf(buf, sizeof(buf), "%02d.%02d.%02d %s",
             t.date,
             t.month,
             t.year,
             wd);
    I2C_LCD_WriteString(I2C_LCD_1, buf);
}

void MenuHandleClock(EncoderState_t s)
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

void MenuDrawMainMenu(void)
{
	// написать его с использованием прокрутки энкодера

	I2C_LCD_SetCursor(I2C_LCD_1, 0,0);
	I2C_LCD_WriteString(I2C_LCD_1, "Select:      ");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, (char*)mainMenuItems[mainMenuIndex]);
}

void MenuHandleMain(EncoderState_t s)
{

	int delta = (s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0;
	if (delta != 0)
	{
		I2C_LCD_Clear(I2C_LCD_1);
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
            TimeSettings_Enter();
        }
        else if (mainMenuIndex == 1) // Create plant
        {
            currentMenu = MENU_ADD_PLANT;
            MenuDrawAddPlant();
        }
        else if (mainMenuIndex == 2)
        {
        	currentMenu = MENU_PLANT_LIST;
            I2C_LCD_Clear(I2C_LCD_1);
        	MenuDrawPlantName(plantListId);
        }
        else if(mainMenuIndex == 3)
        {
            currentMenu = MENU_DELETE_PLANT;
            I2C_LCD_Clear(I2C_LCD_1);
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

void MenuDrawAddPlant()
{
    I2C_LCD_Clear(I2C_LCD_1);
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Create plant?");

    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteString(I2C_LCD_1,
        (editDelta == 0) ? "Create" : "Exit");

}

void MenuHandleAddPlant(EncoderState_t s)
{
    if (s == CLOCKWISE || s == COUNTERCLOCKWISE)
    {
        // Меняем выбор (0 = Create, 1 = Exit)
        editDelta = !editDelta;

        MenuDrawAddPlant();  // просто перерисовываем экран
        EncoderResetState();
        return;
    }

    if (s == BUTTON_PRESSED)
    {

       if (editDelta == 0)
       {
    	   if (PlantStore_GetCount() >= PLANT_STORE_CAPACITY)
    	   {
    	       I2C_LCD_Clear(I2C_LCD_1);
    	       I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    	       I2C_LCD_WriteString(I2C_LCD_1, "Plant list full");
    	       HAL_Delay(2000);

    	       currentMenu = MENU_MAIN;
    	       I2C_LCD_Clear(I2C_LCD_1);
    	       MenuDrawMainMenu();
    	       return;
    	   }
    	   else
    	   {
    	    	Plant_t newPlant = {0};
    	    	snprintf(newPlant.name, sizeof(newPlant.name), "Unnamed%d", PlantStore_GetCount());
    	    	if (PlantStore_Add(&newPlant) != PLANT_STORE_OK)
    	    	{
    	    		currentMenu = MENU_MAIN;
    	    		I2C_LCD_Clear(I2C_LCD_1);
    	    		MenuDrawMainMenu();
    	    		return;
    	    	}
    	    	newPlantCreated = 1;
    	    	currentMenu = MENU_PLANT_SETTINGS;
    	    	return;
    	   }
       }
       else
       {
           // "Exit"
           currentMenu = MENU_MAIN;
           I2C_LCD_Clear(I2C_LCD_1);
           MenuDrawMainMenu();
       }
       EncoderResetState();
       return;
    }

}

void MenuDrawPlantName(uint8_t id)
{
    I2C_LCD_Clear(I2C_LCD_1);

    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    const Plant_t *p = PlantStore_Get(id);
    I2C_LCD_WriteString(I2C_LCD_1, (char *)(p ? p->name : ""));
}

void MenuDrawPlantListMenu(void)
{
    // строка 1 — выбранное растение
    MenuDrawPlantName(plantListId);

    // строка 2 — пункт меню
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);

    I2C_LCD_WriteString(I2C_LCD_1, listMenuItems[listMenuIndex]);
}

void MenuHandlePlantList(EncoderState_t s)
{
    int delta = (s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0;

    if (PlantStore_GetCount() == 0)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "List is empty");
        currentMenu = MENU_MAIN;
        return;
    }

    // Если растение еще не выбрано (первый уровень - выбор растения)
    if (!plantIsSelected)
    {
        if (delta != 0)
        {
            plantListId = (plantListId + delta + PlantStore_GetCount()) % PlantStore_GetCount();
            MenuDrawPlantName(plantListId);
            EncoderResetState();
        }

        if (s == BUTTON_PRESSED)
        {
            plantIsSelected = 1;
            plantListId = (plantListId + delta + PlantStore_GetCount()) % PlantStore_GetCount();
            MenuDrawPlantListMenu();
            EncoderResetState();
        }
        return;
    }
    

    if (delta != 0 && plantIsSelected)
    {
        listMenuIndex = (listMenuIndex + delta + listMenuItemsCount) % listMenuItemsCount;
        MenuDrawPlantListMenu();
        EncoderResetState();
    }

    if (s == BUTTON_PRESSED && plantIsSelected)
    {
        const char* item = listMenuItems[listMenuIndex];

        if (strcmp(item, "Settings editor") == 0)
        {
            editedPlantId = plantListId;
            currentMenu = MENU_PLANT_SETTINGS;
            plantIsSelected = 0; // Сброс состояния выбора при выходе из подменю
            PlantEditor_Enter(PlantStore_Get(editedPlantId));
            MenuDrawPlantSettings();
            EncoderResetState();
        }

        if (strcmp(item, "Delete Plant") == 0)
        {
            currentMenu = MENU_DELETE_PLANT;
            deleteConfirm = 0;
            plantIsSelected = 0; // Сброс состояния выбора при выходе из подменю
            MenuDrawDeletePlant(plantListId);
            EncoderResetState();
        }

        if (strcmp(item, "Exit") == 0)
        {
            plantIsSelected = 0;
            currentMenu = MENU_MAIN;
            I2C_LCD_Clear(I2C_LCD_1);
            MenuDrawMainMenu();
            EncoderResetState();

        }
        return;
    }
}



void MenuDrawPlantSettings(void)
{
    I2C_LCD_Clear(I2C_LCD_1);

    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, (char *)PlantEditor_GetLabel());

    // Вторая строка — значение выбранного параметра
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    {
        char buf[17] = {0};
        const char *value = PlantEditor_GetValue();
        size_t vlen = strlen(value);
        size_t pos = 0;

        if (PlantEditor_IsValueEditing())
            buf[pos++] = '>';

        if (vlen > sizeof(buf) - pos - 1)
            vlen = sizeof(buf) - pos - 1;

        memcpy(buf + pos, value, vlen);
        pos += vlen;

        // Зачистка остатка строки, чтобы старые значения не наслаивались
        while (pos < 16)
            buf[pos++] = ' ';

        buf[16] = '\0';
        I2C_LCD_WriteString(I2C_LCD_1, buf);
    }
}

void MenuHandlePlantSettings(EncoderState_t s)
{

	if (newPlantCreated)
	{
		editedPlantId = PlantStore_GetCount() - 1;
		newPlantCreated = 0;
		Plant_t *p = PlantStore_Get(editedPlantId);
		if (p)
			memcpy(&s_plantBeforeEdit, p, sizeof(Plant_t));
		PlantEditor_Enter(p);
		MenuDrawPlantSettings();
		return;
	}

	Plant_t *p = PlantStore_Get(editedPlantId);
	if (p == NULL)
	{
		currentMenu = MENU_MAIN;
		I2C_LCD_Clear(I2C_LCD_1);
		MenuDrawMainMenu();
		return;
	}

	if (!PlantEditor_IsActive())
	{
		memcpy(&s_plantBeforeEdit, p, sizeof(Plant_t));
		PlantEditor_Enter(p);
		MenuDrawPlantSettings();
		return;
	}
	int delta = (s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0;
	uint8_t buttonPressed = (s == BUTTON_PRESSED);
	uint8_t longPressed = (s == BUTTON_LONG_PRESSED);

	if (delta == 0 && !buttonPressed && !longPressed)
		return;

	if (PlantEditor_Handle(delta, buttonPressed, longPressed) == PLANT_EDITOR_DONE)
	{
		if (PlantEditor_IsDirty())
		{
			PlantStore_Save();
			PlantEditor_ClearDirty();
		}

		Plant_t *pAfter = PlantStore_Get(editedPlantId);
		if (pAfter && Watering_NeedsTimerInit(&s_plantBeforeEdit, pAfter))
		{
			s_wateringPlantIndex = editedPlantId;
			s_wateringInitOption = 0;
			currentMenu = MENU_WATERING_INIT;
			I2C_LCD_Clear(I2C_LCD_1);
			MenuDrawWateringInit();
		}
		else
		{
			currentMenu = MENU_MAIN;
			I2C_LCD_Clear(I2C_LCD_1);
			MenuDrawMainMenu();
		}
	}
	else
	{
		MenuDrawPlantSettings();
	}

}

void MenuDrawDeletePlant(uint8_t id)
{
	if (PlantStore_GetCount() == 0)
	{
		I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
		I2C_LCD_WriteString(I2C_LCD_1, "No plants saved");
		currentMenu = MENU_MAIN;
		HAL_Delay(2000);
		return;
	}

	I2C_LCD_Clear(I2C_LCD_1);

	// Показать выбранное растение
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	I2C_LCD_WriteString(I2C_LCD_1, "Delete plant?");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	    {
	    const Plant_t *p = PlantStore_Get(plantListId);
	    I2C_LCD_WriteString(I2C_LCD_1, (char *)(p ? p->name : ""));
	}

	// Индикатор позиции (например: 2/5)
	char buf[8];
	snprintf(buf, sizeof(buf), "%d/%d", plantListId + 1, PlantStore_GetCount());
	I2C_LCD_SetCursor(I2C_LCD_1, 12, 1);
	I2C_LCD_WriteString(I2C_LCD_1, buf);
}

void MenuDrawDeleteConfirm(uint8_t id, uint8_t yesSelected)
{
    I2C_LCD_Clear(I2C_LCD_1);

    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Delete plant?");

    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteString(I2C_LCD_1, yesSelected ? ">Yes" : " Yes");

    I2C_LCD_SetCursor(I2C_LCD_1, 6, 1);
    I2C_LCD_WriteString(I2C_LCD_1, !yesSelected ? ">No" : " No");
}

void MenuHandleDeletePlant(EncoderState_t s)
{
    int delta = (s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0;

	if (PlantStore_GetCount() == 0)
	{
	    MenuDrawDeletePlant(0);
	    return;
	}

	if (deleteConfirm == 0)
	{
	    if (delta != 0)
	    {
	        plantListId = (plantListId + delta + PlantStore_GetCount()) % PlantStore_GetCount();
	        MenuDrawDeletePlant(plantListId);

	    }

	    if (s == BUTTON_PRESSED)
	    {
	        deleteConfirm = 1;
	        deleteYes = 1;
	        MenuDrawDeleteConfirm(plantListId, deleteYes);
	    }
        EncoderResetState();
	    return;
	}

	if (delta != 0)
	{
	    deleteYes = !deleteYes; // переключение Yes <-> No
	    MenuDrawDeleteConfirm(plantListId, deleteYes);
	    EncoderResetState();
	}

	if (s == BUTTON_PRESSED)
	{
	    if (deleteYes)
	    {
	        PlantStore_Delete(plantListId);
	        if (plantListId >= PlantStore_GetCount())
	            plantListId = PlantStore_GetCount() ? PlantStore_GetCount() - 1U : 0U;
	        PlantStore_Save();
	    }

    deleteConfirm = 0;
    plantIsSelected = 0;
    currentMenu = MENU_PLANT_LIST;
    I2C_LCD_Clear(I2C_LCD_1);
    MenuDrawPlantName(plantListId);
    EncoderResetState();
    return;
}
}

/* ===================== Диалог инициализации TIMER-полива ==================== */

static void MenuDrawWateringInit(void)
{
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Watering?");

    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    if (s_wateringInitOption == 0)
        I2C_LCD_WriteString(I2C_LCD_1, ">Now  In...");
    else
        I2C_LCD_WriteString(I2C_LCD_1, " Now  >In...");
}

void MenuHandleWateringInit(EncoderState_t s)
{
    int delta = (s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0;

    if (delta != 0)
    {
        s_wateringInitOption = (s_wateringInitOption + delta + 2) % 2;
        MenuDrawWateringInit();
        EncoderResetState();
        return;
    }

    if (s == BUTTON_PRESSED)
    {
        if (s_wateringInitOption == 0)
        {
            /* ПОЛИТЬ СЕЙЧАС */
            if (s_wateringInSet)
            {
                /* Сценарий 1: In задан, курсор возвращён на Now.
                 * Полив запускается немедленно, T0 = установленное время In. */
                Watering_StartNowAt(s_wateringPlantIndex, s_wateringInEpoch);
            }
            else
            {
                /* Сценарий 3: Now без настройки In — T0 = текущее время. */
                Watering_StartNow(s_wateringPlantIndex);
            }
            currentMenu = MENU_MAIN;
            I2C_LCD_Clear(I2C_LCD_1);
            MenuDrawMainMenu();
        }
        else
        {
            /* ПОЛИТЬ В... */
            if (s_wateringInSet)
            {
                /* Сценарий 2: In задан, курсор остался на In.
                 * Немедленного полива нет, T0 = установленное время In. */
                Watering_StartAt(s_wateringPlantIndex, s_wateringInEpoch);
                currentMenu = MENU_MAIN;
                I2C_LCD_Clear(I2C_LCD_1);
                MenuDrawMainMenu();
            }
            else
            {
                /* In ещё не задан — перейти к выбору времени.
                 * Установленное время не сбрасывается при возврате на Now. */
                DateTime_t now;
                DS1302_GetTime(&now);
                s_wateringSetHour = now.hour;
                s_wateringSetMin = now.min;
                currentMenu = MENU_WATERING_SET_HOUR;
                I2C_LCD_Clear(I2C_LCD_1);
                MenuDrawWateringSetTime();
            }
        }
        EncoderResetState();
        return;
    }
}

static void MenuDrawWateringSetTime(void)
{
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Watering time:");

    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    char buf[9];
    snprintf(buf, sizeof(buf), "%02d:%02d", s_wateringSetHour, s_wateringSetMin);
    I2C_LCD_WriteString(I2C_LCD_1, buf);
}

void MenuHandleWateringSetHour(EncoderState_t s)
{
    int delta = (s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0;

    if (delta != 0)
    {
        int h = (int)s_wateringSetHour + delta;
        if (h < 0) h = 23;
        if (h > 23) h = 0;
        s_wateringSetHour = (uint8_t)h;
        MenuDrawWateringSetTime();
        EncoderResetState();
        return;
    }

    if (s == BUTTON_PRESSED)
    {
        currentMenu = MENU_WATERING_SET_MIN;
        EncoderResetState();
        return;
    }
}

void MenuHandleWateringSetMin(EncoderState_t s)
{
    int delta = (s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0;

    if (delta != 0)
    {
        int m = (int)s_wateringSetMin + delta;
        if (m < 0) m = 59;
        if (m > 59) m = 0;
        s_wateringSetMin = (uint8_t)m;
        MenuDrawWateringSetTime();
        EncoderResetState();
        return;
    }

    if (s == BUTTON_PRESSED)
    {
        uint32_t epoch = Watering_ComputeEpochToday(s_wateringSetHour, s_wateringSetMin);
        if (epoch != 0)
        {
            s_wateringInEpoch = epoch;
            s_wateringInSet = 1;
        }
        /* Вернуться на экран Now / In: время In сохранено,
         * пользователь может оставить курсор на In (сценарий 2)
         * или переместить на Now (сценарий 1). */
        currentMenu = MENU_WATERING_INIT;
        I2C_LCD_Clear(I2C_LCD_1);
        MenuDrawWateringInit();
        EncoderResetState();
        return;
    }
}

