#include "flash.h"

extern CRC_HandleTypeDef hcrc;

bool FlashReadLog(AddressRecord_t *outLatest)
{
	uint32_t baseAddress = FlashGetLogPageAddress();
	uint32_t latestVersion = 0;

	AddressRecord_t record;
	bool found = false;

	uint32_t dataLength = (sizeof(AddressRecord_t) - sizeof(uint32_t))/4;

	for(int i = 0; i < LOG_RECORD_PER_PAGE; i++)
	{
		uint32_t address = baseAddress + i * LOG_RECORD_SIZE;
		memcpy(&record, (const void*)address, LOG_RECORD_SIZE);

		if(record.magic != LOG_MAGIC)
			continue;

		__HAL_CRC_DR_RESET(&hcrc);

		uint32_t calculated = HAL_CRC_Calculate(&hcrc, (uint32_t*)&record, dataLength);

		if(calculated != record.crc)
			continue;

		if(record.version >= latestVersion)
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

}


bool FlashReadPlant(uint8_t plantIndex, Plant_t *outLatest)
{

}

bool FlashWritePlant(uint8_t plantIndex, Plant_t *data)
{



}

bool FlashDeletePlant(uint8_t plantIndex)
{

}
