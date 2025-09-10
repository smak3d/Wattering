/*
 * menu.h
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */

#ifndef INC_MENU_H_
#define INC_MENU_H_

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "stm32f1xx_hal.h"
#include "I2C_LCD.h"
#include "encoder.h"
#include "ds1302.h"


#define BLINK_PERIOD_MS 500
#define BLINK_NAV_PERIOD_MS 500
#define BLINK_EDIT_PERIOD_MS 600

typedef enum{
	MENU_CLOCK,
	MENU_MAIN,
	MENU_DATE_SETTINGS,
	MENU_PLANT_1,
	MENU_PLANT_2,
	MENU_PLANT_3,
	MENU_PLANT_4,
	MENU_EXIT
}MenuState;

typedef enum{
	DATE_HOUR,
	DATE_MINUTE,
	DATE_SECOND,
	DATE_DAY,
	DATE_MONTH,
	DATE_YEAR,
	DATE_WEEKDAY
}DateSettings;

typedef enum{
	PLANT_SOIL_MOISTURE,
	PLANT_SOIL_PH,
	PLANT_DAYLIGHT,
	PLANT_TEMPERATURE,
	PLANT_IS_ACTIVE
}PlantSettings;

/* Публичный API меню */
void MenuInit(void);
void MenuUpdate(void);

#endif /* INC_MENU_H_ */
