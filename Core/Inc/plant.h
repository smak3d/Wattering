#ifndef PLANT_H
#define PLANT_H

#include <stdbool.h>
#include <stdint.h>

//#include "датчик температуры"
//#include "датчик влажности почвы"


typedef struct{

	bool isNamed;
	char name[16];

	bool plantIsActive;

	bool workByTimer;
	uint8_t wateringDuration;
	uint8_t wateringFrequency;

	bool workByMoistureSensor;
	uint16_t targetMoisture;

	bool  daylightControl;
	uint8_t lightStart;
	uint8_t lightEnd;

	bool temperatureControl;
	int8_t  minTemp;
	int8_t maxTemp;

	bool gidroponicMode;

		bool pHControl;
		float targetPH;

		bool ecControl;
		float targetEC;

		bool aerationControl;
		bool aerationContinuous;
		uint8_t aerationDuration;
		uint8_t aerationFrequency;

		bool waterLevelControl;
		bool minimalLevelAlarm;
		bool autoRefill;

		bool solutionTemperature;
		uint8_t targetMinTemp;
		uint8_t targetMaxTemp;

		bool uvSterilization;
		bool modeSterillizationContinuous;
		uint8_t sterilizationDuration;
		uint8_t sterilizationFrequency;

	bool UPSupply;
	bool lowBatteryAlarm;
	bool autoSafeShutdown;

}Plant_t;

void PlantAddToList(Plant_t *src, Plant_t *list, uint8_t *count);
void PlantDeleteFromList(int index, Plant_t *list, uint8_t *count);

bool PlantIsVisible(Plant_t *p);
bool PlantIsWorkByTimer(Plant_t *p);
bool PlantIsTempControl(Plant_t *p);
bool PlantIsMoisture(Plant_t *p);
bool PlantIsDaylightControl(Plant_t *p);
bool PlnatIsActive(Plant_t *p);

bool PlantIsGidroponicMode(Plant_t *p);
bool PlantIsPHControl(Plant_t *p);
bool PlantIsECControl(Plant_t *p);
bool PlantIsAeration(Plant_t *p);
bool PlantIsAerationContinuous(Plant_t *p);
bool PlantIsWaterLevel(Plant_t *p);
bool PlantIsSterilizationContinuous(Plant_t *p);
bool PlantIsSolTemp(Plant_t *p);
bool PlantIsUVSterilization(Plant_t *p);
bool PlantIsUSuply(Plant_t *p);

void PlantToggleBool(bool *flag);

void PlantSetName(Plant_t *p, int delta);
void PlantSetDuration(Plant_t *p , int delta);
void PlantSetFrequency(Plant_t*p, int delta);
void PlantSetTargetMoisture(Plant_t *p, int delta);
void PlantSetLightStart(Plant_t *p, int delta);
void PlantSetLightEnd(Plant_t *p, int delta);
void PlantSetMinTemp(Plant_t *p, int delta);
void PlantSetMaxTemp(Plant_t *p, int delta);
void PlantSetTargetPH(Plant_t *p, int delta);
void PlantSetTargetEC(Plant_t *p, int delta);
void PlantSetAerationDuration(Plant_t *p, int delta);
void PlantSetAerationFrequency(Plant_t *p, int delta);
void PlantSetTargetSolMin(Plant_t *p, int delta);
void PlantSetTargetSolMax(Plant_t *p, int delta);
void PlantSetUVDuration(Plant_t *p, int delta);
void PlantSetUVFrequency(Plant_t *p, int delta);

void PlantToggleWorkByTimer(Plant_t *p , int d);
void PlantToggleWorkByMoisture(Plant_t *p, int d);
void PlantToggleDaylight(Plant_t *p, int d);
void PlantToggleTempControl(Plant_t *p, int d);
void PlantTogglePHControl(Plant_t *p , int d);
void PlantToggleECControl(Plant_t *p, int d);
void PlantToggleAeration(Plant_t *p, int d);
void PlantToggleAerationMode(Plant_t *p, int d);
void PlantToggleWaterLevel(Plant_t *p, int d);
void PlantToggleMinLevelAlarm(Plant_t *p, int d);
void PlantToggleAutoRefill(Plant_t *p, int d);
void PlantToggleSolTemp(Plant_t *p, int d);
void PlantToggleUV(Plant_t *p, int d);
void PlantToggleUVMode(Plant_t *p, int d);
void PlantToggleUPS(Plant_t *p, int d);
void PlantToggleLowBatt(Plant_t *p, int d);
void PlantToggleSafeShutdown(Plant_t *p, int d);
void PlantToggleActive(Plant_t *p, int d);
void PlantToggleGidroponicMode(Plant_t *p, int d);
void PlantBackToMain(Plant_t *plant);

#endif




















