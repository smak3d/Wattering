/*
 * test_plant_store.c — изолированный хост-тест модуля plant_store.
 *
 *   gcc -std=c11 -ICore/Inc \
 *       -IDrivers/STM32F1xx_HAL_Driver/Inc \
 *       -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy \
 *       -IDrivers/CMSIS/Device/ST/STM32F1xx/Include \
 *       -IDrivers/CMSIS/Include \
 *       -DSTM32F103xB -DUSE_HAL_DRIVER \
 *       -D'FLASH_COPY_FROM(d,s,n)=flash_copy_from(d,s,n)' \
 *       test/test_plant_store.c Core/Src/plant_store.c Core/Src/flash.c -o test_plant_store
 */

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "flash.h"
#include "plant_store.h"

/* ========================================================================
 *  Эмуляция железа для хост-теста.
 * ======================================================================== */

#define FLASH_SIZE (64UL * 1024UL)
#define FLASH_ADDR_BASE 0x08000000UL
#define FLASH_ADDR_END 0x08010000UL

static uint8_t g_flash[FLASH_SIZE];

static CRC_TypeDef g_crc_regs;
CRC_HandleTypeDef hcrc;

static void flash_reset(void)
{
    memset(g_flash, 0xFF, sizeof(g_flash));
    memset(&g_crc_regs, 0, sizeof(g_crc_regs));
    hcrc.Instance = &g_crc_regs;
}

/* Перехват чтения Flash вместо plain memcpy из flash.c. */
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
HAL_StatusTypeDef HAL_FLASH_Unlock(void) { return HAL_OK; }
HAL_StatusTypeDef HAL_FLASH_Lock(void) { return HAL_OK; }
HAL_StatusTypeDef HAL_FLASH_Program(uint32_t TypeProgram, uint32_t Address, uint64_t Data)
{
    (void)TypeProgram;
    if (Address < FLASH_ADDR_BASE || Address >= FLASH_ADDR_END || (Address & 3U) != 0U)
        return HAL_ERROR;
    *(uint32_t *)(g_flash + (Address - FLASH_ADDR_BASE)) = (uint32_t)Data;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_FLASHEx_Erase(FLASH_EraseInitTypeDef *init, uint32_t *PageError)
{
    uint32_t i;
    for (i = 0; i < init->NbPages; i++) {
        uint32_t pa = init->PageAddress + i * FLASH_PAGE_SIZE;
        if (pa < FLASH_ADDR_BASE || pa + FLASH_PAGE_SIZE > FLASH_ADDR_END) {
            if (PageError) *PageError = pa;
            return HAL_ERROR;
        }
        memset(g_flash + (pa - FLASH_ADDR_BASE), 0xFF, FLASH_PAGE_SIZE);
    }
    return HAL_OK;
}

/* STM32-совместимый CRC32. */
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
    strncpy(p.name, name, sizeof(p.name) - 1);
    p.name[sizeof(p.name) - 1] = '\0';
    return p;
}

static int g_run = 0, g_failed = 0;

#define CHECK_TRUE(expr, msg) do { \
    g_run++; \
    if (!(expr)) { g_failed++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } \
    else { printf("PASS: %s\n", msg); } \
} while (0)

#define CHECK_EQ(expected, actual, msg) do { \
    g_run++; \
    if ((long)(expected) != (long)(actual)) { \
        g_failed++; printf("FAIL: %s (line %d): expected %ld, got %ld\n", msg, __LINE__, \
                           (long)(expected), (long)(actual)); \
    } else { printf("PASS: %s\n", msg); } \
} while (0)

#define CHECK_STREQ(expected, actual, msg) do { \
    g_run++; \
    if (strcmp((expected), (actual)) != 0) { \
        g_failed++; printf("FAIL: %s (line %d): expected \"%s\", got \"%s\"\n", msg, __LINE__, \
                           (expected), (actual)); \
    } else { printf("PASS: %s\n", msg); } \
} while (0)

static void test_empty_flash(void)
{
    printf("--- empty flash ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация");
    CHECK_EQ(0, PlantStore_GetCount(), "нулевое количество после пустой Flash");
}

static void test_add_one(void)
{
    printf("--- add one ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация");
    Plant_t p = make_plant("Tomato");
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Add(&p), "добавление растения");
    CHECK_EQ(1, PlantStore_GetCount(), "количество после добавления");
    Plant_t *got = PlantStore_Get(0);
    CHECK_TRUE(got != NULL, "указатель не NULL");
    CHECK_STREQ("Tomato", got->name, "имя");
}

static void test_add_several(void)
{
    printf("--- add several ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация");
    Plant_t a = make_plant("A");
    Plant_t b = make_plant("B");
    Plant_t c = make_plant("C");
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Add(&a), "add A");
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Add(&b), "add B");
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Add(&c), "add C");
    CHECK_EQ(3, PlantStore_GetCount(), "три растения");
    CHECK_STREQ("A", PlantStore_Get(0)->name, "индекс 0");
    CHECK_STREQ("B", PlantStore_Get(1)->name, "индекс 1");
    CHECK_STREQ("C", PlantStore_Get(2)->name, "индекс 2");
}

static void test_add_full(void)
{
    printf("--- add full ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация");
    for (uint32_t i = 0; i < PLANT_STORE_CAPACITY; i++) {
        char name[8];
        snprintf(name, sizeof(name), "P%lu", (unsigned long)i);
        Plant_t p = make_plant(name);
        CHECK_EQ(PLANT_STORE_OK, PlantStore_Add(&p), "добавление пока не полно");
    }
    CHECK_EQ(PLANT_STORE_CAPACITY, PlantStore_GetCount(), "collection full");
    Plant_t extra = make_plant("Extra");
    CHECK_EQ(PLANT_STORE_ERR_FULL, PlantStore_Add(&extra), "переполнение отклоняется");
    CHECK_EQ(PLANT_STORE_CAPACITY, PlantStore_GetCount(), "количество не выросло");
}

static void test_get_invalid_index(void)
{
    printf("--- get invalid index ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация");
    CHECK_TRUE(PlantStore_Get(0) == NULL, "пустой магазин: индекс 0");
    Plant_t p = make_plant("Solo");
    PlantStore_Add(&p);
    CHECK_TRUE(PlantStore_Get(1) == NULL, "индекс за пределами");
    CHECK_TRUE(PlantStore_Get(PLANT_STORE_CAPACITY) == NULL, "индекс >= CAPACITY");
    CHECK_TRUE(PlantStore_Get(255) == NULL, "индекс 255");
}

static void test_get_returns_real_instance(void)
{
    printf("--- get returns real instance ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация");
    Plant_t p = make_plant("EditMe");
    PlantStore_Add(&p);
    Plant_t *got = PlantStore_Get(0);
    CHECK_TRUE(got != NULL, "указатель получен");
    got->targetPH = 7.5f;
    got->flags |= PLANT_FLAG_IS_ACTIVE;
    Plant_t *again = PlantStore_Get(0);
    CHECK_EQ(7.5f, again->targetPH, "изменение через указатель видно");
    CHECK_TRUE(PlantGetFlag(again, PLANT_FLAG_IS_ACTIVE), "флаг через указатель виден");
    /* тот же адрес — нет копирования */
    CHECK_TRUE(got == again, "повторный Get возвращает тот же адрес");
}

static void test_delete(void)
{
    printf("--- delete ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация");
    Plant_t first = make_plant("First");
    Plant_t middle = make_plant("Middle");
    Plant_t last = make_plant("Last");
    PlantStore_Add(&first);
    PlantStore_Add(&middle);
    PlantStore_Add(&last);
    CHECK_EQ(3, PlantStore_GetCount(), "три до удаления");

    /* удаление первого */
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Delete(0), "удалить первый");
    CHECK_EQ(2, PlantStore_GetCount(), "двое после удаления первого");
    CHECK_STREQ("Middle", PlantStore_Get(0)->name, "сдвиг после удаления первого");
    CHECK_STREQ("Last", PlantStore_Get(1)->name, "хвост после удаления первого");

    /* удаление последнего */
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Delete(1), "удалить последний");
    CHECK_EQ(1, PlantStore_GetCount(), "одно после удаления последнего");
    CHECK_STREQ("Middle", PlantStore_Get(0)->name, "остался средний");

    /* удаление из одного элемента */
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Delete(0), "удалить последний оставшийся");
    CHECK_EQ(0, PlantStore_GetCount(), "ноль после удаления из одного");

    CHECK_EQ(PLANT_STORE_ERR_INVALID_INDEX, PlantStore_Delete(0), "удаление из пустого");
}

static void test_save_load_cycle(void)
{
    printf("--- save/load cycle ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация 1");
    Plant_t alpha = make_plant("Alpha");
    Plant_t beta = make_plant("Beta");
    alpha.targetPH = 6.5f;
    beta.targetPH = 8.0f;
    beta.wateringDuration = 30;
    PlantStore_Add(&alpha);
    PlantStore_Add(&beta);
    Plant_t *p = PlantStore_Get(1);
    p->targetPH = 8.0f;
    p->wateringDuration = 30;
    CHECK_TRUE(PlantStore_Save(), "сохранение");

    /* повторная инициализация — загрузка из того же буфера Flash (не сбрасываем) */
    CHECK_TRUE(PlantStore_Init(), "инициализация 2 (загрузка)");
    CHECK_EQ(2, PlantStore_GetCount(), "количество после загрузки");
    CHECK_STREQ("Alpha", PlantStore_Get(0)->name, "растение 0 после загрузки");
    CHECK_STREQ("Beta", PlantStore_Get(1)->name, "растение 1 после загрузки");
    CHECK_EQ(8.0f, PlantStore_Get(1)->targetPH, "targetPH после загрузки");
    CHECK_EQ(30, PlantStore_Get(1)->wateringDuration, "wateringDuration после загрузки");
}

static void test_null_pointers(void)
{
    printf("--- null pointers ---\n");
    flash_reset();
    CHECK_TRUE(PlantStore_Init(), "инициализация");
    CHECK_EQ(PLANT_STORE_ERR_NULL, PlantStore_Add((Plant_t *)NULL), "NULL в Add");
    CHECK_TRUE(PlantStore_Get(0) == NULL, "Get пустого");
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    test_empty_flash();
    test_add_one();
    test_add_several();
    test_add_full();
    test_get_invalid_index();
    test_get_returns_real_instance();
    test_delete();
    test_save_load_cycle();
    test_null_pointers();

    printf("\n%d checks, %d failed\n", g_run, g_failed);
    return g_failed ? 1 : 0;
}
