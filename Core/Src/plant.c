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

// plantMenuHandlers
void PlantToggleBool(bool *flag){*flag =!(*flag);}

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

void PlantSetDuration(Plant_t *p , int delta)
{
	if(p->wateringDuration + delta < 60 && p->wateringDuration + delta >= 0)
		p->wateringDuration += delta;
}
void PlantSetFrequency(Plant_t*p, int delta)
{
	if (p-> wateringFrequency + delta < 168 && p->wateringFrequency + delta >= 0)
		p->wateringFrequency += delta;
}

void PlantSetTargetMoisture(Plant_t *p, int delta) {p->targetMoisture +=delta;}
void PlantSetLightStart(Plant_t *p, int delta) {p->lightStart = (p->lightStart + delta) % 24;}
void PlantSetLightEnd(Plant_t *p, int delta){p->lightEnd = (p->lightEnd + delta) % 24;}
void PlantSetMinTemp(Plant_t *p, int delta){p->minTemp += delta;}
void PlantSetMaxTemp(Plant_t *p, int delta){p->maxTemp += delta;}
void PlantSetTargetPH(Plant_t *p, int delta){p->targetPH += 0.1f*delta;}
void PlantSetTargetEC(Plant_t *p, int delta){p->targetEC += 0.1f*delta;}
void PlantSetAerationDuration(Plant_t *p, int delta){p->aerationDuration += delta;}
void PlantSetAerationFrequency(Plant_t *p, int delta){p->aerationFrequency += delta;}
void PlantSetTargetSolMin(Plant_t *p, int delta){p->targetMinTemp += delta;}
void PlantSetTargetSolMax(Plant_t *p, int delta){p->targetMaxTemp += delta;}
void PlantSetUVDuration(Plant_t *p, int delta){p->sterilizationDuration += delta;}
void PlantSetUVFrequency(Plant_t *p, int delta){p->sterilizationFrequency += delta;}

void PlantToggleWorkByTimer(Plant_t *p , int d) {if(d) PlantToggleBool(&p->workByTimer);}
void PlantToggleWorkByMoisture(Plant_t *p, int d){if(d) PlantToggleBool(&p->workByMoistureSensor);}
void PlantToggleDaylight(Plant_t *p, int d){if(d)PlantToggleBool(&p->daylightControl);}
void PlantToggleTempControl(Plant_t *p, int d){if(d)PlantToggleBool(&p->temperatureControl);}
void PlantTogglePHControl(Plant_t *p , int d){if(d)PlantToggleBool(&p->pHControl);}
void PlantToggleECControl(Plant_t *p, int d){if(d)PlantToggleBool(&p->ecControl);}
void PlantToggleAeration(Plant_t *p, int d){if(d)PlantToggleBool(&p->aerationControl);}
void PlantToggleAerationMode(Plant_t *p, int d){if(d)PlantToggleBool(&p->aerationContinuous);}
void PlantToggleWaterLevel(Plant_t *p, int d){if(d)PlantToggleBool(&p->waterLevelControl);}
void PlantToggleMinLevelAlarm(Plant_t *p, int d){if(d)PlantToggleBool(&p->minimalLevelAlarm);}
void PlantToggleAutoRefill(Plant_t *p, int d){if(d)PlantToggleBool(&p->autoRefill);}
void PlantToggleSolTemp(Plant_t *p, int d){if(d)PlantToggleBool(&p->solutionTemperature);}
void PlantToggleUV(Plant_t *p, int d){if(d)PlantToggleBool(&p->uvSterilization);}
void PlantToggleUVMode(Plant_t *p, int d){if(d)PlantToggleBool(&p->modeSterillizationContinuous);}
void PlantToggleUPS(Plant_t *p, int d){if(d)PlantToggleBool(&p->UPSupply);}
void PlantToggleLowBatt(Plant_t *p, int d){if(d)PlantToggleBool(&p->lowBatteryAlarm);}
void PlantToggleSafeShutdown(Plant_t *p, int d){if(d)PlantToggleBool(&p->autoSafeShutdown);}
void PlantToggleActive(Plant_t *p, int d){if(d)PlantToggleBool(&p->plantIsActive);}
void PlantToggleGidroponicMode(Plant_t *p, int d){if(d)PlantToggleBool(&p->gidroponicMode);}
void PlantBackToMain(Plant_t *plant)
{
	(void)plant;

	currentMenu = MENU_MAIN;
	I2C_LCD_Clear(I2C_LCD_1);
	MenuDrawMainMenu();
}




