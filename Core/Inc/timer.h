#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>
#include <stdbool.h>

typedef struct
{
    uint32_t startTime;
    uint32_t duration;
    bool isRunning;
} Timer_t;


void TimerInit(Timer_t *timer);

void TimerStart(Timer_t *timer, uint32_t duration);

void TimerStop(Timer_t *timer);

uint32_t TimerGetElapsed(const Timer_t *timer);

bool TimerIsRunning(const Timer_t *timer);

bool TimerIsExpired(const Timer_t *timer);

#endif