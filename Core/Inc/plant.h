#ifndef PLANT_H
#define PLANT_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define PLANT_NAME_MAX_LEN 	16
typedef uint16_t PlantFlags_t;

enum {
    PLANT_FLAG_IS_NAMED                     = (1UL << 0),
    PLANT_FLAG_IS_ACTIVE                    = (1UL << 1),

    PLANT_FLAG_DAYLIGHT_CONTROL             = (1UL << 4),
    PLANT_FLAG_TEMPERATURE_CONTROL          = (1UL << 5),

    PLANT_FLAG_GIDROPONIC_MODE              = (1UL << 6),
    PLANT_FLAG_PH_CONTROL                   = (1UL << 7),
    PLANT_FLAG_EC_CONTROL                   = (1UL << 8),

    PLANT_FLAG_AERATION_CONTROL             = (1UL << 9),
    PLANT_FLAG_AERATION_CONTINUOUS          = (1UL << 10),

    PLANT_FLAG_WATER_LEVEL_CONTROL          = (1UL << 11),
    PLANT_FLAG_MIN_WATER_LEVEL_ALARM        = (1UL << 12),
    PLANT_FLAG_AUTO_WATER_REFILL            = (1UL << 13),

    PLANT_FLAG_SOLUTION_TEMP_CONTROL        = (1UL << 14),
    PLANT_FLAG_SOLUTION_STERILIZATION    	= (1UL << 15)

};

/* Единственный источник истины о режиме полива растения.
 * TIMER и MOISTURE взаимоисключают друг друга. */
typedef enum {
    WATERING_MODE_TIMER = 0,
    WATERING_MODE_MOISTURE = 1,
    WATERING_MODE_COUNT = 2
} WateringMode_t;

typedef struct __attribute__((aligned(4)))
{
    /* ---- 32-bit section ---- */
    float           targetPH;
    float           targetEC;

    /* ---- 16-bit section ---- */
    PlantFlags_t    flags;
    WateringMode_t  wateringMode;
    uint16_t        targetMoisture;

    /* ---- 8-bit section ---- */
    uint16_t        wateringDuration;   /* длительность полива, секунды */
    uint8_t         wateringFrequency;  /* интервал полива, часы        */

    uint8_t         lightStart;
    uint8_t         lightEnd;

    int8_t          minTemp;
    int8_t          maxTemp;

    uint8_t         aerationDuration;
    uint8_t         aerationFrequency;

    uint8_t         targetMinTemp;
    uint8_t         targetMaxTemp;

    uint8_t         sterilizationDuration;
    uint8_t         sterilizationFrequency;

    /* ---- TIMER-полив: постоянное состояние (сохраняется во Flash) ---- */
    uint32_t        wateringStartTime;     /* точка отсчёта TIMER-расписания (T0), сек с 2000 */
    uint8_t         wateringTimerInitialized; /* признак инициализации TIMER-цикла */

    char           name[16];

} Plant_t;

//  перенести функции работы с массивом Структур к чертям из plant.h
void PlantAddToList(Plant_t *src, Plant_t *list, uint8_t *count);
void PlantDeleteFromList(int index, Plant_t *list, uint8_t *count);

// что ты хочешь от этой функции ?
bool PlantIsVisible(const Plant_t *p);

// предикаты видимости пунктов меню + доступ к флагам
bool PlantIsNamed(const Plant_t *p);
bool PlantIsActive(const Plant_t *p);
bool PlantIsPHControl(const Plant_t *p);


/* Единый интерфейс доступа к режиму полива.
 * Заменяет пару взаимоисключающих флагов WORK_BY_TIMER / WORK_BY_MOISTURE. */
static inline WateringMode_t Plant_GetWateringMode(const Plant_t *plant)
{
    if (!plant)
        return WATERING_MODE_TIMER;
    return plant->wateringMode;
}

static inline void Plant_SetWateringMode(Plant_t *plant, WateringMode_t mode)
{
    if (!plant)
        return;
    if (mode < WATERING_MODE_COUNT)
        plant->wateringMode = mode;
}

bool PlantGetFlag(const Plant_t *p, PlantFlags_t flag);
void PlantSetFlag(Plant_t *p, PlantFlags_t flag, bool enable);


void PlantSetName(Plant_t *p, const char *name);


#endif




















