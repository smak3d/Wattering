#ifndef DS1302_H
#define DS1302_H

#include "stm32f1xx_hal.h"
#include <time.h>

// ==== Пины для DS1302 (настраивай под свой проект) ====
#define DS1302_SCLK_PORT   GPIOA
#define DS1302_SCLK_PIN    GPIO_PIN_1

#define DS1302_IO_PORT     GPIOA
#define DS1302_IO_PIN      GPIO_PIN_2

#define DS1302_CE_PORT     GPIOA
#define DS1302_CE_PIN      GPIO_PIN_0

// ==== Команды ====
enum {
    DS1302_SECONDS = 0x80,
    DS1302_MINUTES = 0x82,
    DS1302_HOURS   = 0x84,
    DS1302_DATE    = 0x86,
    DS1302_MONTH   = 0x88,
    DS1302_DAY     = 0x8A,
    DS1302_YEAR    = 0x8C,
    DS1302_WP      = 0x8E,
    DS1302_CHARGE  = 0x90,
    DS1302_CLOCK_BURST = 0xBE,
    DS1302_RAM_BASE    = 0xC0
};

// ==== Функции ====
void DS1302_Init(void);

void DS1302_SetTime(time_t t);
time_t DS1302_GetTime(void);

void DS1302_WriteReg(uint8_t reg, uint8_t val);
uint8_t DS1302_ReadReg(uint8_t reg);

void DS1302_StoreByte(uint8_t addr, uint8_t data);
uint8_t DS1302_RecallByte(uint8_t addr);

#endif
