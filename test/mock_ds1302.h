#ifndef MOCK_DS1302_H
#define MOCK_DS1302_H

#include <stdint.h>

typedef struct {
    uint8_t hour;
    uint8_t min;
    uint8_t sec;
    uint8_t date;
    uint8_t month;
    uint8_t year;
    uint8_t weekday;
} DateTime_t;

void DS1302_GetTime(DateTime_t *time);

#endif