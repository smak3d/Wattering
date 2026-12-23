#include "flash.h"

#include <string.h>

extern CRC_HandleTypeDef hcrc;

#ifndef FLASH_COPY_FROM
#define FLASH_COPY_FROM(dest, src, n) memcpy((dest), (src), (n))
#endif

_Static_assert((sizeof(PlantRecord_t) % 4U) == 0U, "PlantRecord_t must be 4-byte aligned");
_Static_assert(offsetof(PlantRecord_t, crc) == sizeof(PlantRecord_t) - sizeof(uint32_t),
               "crc must be the last field of PlantRecord_t");


extern void flash_copy_from(void *dest, const void *src, size_t n);

/* ========================================================================
 *  Низкоуровневые примитивы работы с Flash.
 *  Не знают о суррогатных объектах проекта (растениях, настройках, меню).
 * ======================================================================== */

static bool flash_unlock(void)
{
    return HAL_FLASH_Unlock() == HAL_OK;
}

static bool flash_lock(void)
{
    return HAL_FLASH_Lock() == HAL_OK;
}

static bool flash_program_word(uint32_t address, uint32_t data)
{
    return HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address, data) == HAL_OK;
}

static bool flash_erase_page(uint32_t page_address)
{
    FLASH_EraseInitTypeDef eraseInit;
    uint32_t pageError = 0U;

    eraseInit.TypeErase = FLASH_TYPEERASE_PAGES;
    eraseInit.Banks = FLASH_BANK_1;
    eraseInit.PageAddress = page_address;
    eraseInit.NbPages = 1;

    return HAL_FLASHEx_Erase(&eraseInit, &pageError) == HAL_OK;
}

static bool flash_address_in_flash(uint32_t address)
{
    return FLASH_IS_FLASH_ADDRESS(address);
}

static bool flash_address_in_storage(uint32_t address)
{
    return FLASH_IS_STORAGE_ADDRESS(address);
}

static uint32_t flash_crc32(const uint32_t *buffer, uint32_t wordCount)
{
    __HAL_CRC_DR_RESET(&hcrc);
    return HAL_CRC_Calculate(&hcrc, (uint32_t *)buffer, wordCount);
}

static uint32_t flash_read_word_from_struct(const void *record, uint32_t wordIndex)
{
    uint32_t word;
    memcpy(&word, (const uint8_t *)record + wordIndex * 4U, 4U);
    return word;
}

/* ========================================================================
 *  Публичный API
 * ======================================================================== */

bool FlashReadLog(AddressRecord_t *outLatest)
{
    if (outLatest == NULL)
        return false;

    uint32_t baseAddress = FlashGetLogPageAddress();
    if (!flash_address_in_flash(baseAddress))
        return false;

    uint32_t latestVersion = 0U;
    AddressRecord_t record;
    bool found = false;
    uint32_t dataLength = (sizeof(AddressRecord_t) - sizeof(uint32_t)) / 4U;

    for (uint32_t i = 0U; i < LOG_RECORD_PER_PAGE; i++)
    {
        uint32_t address = baseAddress + i * LOG_RECORD_SIZE;
        if (!flash_address_in_flash(address + LOG_RECORD_SIZE - 1U))
            break;

        FLASH_COPY_FROM(&record, (const void *)address, LOG_RECORD_SIZE);

        if (record.magic != LOG_MAGIC)
            continue;

        if (flash_crc32((uint32_t *)&record, dataLength) != record.crc)
            continue;

        if (record.version >= latestVersion)
        {
            latestVersion = record.version;
            *outLatest = record;
            found = true;
        }
    }
    return found;
}

bool FlashWriteLog(const AddressRecord_t *table)
{
    if (table == NULL)
        return false;

    uint32_t baseAddress = FlashGetLogPageAddress();
    if (!flash_address_in_storage(baseAddress) || !FLASH_IS_PAGE_ALIGNED(baseAddress))
        return false;

    AddressRecord_t record = *table;
    uint32_t dataLength = (sizeof(AddressRecord_t) - sizeof(uint32_t)) / 4U;
    record.crc = flash_crc32((uint32_t *)&record, dataLength);

    if (!flash_unlock())
        return false;

    bool ok = flash_erase_page(baseAddress);
    if (ok)
    {
        for (uint32_t i = 0U; i < sizeof(AddressRecord_t) / 4U && ok; i++)
        {
            uint32_t word = flash_read_word_from_struct(&record, i);
            ok = flash_program_word(baseAddress + i * 4U, word);
        }
    }

    flash_lock();

    if (ok)
    {
        AddressRecord_t verify;
        FLASH_COPY_FROM(&verify, (const void *)baseAddress, sizeof(AddressRecord_t));
        ok = (memcmp(&verify, &record, sizeof(AddressRecord_t)) == 0);
    }

    return ok;
}

bool FlashReadPlant(uint8_t plantIndex, Plant_t *outLatest)
{
    if (outLatest == NULL)
        return false;
    if (plantIndex >= STRUCT_COUNT)
        return false;

    uint32_t baseAddress = FlashGetPlantPageAddress(plantIndex);
    if (!flash_address_in_flash(baseAddress))
        return false;

    PlantRecord_t record;
    FLASH_COPY_FROM(&record, (const void *)baseAddress, sizeof(PlantRecord_t));

    if (record.magic != PLANT_MAGIC)
        return false;

    uint32_t dataLength = (sizeof(PlantRecord_t) - sizeof(uint32_t)) / 4U;
    if (flash_crc32((uint32_t *)&record, dataLength) != record.crc)
        return false;

    *outLatest = record.data;
    return true;
}

bool FlashWritePlant(uint8_t plantIndex, Plant_t *data)
{
    if (data == NULL)
        return false;
    if (plantIndex >= STRUCT_COUNT)
        return false;

    uint32_t pageAddress = FlashGetPlantPageAddress(plantIndex);
    if (!flash_address_in_storage(pageAddress) || !FLASH_IS_PAGE_ALIGNED(pageAddress))
        return false;

    PlantRecord_t record;
    record.magic = PLANT_MAGIC;
    record.version = 1U;

    PlantRecord_t existing;
    FLASH_COPY_FROM(&existing, (const void *)pageAddress, sizeof(PlantRecord_t));
    if (existing.magic == PLANT_MAGIC)
    {
        uint32_t dataLength = (sizeof(PlantRecord_t) - sizeof(uint32_t)) / 4U;
        if (flash_crc32((uint32_t *)&existing, dataLength) == existing.crc)
            record.version = existing.version + 1U;
    }

    memcpy(&record.data, data, sizeof(Plant_t));
    uint32_t dataLength = (sizeof(PlantRecord_t) - sizeof(uint32_t)) / 4U;
    record.crc = flash_crc32((uint32_t *)&record, dataLength);

    if (!flash_unlock())
        return false;

    bool ok = flash_erase_page(pageAddress);
    if (ok)
    {
        for (uint32_t i = 0U; i < sizeof(PlantRecord_t) / 4U && ok; i++)
        {
            uint32_t word = flash_read_word_from_struct(&record, i);
            ok = flash_program_word(pageAddress + i * 4U, word);
        }
    }

    flash_lock();

    if (ok)
    {
        PlantRecord_t verify;
        FLASH_COPY_FROM(&verify, (const void *)pageAddress, sizeof(PlantRecord_t));
        ok = (memcmp(&verify, &record, sizeof(PlantRecord_t)) == 0);
    }

    return ok;
}

bool FlashDeletePlant(uint8_t plantIndex)
{
    if (plantIndex >= STRUCT_COUNT)
        return false;

    uint32_t pageAddress = FlashGetPlantPageAddress(plantIndex);
    if (!flash_address_in_storage(pageAddress) || !FLASH_IS_PAGE_ALIGNED(pageAddress))
        return false;

    bool ok;
    if (!flash_unlock())
        return false;

    ok = flash_erase_page(pageAddress);
    flash_lock();
    return ok;
}
