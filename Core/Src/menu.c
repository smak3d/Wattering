/*
 * menu.c
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */
#include "menu.h"

static MenuState currentMenu = MENU_CLOCK;
static DateSettings currentDateSettings = DATE_SETTINGS_HOUR;
static PlantSettings currentPlantSettings = PLANT_SETTINGS_NAME;
// добавить PlantSettings
static uint32_t lastBlinkTimestampMs = 0;
static uint8_t isBlinkOn = 1;
static uint8_t isEditingField = 0;
static uint8_t timeDirty = 0;
static DateTime_t timeShadow;
 
static Plant_t tmpPlant;
static uint8_t nameCharIdx = 0;
static uint8_t plantDirty = 0;
static Plant_t plantList[10];
static uint8_t plantListId = 0;
static int editDelta = 0;

 
static uint8_t mainMenuIndex=0;
static const char* mainMenuItems[] = {"Date settings", "Create plant", "Plant list", "Delete Plant","Exit"};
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
static void MenuDrawPlantSettings(void);
static void MenuDrawPlantList(void);
static void MenuDrawEditName(void);
static void MenuDrawDeletePlant(void);
static void printTwoDigit(uint8_t val);
static void blinkCursor(uint32_t periodMs);
static void handleButtonLongShort(void);
static void clampTimeField(DateSettings field);
 
// plantMenu
static bool alwaysVisible(Plant_t *p){return true;}
static bool isWorkByTimer(Plant_t *p){return p->workByTimer;}
static bool isTempControl(Plant_t *p){return p->temperatureControl;}
static bool isMoisture(Plant_t *p){return p->workByMoistureSensor;}
static bool isDaylightControl(Plant_t *p){return p->daylightControl;}
static bool isActive(Plant_t *p){return p->plantIsActive;}
 
// gidroponic
static bool isGidroponicMode(Plant_t *p){return p->gidroponicMode;}
static bool isPHControl(Plant_t *p){return p->pHControl;}
static bool isECControl(Plant_t *p){return p->ecControl;}
static bool isAeration(Plant_t *p){return p->aerationControl;}
static bool isAerationContinuous(Plant_t *p){return p->aerationContinuous;}
static bool isWaterLevel(Plant_t *p){return p->waterLevelControl;}
static bool isSterilizationContinuous(Plant_t *p){return p-> modeSterillizationContinuous;}
static bool isSolTemp(Plant_t *p){return p->solutionTemperature;}
static bool isUVSterilization(Plant_t *p){return p->uvSterilization;}
static bool isUSuply(Plant_t *p){return p->UPSupply;}
// plantMenuHandlers
static void toggleBool(bool *flag){*flag =!(*flag);}
 
static void editName(Plant_t *p, int delta)
{
    char *name = p->name;
    if (nameCharIdx >= 15) nameCharIdx = 15;

    char current = name[nameCharIdx];
    if (current == 0 || current < ' ') current = 'A';

    if (delta > 0) {
        if (current == 'Z') current = 'A';
        else current++;
    } else if (delta < 0) {
        if (current == 'A') current = 'Z';
        else current--;
    }

    name[nameCharIdx] = current;
    name[nameCharIdx + 1] = 0;
    
    // Mark that plant has been modified
    plantDirty = 1;
}



static void editDuration(Plant_t *p , int delta)
{
	if(p->wateringDuration + delta < 60 && p->wateringDuration + delta >= 0)
		p->wateringDuration += delta;
}
static void editFrequency(Plant_t*p, int delta)
{
	if (p-> wateringFrequency + delta < 168 && p->wateringFrequency + delta >= 0)
		p->wateringFrequency += delta;
}
static void editTargetMoisture(Plant_t *p, int delta) {p->targetMoisture +=delta;}
static void editLightStart(Plant_t *p, int delta) {p->lightStart = (p->lightStart + delta) % 24;}
static void editLightEnd(Plant_t *p, int delta){p->lightEnd = (p->lightEnd + delta) % 24;}
static void editMinTemp(Plant_t *p, int delta){p->minTemp += delta;}
static void editMaxTemp(Plant_t *p, int delta){p->maxTemp += delta;}
static void editTargetPH(Plant_t *p, int delta){p->targetPH += 0.1f*delta;}
static void editTargetEC(Plant_t *p, int delta){p->targetEC += 0.1f*delta;}
static void editAerationDuration(Plant_t *p, int delta){p->aerationDuration += delta;}
static void editAerationFrequency(Plant_t *p, int delta){p->aerationFrequency += delta;}
static void editTargetSolMin(Plant_t *p, int delta){p->targetMinTemp += delta;}
static void editTargetSolMax(Plant_t *p, int delta){p->targetMaxTemp += delta;}
static void editUVDuration(Plant_t *p, int delta){p->sterilizationDuration += delta;}
static void editUVFrequency(Plant_t *p, int delta){p->sterilizationFrequency += delta;}
 
static void toggleWorkByTimer(Plant_t *p , int d) {if(d) toggleBool(&p->workByTimer);}
static void toggleWorkByMoisture(Plant_t *p, int d){if(d) toggleBool(&p->workByMoistureSensor);}
static void toggleDaylight(Plant_t *p, int d){if(d)toggleBool(&p->daylightControl);}
static void toggleTempControl(Plant_t *p, int d){if(d)toggleBool(&p->temperatureControl);}
static void togglePHControl(Plant_t *p , int d){if(d)toggleBool(&p->pHControl);}
static void toggleECControl(Plant_t *p, int d){if(d)toggleBool(&p->ecControl);}
static void toggleAeration(Plant_t *p, int d){if(d)toggleBool(&p->aerationControl);}
static void toggleAerationMode(Plant_t *p, int d){if(d)toggleBool(&p->aerationContinuous);}
static void toggleWaterLevel(Plant_t *p, int d){if(d)toggleBool(&p->waterLevelControl);}
static void toggleMinLevelAlarm(Plant_t *p, int d){if(d)toggleBool(&p->minimalLevelAlarm);}
static void toggleAutoRefill(Plant_t *p, int d){if(d)toggleBool(&p->autoRefill);}
static void toggleSolTemp(Plant_t *p, int d){if(d)toggleBool(&p->solutionTemperature);}
static void toggleUV(Plant_t *p, int d){if(d)toggleBool(&p->uvSterilization);}
static void toggleUVMode(Plant_t *p, int d){if(d)toggleBool(&p->modeSterillizationContinuous);}
static void toggleUPS(Plant_t *p, int d){if(d)toggleBool(&p->UPSupply);}
static void toggleLowBatt(Plant_t *p, int d){if(d)toggleBool(&p->lowBatteryAlarm);}
static void toggleSafeShutdown(Plant_t *p, int d){if(d)toggleBool(&p->autoSafeShutdown);}
static void toggleActive(Plant_t *p, int d){if(d)toggleBool(&p->plantIsActive);}
static void toggleGidroponicMode(Plant_t *p, int d){if(d)toggleBool(&p->gidroponicMode);}
 
static const PlantMenuItem plantMenu[] = {
    {PLANT_SETTINGS_NAME, "Name:", alwaysVisible, editName, NULL},
    {PLANT_SETTINGS_ACTIVE, "Active:", alwaysVisible, toggleActive, NULL},
    {PLANT_SETTINGS_WORK_BY_TIMER, "Timer Mode:", alwaysVisible, toggleWorkByTimer, NULL},
    {PLANT_SETTINGS_WATERING_DURATION, "Duration:", isWorkByTimer, editDuration, NULL},
    {PLANT_SETTINGS_WATERING_FREQUENCY, "Frequency:", isWorkByTimer, editFrequency, NULL},
    {PLANT_SETTINGS_WORK_BY_MOISTURE_SENSOR, "Moisture Mode:", alwaysVisible, toggleWorkByMoisture, NULL},
    {PLANT_SETTINGS_TARGET_MOISTURE, "Target Moisture:", isMoisture, editTargetMoisture, NULL},
    {PLANT_SETTINGS_DAYLIGHT_CONTROL, "Daylight:", alwaysVisible, toggleDaylight, NULL},
    {PLANT_SETTINGS_LIGHT_START, "Light Start:", isDaylightControl, editLightStart, NULL},
    {PLANT_SETTINGS_LIGHT_END, "Light End:", isDaylightControl, editLightEnd, NULL},
    {PLANT_SETTINGS_TEMPERATURE_CONTROL, "Temp Control:", alwaysVisible, toggleTempControl, NULL},
    {PLANT_SETTINGS_MIN_TEMP, "Min Temp:", isTempControl, editMinTemp, NULL},
    {PLANT_SETTINGS_MAX_TEMP, "Max Temp:", isTempControl, editMaxTemp, NULL},
    {PLANT_SETTINGS_GIDROPONIC_MODE, "Gidroponic:", alwaysVisible, toggleGidroponicMode, NULL},
    {PLANT_SETTINGS_PH_CONTROL, "pH Control:", isGidroponicMode, togglePHControl, NULL},
    {PLANT_SETTINGS_TARGET_PH, "Target pH:", isPHControl, editTargetPH, NULL},
    {PLANT_SETTINGS_EC_CONTROL, "EC Control:", isGidroponicMode, toggleECControl, NULL},
    {PLANT_SETTINGS_TARGET_EC, "Target EC:", isECControl, editTargetEC, NULL},
    {PLANT_SETTINGS_AERATION_CONTROL, "Aeration:", isGidroponicMode, toggleAeration, NULL},
    {PLANT_SETTINGS_AERATION_CONTINUOUS, "Aeration Cont:", isAeration, toggleAerationMode, NULL},
    {PLANT_SETTINGS_AERATION_DURATION, "Aer Dur:", isAeration, editAerationDuration, NULL},
    {PLANT_SETTINGS_AERATION_FREQUENCY, "Aer Freq:", isAeration, editAerationFrequency, NULL},
    {PLANT_SETTINGS_WATERLEVEL_CONTROL, "Water Level:", isGidroponicMode, toggleWaterLevel, NULL},
    {PLANT_SETTINGS_MINIMAL_LEVEL_ALARM, "Min Alarm:", isWaterLevel, toggleMinLevelAlarm, NULL},
    {PLANT_SETTINGS_AUTO_REFILL, "Auto Refill:", isWaterLevel, toggleAutoRefill, NULL},
    {PLANT_SETTINGS_SOLUTION_TEMPERATURE, "Sol Temp:", isGidroponicMode, toggleSolTemp, NULL},
    {PLANT_SETTINGS_TARGET_SOLUTION_MIN_TEMP, "Sol Min:", isSolTemp, editTargetSolMin, NULL},
    {PLANT_SETTINGS_TARGET_SOLUTION_MAX_TEMP, "Sol Max:", isSolTemp, editTargetSolMax, NULL},
    {PLANT_SETTINGS_UV_STERILIZATION, "UV Steril:", isGidroponicMode, toggleUV, NULL},
    {PLANT_SETTINGS_UV_CONTINUOUS, "UV Cont:", isUVSterilization, toggleUVMode, NULL},
    {PLANT_SETTINGS_UV_DURATION, "UV Dur:", isUVSterilization, editUVDuration, NULL},
    {PLANT_SETTINGS_UV_FREQUENCY, "UV Freq:", isUVSterilization, editUVFrequency, NULL},
    {PLANT_SETTINGS_UNINTERRUPTABLE_SUPPLY, "UPS:", alwaysVisible, toggleUPS, NULL},
    {PLANT_SETTINGS_LOW_BATTERY_ALARM, "Low Batt Alarm:", isUSuply, toggleLowBatt, NULL},
    {PLANT_SETTINGS_AUTO_SAFE_SHUTDOWN, "Safe Shutdown:", isUSuply, toggleSafeShutdown, NULL},
    {PLANT_SETTINGS_BACK, "Back", alwaysVisible, NULL, NULL}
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
 
static void MenuDrawPlant(uint8_t plantID)
{
    I2C_LCD_Clear(I2C_LCD_1);
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "PlantNameHere");
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    I2C_LCD_WriteString(I2C_LCD_1, "TODO: details");
}
 
static void MenuDrawPlantList(void)
{
	if(plantListId == 0)
	{
		I2C_LCD_Clear(I2C_LCD_1);
		I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
		I2C_LCD_WriteString(I2C_LCD_1, "PlantListIsEmpty");
		I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
		I2C_LCD_WriteString(I2C_LCD_1, "AddNewPlant");
		currentMenu = MENU_MAIN;
		HAL_Delay(2000);
	}
}
 
 
static void MenuDrawEditName(void)
{
    static char lastName[17] = {0};
    static uint8_t lastCharIdx = 255; // Invalid index to force initial draw
    
    // Handle encoder rotation for character editing
    if (editDelta != 0)
    {
        editName(&tmpPlant, editDelta);
        editDelta = 0;
    }
    
    // Redraw only if name changed or cursor position changed
    if (strcmp(lastName, tmpPlant.name) != 0 || lastCharIdx != nameCharIdx)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "Enter plant name:");
        
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
        if (strlen(tmpPlant.name) == 0)
        {
            I2C_LCD_WriteString(I2C_LCD_1, "________________");
        }
        else
        {
            I2C_LCD_WriteString(I2C_LCD_1, tmpPlant.name);
            // Pad with underscores for remaining positions
            for (int i = strlen(tmpPlant.name); i < 16; i++)
            {
                I2C_LCD_WriteChar(I2C_LCD_1, '_');
            }
        }
        
        strcpy(lastName, tmpPlant.name);
        lastCharIdx = nameCharIdx;
    }
    
    // Set cursor to current character position
    I2C_LCD_SetCursor(I2C_LCD_1, nameCharIdx, 1);
}


 
static void MenuDrawPlantSettings(void)
{
    I2C_LCD_Clear(I2C_LCD_1);
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
    I2C_LCD_WriteString(I2C_LCD_1, "Plant Settings");
    I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
    
    // Show current plant name
    if (strlen(tmpPlant.name) > 0)
    {
        I2C_LCD_WriteString(I2C_LCD_1, tmpPlant.name);
    }
    else
    {
        I2C_LCD_WriteString(I2C_LCD_1, "Unnamed Plant");
    }
    
    // Add blinking cursor or indicator
    blinkCursor(BLINK_PERIOD_MS);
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
        	I2C_LCD_Clear(I2C_LCD_1);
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
                I2C_LCD_Clear(I2C_LCD_1);
                memset(&tmpPlant, 0, sizeof(tmpPlant));
                memset(tmpPlant.name, 0, sizeof(tmpPlant.name)); // Clear name explicitly
                tmpPlant.plantIsActive = true;
                currentPlantSettings = PLANT_SETTINGS_NAME;
                plantMenuIndex = 0;
                plantDirty = 0;
                nameCharIdx = 0; // Start at first character
                MenuDrawEditName();
            }
            else if (mainMenuIndex == 2)
            {
            	currentMenu = MENU_PLANT_LIST;
            	I2C_LCD_Clear(I2C_LCD_1);
            	MenuDrawPlantList();
            }
            else if(mainMenuIndex == 3)
            {
            	currentMenu = MENU_DELETE_PLANT;
            	I2C_LCD_Clear(I2C_LCD_1);
            	MenuDrawDeletePlant();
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
 
    else if (currentMenu == MENU_ADD_PLANT)
    {
        // Handle encoder rotation for character editing
        if (s == CLOCKWISE || s == COUNTERCLOCKWISE)
        {
            int delta = (s == CLOCKWISE) ? 1 : -1;
            editDelta = delta;
            plantDirty = 1;
            MenuDrawEditName();
            EncoderResetState(); // Reset state immediately after processing
            return; // Exit early to avoid double processing
        }

        // Handle button press for cursor movement or completion
        if (s == BUTTON_PRESSED)
        {
            EncoderResetState();
            
            // Move cursor to next character position
            nameCharIdx = (nameCharIdx + 1) % 16;
            
            // If we've gone through all 16 positions, move to plant settings
            if (nameCharIdx == 0 && strlen(tmpPlant.name) > 0)
            {
                // Name is complete, move to plant settings
                currentMenu = MENU_PLANT_SETTINGS;
                I2C_LCD_Clear(I2C_LCD_1);
                MenuDrawPlantSettings();
            }
            else
            {
                // Just update the display with new cursor position
                MenuDrawEditName();
            }
            
            return; // Exit early to avoid double processing
        }
        
        // Handle long press to cancel and return to main menu
        // Check if button was held down for long time
        static uint32_t lastButtonPressTime = 0;
        static uint8_t buttonWasPressed = 0;
        
        if (s == BUTTON_PRESSED && !buttonWasPressed)
        {
            lastButtonPressTime = HAL_GetTick();
            buttonWasPressed = 1;
        }
        else if (s == BUTTON_RELEASED && buttonWasPressed)
        {
            uint32_t pressDuration = HAL_GetTick() - lastButtonPressTime;
            buttonWasPressed = 0;
            
            // If button was held for more than 1.5 seconds, treat as long press
            if (pressDuration > 1500)
            {
                EncoderResetState();
                currentMenu = MENU_MAIN;
                I2C_LCD_Clear(I2C_LCD_1);
                MenuDrawMainMenu();
                return;
            }
        }
        else if (s == NO_ACTION)
        {
            buttonWasPressed = 0;
        }
    }


    else if (currentMenu == MENU_PLANT_SETTINGS) {
        // Обновление меню настроек растения
        int delta = 0;
        if (s == CLOCKWISE || s == COUNTERCLOCKWISE) {
            delta = (s == CLOCKWISE) ? 1 : -1;
            int visibleCount = getVisibleCount(&tmpPlant);
            if (visibleCount > 0) {
                plantMenuIndex = (plantMenuIndex + delta + visibleCount) % visibleCount;
            }
            int arrIdx = getVisibleIndex(&tmpPlant, plantMenuIndex);
            if (arrIdx >= 0 && plantMenu[arrIdx].onEdit) {
                plantMenu[arrIdx].onEdit(&tmpPlant, abs(delta));
                plantDirty = 1;
            }
           // MenuDrawPlantSettings();
            EncoderResetState();
        }
 
        if (s == BUTTON_PRESSED) {
            EncoderResetState();
            int arrIdx = getVisibleIndex(&tmpPlant, plantMenuIndex);
            if (arrIdx >= 0) {
                if (plantMenu[arrIdx].id == PLANT_SETTINGS_NAME) {
                    // Advance char index for name
                    nameCharIdx = (nameCharIdx + 1) % 16;
                    if (nameCharIdx == 0) {
                        // Move to next setting after full name
                        currentPlantSettings = (PlantSettings)((int)currentPlantSettings + 1);
                    }
                } else if (plantMenu[arrIdx].onSelect) {
                    plantMenu[arrIdx].onSelect(&tmpPlant);
                } else if (plantMenu[arrIdx].id == PLANT_SETTINGS_BACK) {
                    if (plantDirty) {
                        // TODO: Save plant, e.g., AddPlant(&tmpPlant);
                    }
                    currentMenu = MENU_MAIN;
                    I2C_LCD_Clear(I2C_LCD_1);
                    MenuDrawMainMenu();
                    return;
                } else {
                    // Advance to next visible setting
                    int nextIdx = (plantMenuIndex + 1) % getVisibleCount(&tmpPlant);
                    plantMenuIndex = nextIdx;
                }
            }
        }
        blinkCursor(BLINK_PERIOD_MS);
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
        
        // Handle blinking for MENU_ADD_PLANT - Blinking cursor for name editing
        if(currentMenu == MENU_ADD_PLANT)
        {
            I2C_LCD_SetCursor(I2C_LCD_1, nameCharIdx, 1);
            
            if(isBlinkOn)
            {
                char currentChar = tmpPlant.name[nameCharIdx];
                if(currentChar == 0 || currentChar < ' ')
                {
                    I2C_LCD_WriteChar(I2C_LCD_1, '_');
                }
                else
                {
                    I2C_LCD_WriteChar(I2C_LCD_1, ' ');
                }
            }
        }
        
        // Handle blinking for MENU_PLANT_SETTINGS - Simple indicator for navigation
        if(currentMenu == MENU_PLANT_SETTINGS)
        {
            I2C_LCD_SetCursor(I2C_LCD_1, 15, 0);
            if(isBlinkOn)
            {
                I2C_LCD_WriteChar(I2C_LCD_1, '>');
            }
            else
            {
                I2C_LCD_WriteChar(I2C_LCD_1, ' ');
            }
        }
    }
}
 
 
static void clampTimeField(DateSettings field)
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
