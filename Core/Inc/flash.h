/*
 * flash.h
 *
 *  Created on: Feb 28, 2026
 *      Author: DELL
 */
#include "plant.h"
#include "stm32f1xx_hal.h"
#include <stdbool.h>
#include <stdint.h>
#include "stm32f1xx_hal_flash_ex.h"

#ifndef INC_FLASH_H_
#define INC_FLASH_H_

#define PLANT_MAGIC 0X504C4E54UL // "PLNT"
#define LOG_MAGIC 0X41444452UL // "ADDR"

#define PLANT_DATA_VERSION 2U  /* версия макета Plant_t во Flash */

#define STRUCT_COUNT 10UL

#define PLANT_RECORD_SIZE sizeof(PlantRecord_t)
#define LOG_RECORD_SIZE sizeof(AddressRecord_t)

#define FLASH_BASE_ADDR 0X08000000UL
#define FLASH_TOTAL_SIZE (64UL * 1024UL)
#define FLASH_END_ADDR (FLASH_BASE_ADDR + FLASH_TOTAL_SIZE)
#define FLASH_PAGE_COUNT (FLASH_TOTAL_SIZE/FLASH_PAGE_SIZE)

#define STORAGE_PAGE_COUNT 11UL
#define LOG_PAGE_INDEX (STORAGE_PAGE_COUNT - 1UL)
#define PLANT_PAGE_COUNT STRUCT_COUNT

#define FLASH_STORAGE_BASE \
	(FLASH_END_ADDR-(STORAGE_PAGE_COUNT * FLASH_PAGE_SIZE))

#define ADDRES_PAGE_INDEX 10UL

#define PLANT_RECORD_PER_PAGE  (FLASH_PAGE_SIZE / PLANT_RECORD_SIZE)
#define LOG_RECORD_PER_PAGE (FLASH_PAGE_SIZE / LOG_RECORD_SIZE)

#define FLASH_IS_FLASH_ADDRESS(addr)  ((addr) >= FLASH_BASE_ADDR && (addr) < FLASH_END_ADDR)
#define FLASH_IS_STORAGE_ADDRESS(addr) ((addr) >= FLASH_STORAGE_BASE && (addr) < FLASH_END_ADDR)
#define FLASH_IS_PAGE_ALIGNED(addr)   (((addr) & (FLASH_PAGE_SIZE - 1UL)) == 0UL)
#define FLASH_IS_WORD_ALIGNED(addr)   (((addr) & 3UL) == 0UL)

typedef struct
{
    uint32_t magic;
    uint32_t version;
    uint32_t activeMask;
    uint32_t plantVersion[STRUCT_COUNT];
    uint32_t crc;
} AddressRecord_t;

typedef struct __attribute__((aligned(4)))
{
    uint32_t magic;
    uint32_t version;
    Plant_t  data;
    uint32_t crc;
} PlantRecord_t;

bool FlashReadLog(AddressRecord_t *outLatest);
bool FlashWriteLog(const AddressRecord_t *table);

bool FlashReadPlant(uint8_t plantIndex, Plant_t *outLatest);
bool FlashWritePlant(uint8_t plantIndex, Plant_t *data);
bool FlashDeletePlant(uint8_t plantIndex);

static inline uint32_t FlashGetPlantPageAddress(uint32_t index)
{
	return FLASH_STORAGE_BASE + (index * FLASH_PAGE_SIZE);
}

static inline uint32_t FlashGetLogPageAddress(void)
{
	return FLASH_STORAGE_BASE + (LOG_PAGE_INDEX * FLASH_PAGE_SIZE);
}


#endif /* INC_FLASH_H_ */
