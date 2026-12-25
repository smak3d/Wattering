/*
 * plant_store.c
 *
 * Реализация хранилища коллекции растений.
 * Владелец массива Plant_t в ОЗУ и чтение/запись через flash.h.
 */

#include "plant_store.h"

#include "flash.h"
#include <string.h>

_Static_assert(PLANT_STORE_CAPACITY == STRUCT_COUNT,
               "store capacity must match flash plant slots");

typedef struct {
    Plant_t plants[PLANT_STORE_CAPACITY];
    uint8_t count;
} PlantStore_t;

static PlantStore_t store;

bool PlantStore_Init(void)
{
    store.count = 0;
    memset(store.plants, 0, sizeof(store.plants));

    for (uint32_t i = 0; i < PLANT_STORE_CAPACITY; i++)
    {
        Plant_t plant;
        if (FlashReadPlant((uint8_t)i, &plant))
        {
            if (store.count < PLANT_STORE_CAPACITY)
            {
                store.plants[store.count] = plant;
                store.count++;
            }
        }
    }

    return true;
}

PlantStoreResult_t PlantStore_Add(const Plant_t *plant)
{
    if (plant == NULL)
        return PLANT_STORE_ERR_NULL;

    if (store.count >= PLANT_STORE_CAPACITY)
        return PLANT_STORE_ERR_FULL;

    store.plants[store.count] = *plant;
    store.count++;
    return PLANT_STORE_OK;
}

PlantStoreResult_t PlantStore_Delete(uint8_t index)
{
    if (index >= store.count)
        return PLANT_STORE_ERR_INVALID_INDEX;

    for (uint8_t i = index; i < (uint8_t)(store.count - 1); i++)
        store.plants[i] = store.plants[i + 1];

    store.count--;
    return PLANT_STORE_OK;
}

Plant_t *PlantStore_Get(uint8_t index)
{
    if (index >= store.count)
        return NULL;

    return &store.plants[index];
}

uint8_t PlantStore_GetCount(void)
{
    return store.count;
}

bool PlantStore_Save(void)
{
    bool ok = true;

    for (uint8_t i = 0; i < store.count; i++)
    {
        if (!FlashWritePlant(i, &store.plants[i]))
            ok = false;
    }

    for (uint8_t i = store.count; i < PLANT_STORE_CAPACITY; i++)
    {
        if (!FlashDeletePlant(i))
            ok = false;
    }

    return ok;
}

bool PlantStore_SavePlant(uint8_t index)
{
    if (index >= store.count)
        return false;

    return FlashWritePlant(index, &store.plants[index]);
}
