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
#include <stdint.h>
#include <string.h>

#define BLINK_PERIOD_MS 500

typedef enum{
	MENU_CLOCK,
	MENU_MAIN,
	MENU_DATE_SETTINGS,
	MENU_PLANT_ONE,
	MENU_ADD_PLANT,
	MENU_DELETE_PLANT,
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

typedef enum{
	PLANT_SOIL_MOISTURE,
	PLANT_SOIL_PH,
	PLANT_DAYLIGHT,
	PLANT_TEMPERATURE,
	PLANT_IS_ACTIVE,
}PlantSetttings;

typedef struct{
	char name[16];
	uint8_t soilMoisture; // moisture percentage
	uint8_t lightHours;
	uint8_t plantIsActive;
}PlantSettings_t;


void MenuInit(void);
void MenuUpdate(void);

#endif /* INC_MENU_H_ */
