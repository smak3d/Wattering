/*
 * menu.c
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */
#include "menu.h"
#include <stdio.h>

MenuState currentMenu = MENU_CLOCK;
static DateSettings currentDateSettings = DATE_SETTINGS_HOUR;
static PlantSettings currentPlantSettings = PLANT_SETTINGS_NAME;

static uint32_t lastBlinkTimestampMs = 0;
static uint8_t isBlinkOn = 1;
static uint8_t isEditingField = 0;
static uint8_t timeDirty = 0;
static DateTime_t timeShadow;
 
extern Plant_t tmpPlant;// нужен только для первичной инициализированой нулями копируемой структуры
uint8_t nameCharIdx = 0;
uint8_t plantDirty = 0;//флаг чернового экземпляра
uint8_t newPlantCreated = 0;
static uint8_t listCount = 0; //счётчик созданных экземпляров в массиве
static Plant_t plantList[10];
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
 
static const char* WEEKDAY_ABBR[8] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun", "Mon"};
int week = 7;
 
// для фиксирования продолжительного нажатия кнопки
static uint8_t lastBtnPhysical = 0;
static uint32_t btnPressStartMs = 0;
static uint8_t btnLongReported = 0;
static const uint32_t longPressMs = 1000;
 
//пересмотреть саму необходимость работы с такой вот непонятной хуйнёй и для начала написать что попроще
static const PlantMenuItem plantMenu[] = {
    // Имя - особый случай, редактируется посимвольно через MenuEditName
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
static bool inPlantNameEdit = false;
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
 
void MenuDrawEditName(void)
{
    static char lastName[17] = {0};
    static uint8_t lastCharIdx = 255; // Invalid index to force initial draw
    


    // Redraw only if name changed or cursor position changed
    if (strcmp(lastName, plantList[editedPlantId].name) != 0 || lastCharIdx != nameCharIdx)
    {
    	I2C_LCD_Clear(I2C_LCD_1);
    	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    	I2C_LCD_WriteString(I2C_LCD_1, "Enter plant name:");

        I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
        I2C_LCD_WriteString(I2C_LCD_1, plantList[editedPlantId].name);

        // Pad with underscores for remaining positions
        for (int i = strlen(plantList[editedPlantId].name); i < 16; i++)
        {
            I2C_LCD_WriteChar(I2C_LCD_1, '_');

            if (btnLongReported)
            {
            	btnLongReported = 0;
            	strcpy(lastName, plantList[editedPlantId].name);

            	currentMenu = MENU_PLANT_SETTINGS;
            	I2C_LCD_Clear(I2C_LCD_1);
            	MenuDrawMainMenu();
            }
        }



        strcpy(lastName, plantList[editedPlantId].name);
        lastCharIdx = nameCharIdx;
    }
    

    // Set cursor to current character position
    I2C_LCD_SetCursor(I2C_LCD_1, nameCharIdx, 1);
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
    	case MENU_DATE_SETTINGS:	MenuHandleDateSettings(s); break;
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

    const char* wd = WEEKDAY_ABBR[timeShadow.weekday];

    snprintf(buf, sizeof(buf), "%02d.%02d.%02d %s",
             timeShadow.date,
             timeShadow.month,
             timeShadow.year,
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
            I2C_LCD_Clear(I2C_LCD_1);
            isEditingField = 1;
            currentDateSettings = DATE_SETTINGS_HOUR;
            DS1302_GetTime(&timeShadow); // берём текущее время в локальную копию
            I2C_LCD_Clear(I2C_LCD_1);
            MenuDrawDateSettings();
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

void MenuDrawDateSettings(void)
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

    const char* wd = WEEKDAY_ABBR[timeShadow.weekday];
	I2C_LCD_WriteString(I2C_LCD_1, ((char*)wd));
 
	if(memcmp(&timeShadow, &lastTimeShadow, sizeof(DateTime_t)) != 0)//установили дату
	{
		DS1302_SetTime(&timeShadow);
		DS1302_SetTimeValid();
		lastTimeShadow = timeShadow;
	}
 
}

void MenuHandleDateSettings(EncoderState_t s)
{

     int delta = encoderDelta(s);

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
     // добавить длинное нажатие
	 if(btnLongReported)
	 {
		 btnLongReported = 0;
		 if(timeDirty)
		 {
			 DS1302_SetTime(&timeShadow);
			 DS1302_GetTime(&timeShadow);
			 timeDirty = 0;
		 }
		 currentMenu = MENU_CLOCK;
		 I2C_LCD_Clear(I2C_LCD_1);
		 MenuDrawClock();
		 return;
	 }
     // мигающий курсор
     blinkCursor(BLINK_PERIOD_MS);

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
    	    if (listCount >= 10)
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
    	    	// в массив помещаем временный экземпляр
    	    	snprintf(tmpPlant.name, sizeof(tmpPlant.name), "Unnamed%d", listCount);
    	    	PlantAddToList(&tmpPlant, plantList, &listCount);
    	    	   plantMenuIndex = 0;
    	    	   nameCharIdx = 0;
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
    I2C_LCD_WriteString(I2C_LCD_1, plantList[id].name);
}

void MenuEditName(Plant_t *p, int delta)
{
    char *name = p->name;

    if (nameCharIdx >= 15)
        nameCharIdx = 15;

    char current = name[nameCharIdx];

    if (current == 0 || current < ' ')
        current = 'A';

    if (delta > 0)
        current = (current == 'Z') ? 'A' : (char)(current + 1);
    else if (delta < 0)
        current = (current == 'Z') ? 'A' : (char)(current - 1);

    name[nameCharIdx] = current;
    name[nameCharIdx + 1] = 0;

    plantDirty = 1;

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

    if (listCount == 0)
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
            plantListId = (plantListId + delta + listCount) % listCount;
            MenuDrawPlantName(plantListId);
            EncoderResetState();
        }

        if (s == BUTTON_PRESSED)
        {
            plantIsSelected = 1;
            plantListId = (plantListId + delta + listCount) % listCount;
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

    int arrIdx = getVisibleIndex(&plantList[editedPlantId], plantMenuIndex);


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
    I2C_LCD_WriteString(I2C_LCD_1, plantList[editedPlantId].name[0] ? plantList[editedPlantId].name : "Unnamed");
    I2C_LCD_SetCursor(I2C_LCD_1, 15, 1);
    I2C_LCD_WriteChar(I2C_LCD_1, '>');

}

void MenuHandlePlantSettings(EncoderState_t s)
{

	// если это новый экземпляр растения
	if(newPlantCreated)
	{
		editedPlantId = listCount-1;
	    plantDirty = 1;
		newPlantCreated = 0;
	}

    
	Plant_t *p = &plantList[editedPlantId];
	int delta = encoderDelta(s);

	int arrIdx = getVisibleIndex(p, plantMenuIndex);
	const PlantMenuItem *item = &plantMenu[arrIdx];

    if (btnLongReported)
	{
		btnLongReported = 0;
		if (inPlantNameEdit || inValueEdit)
		{
			inPlantNameEdit = false;
			inValueEdit = false;
			plantDirty = 1;
			MenuDrawPlantSettings();
		}
		else
		{
			currentMenu = MENU_MAIN;
			I2C_LCD_Clear(I2C_LCD_1);
			MenuDrawMainMenu();
		}
		return;
	}

	if (delta !=0)
	{
		if(inPlantNameEdit)
		{
	         MenuEditName(&plantList[editedPlantId], delta);
	         MenuDrawEditName();
	    }
		else if(inValueEdit)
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
        if(inPlantNameEdit)
        {
            char *name = plantList[editedPlantId].name;
            bool isEmpty = (name[0] == '\0');

            if (name[nameCharIdx] == ' ' || isEmpty)
            {
                inPlantNameEdit = false;
                if (!isEmpty)
                    plantDirty = 1;
                MenuDrawPlantSettings();
            }
            else if (nameCharIdx < 15)
            {
                nameCharIdx++;
                MenuDrawEditName();
            }
            else
            {
                inPlantNameEdit = false;
                plantDirty = 1;
                MenuDrawPlantSettings();
            }
            return;
        }
        else if(inValueEdit) // нзх мне вообще этот кухок кода ?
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
        	inPlantNameEdit = true;
        	nameCharIdx = 0;
        	MenuDrawEditName();
        	break;
        case TYPE_NONE:
        	currentMenu = MENU_MAIN;
        	return;
        }

     }

     blinkCursor(BLINK_PERIOD_MS);
}

void MenuDrawDeletePlant(uint8_t id)
{
	if (listCount == 0)
	{
	    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	    I2C_LCD_WriteString(I2C_LCD_1, "No plants saved");
	    currentMenu = MENU_MAIN;
	    HAL_Delay(2000);
	    return;
	}

	// Показать выбранное растение
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
	I2C_LCD_WriteString(I2C_LCD_1, "Delete plant?");
	I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
	I2C_LCD_WriteString(I2C_LCD_1, plantList[plantListId].name);

	// Индикатор позиции (например: 2/5)
	char buf[8];
	snprintf(buf, sizeof(buf), "%d/%d", plantListId + 1, listCount);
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

	if (listCount == 0)
		MenuDrawDeletePlant(0);

	if (deleteConfirm == 0)
	{
	    if (delta != 0)
	    {
	        plantListId = (plantListId + delta + listCount) % listCount;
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
            PlantDeleteFromList(plantListId, plantList, &listCount);
        }

        deleteConfirm = 0;
        MenuDrawDeletePlant(plantListId);
        EncoderResetState();
    }
}

void printTwoDigit(uint8_t val)
{
	char b[3];
	snprintf(b, sizeof(b), "%02d", val);
	I2C_LCD_WriteString(I2C_LCD_1, b);
}
 
void blinkCursor(uint32_t periodMs)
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
 
void clampTimeField(DateSettings field)
{
    switch(field)
    {
    case DATE_SETTINGS_HOUR:    timeShadow.hour   %= 24; break;
    case DATE_SETTINGS_MINUTE:  timeShadow.min = (timeShadow.min + 60)% 60; break;
    case DATE_SETTINGS_SECOND:  timeShadow.sec    %= 60; break;
    case DATE_SETTINGS_DAY:     timeShadow.date %= 32; break;
    case DATE_SETTINGS_MONTH:   timeShadow.month %= 13; break;
    case DATE_SETTINGS_WEEKDAY: timeShadow.weekday = (timeShadow.weekday + week)% week; break;
    default: break;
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

