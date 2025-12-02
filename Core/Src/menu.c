/*
 * menu.c
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */
#include "menu.h"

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
 
static const char* WEEKDAY_ABBR[7] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
 
// для фиксирования продолжительного нажатия кнопки
static uint8_t lastBtnPhysical = 0;
static uint32_t btnPressStartMs = 0;
static uint8_t btnLongReported = 0;
static const uint32_t longPressMs = 1000;
 
static const PlantMenuItem plantMenu[] = {
    {PLANT_SETTINGS_NAME, "Set Name:", PlantIsVisible, PlantSetName,MenuDrawEditName}, // виден
    {PLANT_SETTINGS_ACTIVE, "Set Active:", PlantIsVisible, PlantToggleActive, NULL}, // виден
    {PLANT_SETTINGS_WORK_BY_TIMER, "Timer Mode:", PlantIsVisible, PlantToggleWorkByTimer, NULL}, // виден
    {PLANT_SETTINGS_WATERING_DURATION, "Duration:", PlantIsWorkByTimer, PlantSetDuration, NULL},
    {PLANT_SETTINGS_WATERING_FREQUENCY, "Frequency:", PlantIsWorkByTimer, PlantSetFrequency, NULL},
    {PLANT_SETTINGS_WORK_BY_MOISTURE_SENSOR, "Moisture Mode:", PlantIsVisible, PlantToggleWorkByMoisture, NULL}, // виден
    {PLANT_SETTINGS_TARGET_MOISTURE, "Target Moisture:", PlantIsMoisture, PlantSetTargetMoisture, NULL},
    {PLANT_SETTINGS_DAYLIGHT_CONTROL, "Daylight:", PlantIsVisible, PlantToggleDaylight, NULL}, // виден
    {PLANT_SETTINGS_LIGHT_START, "Light Start:", PlantIsDaylightControl, PlantSetLightStart, NULL},
    {PLANT_SETTINGS_LIGHT_END, "Light End:", PlantIsDaylightControl, PlantSetLightEnd, NULL},
    {PLANT_SETTINGS_TEMPERATURE_CONTROL, "Temp Control:", PlantIsVisible, PlantToggleTempControl, NULL}, // виден
    {PLANT_SETTINGS_MIN_TEMP, "Min Temp:", PlantIsTempControl, PlantSetMinTemp, NULL},
    {PLANT_SETTINGS_MAX_TEMP, "Max Temp:", PlantIsTempControl, PlantSetMaxTemp, NULL},
    {PLANT_SETTINGS_GIDROPONIC_MODE, "Gidroponic mode:", PlantIsVisible, PlantToggleGidroponicMode, NULL}, // виден
    {PLANT_SETTINGS_PH_CONTROL, "pH Control:", PlantIsGidroponicMode, PlantTogglePHControl, NULL},
    {PLANT_SETTINGS_TARGET_PH, "Target pH:", PlantIsPHControl, PlantSetTargetPH, NULL},
    {PLANT_SETTINGS_EC_CONTROL, "EC Control:", PlantIsGidroponicMode, PlantToggleECControl, NULL},
    {PLANT_SETTINGS_TARGET_EC, "Target EC:", PlantIsECControl, PlantSetTargetEC, NULL},
    {PLANT_SETTINGS_AERATION_CONTROL, "Aeration:", PlantIsGidroponicMode, PlantToggleAeration, NULL},
    {PLANT_SETTINGS_AERATION_CONTINUOUS, "Aeration Cont:", PlantIsAeration, PlantToggleAerationMode, NULL},
    {PLANT_SETTINGS_AERATION_DURATION, "Aer Dur:", PlantIsAeration, PlantSetAerationDuration, NULL},
    {PLANT_SETTINGS_AERATION_FREQUENCY, "Aer Freq:", PlantIsAeration, PlantSetAerationFrequency, NULL},
    {PLANT_SETTINGS_WATERLEVEL_CONTROL, "Water Level:", PlantIsGidroponicMode, PlantToggleWaterLevel, NULL},
    {PLANT_SETTINGS_MINIMAL_LEVEL_ALARM, "Min Alarm:", PlantIsWaterLevel, PlantToggleMinLevelAlarm, NULL},
    {PLANT_SETTINGS_AUTO_REFILL, "Auto Refill:", PlantIsWaterLevel, PlantToggleAutoRefill, NULL},
    {PLANT_SETTINGS_SOLUTION_TEMPERATURE, "Sol Temp:", PlantIsGidroponicMode, PlantToggleSolTemp, NULL},
    {PLANT_SETTINGS_TARGET_SOLUTION_MIN_TEMP, "Sol Min:", PlantIsSolTemp, PlantSetTargetSolMin, NULL},
    {PLANT_SETTINGS_TARGET_SOLUTION_MAX_TEMP, "Sol Max:", PlantIsSolTemp, PlantSetTargetSolMax, NULL},
    {PLANT_SETTINGS_UV_STERILIZATION, "UV Steril:", PlantIsGidroponicMode, PlantToggleUV, NULL},
    {PLANT_SETTINGS_UV_CONTINUOUS, "UV Cont:", PlantIsUVSterilization, PlantToggleUVMode, NULL},
    {PLANT_SETTINGS_UV_DURATION, "UV Dur:", PlantIsUVSterilization, PlantSetUVDuration, NULL},
    {PLANT_SETTINGS_UV_FREQUENCY, "UV Freq:", PlantIsUVSterilization, PlantSetUVFrequency, NULL},
    {PLANT_SETTINGS_UNINTERRUPTABLE_SUPPLY, "UPS:", PlantIsVisible, PlantToggleUPS, NULL},
    {PLANT_SETTINGS_LOW_BATTERY_ALARM, "Low Batt Alarm:", PlantIsUSuply, PlantToggleLowBatt, NULL},
    {PLANT_SETTINGS_AUTO_SAFE_SHUTDOWN, "Safe Shutdown:", PlantIsUSuply, PlantToggleSafeShutdown, NULL},
    {PLANT_SETTINGS_BACK, "Back:", PlantIsVisible, NULL, PlantBackToMain} // виден
};

static const uint8_t plantMenuSize = sizeof(plantMenu)/sizeof(plantMenu[0]);
static uint8_t plantMenuIndex = 0; // Current visible index
 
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
    
    // Handle encoder rotation for character editing
    if (editDelta != 0)
    {
        PlantSetName(&plantList[editedPlantId], editDelta);
        editDelta = 0;
    }
    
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
    const char* wd = (timeShadow.weekday >= 1 && timeShadow.weekday <= 7) ?
                     WEEKDAY_ABBR[timeShadow.weekday] : "   ";
 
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
	const char* wd = (timeShadow.weekday >= 0 && timeShadow.weekday<=6)? WEEKDAY_ABBR[timeShadow.weekday]: " ";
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
    	    	PlantAddToList(&tmpPlant,&plantList,listCount);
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

void MenuDrawPlantList(uint8_t id, uint8_t menuIdx)
{
    I2C_LCD_Clear(I2C_LCD_1);

    // строка 1 — имя растения
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, plantList[id].name);

    // строка 2 — текущий пункт подменю
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteString(I2C_LCD_1, listMenuItems[menuIdx]);
}

void MenuDrawPlantListMenu(void)
{
    I2C_LCD_Clear(I2C_LCD_1);

    // строка 1 — выбранное растение
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, plantList[plantListId].name);

    // строка 2 — пункт меню
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteChar(I2C_LCD_1, '>');  // показываем выделение
    I2C_LCD_WriteString(I2C_LCD_1, listMenuItems[listMenuIndex]);
}

void MenuHandlePlantList(EncoderState_t s)
{
    if (listCount == 0)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "List is empty");
        currentMenu = MENU_MAIN;
        return;
    }

    int delta = encoderDelta(s);

    if (!plantIsSelected)
    {
        if (delta != 0)
        {
            plantListId = (plantListId + delta + listCount) % listCount;
            MenuDrawPlantList(plantListId, listMenuIndex);
        }

        if (s == BUTTON_PRESSED)
        {
            plantIsSelected = 1;
            listMenuIndex = 0;   // начать с первого пункта
            MenuDrawPlantListMenu();
        }
        return;
    }
    // подменю
    if (delta != 0)
    {
        listMenuIndex = (listMenuIndex + delta + listMenuItemsCount) % listMenuItemsCount;
        MenuDrawPlantListMenu();
    }

    if (s == BUTTON_PRESSED)
    {
        const char* item = listMenuItems[listMenuIndex];

        if (strcmp(item, "Settings editor") == 0)
        {
            editedPlantId = plantListId;
            currentMenu = MENU_PLANT_SETTINGS;
            MenuDrawPlantSettings();
            plantIsSelected = 0;
            return;
        }

        if (strcmp(item, "Delete Plant") == 0)
        {
            currentMenu = MENU_DELETE_PLANT;
            deleteConfirm = 0;
            MenuDrawDeletePlant(plantListId);
            plantIsSelected = 0;
            return;
        }

        if (strcmp(item, "Exit") == 0)
        {
            plantIsSelected = 0;
            currentMenu = MENU_MAIN;
            MenuDrawMainMenu();
            return;
        }
    }
}


// здесь отрисовывается только label из plantMenu
void MenuDrawPlantSettings(void)
{
    static char lastValueStr[16] = "";
    I2C_LCD_Clear(I2C_LCD_1);

    int arrIdx = getVisibleIndex(&plantList[editedPlantId], plantMenuIndex);
    //if (arrIdx < 0) return;

    const PlantMenuItem *item = &plantMenu[arrIdx];
    const char *valueStr = item->label;

    // Только если значение изменилось — перерисовываем
    if (strcmp(valueStr, lastValueStr) != 0) {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, item->label);
    }

    // Вторая строка — имя растения и стрелка
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteString(I2C_LCD_1, tmpPlant.name[0] ? tmpPlant.name : "Unnamed");
    I2C_LCD_SetCursor(I2C_LCD_1, 15, 1);
    I2C_LCD_WriteChar(I2C_LCD_1, '>');

}

void MenuHandlePlantSettings(EncoderState_t s)
{

	// если это новый экземпляр растения
	if(newPlantCreated)
	{
		editedPlantId = listCount;
	    plantDirty = 1;
	}

	Plant_t *p = &plantList[editedPlantId];

	int arrIdx = getVisibleIndex(p, plantMenuIndex);

	int delta = encoderDelta(s);

	if (delta !=0)
	{
        plantMenuIndex = (plantMenuIndex + delta + 9) % 9;

        MenuDrawPlantSettings();
        EncoderResetState();
	}

    if (s == BUTTON_PRESSED)
    {

        const PlantMenuItem *item = &plantMenu[arrIdx];

        if(item->onSelect != NULL)
        {
        	item->onSelect(p);
        }
        EncoderResetState();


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
	if (listCount == 0)
		MenuDrawDeletePlant(0);

	if (deleteConfirm == 0)
	{
	    int delta = encoderDelta(s);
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

	    return;
	}

    int delta = encoderDelta(s);
    if (delta != 0)
    {
        deleteYes = !deleteYes; // переключение Yes <-> No
        MenuDrawDeleteConfirm(plantListId, deleteYes);
    }

    if (s == BUTTON_PRESSED)
    {
        if (deleteYes)
        {
            PlantDeleteFromList(plantListId, plantList, &listCount);
        }

        deleteConfirm = 0;
        MenuDrawDeletePlant(plantListId);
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
    case DATE_SETTINGS_MINUTE:  timeShadow.min    %= 60; break;
    case DATE_SETTINGS_SECOND:  timeShadow.sec    %= 60; break;
    case DATE_SETTINGS_DAY:     if(timeShadow.date == 0) timeShadow.date = 1;
                                else timeShadow.date %= 32; break;
    case DATE_SETTINGS_MONTH:   if(timeShadow.month == 0) timeShadow.month = 1;
                                else timeShadow.month %= 13; break;
    case DATE_SETTINGS_WEEKDAY: if(timeShadow.weekday == 0) timeShadow.weekday = 1;
                                else timeShadow.weekday %= 8; break;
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

