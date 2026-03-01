#include "flash.h"

CRC_HandleTypeDef hcrc;

bool FlashReadLog(AddressRecord_t *outLatest)
{
	uint32_t baseAddress = FlashGetLogPageAddress();
	uint32_t latestVersion = 0;

	uint32_t address = 0;
	AddressRecord_t record;
	bool found = false;

	for(int i = 0; i < LOG_RECORD_PER_PAGE; i++)
	{
		address = baseAddress + i * LOG_RECORD_SIZE;
		memcpy(&record, (const void*)address, LOG_RECORD_SIZE);

		if(record.magic != LOG_MAGIC)
		{
			continue;
		}

	//	if(crc32(record))

		if(record.version >= latestVersion)
		{
			latestVersion = record.version;
			*outLatest = record;
			found = true;
		}

	}
	return found;

}

static inline uint32_t FlashGetPlantPageAddress(uint32_t index)
{
	return FLASH_STORAGE_BASE + (index * FLASH_PAGE_SIZE);
}

static inline uint32_t FlashGetLogPageAddress(void)
{
	return FLASH_STORAGE_BASE + (LOG_PAGE_INDEX * FLASH_PAGE_SIZE);
}

