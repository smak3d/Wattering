#include "ds1302.h"

// === Вспомогательные макросы ===
#define DS1302_SCLK_HIGH() HAL_GPIO_WritePin(DS1302_SCLK_PORT, DS1302_SCLK_PIN, GPIO_PIN_SET)
#define DS1302_SCLK_LOW()  HAL_GPIO_WritePin(DS1302_SCLK_PORT, DS1302_SCLK_PIN, GPIO_PIN_RESET)

#define DS1302_CE_HIGH()   HAL_GPIO_WritePin(DS1302_CE_PORT, DS1302_CE_PIN, GPIO_PIN_SET)
#define DS1302_CE_LOW()    HAL_GPIO_WritePin(DS1302_CE_PORT, DS1302_CE_PIN, GPIO_PIN_RESET)

static void DS1302_IO_Write(int state) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DS1302_IO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DS1302_IO_PORT, &GPIO_InitStruct);

    HAL_GPIO_WritePin(DS1302_IO_PORT, DS1302_IO_PIN, state ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static int DS1302_IO_Read(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DS1302_IO_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(DS1302_IO_PORT, &GPIO_InitStruct);

    return HAL_GPIO_ReadPin(DS1302_IO_PORT, DS1302_IO_PIN);
}

// === Передача байта ===
static void DS1302_WriteByte(uint8_t data) {
    for (int i = 0; i < 8; i++) {
        DS1302_IO_Write(data & 0x01);
        HAL_Delay(1);
        DS1302_SCLK_HIGH();
        HAL_Delay(1);
        DS1302_SCLK_LOW();
        data >>= 1;
    }
}

// === Чтение байта ===
static uint8_t DS1302_ReadByte(void) {
    uint8_t value = 0;
    for (int i = 0; i < 8; i++) {
        if (DS1302_IO_Read()) value |= (1 << i);
        HAL_Delay(1);
        DS1302_SCLK_HIGH();
        HAL_Delay(1);
        DS1302_SCLK_LOW();
    }
    return value;
}

// === API ===
void DS1302_Init(void) {
    // Настройка пинов SCLK и CE как выходы
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = DS1302_SCLK_PIN | DS1302_CE_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(DS1302_SCLK_PORT, &GPIO_InitStruct);

    DS1302_CE_LOW();
    DS1302_SCLK_LOW();
}

static uint8_t bin2bcd(uint8_t val)
{
	return (val%10)|((val/10)<<4);
}

static uint8_t bcd2bin(uint8_t val)
{
	return (val&0x0F)+((val>>4)*10);
}

void DS1302_WriteReg(uint8_t reg, uint8_t val) {
    DS1302_CE_HIGH();
    HAL_Delay(1);
    DS1302_WriteByte(reg);
    DS1302_WriteByte(val);
    HAL_Delay(1);
    DS1302_CE_LOW();
}

uint8_t DS1302_ReadReg(uint8_t reg) {
    uint8_t val;
    DS1302_CE_HIGH();
    HAL_Delay(1);
    DS1302_WriteByte(reg | 0x01); // бит R/W
    val = DS1302_ReadByte();
    HAL_Delay(1);
    DS1302_CE_LOW();
    return val;
}

void DS1302_StoreByte(uint8_t addr, uint8_t data) {
    if (addr > 30) return;
    DS1302_WriteReg(DS1302_RAM_BASE + (addr << 1), data);
}

uint8_t DS1302_RecallByte(uint8_t addr) {
    if (addr > 30) return 0;
    return DS1302_ReadReg(DS1302_RAM_BASE + (addr << 1) + 1);
}

void DS1302_SetTime(DateTime_t *dt) {
    DS1302_WriteReg(DS1302_SECONDS, bin2bcd(dt->sec));
    DS1302_WriteReg(DS1302_MINUTES, bin2bcd(dt->min));
    DS1302_WriteReg(DS1302_HOURS,   bin2bcd(dt->hour));
    DS1302_WriteReg(DS1302_DATE,    bin2bcd(dt->date));
    DS1302_WriteReg(DS1302_MONTH,   bin2bcd(dt->month));
    DS1302_WriteReg(DS1302_DAY,     bin2bcd(dt->weekday));
    DS1302_WriteReg(DS1302_YEAR,    bin2bcd(dt->year));
}

void DS1302_GetTime(DateTime_t *dt) {
    dt->sec     = bcd2bin(DS1302_ReadReg(DS1302_SECONDS));
    dt->min     = bcd2bin(DS1302_ReadReg(DS1302_MINUTES));
    dt->hour    = bcd2bin(DS1302_ReadReg(DS1302_HOURS));
    dt->date    = bcd2bin(DS1302_ReadReg(DS1302_DATE));
    dt->month   = bcd2bin(DS1302_ReadReg(DS1302_MONTH));
    dt->weekday = bcd2bin(DS1302_ReadReg(DS1302_DAY));
    dt->year    = bcd2bin(DS1302_ReadReg(DS1302_YEAR));
}

uint8_t DS1302_IsTimeValid(void)
{
	return (DS1302_RecallByte(DS1302_FLAG_ADDR) == DS1302_FLAG_VALUE);
}

void DS1302_SetTimeValid(void)
{
	DS1302_StoreByte(DS1302_FLAG_ADDR, DS1302_FLAG_VALUE);
}

void DS1302_ClockHalt(uint8_t halt)
{
    uint8_t sec = DS1302_ReadReg(0x81); // читаем регистр секунд (чтение = 0x81)

    sec &= 0x7F;

    if(halt)
    {
        sec |= 0x80; // ставим бит CH (остановить)
    }
    else
    {
        sec &= ~0x80; // сбрасываем бит CH (запустить)
    }

    DS1302_WriteReg(0x80, sec); // пишем обратно (запись = 0x80)
}

void DS1302_ConfigureTime(DateTime_t *dt)
{
    DS1302_WriteReg(DS1302_WP, 0X00);
    DS1302_ClockHalt(STOP);
    DS1302_SetTime(dt);
    DS1302_ClockHalt(START);
    DateTime_t verify;
    DS1302_GetTime(&verify);

    if (memcmp(dt, &verify, sizeof(DateTime_t)) == 0)
    {
        DS1302_SetTimeValid();
    }

}
