#include "watering.h"
#include "main.h"
#include "plant_store.h"
#include "ds1302.h"
#include <string.h>

/* ===================== GPIO макросы (локальные, без .ioc) ==================== */

#define WATERING_PUMP_PORT      GPIOA
#define WATERING_PUMP_PIN       GPIO_PIN_3

#define WATERING_VALVE_PORT     GPIOA
#define WATERING_VALVE_PIN      GPIO_PIN_4

#define WATERING_LED_PORT       GPIOC
#define WATERING_LED_PIN        GPIO_PIN_13

/* ===================== Уровни управления (активно высоко) ==================== */

#define PUMP_ON     GPIO_PIN_SET
#define PUMP_OFF    GPIO_PIN_RESET
#define VALVE_ON    GPIO_PIN_SET
#define VALVE_OFF   GPIO_PIN_RESET
#define LED_ON      GPIO_PIN_RESET
#define LED_OFF     GPIO_PIN_SET

/* ===================== Состояния конечного автомата ==================== */

typedef enum {
    WATERING_STATE_IDLE,
    WATERING_STATE_WATERING
} WateringState_t;

/* ===================== Централизованное состояние подсистемы ==================== */

typedef struct {
    WateringState_t state;          /* текущее состояние КА            */
    uint32_t        nextWateringTime; /* ближайшая будущая граница (epoch сек) */
    uint32_t        wateringStartTick; /* момент запуска насоса (HAL_GetTick) */
    uint8_t         wateringPlantIndex; /* индекс поливаемого растения   */
    uint32_t        wateringDurationMs;  /* длительность полива в мс      */
    uint32_t        lastCheckTick;    /* такт последнего чтения RTC    */
    bool            isInitialized;    /* признак первого вызова после рестарта */
} WateringContext_t;

static WateringContext_t ctx;

/* ===================== Вспомогательные функции ==================== */

static void Pump_Set(bool on)
{
    HAL_GPIO_WritePin(WATERING_PUMP_PORT, WATERING_PUMP_PIN,
                      on ? PUMP_ON : PUMP_OFF);
}

static void Valve_Set(bool on)
{
    HAL_GPIO_WritePin(WATERING_VALVE_PORT, WATERING_VALVE_PIN,
                      on ? VALVE_ON : VALVE_OFF);
}

static void Led_Set(bool on)
{
    HAL_GPIO_WritePin(WATERING_LED_PORT, WATERING_LED_PIN,
                      on ? LED_ON : LED_OFF);
}

static void AllOutputs_Off(void)
{
    Pump_Set(false);
    Valve_Set(false);
    Led_Set(false);
}

/* Переводит DateTime_t в секунды с 01.01.2000 для сравнения интервалов.
 * Возвращает 0 при некорректных полях даты/времени. */
static uint32_t DateTimeToEpochSeconds(const DateTime_t *dt)
{
    if (dt->month < 1 || dt->month > 12)
        return 0;
    if (dt->date < 1 || dt->date > 31)
        return 0;
    if (dt->hour > 23 || dt->min > 59 || dt->sec > 59)
        return 0;

    static const uint8_t daysInMonth[] = {31, 28, 31, 30, 31, 30,
                                          31, 31, 30, 31, 30, 31};

    uint16_t year = (uint16_t)(dt->year + 2000U);
    uint32_t days = 0;

    for (uint16_t y = 2000; y < year; y++)
        days += (y % 400 == 0 || (y % 4 == 0 && y % 100 != 0)) ? 366UL : 365UL;

    for (uint8_t m = 1; m < dt->month; m++)
    {
        days += daysInMonth[m - 1];
        if (m == 2 && (year % 400 == 0 || (year % 4 == 0 && year % 100 != 0)))
            days += 1UL;
    }

    days += (uint32_t)(dt->date - 1);

    return days * 86400UL
         + (uint32_t)dt->hour * 3600UL
         + (uint32_t)dt->min * 60UL
         + (uint32_t)dt->sec;
}

/* Проверка, что время RTC вадно и не нулевое. */
static bool RTC_IsValid(const DateTime_t *dt)
{
    if (!DS1302_IsTimeValid())
        return false;
    if (dt->year == 0 && dt->month == 0 && dt->date == 0 &&
        dt->hour == 0 && dt->min == 0 && dt->sec == 0)
        return false;
    return true;
}

/* Вычисляет текущую границу расписания для растения:
 * boundary = T0 + floor((Tnow - T0) / I) * I
 * Если Tnow < T0 — возвращает T0 (первая граница ещё не наступила). */
static uint32_t ComputeCurrentBoundary(const Plant_t *p, uint32_t currentSeconds)
{
    uint32_t intervalSeconds = (uint32_t)p->wateringFrequency * 3600UL;
    uint32_t t0 = p->wateringStartTime;

    if (currentSeconds < t0)
        return t0;

    uint32_t k = (currentSeconds - t0) / intervalSeconds;
    return t0 + k * intervalSeconds;
}

/* Вычисляет ближайшую БУДУЩУЮ границу после перезапуска:
 * nextBoundary = T0 + (floor((Tnow - T0) / I) + 1) * I
 * Если Tnow < T0 — следущая граница — сам T0.
 * Пропущенные границы во время отключения питания не восстанавливаются. */
static uint32_t ComputeNextFutureBoundary(const Plant_t *p, uint32_t currentSeconds)
{
    uint32_t intervalSeconds = (uint32_t)p->wateringFrequency * 3600UL;
    uint32_t t0 = p->wateringStartTime;

    if (currentSeconds < t0)
        return t0;

    uint32_t k = (currentSeconds - t0) / intervalSeconds;
    return t0 + (k + 1U) * intervalSeconds;
}

/* ===================== Публичный API ==================== */

void Watering_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    GPIO_InitStruct.Pin = WATERING_PUMP_PIN | WATERING_VALVE_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(WATERING_PUMP_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = WATERING_LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(WATERING_LED_PORT, &GPIO_InitStruct);

    AllOutputs_Off();

    ctx.state = WATERING_STATE_IDLE;
    ctx.nextWateringTime = 0;
    ctx.wateringStartTick = 0;
    ctx.wateringPlantIndex = 0;
    ctx.wateringDurationMs = 0;
    ctx.lastCheckTick = 0;
    ctx.isInitialized = false;
}

void Watering_Update(void)
{
    switch (ctx.state)
    {
    case WATERING_STATE_IDLE:
    {
        uint32_t nowTick = HAL_GetTick();
        if (nowTick - ctx.lastCheckTick < 1000U)
            break;
        ctx.lastCheckTick = nowTick;

        DateTime_t now;
        DS1302_GetTime(&now);

        if (!RTC_IsValid(&now))
            break;

        uint32_t currentSeconds = DateTimeToEpochSeconds(&now);

        /* Первый вызов после перезапуска: вычисляем ближайшую будущую границу,
         * не запуская полив немедленно. Пропущенные сроки не восстанавливаются. */
        if (!ctx.isInitialized)
        {
            ctx.isInitialized = true;

            uint32_t minBoundary = 0xFFFFFFFFU;
            uint8_t  minIndex  = 0;
            bool     found     = false;

            uint8_t count = PlantStore_GetCount();
            for (uint8_t i = 0; i < count; i++)
            {
                Plant_t *p = PlantStore_Get(i);
                if (!p)
                    continue;
                if (!PlantIsActive(p))
                    continue;
                if (Plant_GetWateringMode(p) != WATERING_MODE_TIMER)
                    continue;
                if (p->wateringFrequency == 0)
                    continue;
                if (!p->wateringTimerInitialized)
                    continue;

                uint32_t nextBoundary = ComputeNextFutureBoundary(p, currentSeconds);
                if (nextBoundary < minBoundary)
                {
                    minBoundary = nextBoundary;
                    minIndex = i;
                    found = true;
                }
            }

            if (found)
            {
                ctx.nextWateringTime = minBoundary;
                ctx.wateringPlantIndex = minIndex;
            }
            break;
        }

        /* Обычная работа: ищем растение, чья граница наступила */
        uint8_t count = PlantStore_GetCount();
        for (uint8_t i = 0; i < count; i++)
        {
            Plant_t *p = PlantStore_Get(i);
            if (!p)
                continue;

            if (!PlantIsActive(p))
                continue;
            if (Plant_GetWateringMode(p) != WATERING_MODE_TIMER)
                continue;
            if (p->wateringFrequency == 0)
                continue;
            if (p->wateringDuration == 0)
                continue;
            if (!p->wateringTimerInitialized)
                continue;

            uint32_t intervalSeconds = (uint32_t)p->wateringFrequency * 3600UL;
            uint32_t t0 = p->wateringStartTime;

            if (currentSeconds < t0)
                continue;

            uint32_t boundary = ComputeCurrentBoundary(p, currentSeconds);

            /* Граница должна быть не раньше следующей запланированной,
             * иначе этот срок уже был обработан (или пропущен после рестарта). */
            if (boundary < ctx.nextWateringTime)
                continue;

            /* Длина ноль — полив заблокирован, даже на один такт. */
            if (p->wateringDuration == 0)
                continue;

            /* Время пришло — запускаем полив */
            ctx.wateringPlantIndex = i;
            ctx.wateringStartTick = HAL_GetTick();
            ctx.wateringDurationMs = (uint32_t)p->wateringDuration * 1000UL;

            /* Следующая граница для этого растения — текущая + интервал */
            ctx.nextWateringTime = boundary + intervalSeconds;

            Valve_Set(true);
            Pump_Set(true);
            Led_Set(true);

            ctx.state = WATERING_STATE_WATERING;
            break;
        }
        break;
    }

    case WATERING_STATE_WATERING:
    {
        Plant_t *p = PlantStore_Get(ctx.wateringPlantIndex);
        if (!p)
        {
            AllOutputs_Off();
            ctx.state = WATERING_STATE_IDLE;
            break;
        }

        uint32_t elapsed = HAL_GetTick() - ctx.wateringStartTick;
        if (elapsed >= ctx.wateringDurationMs)
        {
            Pump_Set(false);
            Valve_Set(false);
            Led_Set(false);

            ctx.state = WATERING_STATE_IDLE;
        }
        break;
    }
    }
}

bool Watering_NeedsTimerInit(const Plant_t *before, const Plant_t *after)
{
    if (!after || !before)
        return false;

    if (!PlantIsActive(after))
        return false;
    if (Plant_GetWateringMode(after) != WATERING_MODE_TIMER)
        return false;
    if (after->wateringFrequency == 0)
        return false;

    /* Never initialized — first activation in TIMER mode */
    if (!after->wateringTimerInitialized)
        return true;

    /* Frequency changed while already in TIMER mode → re-init */
    if (Plant_GetWateringMode(before) == WATERING_MODE_TIMER &&
        before->wateringFrequency != after->wateringFrequency)
        return true;

    /* MOISTURE → TIMER with frequency change → re-init */
    if (Plant_GetWateringMode(before) == WATERING_MODE_MOISTURE &&
        before->wateringFrequency != after->wateringFrequency)
        return true;

    return false;
}

void Watering_StartNow(uint8_t plantIndex)
{
    /* Не перезаписывать активную операцию полива */
    if (ctx.state == WATERING_STATE_WATERING)
        return;

    Plant_t *p = PlantStore_Get(plantIndex);
    if (!p)
        return;

    if (p->wateringDuration == 0)
        return;

    DateTime_t now;
    DS1302_GetTime(&now);

    if (!RTC_IsValid(&now))
        return;

    /* T0 = текущее время (фактический момент первого полива) */
    Watering_StartNowAt(plantIndex, DateTimeToEpochSeconds(&now));
}

/* Запустить полив немедленно, используя t0 как точку отсчёта T0.
 * Фактический момент включения насоса не смещает T0: расписание ведётся
 * строго от переданного t0. Насос включается сразу. */
void Watering_StartNowAt(uint8_t plantIndex, uint32_t t0)
{
    /* Не перезаписывать активную операцию полива */
    if (ctx.state == WATERING_STATE_WATERING)
        return;

    Plant_t *p = PlantStore_Get(plantIndex);
    if (!p)
        return;

    if (p->wateringFrequency == 0 || p->wateringDuration == 0)
        return;

    /* T0 — заданная точка отсчёта (не текущее время, если передано иное). */
    p->wateringStartTime = t0;
    p->wateringTimerInitialized = 1;

    DateTime_t now;
    DS1302_GetTime(&now);

    if (RTC_IsValid(&now))
    {
        uint32_t currentSeconds = DateTimeToEpochSeconds(&now);
        /* Следующая граница после текущего момента относительно T0. */
        ctx.nextWateringTime = ComputeNextFutureBoundary(p, currentSeconds);
    }
    else
    {
        ctx.nextWateringTime = t0;
    }

    ctx.wateringPlantIndex = plantIndex;
    ctx.wateringStartTick = HAL_GetTick();
    ctx.wateringDurationMs = (uint32_t)p->wateringDuration * 1000UL;
    ctx.isInitialized = true;

    Valve_Set(true);
    Pump_Set(true);
    Led_Set(true);

    ctx.state = WATERING_STATE_WATERING;

    PlantStore_SavePlant(plantIndex);
}

void Watering_StartAt(uint8_t plantIndex, uint32_t epochSeconds)
{
    /* Не перезаписывать активную операцию полива */
    if (ctx.state == WATERING_STATE_WATERING)
        return;

    Plant_t *p = PlantStore_Get(plantIndex);
    if (!p)
        return;

    if (p->wateringFrequency == 0)
        return;

    /* T0 — это выбранное пользователем время первого полива. */
    p->wateringStartTime = epochSeconds;
    p->wateringTimerInitialized = 1;

    /* Определяем ближайшую будущую границу относительно текущего времени RTC.
     * Если выбранное время в прошлом — пропускаем его, следующая граница
     * вычисляется по формуле T0 + (k+1)*I. */
    DateTime_t now;
    DS1302_GetTime(&now);

    if (RTC_IsValid(&now))
    {
        uint32_t currentSeconds = DateTimeToEpochSeconds(&now);
        ctx.nextWateringTime = ComputeNextFutureBoundary(p, currentSeconds);
    }
    else
    {
        ctx.nextWateringTime = epochSeconds;
    }

    ctx.isInitialized = true;

    PlantStore_SavePlant(plantIndex);
}

uint32_t Watering_ComputeEpochToday(uint8_t hour, uint8_t min)
{
    DateTime_t now;
    DS1302_GetTime(&now);

    if (!RTC_IsValid(&now))
        return 0;

    now.hour = hour;
    now.min = min;
    now.sec = 0;

    return DateTimeToEpochSeconds(&now);
}
