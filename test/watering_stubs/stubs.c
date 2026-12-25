#include "stm32f1xx_hal.h"
#include "ds1302.h"
#include "plant_store.h"
#include "plant.h"
#include <stdio.h>
#include <string.h>

/* ---------- GPIO stub state ---------- */
static GPIO_PinState g_pump = GPIO_PIN_RESET;
static GPIO_PinState g_valve = GPIO_PIN_RESET;
static GPIO_PinState g_led = GPIO_PIN_RESET;

HAL_StatusTypeDef HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState)
{
    (void)GPIOx;
    if (GPIO_Pin == GPIO_PIN_3)   g_pump   = PinState;
    if (GPIO_Pin == GPIO_PIN_4)   g_valve  = PinState;
    if (GPIO_Pin == GPIO_PIN_13)  g_led    = PinState;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_GPIO_Init(GPIO_TypeDef *GPIOx, GPIO_InitTypeDef *GPIO_Init)
{
    (void)GPIOx; (void)GPIO_Init;
    return HAL_OK;
}

static uint32_t g_tick = 0;
uint32_t HAL_GetTick(void) { return g_tick; }

/* ---------- RTC stub ---------- */
static DateTime_t g_now = {0};
static bool g_rtc_valid = true;

void DS1302_GetTime(DateTime_t *t) { *t = g_now; }
uint8_t DS1302_IsTimeValid(void) { return g_rtc_valid ? 1 : 0; }

/* ---------- Plant store stub ---------- */
#define STUB_MAX_PLANTS 8
static Plant_t g_plants[STUB_MAX_PLANTS];
static uint8_t g_count = 0;

Plant_t *PlantStore_Get(uint8_t index)
{
    if (index >= g_count) return NULL;
    return &g_plants[index];
}
uint8_t PlantStore_GetCount(void) { return g_count; }
bool PlantStore_SavePlant(uint8_t index)
{
    (void)index;
    return true;
}

bool PlantIsActive(const Plant_t *p) { return p ? (p->flags & PLANT_FLAG_IS_ACTIVE) : false; }

/* ---------- Test controls ---------- */
void stub_set_time(uint8_t year, uint8_t month, uint8_t date,
                   uint8_t hour, uint8_t min, uint8_t sec)
{
    g_now.year = year; g_now.month = month; g_now.date = date;
    g_now.hour = hour; g_now.min = min; g_now.sec = sec; g_now.weekday = 0;
}
void stub_set_tick(uint32_t t) { g_tick = t; }
void stub_set_rtc_valid(bool v) { g_rtc_valid = v; }
void stub_set_plant(uint8_t index, const Plant_t *p)
{
    if (index >= STUB_MAX_PLANTS) return;
    g_plants[index] = *p;
    if (index >= g_count) g_count = (uint8_t)(index + 1);
}
void stub_reset(void)
{
    g_pump = GPIO_PIN_RESET; g_valve = GPIO_PIN_RESET; g_led = GPIO_PIN_RESET;
    g_tick = 0;
    g_now = (DateTime_t){0};
    g_rtc_valid = true;
    g_count = 0;
    memset(g_plants, 0, sizeof(g_plants));
}
bool stub_outputs_on(void)
{
    /* LED is active-low: LED_ON == GPIO_PIN_RESET (0) */
    return g_pump == GPIO_PIN_SET && g_valve == GPIO_PIN_SET && g_led == GPIO_PIN_RESET;
}
bool stub_outputs_off(void)
{
    return g_pump == GPIO_PIN_RESET && g_valve == GPIO_PIN_RESET && g_led == GPIO_PIN_SET;
}
