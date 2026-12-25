#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "flash.h"

/* ========================================================================
 *  Эмуляция железа для хост-теста (STM32 не подключён).
 *  Заменяет реальные HAL-функции и Flash-память буфером в ОЗУ.
 * ======================================================================== */

#define FLASH_SIZE (64UL * 1024UL)
#define FLASH_ADDR_BASE 0x08000000UL
#define FLASH_ADDR_END 0x08010000UL

static uint8_t g_flash[FLASH_SIZE];
static bool g_unlocked = false;
static int g_program_fail_remaining = 0;
static int g_erase_fail_remaining = 0;
static int g_unlock_fail_remaining = 0;

static CRC_TypeDef g_crc_regs;
CRC_HandleTypeDef hcrc;

static void flash_reset(void)
{
    memset(g_flash, 0xFF, sizeof(g_flash));
    g_unlocked = false;
    g_program_fail_remaining = 0;
    g_erase_fail_remaining = 0;
    g_unlock_fail_remaining = 0;
    memset(&g_crc_regs, 0, sizeof(g_crc_regs));
    hcrc.Instance = &g_crc_regs;
}

/* Перехват чтения Flash: подменяет FLASH_COPY_FROM из flash.c. */
void *flash_copy_from(void *dest, const void *src, size_t n)
{
    uintptr_t s = (uintptr_t)src;
    if (s >= FLASH_ADDR_BASE && s < FLASH_ADDR_END && s + n <= FLASH_ADDR_END) {
        memcpy(dest, g_flash + (s - FLASH_ADDR_BASE), n);
        return dest;
    }
    return memcpy(dest, src, n);
}

/* ---------- HAL stubs ---------- */
HAL_StatusTypeDef HAL_FLASH_Unlock(void)
{
    if (g_unlock_fail_remaining-- > 0)
        return HAL_ERROR;
    g_unlocked = true;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_FLASH_Lock(void)
{
    g_unlocked = false;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_FLASH_Program(uint32_t TypeProgram, uint32_t Address, uint64_t Data)
{
    (void)TypeProgram;
    if (!g_unlocked)
        return HAL_ERROR;
    if (g_program_fail_remaining-- > 0)
        return HAL_ERROR;
    if (Address < FLASH_ADDR_BASE || Address >= FLASH_ADDR_END || (Address & 3U) != 0U)
        return HAL_ERROR;
    *(uint32_t *)(g_flash + (Address - FLASH_ADDR_BASE)) = (uint32_t)Data;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_FLASHEx_Erase(FLASH_EraseInitTypeDef *init, uint32_t *PageError)
{
    uint32_t i;
    if (!g_unlocked)
        return HAL_ERROR;
    if (g_erase_fail_remaining-- > 0) {
        if (PageError)
            *PageError = init->PageAddress;
        return HAL_ERROR;
    }
    for (i = 0; i < init->NbPages; i++) {
        uint32_t pa = init->PageAddress + i * FLASH_PAGE_SIZE;
        if (pa < FLASH_ADDR_BASE || pa + FLASH_PAGE_SIZE > FLASH_ADDR_END) {
            if (PageError)
                *PageError = pa;
            return HAL_ERROR;
        }
        memset(g_flash + (pa - FLASH_ADDR_BASE), 0xFF, FLASH_PAGE_SIZE);
    }
    return HAL_OK;
}

/* STM32-совместимый CRC32 (poly 0x04C11DB7, init 0xFFFFFFFF, без отражения). */
static uint32_t crc32_stm32(const uint32_t *buf, uint32_t words)
{
    uint32_t crc = 0xFFFFFFFFUL;
    uint32_t i, b;
    for (i = 0; i < words; i++) {
        crc ^= buf[i];
        for (b = 0; b < 32; b++) {
            if (crc & 0x80000000UL)
                crc = (crc << 1) ^ 0x04C11DB7UL;
            else
                crc <<= 1;
        }
    }
    return crc;
}

uint32_t HAL_CRC_Calculate(CRC_HandleTypeDef *hcrc, uint32_t pBuffer[], uint32_t BufferLength)
{
    (void)hcrc;
    return crc32_stm32(pBuffer, BufferLength);
}

/* ---------- helpers ---------- */
static bool read_raw_plant(uint8_t index, PlantRecord_t *rec)
{
    uint32_t page = FlashGetPlantPageAddress(index);
    memcpy(rec, g_flash + (page - FLASH_ADDR_BASE), sizeof(PlantRecord_t));
    return true;
}

static Plant_t make_plant(const char *name)
{
    Plant_t p;
    memset(&p, 0, sizeof(p));
    p.targetPH = 6.5f;
    p.targetEC = 1.2f;
    p.flags = 0;
    p.targetMoisture = 60;
    p.wateringDuration = 10;
    p.wateringFrequency = 2;
    p.lightStart = 6;
    p.lightEnd = 22;
    p.minTemp = 18;
    p.maxTemp = 28;
    p.aerationDuration = 5;
    p.aerationFrequency = 1;
    p.targetMinTemp = 20;
    p.targetMaxTemp = 25;
    p.sterilizationDuration = 0;
    p.sterilizationFrequency = 0;
    strncpy(p.name, name, sizeof(p.name) - 1);
    p.name[sizeof(p.name) - 1] = '\0';
    return p;
}

/* ---------- assertions ---------- */
static int g_run = 0, g_failed = 0;

#define CHECK_TRUE(expr, msg) do { \
    g_run++; \
    if (!(expr)) { g_failed++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } \
    else { printf("PASS: %s\n", msg); } \
} while (0)

#define CHECK_EQ(expected, actual, msg) do { \
    g_run++; \
    if ((expected) != (actual)) { \
        g_failed++; printf("FAIL: %s (line %d): expected %lu, got %lu\n", msg, __LINE__, \
                           (unsigned long)(expected), (unsigned long)(actual)); \
    } else { printf("PASS: %s\n", msg); } \
} while (0)

#define CHECK_STREQ(expected, actual, msg) do { \
    g_run++; \
    if (strcmp((expected), (actual)) != 0) { \
        g_failed++; printf("FAIL: %s (line %d): expected \"%s\", got \"%s\"\n", msg, __LINE__, \
                           (expected), (actual)); \
    } else { printf("PASS: %s\n", msg); } \
} while (0)

static void test_read_erased_page(void)
{
    printf("--- read erased page ---\n");
    flash_reset();
    Plant_t p;
    CHECK_TRUE(!FlashReadPlant(0, &p), "чтение стираной страницы: не найдено");
}

static void test_write_read_plant(void)
{
    printf("--- write/read plant ---\n");
    flash_reset();
    Plant_t src = make_plant("Tomato");
    Plant_t out;
    PlantRecord_t rec;
    CHECK_TRUE(FlashWritePlant(0, &src), "запись растения 0");
    CHECK_TRUE(FlashReadPlant(0, &out), "чтение растения 0");
    CHECK_EQ(src.targetPH, out.targetPH, "targetPH");
    CHECK_EQ(src.targetEC, out.targetEC, "targetEC");
    CHECK_EQ(src.flags, out.flags, "flags");
    CHECK_EQ(src.targetMoisture, out.targetMoisture, "targetMoisture");
    CHECK_STREQ(src.name, out.name, "name");
    read_raw_plant(0, &rec);
    CHECK_EQ(rec.magic, PLANT_MAGIC, "хранится magic");
    CHECK_TRUE(rec.version >= 1U, "версия >= 1");
}

static void test_write_sets_layout_version(void)
{
    printf("--- layout version ---\n");
    flash_reset();
    PlantRecord_t rec;
    Plant_t src = make_plant("A");
    FlashWritePlant(0, &src);
    read_raw_plant(0, &rec);
    CHECK_EQ(PLANT_DATA_VERSION, rec.version, "версия макета Plant_t");

    /* повторная запись сохраняет ту же версию макета */
    src = make_plant("B");
    FlashWritePlant(0, &src);
    read_raw_plant(0, &rec);
    CHECK_EQ(PLANT_DATA_VERSION, rec.version, "версия макета при перезаписи");
}

static void test_delete_plant(void)
{
    printf("--- delete plant ---\n");
    flash_reset();
    Plant_t src = make_plant("Del");
    FlashWritePlant(3, &src);
    Plant_t out;
    CHECK_TRUE(FlashReadPlant(3, &out), "растение 3 записано");
    CHECK_TRUE(FlashDeletePlant(3), "удаление растения 3");
    CHECK_TRUE(!FlashReadPlant(3, &out), "чтение после удаления: не найдено");
}

static void test_invalid_index(void)
{
    printf("--- invalid index ---\n");
    flash_reset();
    Plant_t src = make_plant("X");
    Plant_t out;
    CHECK_TRUE(!FlashWritePlant(STRUCT_COUNT, &src), "индекс >= STRUCT_COUNT отклонён");
    CHECK_TRUE(!FlashWritePlant(255, &src), "индекс 255 отклонён");
    CHECK_TRUE(!FlashReadPlant(STRUCT_COUNT, &out), "чтение индекса >= STRUCT_COUNT");
    CHECK_TRUE(!FlashDeletePlant(STRUCT_COUNT), "удаление индекса >= STRUCT_COUNT");
}

static void test_null_pointers(void)
{
    printf("--- null pointers ---\n");
    flash_reset();
    Plant_t src = make_plant("X");
    CHECK_TRUE(!FlashWritePlant(0, (Plant_t *)NULL), "NULL data отклонён");
    CHECK_TRUE(!FlashReadPlant(0, (Plant_t *)NULL), "NULL out отклонён");
    (void)src;
}

static void test_write_log(void)
{
    printf("--- write/read log ---\n");
    flash_reset();
    AddressRecord_t rec;
    memset(&rec, 0, sizeof(rec));
    rec.magic = LOG_MAGIC;
    rec.version = 7;
    rec.activeMask = 0x3;
    memset(rec.plantVersion, 0, sizeof(rec.plantVersion));
    rec.plantVersion[0] = 1;
    CHECK_TRUE(FlashWriteLog(&rec), "запись лога");
    AddressRecord_t out;
    memset(&out, 0, sizeof(out));
    CHECK_TRUE(FlashReadLog(&out), "чтение лога");
    CHECK_EQ(rec.magic, out.magic, "log magic");
    CHECK_EQ(rec.version, out.version, "log version");
    CHECK_EQ(rec.activeMask, out.activeMask, "log activeMask");
}

static void test_corruption_detected(void)
{
    printf("--- corruption detected ---\n");
    flash_reset();
    Plant_t src = make_plant("Corrupt");
    FlashWritePlant(2, &src);
    uint32_t page = FlashGetPlantPageAddress(2);
    g_flash[(page + 8) - FLASH_ADDR_BASE] ^= 0x01U;
    Plant_t out;
    CHECK_TRUE(!FlashReadPlant(2, &out), "порча данных descuberta по CRC");
}

static void test_erase_then_write(void)
{
    printf("--- erase then write ---\n");
    flash_reset();
    Plant_t old = make_plant("Old");
    FlashWritePlant(1, &old);
    CHECK_TRUE(FlashDeletePlant(1), "стирание");
    Plant_t out;
    CHECK_TRUE(!FlashReadPlant(1, &out), "после стирания пусто");
    Plant_t neu = make_plant("New");
    CHECK_TRUE(FlashWritePlant(1, &neu), "запись после стирания");
    CHECK_TRUE(FlashReadPlant(1, &out), "чтение после повторной записи");
}

static void test_failure_injection_unlock(void)
{
    printf("--- failure: unlock error ---\n");
    flash_reset();
    g_unlock_fail_remaining = 1;
    Plant_t src = make_plant("Fail");
    CHECK_TRUE(!FlashWritePlant(0, &src), "ошибка разблокировки -> не успех");
    CHECK_TRUE(!g_unlocked, "Flash остаётся залокирован после ошибки");
}

static void test_failure_injection_program(void)
{
    printf("--- failure: program error ---\n");
    flash_reset();
    g_program_fail_remaining = 1;
    Plant_t src = make_plant("Fail");
    CHECK_TRUE(!FlashWritePlant(0, &src), "ошибка программирования -> не успех");
    g_program_fail_remaining = 0;
    Plant_t retry = make_plant("Retry");
    CHECK_TRUE(FlashWritePlant(0, &retry), "повтор после неудачи успешен");
}

static void test_failure_injection_erase(void)
{
    printf("--- failure: erase error ---\n");
    flash_reset();
    Plant_t base = make_plant("Base");
    FlashWritePlant(0, &base);
    g_erase_fail_remaining = 1;
    Plant_t fail = make_plant("FailErase");
    CHECK_TRUE(!FlashWritePlant(0, &fail), "ошибка стирания -> не успех");
    g_erase_fail_remaining = 0;
    Plant_t retry = make_plant("RetryErase");
    CHECK_TRUE(FlashWritePlant(0, &retry), "повтор после ошибки стирания");
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_read_erased_page();
    test_write_read_plant();
    test_write_sets_layout_version();
    test_delete_plant();
    test_invalid_index();
    test_null_pointers();
    test_write_log();
    test_corruption_detected();
    test_erase_then_write();
    test_failure_injection_unlock();
    test_failure_injection_program();
    test_failure_injection_erase();

    printf("\n%d checks, %d failed\n", g_run, g_failed);
    return g_failed ? 1 : 0;
}
