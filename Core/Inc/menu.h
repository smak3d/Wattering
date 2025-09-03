/*
 * menu.h
 *
 *  Created on: Jul 10, 2025
 *      Author: DELL
 */

#ifndef INC_MENU_H_
#define INC_MENU_H_

#include "I2C_LCD.h"
#include "encoder.h"
#include <stdio.h>
#include <string.h>


typedef enum{
	MENU_MAIN,
	MENU_PLANT_SELECT,
	MENU_PLANT_OPTIONS,
	MENU_EDIT_NAME,
	MENU_SOIL_MOISTURE,
	MENU_LIGHT_HOURS,
	MENU_ACTIVATE_PLANT
}MenuState_t;

typedef enum{
	PLANT_1,
	PLANT_2,
	PLANT_3,
	PLANT_4,
	PLANT_COUNT
}PlantType_t;

typedef struct{
	char name[16];
	uint8_t soilMoisture; // moisture percentage
	uint8_t lightHours;
	uint8_t plantIsActive;
}PlantSettings_t;

void MenuInit(void);

void MenuUpdate(void);

void MenuDisplay(void);

MenuState_t MenuGetState(void);

void MenuCreateNewPlant(void);

void MenuEditPlantName(PlantType_t plant, const char* name);

void MenuSetPlantActive(PlantType_t plant, uint8_t isActive);

uint8 MenuIsPlantActive(PlantType_t plant);

void MenuSaveSettings(void);

void MenuLoadSettings(void);

PlantType_t MenuGetSelectedPlant(void);

PlantSettings_t* MenuGetPlantSettings(PlantType_t plant);

void MenuSetPlantSettings(PlantType_t *plant);

#endif /* INC_MENU_H_ */
