#ifndef PLANT_H
#define PLANT_H

#include <stdint.h>

typedef struct{
	uint8_t soilMoisture; // moisture percentage
	uint8_t soilPH;
	uint8_t lightHours;
	uint8_t temperature;
	uint8_t plantIsActive;
}Plant;

#endif
