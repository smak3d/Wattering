/*
 * plant.c
 *
 *  Created on: Oct 16, 2025
 *      Author: DELL
 */

#include "plant.h"
#include "menu.h"

extern uint8_t nameCharIdx;
extern uint8_t plantDirty;
extern MenuState currentMenu;

// initalize temp structure
Plant_t tmpPlant = {
	.isNamed = false,
	.name = "Unnamed",
	.plantIsActive = false,
	.workByTimer = false,
	.workByMoistureSensor = false,
	.daylightControl = false,
	.temperatureControl = false,
	.gidroponicMode = false,
	.pHControl = false,
	.ecControl = false,
	.aerationControl = false,
	.aerationContinuous = false,
	.waterLevelControl = false,
	.minimalLevelAlarm = false,
	.autoRefill = false,
	.solutionTemperature = false,
	.uvSterilization = false,
	.UPSupply = false,
	.lowBatteryAlarm = false,
	.autoSafeShutdown = false
};


// plantMenu
void PlantAddToList(Plant_t *src, Plant_t *list, uint8_t *count)
{
	list[*count] = *src;
	(*count)++;
}

void PlantDeleteFromList(int index, Plant_t *list, uint8_t *count)
{
	for(int i = index; i< *count-1; i++)
		list[i]=list[i+1];
	(*count)--;
}

bool PlantIsVisible(Plant_t *p){return true;}
bool PlantIsWorkByTimer(Plant_t *p){return p->workByTimer;}
bool PlantIsTempControl(Plant_t *p){return p->temperatureControl;}
bool PlantIsMoisture(Plant_t *p){return p->workByMoistureSensor;}
bool PlantIsDaylightControl(Plant_t *p){return p->daylightControl;}
bool PlantIsActive(Plant_t *p){return p->plantIsActive;}

// gidroponic
bool PlantIsGidroponicMode(Plant_t *p){return p->gidroponicMode;}
bool PlantIsPHControl(Plant_t *p){return p->pHControl;}
bool PlantIsECControl(Plant_t *p){return p->ecControl;}
bool PlantIsAeration(Plant_t *p){return p->aerationControl;}
bool PlantIsAerationContinuous(Plant_t *p){return p->aerationContinuous;}
bool PlantIsWaterLevel(Plant_t *p){return p->waterLevelControl;}
bool PlantIsSterilizationContinuous(Plant_t *p){return p-> modeSterillizationContinuous;}
bool PlantIsSolTemp(Plant_t *p){return p->solutionTemperature;}
bool PlantIsUVSterilization(Plant_t *p){return p->uvSterilization;}
bool PlantIsUSuply(Plant_t *p){return p->UPSupply;}


void PlantSetName(Plant_t *p, int delta)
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

void PlantBackToMain(Plant_t *plant)
{
	(void)plant;

	currentMenu = MENU_MAIN;
	I2C_LCD_Clear(I2C_LCD_1);
	MenuDrawMainMenu();
}




