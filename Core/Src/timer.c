#include "timer.h"
#include "ds1302.h"

static uint8_t TimerGetDaysInMonth(uint16_t year, uint8_t month)
{
    static const uint8_t daysInMonth[] =
    {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    if (month == 2 &&
        (year % 400 == 0 || (year % 4 == 0 && year % 100 != 0)))
    {
        return 29;
    }

    return daysInMonth[month - 1];
}

static uint32_t TimerGetCurrentTime(void)
{
    DateTime_t time;
    DS1302_GetTime(&time);

    uint16_t fullYear = time.year + 2000U; // Assuming the year is stored as an offset from 2000
    uint32_t days = 0;


    for (uint16_t year = 2000; year < fullYear; year++)
    {
        days += (year % 400 == 0 ||
                (year % 4 == 0 && year % 100 != 0)) ? 366 : 365;
    }

    for (uint8_t month = 1; month < time.month; month++)
    {
        days += TimerGetDaysInMonth(fullYear, month);
    }

    days += time.date - 1;

    return days * 86400UL
         + time.hour * 3600UL
         + time.min * 60UL
         + time.sec;
}

void TimerInit(Timer_t *timer)
{
    timer->startTime = 0;
    timer->duration = 0;
    timer->isRunning = false;
}

void TimerStart(Timer_t *timer, uint32_t duration)
{
    timer->startTime = TimerGetCurrentTime();
    timer->duration = duration;
    timer->isRunning = true;
}

void TimerStop(Timer_t *timer)
{
    timer->isRunning = false;
}

uint32_t TimerGetElapsed(const Timer_t *timer)
{
    if (!timer->isRunning)
    {
        return 0;
    }

    return TimerGetCurrentTime() - timer->startTime;
}

bool TimerIsRunning(const Timer_t *timer)
{
    return timer->isRunning;
}

bool TimerIsExpired(const Timer_t *timer)
{
    if (!timer->isRunning)
    {
        return false;
    }

    return TimerGetElapsed(timer) >= timer->duration;
}