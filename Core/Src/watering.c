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

/* ===================== Внутреннее состояние ==================== */

static WateringState_t  s_state           = WATERING_STATE_IDLE;
static uint32_t         s_wateringStartTick = 0;
static uint8_t          s_wateringPlantIndex = 0;
static uint32_t         s_lastCheckTick = 0;
static uint32_t         s_lastFiredBoundary = 0;
static uint8_t          s_lastFiredPlantIndex = 0;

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

    s_state = WATERING_STATE_IDLE;
    s_wateringStartTick = 0;
    s_wateringPlantIndex = 0;
    s_lastFiredBoundary = 0;
    s_lastFiredPlantIndex = 0;
}

void Watering_Update(void)
{
    switch (s_state)
    {
    case WATERING_STATE_IDLE:
    {
        uint32_t nowTick = HAL_GetTick();
        if (nowTick - s_lastCheckTick < 1000U)
            break;
        s_lastCheckTick = nowTick;

        DateTime_t now;
        DS1302_GetTime(&now);

        if (!RTC_IsValid(&now))
            break;

        uint32_t currentSeconds = DateTimeToEpochSeconds(&now);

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

            uint32_t intervalSeconds = (uint32_t)p->wateringFrequency * 3600UL;
            uint32_t t0 = p->wateringLastTime;

            /* Если текущее время ещё не наступило точка отсчёта — ждём */
            if (currentSeconds < t0)
                continue;

            /* Количество полностью прошедших интервалов с T0 */
            uint32_t k = (currentSeconds - t0) / intervalSeconds;

            /* Граница, на которую уже должен был наступить (или наступила) полив */
            uint32_t currentBoundary = t0 + k * intervalSeconds;

            /* Не запускать повторно один и тот же срок для одного растения */
            if (s_lastFiredPlantIndex == i && currentBoundary == s_lastFiredBoundary)
                continue;

            /* Время пришло или прошло — запускаем полив */
            s_wateringPlantIndex = i;
            s_wateringStartTick = HAL_GetTick();
            s_lastFiredPlantIndex = i;
            s_lastFiredBoundary = currentBoundary;

            Valve_Set(true);
            Pump_Set(true);
            Led_Set(true);

            s_state = WATERING_STATE_WATERING;
            break;
        }
        break;
    }

    case WATERING_STATE_WATERING:
    {
        Plant_t *p = PlantStore_Get(s_wateringPlantIndex);
        if (!p)
        {
            AllOutputs_Off();
            s_state = WATERING_STATE_IDLE;
            break;
        }

        uint32_t elapsed = HAL_GetTick() - s_wateringStartTick;
        if (elapsed >= (uint32_t)p->wateringDuration * 1000UL)
        {
            Pump_Set(false);
            Valve_Set(false);
            Led_Set(false);

            s_state = WATERING_STATE_IDLE;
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
    Plant_t *p = PlantStore_Get(plantIndex);
    if (!p)
        return;

    DateTime_t now;
    DS1302_GetTime(&now);

    if (!RTC_IsValid(&now))
        return;

    uint32_t currentSeconds = DateTimeToEpochSeconds(&now);

    p->wateringLastTime = currentSeconds;
    p->wateringTimerInitialized = 1;

    s_wateringPlantIndex = plantIndex;
    s_wateringStartTick = HAL_GetTick();
    s_lastFiredPlantIndex = plantIndex;
    s_lastFiredBoundary = currentSeconds;

    Valve_Set(true);
    Pump_Set(true);
    Led_Set(true);

    s_state = WATERING_STATE_WATERING;

    PlantStore_Save();
}

void Watering_StartAt(uint8_t plantIndex, uint32_t epochSeconds)
{
    Plant_t *p = PlantStore_Get(plantIndex);
    if (!p)
        return;

    if (p->wateringFrequency == 0)
        return;

    /* T0 — это выбранное пользователем время первого полива.
     * Следующие границы считаются как T0 + k * interval. */
    p->wateringLastTime = epochSeconds;
    p->wateringTimerInitialized = 1;

    PlantStore_Save();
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
