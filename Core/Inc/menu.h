/*
 * menu.h
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */

#ifndef INC_MENU_H_
#define INC_MENU_H_

#include "stm32f1xx_hal.h"
#include "encoder.h"
#include "ds1302.h"
#include "I2C_LCD.h"
#include "encoder.h"
#include "plant.h"
#include <stdint.h>
#include <string.h>
#include <stddef.h>

#define BLINK_PERIOD_MS 500

// TYPE_BOOL хранит в offset номер флага PLANT_FLAG_* (bool-поля переехали в Plant_t.flags)
#define ITEM_BOOL(id, txt, vis, flag) \
	{id, txt, vis, TYPE_BOOL, (size_t)(flag), 0, 0, 0}
#define ITEM_U8(id, txt, vis, field, min, max, step) \
	{id, txt, vis, TYPE_UINT8, offsetof(Plant_t, field), min, max, step}
#define ITEM_FLOAT(id, txt, vis, field, min, max, step) \
	{id, txt, vis, TYPE_FLOAT, offsetof(Plant_t, field), min, max, step}

typedef enum{
	TYPE_NONE,
	TYPE_BOOL,
	TYPE_UINT8,
	TYPE_INT8,
	TYPE_FLOAT,
	TYPE_STRING
}ItemType;

typedef enum{
	MENU_CLOCK,
	MENU_MAIN,
	MENU_DATE_SETTINGS,
	MENU_ADD_PLANT,
	MENU_PLANT_LIST,
	MENU_DELETE_PLANT,
    MENU_PLANT_SETTINGS,
	MENU_EXIT
}MenuState;

typedef enum{
	DATE_SETTINGS_HOUR,
	DATE_SETTINGS_MINUTE,
	DATE_SETTINGS_SECOND,
	DATE_SETTINGS_DAY,
	DATE_SETTINGS_MONTH,
	DATE_SETTINGS_YEAR,
	DATE_SETTINGS_WEEKDAY
}DateSettings;


typedef enum {
    // Общие
    PLANT_SETTINGS_NAME,
    PLANT_SETTINGS_ID,
    PLANT_SETTINGS_ACTIVE,

    // Полив по таймеру
    PLANT_SETTINGS_WORK_BY_TIMER,
    PLANT_SETTINGS_WATERING_DURATION,
    PLANT_SETTINGS_WATERING_FREQUENCY,

    // Полив по датчику влажности
    PLANT_SETTINGS_WORK_BY_MOISTURE_SENSOR,

    // Освещение
    PLANT_SETTINGS_DAYLIGHT_CONTROL,

    // Температура воздуха
    PLANT_SETTINGS_TEMPERATURE_CONTROL,

	PLANT_SETTINGS_GIDROPONIC_MODE,

    // pH раствора
    PLANT_SETTINGS_TARGET_PH,

    // EC регулирование
    PLANT_SETTINGS_EC_CONTROL,

    // Аэрация
    PLANT_SETTINGS_AERATION_CONTROL,

    // Уровень воды
    PLANT_SETTINGS_WATERLEVEL_CONTROL,
    PLANT_SETTINGS_AUTO_REFILL,

    // Температура раствора
    PLANT_SETTINGS_SOLUTION_TEMPERATURE,

    // УФ стерилизация
    PLANT_SETTINGS_UV_STERILIZATION,

    // UPS
    PLANT_SETTINGS_UNINTERRUPTABLE_SUPPLY,

    // Возврат назад
    PLANT_SETTINGS_BACK
} PlantSettings;

typedef struct{
	PlantSettings id;
	const char *label;

	bool (*isVisible)(const Plant_t *plant);

	ItemType type;  //DataType
	size_t offset;	//offset in Plant_t

	float minVal;
	float maxVal;
	float step;

} PlantMenuItem;

void MenuInit(void);
void MenuUpdate(void);

void MenuDrawClock(void);
void MenuDrawDateSettings(void);
void MenuDrawMainMenu(void);
void MenuDrawPlantSettings(void);
void MenuDrawAddPlant(void);
void MenuDrawPlantList(uint8_t id, uint8_t listMenuId);
void MenuDrawPlantName(uint8_t id);
void MenuEditName(Plant_t *p, int delta);
void MenuDrawPlantListMenu(void);
void MenuDrawEditName(void);
void MenuDrawDeletePlant(uint8_t id);

void MenuHandleClock(EncoderState_t s);
void MenuHandleMain(EncoderState_t s);
void MenuHandleDateSettings(EncoderState_t s);
void MenuHandleAddPlant(EncoderState_t s);
void MenuHandlePlantList(EncoderState_t s);
void MenuDrawDeleteConfirm(uint8_t id, uint8_t yesSelected);
void MenuHandlePlantSettings(EncoderState_t s);

void MenuHandleDeletePlant(EncoderState_t s);

void printTwoDigit(uint8_t val);
void blinkCursor(uint32_t periodMs);
void handleButtonLongShort(void);
void clampTimeField(DateSettings field);
int  encoderDelta(EncoderState_t s);

#endif /* INC_MENU_H_ */
