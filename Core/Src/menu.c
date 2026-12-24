/*
 * menu.c
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */
#include "menu.h"
#include "plant_editor.h"
#include "plant_store.h"
#include <stdio.h>

MenuState currentMenu = MENU_CLOCK;
static PlantSettings currentPlantSettings = PLANT_SETTINGS_NAME;
 
uint8_t plantDirty = 0;//флаг чернового экземпляра
uint8_t newPlantCreated = 0;
uint8_t plantListId = 0; // индекс активной структуры
uint8_t plantIsSelected = 0; // растение в листе выбрано ?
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
 

// для фиксирования продолжительного нажатия кнопки
static uint8_t lastBtnPhysical = 0;
static uint32_t btnPressStartMs = 0;
static uint8_t btnLongReported = 0;
static const uint32_t longPressMs = 1000;
 
//пересмотреть саму необходимость работы с такой вот непонятной хуйнёй и для начала написать что попроще
static const PlantMenuItem plantMenu[] = {
    // Имя - особый случай, редактируется посимвольно в plant_editor
    {PLANT_SETTINGS_NAME, "Name:", PlantIsVisible, TYPE_STRING, offsetof(Plant_t, name), 0, 0, 0},

    // Булевы значения - теперь одной строкой! (хранятся в Plant_t.flags)
    ITEM_BOOL(PLANT_SETTINGS_ACTIVE, "Active:", PlantIsVisible, PLANT_FLAG_IS_ACTIVE),
    ITEM_BOOL(PLANT_SETTINGS_WORK_BY_TIMER, "Timer Mode:", PlantIsVisible, PLANT_FLAG_WORK_BY_TIMER),

    // Числа - указываем лимиты прямо здесь
    ITEM_U8(PLANT_SETTINGS_WATERING_DURATION, "Duration:", PlantIsWorkByTimer, wateringDuration, 0, 60, 1),
    ITEM_U8(PLANT_SETTINGS_WATERING_FREQUENCY, "Freq:", PlantIsWorkByTimer, wateringFrequency, 0, 168, 1),

    // Float
    ITEM_FLOAT(PLANT_SETTINGS_TARGET_PH, "Target pH:", PlantIsPHControl, targetPH, 4.0, 9.0, 0.1),

    // Кнопка выхода (без данных)
    {PLANT_SETTINGS_BACK, "Back", PlantIsVisible, TYPE_NONE, 0, 0, 0, 0}
};

static const uint8_t plantMenuSize = sizeof(plantMenu)/sizeof(plantMenu[0]);
static uint8_t plantMenuIndex = 0; // Current visible index
static bool inValueEdit = false;
static uint8_t editingVisibleIdx = 0;
  
void getValueStr(const PlantMenuItem *item, Plant_t *p, char *buff)
{
	void *ptr = (uint8_t*)p + item->offset;

	switch(item->type)
	{
		case TYPE_BOOL: sprintf(buff, "%s", PlantGetFlag(p, (PlantFlags_t)item->offset) ? "yes" : "no");break;
		case TYPE_UINT8: sprintf(buff, "%d", *(uint8_t*)ptr); break;
		case TYPE_INT8: sprintf(buff, "%d", *(int8_t*)ptr); break;
		case TYPE_FLOAT: sprintf(buff, "%1f", *(float*)ptr); break;
		case TYPE_STRING: sprintf(buff, "%s", (char*)ptr); break;
		default: buff[0] = 0;
	}
}

void changeValue(const PlantMenuItem *item, Plant_t *p, int delta)
{
	void *ptr = (uint8_t*)p + item->offset;

	if(item->type == TYPE_BOOL)
	{
		PlantFlags_t flag = (PlantFlags_t)item->offset;
		PlantSetFlag(p, flag, !PlantGetFlag(p, flag));
	}
	else if(item->type == TYPE_UINT8)
	{
		int val = *(uint8_t*)ptr +(delta *(int)item->step);
		if (val < item->minVal) val = item->minVal;
		if (val > item->maxVal) val = item->maxVal;
		*(uint8_t*)ptr = (uint8_t)val;
	}
	else if(item->type == TYPE_FLOAT)
	{
		float val = *(float*)ptr + (delta * item->step);
		if(val < item->minVal)val = item->minVal;
		if(val > item->maxVal)val = item->maxVal;
		*(float*)ptr = val;
	}
}

static int getVisibleCount(Plant_t *p) {
    int count = 0;
    for (int i = 0; i < plantMenuSize; i++) {
        if (plantMenu[i].isVisible(p)) count++;
    }
    return count;
}
 
static int getVisibleIndex(Plant_t *p, int targetIdx) {
    int vis = 0;
    for (int i = 0; i < plantMenuSize; i++) {
        if (plantMenu[i].isVisible(p)) {
            if (vis == targetIdx) return i;
            vis++;
        }
    }
    return -1;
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
    handleButtonLongShort();

    switch(currentMenu)
    {
    	case MENU_CLOCK:			MenuHandleClock(s); break;
    	case MENU_MAIN: 			MenuHandleMain(s); break;
     case MENU_DATE_SETTINGS:
     {
         if (TimeSettings_Handle(encoderDelta(s), (s == BUTTON_PRESSED), btnLongReported) == TIME_SETTINGS_DONE)
         {
             btnLongReported = 0;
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

	int delta = encoderDelta(s);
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
    	    	   plantMenuIndex = 0;
    	    	   I2C_LCD_Clear(I2C_LCD_1);
    	    	newPlantCreated = 1;
    	    	currentMenu = MENU_PLANT_SETTINGS;
    	    	MenuDrawPlantSettings();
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
    int delta = encoderDelta(s);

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


// здесь отрисовывается только label из plantMenu
void MenuDrawPlantSettings(void)
{
	//почистил экран
    I2C_LCD_Clear(I2C_LCD_1);

    static char lastValueStr[16] = "";

    int arrIdx = getVisibleIndex(PlantStore_Get(editedPlantId), plantMenuIndex);


    const PlantMenuItem *item = &plantMenu[arrIdx];
    const char *valueStr = item->label;

    // Только если значение изменилось — перерисовываем
    if (strcmp(valueStr, lastValueStr) != 0) {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, item->label);
    }

    if(item->type != TYPE_NONE)
    {

    }

    // Вторая строка — имя растения и стрелка
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    {
        const Plant_t *pp = PlantStore_Get(editedPlantId);
        const char *name = (pp != NULL && pp->name[0] != 0) ? pp->name : "Unnamed";
        I2C_LCD_WriteString(I2C_LCD_1, (char *)name);
    }
    I2C_LCD_SetCursor(I2C_LCD_1, 15, 1);
    I2C_LCD_WriteChar(I2C_LCD_1, '>');

}

void MenuHandlePlantSettings(EncoderState_t s)
{

	// если это новый экземпляр растения
	if(newPlantCreated)
	{
		editedPlantId = PlantStore_GetCount() - 1;
	    plantDirty = 1;
		newPlantCreated = 0;
	}

	// пока активен редактор растения — события принадлежат ему
	if (PlantEditor_IsActive())
	{
		if (PlantEditor_Handle(encoderDelta(s), (s == BUTTON_PRESSED), btnLongReported) == PLANT_EDITOR_DONE)
		{
			btnLongReported = 0;
			MenuDrawPlantSettings();
			PlantStore_Save();
		}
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
	int delta = encoderDelta(s);

	int arrIdx = getVisibleIndex(p, plantMenuIndex);
	const PlantMenuItem *item = &plantMenu[arrIdx];

    if (btnLongReported)
	{
		btnLongReported = 0;
		if (inValueEdit)
		{
			inValueEdit = false;
			plantDirty = 1;
			MenuDrawPlantSettings();
		}
		else
		{
			if (plantDirty)
				PlantStore_Save();
			plantDirty = 0;
			currentMenu = MENU_MAIN;
			I2C_LCD_Clear(I2C_LCD_1);
			MenuDrawMainMenu();
		}
		return;
	}

	if (delta !=0)
	{
		if(inValueEdit)
		{
	         changeValue(item, p, delta);
	         MenuDrawPlantSettings();
	    }
		else
	    {
	         int visCount = getVisibleCount(p);
	         plantMenuIndex = (plantMenuIndex + delta + visCount) % visCount;
	         MenuDrawPlantSettings();
	    }
	    EncoderResetState();
	}
	if (s == BUTTON_PRESSED)
	{
        EncoderResetState();
        if(inValueEdit) // нзх мне вообще этот кухок кода ?
        {
            inValueEdit = false;
            plantDirty = 1;
            MenuDrawPlantSettings();
            return;
        }

        switch(item->type)
        {
        case TYPE_BOOL:
        	changeValue(item, p, 1);
        	plantDirty = 1;
        	MenuDrawPlantSettings();
        	break;
        case TYPE_UINT8:
        	inValueEdit = true;
        	editingVisibleIdx = plantMenuIndex;
        	MenuDrawPlantSettings();
        	break;
        case TYPE_FLOAT:
        	inValueEdit = true;
        	editingVisibleIdx = plantMenuIndex;
        	MenuDrawPlantSettings();
        	break;

        case TYPE_STRING:
        	PlantEditor_Enter(PlantStore_Get(editedPlantId));
        	break;
        case TYPE_NONE:
        	if (plantDirty)
        		PlantStore_Save();
        	plantDirty = 0;
        	currentMenu = MENU_MAIN;
        	return;
        }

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
    int delta = encoderDelta(s);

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

void handleButtonLongShort(void)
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

int encoderDelta(EncoderState_t s)
{
	if (s == CLOCKWISE) return +1;
	if (s == COUNTERCLOCKWISE) return -1;
	return 0;
}

