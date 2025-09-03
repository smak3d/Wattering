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

void DS1302_SetTime(time_t t) {
    struct tm *tm_info = localtime(&t);
    DS1302_WriteReg(DS1302_SECONDS, (tm_info->tm_sec % 10) | ((tm_info->tm_sec / 10) << 4));
    DS1302_WriteReg(DS1302_MINUTES, (tm_info->tm_min % 10) | ((tm_info->tm_min / 10) << 4));
    DS1302_WriteReg(DS1302_HOURS,   (tm_info->tm_hour % 10) | ((tm_info->tm_hour / 10) << 4));
    DS1302_WriteReg(DS1302_DATE,    (tm_info->tm_mday % 10) | ((tm_info->tm_mday / 10) << 4));
    DS1302_WriteReg(DS1302_MONTH,   ((tm_info->tm_mon + 1) % 10) | (((tm_info->tm_mon + 1) / 10) << 4));
    DS1302_WriteReg(DS1302_DAY,     tm_info->tm_wday + 1);
    DS1302_WriteReg(DS1302_YEAR,    ((tm_info->tm_year - 100) % 10) | (((tm_info->tm_year - 100) / 10) << 4));
}

time_t DS1302_GetTime(void) {
    uint8_t regs[7];
    struct tm tm_info = {0};

    DS1302_CE_HIGH();
    HAL_Delay(1);
    DS1302_WriteByte(DS1302_CLOCK_BURST | 0x01);
    for (int i = 0; i < 7; i++) regs[i] = DS1302_ReadByte();
    DS1302_CE_LOW();

    tm_info.tm_sec  = (regs[0] & 0x0F) + ((regs[0] >> 4) * 10);
    tm_info.tm_min  = (regs[1] & 0x0F) + ((regs[1] >> 4) * 10);
    tm_info.tm_hour = (regs[2] & 0x0F) + ((regs[2] >> 4) * 10);
    tm_info.tm_mday = (regs[3] & 0x0F) + ((regs[3] >> 4) * 10);
    tm_info.tm_mon  = (regs[4] & 0x0F) + ((regs[4] >> 4) * 10) - 1;
    tm_info.tm_year = (regs[6] & 0x0F) + ((regs[6] >> 4) * 10) + 100;

    return mktime(&tm_info);
}
