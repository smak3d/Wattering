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
static const uint8_t mainMenuItemsCount = sizeof(mainMenuItems)/sizeof(mainMenuItems[0]);
static const uint8_t listMenuItemsCount = sizeof(listMenuItems)/sizeof(listMenuItems[0]);

/* Диалог подтверждения сохранения при выходе из PlantEditor. */
static uint8_t saveConfirm = 0;   /* 0 = диалог не показан, 1 = показан */
static uint8_t saveYes = 1;       /* 1 = Save выбран, 0 = Discard */

static void MenuDrawSaveConfirm(void)
{
    I2C_LCD_Clear(I2C_LCD_1);
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Save changes?");
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    if (saveYes)
        I2C_LCD_WriteString(I2C_LCD_1, ">Save  Discard");
    else
        I2C_LCD_WriteString(I2C_LCD_1, " Save  >Discard");
}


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
            PlantEditor_Enter(PlantStore_Get(editedPlantId), false);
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

    /* Индикация редактируемого сегмента времени Watering? (час / минута):
     * мигающий блок курсора над HH или MM в строке "Now In HH:MM".
     * Колонки HH=9, MM=12 не зависят от выбранного варианта Now/In. */
    {
        int8_t seg = PlantEditor_WateringTimeSegment();
        if (seg >= 0)
        {
            uint8_t col = (seg == 0) ? 9u : 12u;
            I2C_LCD_SetCursor(I2C_LCD_1, col, 1);
            I2C_LCD_Cursor(I2C_LCD_1);
            I2C_LCD_Blink(I2C_LCD_1);
        }
        else
        {
            I2C_LCD_NoCursor(I2C_LCD_1);
            I2C_LCD_NoBlink(I2C_LCD_1);
        }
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
			PlantEditor_Enter(p, true);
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

	if (saveConfirm)
	{
		/* Диалог Save / Discard при выходе из PlantEditor.
		 * Все события энкодера обрабатываются диалогом, а не редактором. */
		int delta = (s == CLOCKWISE) ? 1 : (s == COUNTERCLOCKWISE) ? -1 : 0;

		if (delta != 0)
		{
			saveYes = !saveYes; /* переключение Save <-> Discard */
			MenuDrawSaveConfirm();
			EncoderResetState();
			return;
		}

		if (s == BUTTON_PRESSED)
		{
			/* Коротким нажатием подтверждать выбранный пункт. */
			if (!saveYes)
			{
				/* Discard: отменить сессию, не меняя PlantStore. */
				PlantEditor_Discard();
				saveConfirm = 0;
				currentMenu = MENU_MAIN;
				I2C_LCD_Clear(I2C_LCD_1);
				MenuDrawMainMenu();
				EncoderResetState();
				return;
			}

			/* Save: закоммитить рабочую копию. */
			if (!PlantEditor_Commit())
			{
				/* Ошибка записи во Flash: не закрываем редактор,
				 * не сбрасываем рабочую копию, отложенные действия и dirty,
				 * оставляем возможность повторить Save. */
				EncoderResetState();
				return;
			}

			/* Успех: закрыть редактор и выйти в главное меню. */
			PlantEditor_Discard();
			saveConfirm = 0;
			currentMenu = MENU_MAIN;
			I2C_LCD_Clear(I2C_LCD_1);
			MenuDrawMainMenu();
			EncoderResetState();
			return;
		}

		return;
	}

	if (!PlantEditor_IsActive())
	{
		PlantEditor_Enter(p, false);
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
		if (!PlantEditor_IsDirty() && !PlantEditor_HasPendingAction())
		{
			currentMenu = MENU_MAIN;
			I2C_LCD_Clear(I2C_LCD_1);
			MenuDrawMainMenu();
			return;
		}

		saveConfirm = 1;
		saveYes = 1;
		MenuDrawSaveConfirm();
		EncoderResetState();
		return;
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



