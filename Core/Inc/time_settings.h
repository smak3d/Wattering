/*
 * time_settings.h
 *
 *  Модуль настройки даты и времени (RTC DS1302).
 */

#ifndef INC_TIME_SETTINGS_H_
#define INC_TIME_SETTINGS_H_

#include "ds1302.h"
#include <stdint.h>

#define BLINK_PERIOD_MS 500

typedef enum{
	DATE_SETTINGS_HOUR,
	DATE_SETTINGS_MINUTE,
	DATE_SETTINGS_SECOND,
	DATE_SETTINGS_DAY,
	DATE_SETTINGS_MONTH,
	DATE_SETTINGS_YEAR,
	DATE_SETTINGS_WEEKDAY
}DateSettings;

typedef enum{
	TIME_SETTINGS_ACTIVE,
	TIME_SETTINGS_DONE
}TimeSettingsResult;

extern const char* const WEEKDAY_ABBR[8];

void TimeSettings_Enter(void);
TimeSettingsResult TimeSettings_Handle(int delta, uint8_t buttonPressed, uint8_t longPressed);

#endif /* INC_TIME_SETTINGS_H_ */
