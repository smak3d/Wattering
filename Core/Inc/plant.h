#include <stdbool.h>
//#include "датчик температуры"
//#include "датчик влажности почвы"



typedef struct{
	char name[16];
	uint8_t id;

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

	bool plantIsActive;
}Plant_t;

