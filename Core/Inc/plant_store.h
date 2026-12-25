/*
 * plant_store.h
 *
 * Хранилище коллекции растений Plant_t.
 * Единственный владелец массива экземпляров в оперативной памяти.
 * Работа с Flash инкапсулирована внутри plant_store.c.
 */

#ifndef PLANT_STORE_H_
#define PLANT_STORE_H_

#include "plant.h"
#include <stdbool.h>
#include <stdint.h>

/* Вместимость коллекции совпадает с количеством ячеек растений во Flash. */
#define PLANT_STORE_CAPACITY 10U

typedef enum {
    PLANT_STORE_OK = 0,
    PLANT_STORE_ERR_NULL,
    PLANT_STORE_ERR_FULL,
    PLANT_STORE_ERR_INVALID_INDEX,
    PLANT_STORE_ERR_FLASH
} PlantStoreResult_t;

/* Инициализировать хранилище и загрузить коллекцию из Flash.
 * Возвращает true при успешной инициализации (включая пустое состояние). */
bool PlantStore_Init(void);

/* Добавить копию экземпляра в конец коллекции.
 * PLANT_STORE_ERR_FULL — при переполнении, PLANT_STORE_ERR_NULL — при NULL. */
PlantStoreResult_t PlantStore_Add(const Plant_t *plant);

/* Удалить экземпляр по индексу (с сдвигом хвоста коллекции). */
PlantStoreResult_t PlantStore_Delete(uint8_t index);

/* Получить указатель на реальный экземпляр из коллекции (не копия).
 * NULL при некорректном индексе. Изменения через указатель видны Store. */
Plant_t *PlantStore_Get(uint8_t index);

/* Текущее количество растений в коллекции. */
uint8_t PlantStore_GetCount(void);

/* Сохранить актуальную коллекцию во Flash.
 * true при успешной записи всех записей. */
bool PlantStore_Save(void);

/* Сохранить только одного растения по индексу во Flash.
 * Минимизирует износ Flash при изменении одного поля (например T0). */
bool PlantStore_SavePlant(uint8_t index);

#endif /* PLANT_STORE_H_ */
