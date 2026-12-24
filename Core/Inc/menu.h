#ifndef INC_MENU_H_
#define INC_MENU_H_

#include "stm32f1xx_hal.h"
#include "encoder.h"
#include "ds1302.h"
#include "time_settings.h"
#include "I2C_LCD.h"
#include "plant.h"
#include <stdint.h>
#include <string.h>
#include <stddef.h>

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

void MenuInit(void);
void MenuUpdate(void);

void MenuDrawClock(void);
void MenuDrawMainMenu(void);
void MenuDrawPlantSettings(void);
void MenuDrawAddPlant(void);
void MenuDrawPlantList(uint8_t id, uint8_t listMenuId);
void MenuDrawPlantName(uint8_t id);
void MenuDrawPlantListMenu(void);
void MenuDrawDeletePlant(uint8_t id);

void MenuHandleClock(EncoderState_t s);
void MenuHandleMain(EncoderState_t s);
void MenuHandleAddPlant(EncoderState_t s);
void MenuHandlePlantList(EncoderState_t s);
void MenuDrawDeleteConfirm(uint8_t id, uint8_t yesSelected);
void MenuHandlePlantSettings(EncoderState_t s);

void MenuHandleDeletePlant(EncoderState_t s);

void handleButtonLongShort(void);
int  encoderDelta(EncoderState_t s);

#endif /* INC_MENU_H_ */
