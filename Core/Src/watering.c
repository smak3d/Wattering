#include "watering.h"
#include "main.h"
#include "plant_store.h"
#include "ds1302.h"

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
#define LED_ON      GPIO_PIN_SET
#define LED_OFF     GPIO_PIN_RESET

/* ===================== Состояния конечного автомата ==================== */

typedef enum {
    WATERING_STATE_IDLE,
    WATERING_STATE_WATERING
} WateringState_t;

/* ===================== Внутреннее состояние ==================== */

static WateringState_t  s_state           = WATERING_STATE_IDLE;
static uint32_t         s_wateringStartTick = 0;
static uint8_t          s_wateringPlantIndex = 0;
static uint32_t         s_lastWateringTime[PLANT_STORE_CAPACITY] = {0};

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

/* Переводит DateTime_t в секунды с 01.01.2000 для сравнения интервалов. */
static uint32_t DateTimeToEpochSeconds(const DateTime_t *dt)
{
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
}

void Watering_Update(void)
{
    switch (s_state)
    {
    case WATERING_STATE_IDLE:
    {
        DateTime_t now;
        DS1302_GetTime(&now);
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

            uint32_t intervalSeconds = (uint32_t)p->wateringFrequency * 3600UL;
            uint32_t last = s_lastWateringTime[i];

            bool due = (last == 0) || ((currentSeconds - last) >= intervalSeconds);
            if (!due)
                continue;

            s_wateringPlantIndex = i;
            s_wateringStartTick = HAL_GetTick();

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

            DateTime_t now;
            DS1302_GetTime(&now);
            s_lastWateringTime[s_wateringPlantIndex] = DateTimeToEpochSeconds(&now);

            s_state = WATERING_STATE_IDLE;
        }
        break;
    }
    }
}
