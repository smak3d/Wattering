#ifndef INC_MENU_H_
#define INC_MENU_H_

#include "encoder.h"
#include <stdint.h>

typedef enum{
	MENU_CLOCK,
	MENU_MAIN,
	MENU_DATE_SETTINGS,
	MENU_ADD_PLANT,
	MENU_PLANT_LIST,
	MENU_DELETE_PLANT,
    MENU_PLANT_SETTINGS,
	MENU_EXIT,
    MENU_WATERING_INIT,
    MENU_WATERING_SET_HOUR,
    MENU_WATERING_SET_MIN
}MenuState;

void MenuInit(void);
void MenuUpdate(void);

void MenuDrawClock(void);
void MenuDrawMainMenu(void);
void MenuDrawPlantSettings(void);
void MenuDrawAddPlant(void);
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

void MenuHandleWateringInit(EncoderState_t s);
void MenuHandleWateringSetHour(EncoderState_t s);
void MenuHandleWateringSetMin(EncoderState_t s);

#endif /* INC_MENU_H_ */
