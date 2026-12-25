#ifndef WATERING_H
#define WATERING_H

#include "plant.h"
#include <stdbool.h>
#include <stdint.h>

void Watering_Init(void);
void Watering_Update(void);


bool Watering_NeedsTimerInit(const Plant_t *before, const Plant_t *after);

/* Начать полив "сейчас": зафиксировать текущее время RTC как точку отсчёта
 * и сразу запустить насос. */
void Watering_StartNow(uint8_t plantIndex);

/* Назначить время первого полива: зафиксировать выбранный timestamp (секунды
 * с 01.01.2000) как точку отсчёта TIMER-цикла. Насос не запускается. */
void Watering_StartAt(uint8_t plantIndex, uint32_t epochSeconds);

/* Вычисляет epoch-seconds для текущей даты RTC с заданным часом и минутой.
 * Используется для установки времени первого полива "в HH:MM". */
uint32_t Watering_ComputeEpochToday(uint8_t hour, uint8_t min);

#endif /* WATERING_H */
