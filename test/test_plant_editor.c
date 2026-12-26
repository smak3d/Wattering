/*
 * test_plant_editor.c — изолированный тест модуля plant_editor (host-сборка).
 * Новая модель: рабочая копия workPlant, грязность по сравнению со снимком,
 * сохранение и применение только по PlantEditor_Commit().
 *
 *   gcc -Itest -ICore/Inc test/test_plant_editor.c Core/Src/plant_editor.c -o test/test_plant_editor.exe
 */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "plant_editor.h"
#include "I2C_LCD.h"
#include "encoder.h"
#include "ds1302.h"
#include "plant_store.h"
#include "watering.h"

#define NAME_LAST_EDIT_IDX_TEST (PLANT_NAME_MAX_LEN - 2)

/* ---------- stubs ---------- */
static int g_encoder_resets = 0;
void EncoderResetState(void) { g_encoder_resets++; }

static DateTime_t g_editor_now = {0, 0, 0, 1, 12, 0, 0}; /* RTC = 12:00 */
void DS1302_GetTime(DateTime_t *t) { if (t) *t = g_editor_now; }
uint8_t DS1302_IsTimeValid(void) { return 1; }

static Plant_t g_editor_plants[8];
static uint8_t g_editor_count = 0;
static bool g_save_plant_fail = false; /* имитация отказа записи во Flash */
Plant_t *PlantStore_Get(uint8_t index)
{
    if (index >= g_editor_count)
        return NULL;
    return &g_editor_plants[index];
}
uint8_t PlantStore_GetCount(void) { return g_editor_count; }
bool PlantStore_SavePlant(uint8_t index) { (void)index; return !g_save_plant_fail; }

PlantStoreResult_t PlantStore_Add(const Plant_t *plant)
{
    if (!plant) return PLANT_STORE_ERR_NULL;
    if (g_editor_count >= 8) return PLANT_STORE_ERR_FULL;
    g_editor_plants[g_editor_count] = *plant;
    g_editor_count++;
    return PLANT_STORE_OK;
}

PlantStoreResult_t PlantStore_Delete(uint8_t index)
{
    if (index >= g_editor_count) return PLANT_STORE_ERR_INVALID_INDEX;
    for (uint8_t i = index; i + 1 < g_editor_count; i++)
        g_editor_plants[i] = g_editor_plants[i + 1];
    g_editor_count--;
    return PLANT_STORE_OK;
}

static int g_water_start_now = 0;
static int g_water_start_now_at = 0;
static int g_water_start_at = 0;
static int g_water_compute_epoch = 0;
static uint8_t g_water_last_index = 0;
static uint32_t g_water_last_t0 = 0;

void Watering_StartNow(uint8_t plantIndex) { g_water_start_now++; g_water_last_index = plantIndex; }
void Watering_StartNowAt(uint8_t plantIndex, uint32_t t0)
{
    g_water_start_now_at++;
    g_water_last_index = plantIndex;
    g_water_last_t0 = t0;
}
void Watering_StartAt(uint8_t plantIndex, uint32_t epochSeconds) { g_water_start_at++; g_water_last_index = plantIndex; g_water_last_t0 = epochSeconds; }
uint32_t Watering_ComputeEpochToday(uint8_t hour, uint8_t min) { g_water_compute_epoch++; return (uint32_t)hour * 3600UL + (uint32_t)min * 60UL; }

static int g_lcd_clears = 0;
void I2C_LCD_Clear(uint8_t i) { (void)i; g_lcd_clears++; }
void I2C_LCD_SetCursor(uint8_t i, uint8_t c, uint8_t r) { (void)i; (void)c; (void)r; }
void I2C_LCD_WriteString(uint8_t i, char *s) { (void)i; (void)s; }
void I2C_LCD_WriteChar(uint8_t i, char ch) { (void)i; (void)ch; }

bool PlantIsVisible(const Plant_t *p) { (void)p; return true; }
bool PlantIsWorkByTimer(const Plant_t *p) { (void)p; return false; }
bool PlantIsPHControl(const Plant_t *p) { (void)p; return false; }
bool PlantGetFlag(const Plant_t *p, PlantFlags_t flag) { (void)p; (void)flag; return false; }
void PlantSetFlag(Plant_t *p, PlantFlags_t flag, bool enable) { (void)p; (void)flag; (void)enable; }

/* ---------- harness ---------- */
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

typedef struct {
    Plant_t plant;
    char canary[8];
} PlantWrapper_t;

static void reset_state(void)
{
    g_encoder_resets = 0;
    g_lcd_clears = 0;
    g_editor_count = 0; /* каждый тест получает чистый Store */
    g_water_start_now = 0;
    g_water_start_now_at = 0;
    g_water_start_at = 0;
    g_water_compute_epoch = 0;
    g_water_last_index = 0;
    g_water_last_t0 = 0;
    g_save_plant_fail = false;
}

static Plant_t *new_plant(const char *name)
{
    static PlantWrapper_t w;
    memset(&w, 0, sizeof(w));
    for (int i = 0; i < 8; i++)
        w.canary[i] = (char)0xAA;
    if (name)
        strncpy(w.plant.name, name, PLANT_NAME_MAX_LEN - 1);
    w.plant.name[PLANT_NAME_MAX_LEN - 1] = '\0';
    return &w.plant;
}

static bool canary_ok(const Plant_t *p);

/* Поместить растение в тестовый Store и войти в редактор для его копии. */
static Plant_t *enter_editor(Plant_t *src)
{
    if (g_editor_count < 8)
    {
        g_editor_plants[g_editor_count] = *src;
        g_editor_count++;
    }
    PlantEditor_Enter(PlantStore_Get((uint8_t)(g_editor_count - 1)), false);
    return PlantStore_Get((uint8_t)(g_editor_count - 1));
}

/* Войти в редактирование имени: кнопка на NAME (первый видимый пункт) */
static void enter_name_edit(Plant_t *p)
{
    (void)p;
    PlantEditor_Handle(0, 1, 0);
}

/* вращение CW до целевого символа в слоте */
static void spin_cw(Plant_t *p, uint8_t idx, char target)
{
    for (int i = 0; i < 28; i++) {
        PlantEditor_Handle(1, 0, 0);
        if (p->name[idx] == target)
            break;
    }
}

/* сдвиг курсора короткими нажатиями (имя должно быть непустым) */
static void cursor_to(Plant_t *p, uint8_t idx)
{
    for (uint8_t i = 0; i < idx; i++)
        PlantEditor_Handle(0, 1, 0);
}

/* прокрутить видимый список до пункта с индексом arrIdx */
static void nav_to(int arrIdx)
{
    int cur = 0;
    /* visible order: 0 NAME,1 Active,2 Mode,3 Duration,4 Freq,5 Watering?,6 Back */
    int target = arrIdx;
    if (target < 0) target = 0;
    /* текущий visibleIdx unknown; просто прокручиваем вперёд target шагов */
    for (int i = 0; i < target; i++)
        PlantEditor_Handle(1, 0, 0);
}

/* прокрутить вперёд на `steps` видимых пунктов (visibleIdx с 0 после Enter) */
static void vis_forward(int steps)
{
    for (int i = 0; i < steps; i++)
        PlantEditor_Handle(1, 0, 0);
}

/* ---------- сценарии ---------- */

static void test_lifecycle(void)
{
    printf("--- lifecycle ---\n");
    reset_state();

    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(0, 0, 0), "Handle до Enter: DONE");
    CHECK_TRUE(!PlantEditor_IsActive(), "неактивен до Enter");

    Plant_t *p = new_plant("AB");
    Plant_t *store = enter_editor(p);
    CHECK_TRUE(PlantEditor_IsActive(), "Enter активирует");
    CHECK_EQ(0, PlantEditor_IsDirty(), "без изменений не грязно");

    /* long press без изменений — выйти сразу, не грязно */
    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(0, 0, 1), "long press завершает");
    CHECK_TRUE(!PlantEditor_IsActive(), "после long press неактивен");
    CHECK_EQ(0, PlantEditor_IsDirty(), "long press без изменений не грязно");
    CHECK_TRUE(g_encoder_resets >= 1, "long press сбрасывает энкодер");
    CHECK_TRUE(canary_ok(p), "canary цел после long press");

    /* store не изменился */
    CHECK_STREQ("AB", store->name, "имя store не меняется при выходе без правок");
}

static bool canary_ok(const Plant_t *p)
{
    const PlantWrapper_t *w = (const PlantWrapper_t *)p;
    for (int i = 0; i < 8; i++)
        if (w->canary[i] != (char)0xAA)
            return false;
    return true;
}

static void test_working_copy_isolation(void)
{
    printf("--- working copy isolation ---\n");
    reset_state();

    Plant_t *p = new_plant("Dur");
    p->wateringDuration = 100;
    Plant_t *store = enter_editor(p);

    /* перейти к Duration (arrIdx 3), войти в редактирование, изменить на 200 */
    nav_to(3);
    PlantEditor_Handle(0, 1, 0);        /* ввод редактирования значения */
    PlantEditor_Handle(1, 0, 0);        /* +10 step (Duration step=10, но delta=1 -> +1?) */
    /* Duration шаг 10, rotate 1 -> +1? changeValue использует step. delta=1 -> +10. */
    PlantEditor_Handle(0, 1, 0);        /* подтвердить значение */

    /* Оригинал в Store не изменился до Commit */
    CHECK_EQ(100, store->wateringDuration, "Duration store не меняется до Commit");
    CHECK_TRUE(PlantEditor_IsDirty(), "есть несохранённые изменения");
    CHECK_STREQ("110 sec", PlantEditor_GetValue(), "значение в рабочей копии");

    /* Commit применяет изменения */
    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_EQ(110, store->wateringDuration, "Duration store изменился после Commit");
    CHECK_EQ(0, PlantEditor_IsDirty(), "после Commit не грязно (снимок обновлён?)");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_discard_reenter(void)
{
    printf("--- discard / re-enter ---\n");
    reset_state();

    Plant_t *p = new_plant("Disc");
    p->wateringDuration = 100;
    Plant_t *store = enter_editor(p);

    nav_to(3);
    PlantEditor_Handle(0, 1, 0);
    PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);
    CHECK_TRUE(PlantEditor_IsDirty(), "грязно после правки");
    CHECK_EQ(100, store->wateringDuration, "store не изменился");

    /* Discard = выход без Commit. Повторный вход — загрузка из исходного Store. */
    PlantEditor_Enter(store, false);
    nav_to(3);
    CHECK_STREQ("100 sec", PlantEditor_GetValue(), "после Discard текущее значение исходное");
    CHECK_EQ(0, PlantEditor_IsDirty(), "после повторного входа не грязно");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_watering_in_no_side_effect(void)
{
    printf("--- Watering? In: нет побочных эффектов ---\n");
    reset_state();

    g_editor_now = (DateTime_t){10, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("In");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 0;
    p->wateringTimerInitialized = 0;
    Plant_t *store = enter_editor(p);

    /* перейти к Watering? (arrIdx 5) */
    nav_to(5);
    PlantEditor_Handle(0, 1, 0);    /* WT_NAV */
    /* выбрать In */
    PlantEditor_Handle(1, 0, 0);    /* option = In */
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_HOUR */
    /* часы 13 */
    for (int i = 0; i < 13; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_MIN */
    /* минуты 40 */
    for (int i = 0; i < 40; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);    /* подтвердить In */

    /* Store и таймер не изменились, насоса не было */
    CHECK_EQ(0, store->wateringStartTime, "In: store T0 не изменён");
    CHECK_EQ(0, store->wateringTimerInitialized, "In: store initialized не изменён");
    CHECK_EQ(0, g_water_start_at, "In: StartAt не вызывался при редактировании");
    CHECK_EQ(0, g_water_start_now, "In: StartNow не вызывался");
    CHECK_EQ(0, g_water_start_now_at, "In: StartNowAt не вызывался");
    CHECK_TRUE(PlantEditor_IsDirty(), "In: есть несохранённые изменения");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_watering_in_reenter_shows_workcopy(void)
{
    printf("--- Watering? In: повторный вход из рабочей копии ---\n");
    reset_state();

    g_editor_now = (DateTime_t){0, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("In2");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 0;
    p->wateringTimerInitialized = 0;
    Plant_t *store = enter_editor(p);

    /* Подтвердить In 13:40 в рабочей копии. */
    nav_to(5);
    PlantEditor_Handle(0, 1, 0);
    PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);
    for (int i = 0; i < 13; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);
    for (int i = 0; i < 40; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);

    /* Store до Commit не изменился. */
    CHECK_EQ(0, store->wateringStartTime, "In: store T0 до Commit");

    /* Commit закрепляет рабочую копию. */
    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_EQ(13 * 3600 + 40 * 60, (int)store->wateringStartTime, "In: store T0 после Commit");

    /* Повторный вход — время берется из сохранённого состояния. */
    PlantEditor_Enter(store, false);
    nav_to(5);
    PlantEditor_Handle(0, 1, 0);
    CHECK_STREQ(">Now  In 13:40", PlantEditor_GetValue(), "повторный вход показывает сохранённое время");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_watering_now_immediate(void)
{
    printf("--- Watering? Now: немедленный полив при выборе ---\n");
    reset_state();

    g_editor_now = (DateTime_t){12, 30, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("Now");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 0;
    p->wateringTimerInitialized = 0;
    Plant_t *store = enter_editor(p);

    nav_to(5);
    PlantEditor_Handle(0, 1, 0);    /* WT_NAV, option = Now */
    PlantEditor_Handle(0, 1, 0);    /* Now -> пуск насоса сразу */

    /* Один пуск насоса ровно один раз при выборе команды */
    CHECK_EQ(1, g_water_start_now, "Now: StartNow вызван ровно один раз при выборе");
    CHECK_EQ(0, g_water_start_now_at, "Now: StartNowAt не вызывался");
    CHECK_EQ(0, g_water_start_at, "Now: StartAt не вызывался");

    /* Сохранённые настройки и расписание не трогались */
    CHECK_EQ(0, store->wateringStartTime, "Now: store T0 не изменён");
    CHECK_EQ(0, store->wateringTimerInitialized, "Now: store initialized не изменён");
    CHECK_TRUE(!PlantEditor_IsDirty(), "Now: редактор не грязный, сохранение не требуется");

    /* Save не повторяет полив и не применяет отложенное действие */
    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_EQ(1, g_water_start_now, "Now→Save: дополнительных пусков нет");
    CHECK_EQ(0, g_water_start_now_at, "Now→Save: StartNowAt не вызывался");
    CHECK_EQ(0, g_water_start_at, "Now→Save: StartAt не вызывался (TimerInitialized=0)");
    CHECK_EQ(0, store->wateringStartTime, "Now→Save: store T0 без изменений");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_watering_now_discard(void)
{
    printf("--- Now → Discard: полив был, расписание без изменений ---\n");
    reset_state();

    g_editor_now = (DateTime_t){12, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("NDsc");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 9 * 3600; /* текущее расписание 9:00 */
    p->wateringTimerInitialized = 1;
    Plant_t *store = enter_editor(p);

    nav_to(5);
    PlantEditor_Handle(0, 1, 0);    /* WT_NAV */
    PlantEditor_Handle(0, 1, 0);    /* выбрать Now -> пуск насоса */
    CHECK_EQ(1, g_water_start_now, "Now: StartNow вызван");

    PlantEditor_Discard();
    CHECK_TRUE(!PlantEditor_IsActive(), "Discard закрывает редактор");
    CHECK_EQ(1, g_water_start_now, "Discard: StartNow не повторялся");
    CHECK_EQ(0, g_water_start_now_at, "Discard: StartNowAt не вызывался");
    CHECK_EQ(0, g_water_start_at, "Discard: StartAt не вызывался");
    CHECK_EQ(9 * 3600, (int)store->wateringStartTime, "Discard: store T0 без изменений");
    CHECK_EQ(1, store->wateringTimerInitialized, "Discard: store initialized без изменений");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_watering_save_applies_schedule(void)
{
    printf("--- Watering? Save: расписание применяется без пуска ---\n");
    reset_state();

    g_editor_now = (DateTime_t){8, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("Sched");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 9 * 3600; /* сохранённое расписание 9:00 */
    p->wateringTimerInitialized = 1;
    Plant_t *store = enter_editor(p);

    nav_to(5);
    PlantEditor_Handle(0, 1, 0);
    PlantEditor_Handle(1, 0, 0);    /* In */
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_HOUR */
    for (int i = 0; i < 0; i++) PlantEditor_Handle(1, 0, 0);   /* 9:00 из рабочей копии */
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_MIN */
    for (int i = 0; i < 0; i++) PlantEditor_Handle(1, 0, 0);   /* 0 */
    PlantEditor_Handle(0, 1, 0);    /* подтвердить In -> workPlant T0 = 9:00 */

    CHECK_EQ(0, g_water_start_at, "Save: StartAt не вызывался при редактировании");

    /* Commit пересчитывает расписание (StartAt), насоса нет */
    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_EQ(1, g_water_start_at, "Save: StartAt вызван при Commit");
    CHECK_EQ(9 * 3600 + 0 * 60, (int)g_water_last_t0, "Save: T0 = 9:00");
    CHECK_EQ(0, g_water_start_now_at, "Save: StartNowAt не вызывался (нет Now)");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

/* In → Discard: рабочая копия меняется, действующее расписание не меняется. */
static void test_watering_in_discard_keeps_schedule(void)
{
    printf("--- Watering? In + Discard: расписание не меняется ---\n");
    reset_state();

    g_editor_now = (DateTime_t){8, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("InD");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 9 * 3600; /* текущее расписание 9:00 */
    p->wateringTimerInitialized = 1;
    Plant_t *store = enter_editor(p);

    nav_to(5);
    PlantEditor_Handle(0, 1, 0);    /* WT_NAV */
    PlantEditor_Handle(1, 0, 0);    /* option = In (T0 из рабочей копии = 9:00) */
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_HOUR */
    for (int i = 0; i < 4; i++) PlantEditor_Handle(1, 0, 0);   /* 9 -> 13 */
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_MIN */
    for (int i = 0; i < 40; i++) PlantEditor_Handle(1, 0, 0);  /* 0 -> 40 */
    PlantEditor_Handle(0, 1, 0);    /* подтвердить In 13:40 в рабочей копии */

    CHECK_EQ(0, g_water_start_at, "In: StartAt не вызывался при редактировании");
    CHECK_TRUE(PlantEditor_IsDirty(), "In: есть несохранённые изменения");

    PlantEditor_Discard();

    CHECK_EQ(9 * 3600, (int)store->wateringStartTime, "Discard: store T0 без изменений");
    CHECK_EQ(1, store->wateringTimerInitialized, "Discard: store initialized без изменений");
    CHECK_EQ(0, g_water_start_at, "Discard: StartAt не вызывался");
    CHECK_EQ(0, g_water_start_now, "Discard: StartNow не вызывался");
    CHECK_TRUE(!PlantEditor_IsActive(), "Discard закрывает редактор");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

/* In → Now: рабочая копия меняется, полив сразу, Save применяет время из рабочей копии. */
static void test_in_then_now_save(void)
{
    printf("--- In → Now: рабочая копия меняется, полив сразу, Save применяет время ---\n");
    reset_state();

    g_editor_now = (DateTime_t){0, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("InNow");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 0;
    p->wateringTimerInitialized = 0;
    Plant_t *store = enter_editor(p);

    /* In 13:40 в рабочую копию */
    nav_to(5);
    PlantEditor_Handle(0, 1, 0);    /* WT_NAV */
    PlantEditor_Handle(1, 0, 0);    /* option = In */
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_HOUR (из RTC = 00:00) */
    for (int i = 0; i < 13; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_MIN */
    for (int i = 0; i < 40; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);    /* подтвердить In -> workPlant T0 = 13:40 */

    CHECK_TRUE(PlantEditor_IsDirty(), "In: грязно, рабочая копия изменена");

    /* Now -> немедленный полив, без изменений в рабочей копии */
    PlantEditor_Handle(0, 1, 0);    /* WT_IDLE -> WT_NAV */
    PlantEditor_Handle(1, 0, 0);    /* option = In -> Now */
    PlantEditor_Handle(0, 1, 0);    /* выбрать Now */
    CHECK_EQ(1, g_water_start_now, "Now: StartNow вызван");

    /* Save применяет настройки из рабочей копии (T0 = 13:40), не повторяет полив */
    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_EQ(1, g_water_start_at, "Save: StartAt вызван");
    CHECK_EQ(13 * 3600 + 40 * 60, (int)g_water_last_t0, "Save: T0 = 13:40");
    CHECK_EQ(13 * 3600 + 40 * 60, (int)store->wateringStartTime, "Save: store T0 = 13:40");
    CHECK_EQ(1, store->wateringTimerInitialized, "Save: store initialized = 1");
    CHECK_EQ(1, g_water_start_now, "Save: StartNow не повторялся");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

/* Now → In → Save: немедленный полив при Now, новое расписание 적용яется при Save. */
static void test_now_then_in_save(void)
{
    printf("--- Now → In → Save: полив немедленно, расписание после Save ---\n");
    reset_state();

    g_editor_now = (DateTime_t){0, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("NowIn");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 0;
    p->wateringTimerInitialized = 0;
    Plant_t *store = enter_editor(p);

    nav_to(5);
    PlantEditor_Handle(0, 1, 0);    /* WT_NAV, option = Now */
    PlantEditor_Handle(0, 1, 0);    /* выбрать Now -> немедленный полив */
    CHECK_EQ(1, g_water_start_now, "Now: StartNow вызван");

    /* повторное открытие Watering? и выбор In 13:40 */
    PlantEditor_Handle(0, 1, 0);    /* WT_IDLE -> WT_NAV */
    PlantEditor_Handle(1, 0, 0);    /* option = In */
    PlantEditor_Handle(0, 1, 0);    /* выбрать In -> WT_EDIT_HOUR */
    for (int i = 0; i < 13; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_MIN */
    for (int i = 0; i < 40; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);    /* подтвердить In */

    CHECK_EQ(1, g_water_start_now, "после In StartNow не повторялся");
    CHECK_EQ(0, g_water_start_at, "StartAt не вызывался до Save");

    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_EQ(0, g_water_start_now_at, "Now→In→Save: StartNowAt не вызывался");
    CHECK_EQ(1, g_water_start_at, "Now→In→Save: StartAt вызван при Commit");
    CHECK_EQ(13 * 3600 + 40 * 60, (int)g_water_last_t0, "Now→In→Save: T0 = 13:40");
    CHECK_EQ(13 * 3600 + 40 * 60, (int)store->wateringStartTime, "Now→In→Save: store T0 = 13:40");
    CHECK_EQ(1, store->wateringTimerInitialized, "Now→In→Save: store initialized = 1");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

/* Now → выход → новый вход: старый Now не повторяется. */
static void test_now_not_in_next_session(void)
{
    printf("--- Now не повторяется в следующей сессии ---\n");
    reset_state();

    g_editor_now = (DateTime_t){12, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("NRee");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 100;
    p->wateringFrequency = 2;
    p->wateringStartTime = 0;
    p->wateringTimerInitialized = 0;
    Plant_t *store = enter_editor(p);

    nav_to(5);
    PlantEditor_Handle(0, 1, 0);    /* WT_NAV */
    PlantEditor_Handle(0, 1, 0);    /* выбрать Now */
    CHECK_EQ(1, g_water_start_now, "Now выбран: StartNow вызван");

    /* выход из редактора без Save */
    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(0, 0, 1), "выход из редактора");
    CHECK_TRUE(!PlantEditor_IsActive(), "редактор закрыт");

    /* новый вход в ту же настройку */
    PlantEditor_Enter(store, false);

    /* правка другого параметра: Duration 100 → 110 */
    nav_to(3);
    PlantEditor_Handle(0, 1, 0);    /* вход в редактирование значения */
    PlantEditor_Handle(1, 0, 0);    /* +10 */
    PlantEditor_Handle(0, 1, 0);    /* подтверждение */

    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_EQ(110, store->wateringDuration, "новая сессия: Duration сохранён");
    CHECK_EQ(1, g_water_start_now, "новая сессия: старый Now не повторён");
    CHECK_EQ(0, g_water_start_now_at, "новая сессия: StartNowAt не вызывался");
    CHECK_EQ(0, g_water_start_at, "новая сессия: StartAt не вызывался");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

/* In → повторный вход в Watering?: Now не появляется самопроизвольно. */
static void test_in_reopen_now_not_spontaneous(void)
{
    printf("--- In: повторный вход в Watering? без Now ---\n");
    reset_state();

    g_editor_now = (DateTime_t){0, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("InR");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 0;
    p->wateringTimerInitialized = 0;
    enter_editor(p);

    /* подтвердить In 09:05 */
    nav_to(5);
    PlantEditor_Handle(0, 1, 0);    /* WT_NAV */
    PlantEditor_Handle(1, 0, 0);    /* option = In */
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_HOUR */
    for (int i = 0; i < 9; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);    /* WT_EDIT_MIN */
    for (int i = 0; i < 5; i++) PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);    /* подтвердить In */
    CHECK_STREQ(" Now >In 09:05", PlantEditor_GetValue(), "повторный вход: подсвечен In, не Now");

    /* повторное открытие Watering? */
    PlantEditor_Handle(0, 1, 0);    /* WT_IDLE -> WT_NAV */
    CHECK_STREQ(" Now >In 09:05", PlantEditor_GetValue(), "повторный вход: подсвечен In, не Now");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

/* Первый вход в Watering?: стрелка «>» отсутствует до нажатия кнопки. */
static void test_watering_first_entry_no_arrow(void)
{
    printf("--- Watering? first entry: no arrow until button press ---\n");
    reset_state();

    g_editor_now = (DateTime_t){12, 0, 0, 1, 1, 0, 0};
    Plant_t *p = new_plant("First");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    p->wateringStartTime = 0;
    p->wateringTimerInitialized = 0;
    enter_editor(p);

    /* Перейти к Watering? без нажатия кнопки — состояние WT_IDLE, нет «>». */
    nav_to(5);
    CHECK_STREQ(" Now  In 12:00", PlantEditor_GetValue(), "первый вход: нет «>» около Now");

    /* Первое нажатие кнопки — WT_NAV, «>» около Now. */
    PlantEditor_Handle(0, 1, 0);
    CHECK_STREQ(">Now  In 12:00", PlantEditor_GetValue(), "после нажатия: «>» около Now");

    CHECK_TRUE(canary_ok(p), "canary цел");
}

/* 1. Новое растение → Discard: запись удалена из PlantStore. */
static void test_new_plant_discard_removed(void)
{
    printf("--- new plant: Discard удаляет запись из Store ---\n");
    reset_state();

    Plant_t *np = new_plant("New");
    np->wateringMode = WATERING_MODE_TIMER;
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Add(np), "добавление нового растения в Store");
    CHECK_EQ(1, PlantStore_GetCount(), "в Store 1 растение");

    Plant_t *store = PlantStore_Get(0);
    PlantEditor_Enter(store, true);
    CHECK_TRUE(PlantEditor_IsActive(), "редактор активен");

    PlantEditor_Discard();
    CHECK_TRUE(!PlantEditor_IsActive(), "редактор закрыт");
    CHECK_EQ(0, PlantStore_GetCount(), "после Discard запись удалена из Store");
}

/* 2. Новое растение → Save: запись остаётся в PlantStore. */
static void test_new_plant_save_remains(void)
{
    printf("--- new plant: Save оставляет запись в Store ---\n");
    reset_state();

    Plant_t *np = new_plant("New2");
    np->wateringMode = WATERING_MODE_TIMER;
    np->wateringDuration = 10;
    CHECK_EQ(PLANT_STORE_OK, PlantStore_Add(np), "добавление нового растения в Store");

    Plant_t *store = PlantStore_Get(0);
    PlantEditor_Enter(store, true);

    vis_forward(3); /* Duration */
    PlantEditor_Handle(0, 1, 0);
    PlantEditor_Handle(1, 0, 0); /* +10 -> 20 */
    PlantEditor_Handle(0, 1, 0); /* подтвердить */
    CHECK_STREQ("20 sec", PlantEditor_GetValue(), "Duration в рабочей копии");

    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_EQ(1, PlantStore_GetCount(), "запись осталась в Store после Save");
    CHECK_EQ(20, store->wateringDuration, "Duration сохранён в store");
}

/* 3. Редактирование существующего → Discard: исходная запись не удалена и не изменена. */
static void test_existing_plant_discard_keeps(void)
{
    printf("--- existing plant: Discard не удаляет и не меняет запись ---\n");
    reset_state();

    Plant_t *p = new_plant("Exist");
    p->wateringDuration = 100;
    Plant_t *store = enter_editor(p); /* существующее: isNew = false */
    CHECK_EQ(1, PlantStore_GetCount(), "в Store 1 растение");

    vis_forward(3); /* Duration */
    PlantEditor_Handle(0, 1, 0);
    PlantEditor_Handle(1, 0, 0);
    PlantEditor_Handle(0, 1, 0);
    CHECK_TRUE(PlantEditor_IsDirty(), "грязно после правки");
    CHECK_EQ(100, store->wateringDuration, "store не изменился до Discard");

    PlantEditor_Discard();
    CHECK_TRUE(!PlantEditor_IsActive(), "редактор закрыт");
    CHECK_EQ(1, PlantStore_GetCount(), "запись осталась в Store");
    CHECK_EQ(100, store->wateringDuration, "store не изменён после Discard");
}

/* 4. Timer → Moisture: список пунктов соответствует workPlant. */
static void test_timer_to_moisture_visibility(void)
{
    printf("--- Timer -> Moisture: пункты по workPlant ---\n");
    reset_state();

    Plant_t *p = new_plant("Tm");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_TIMER;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    Plant_t *store = enter_editor(p); /* visibleIdx = 0, TIMER, count = 7 */

    vis_forward(4); /* индекс 4 */
    CHECK_STREQ("Freq:", PlantEditor_GetLabel(), "TIMER: индекс 4 = Freq:");

    /* перейти к Watering Mode (индекс 2) с учётом wrapping (count=7): 4->2 = 5 шагов */
    vis_forward(5);
    CHECK_STREQ("Watering Mode:", PlantEditor_GetLabel(), "на Watering Mode:");
    PlantEditor_Handle(0, 1, 0); /* переключить режим Timer -> Moisture */
    CHECK_STREQ("Moisture", PlantEditor_GetValue(), "режим рабочей копии = Moisture");

    /* в MOISTURE: индекс 4 = Back (Freq: и Watering? скрыты) */
    vis_forward(2); /* 2->3(Duration)->4(Back) */
    CHECK_STREQ("Back", PlantEditor_GetLabel(), "MOISTURE: индекс 4 = Back (Freq: убран)");
}

/* 5. Moisture → Timer: пункты восстанавливаются. */
static void test_moisture_to_timer_visibility(void)
{
    printf("--- Moisture -> Timer: восстановление пунктов ---\n");
    reset_state();

    Plant_t *p = new_plant("Ms");
    p->flags = PLANT_FLAG_IS_ACTIVE;
    p->wateringMode = WATERING_MODE_MOISTURE;
    p->wateringDuration = 10;
    p->wateringFrequency = 2;
    Plant_t *store = enter_editor(p); /* visibleIdx = 0, MOISTURE, count = 5 */

    vis_forward(4); /* индекс 4 */
    CHECK_STREQ("Back", PlantEditor_GetLabel(), "MOISTURE: индекс 4 = Back (Freq: скрыт)");

    /* перейти к Watering Mode (индекс 2) с учётом wrapping (count=5): 4->2 = 3 шага */
    vis_forward(3);
    CHECK_STREQ("Watering Mode:", PlantEditor_GetLabel(), "на Watering Mode:");
    PlantEditor_Handle(0, 1, 0); /* переключить режим Moisture -> Timer */
    CHECK_STREQ("Timer", PlantEditor_GetValue(), "режим рабочей копии = Timer");

    /* в TIMER: индекс 4 = Freq: */
    vis_forward(2); /* 2->3(Duration)->4(Freq) */
    CHECK_STREQ("Freq:", PlantEditor_GetLabel(), "TIMER: индекс 4 = Freq: (восстановлен)");
}

/* 6. Значения рабочей копии отображаются до сохранения. */
static void test_workcopy_values_before_save(void)
{
    printf("--- значения рабочей копии до сохранения ---\n");
    reset_state();

    Plant_t *p = new_plant("Dur");
    p->wateringDuration = 100;
    Plant_t *store = enter_editor(p);

    vis_forward(3); /* Duration */
    PlantEditor_Handle(0, 1, 0);
    PlantEditor_Handle(1, 0, 0); /* +10 -> 110 */
    CHECK_STREQ("110 sec", PlantEditor_GetValue(), "Duration рабочей копии отображается до Commit");
    CHECK_EQ(100, store->wateringDuration, "store не изменился до Commit");

    CHECK_TRUE(PlantEditor_Commit(), "Commit успешен");
    CHECK_STREQ("110 sec", PlantEditor_GetValue(), "Duration после Commit");
    CHECK_EQ(110, store->wateringDuration, "store сохранён");
}

int main(void)
{
    printf("Running PlantEditor tests (working-copy model)...\n\n");

    test_lifecycle();
    test_working_copy_isolation();
    test_discard_reenter();
    test_watering_in_no_side_effect();
    test_watering_in_reenter_shows_workcopy();
    test_watering_now_immediate();
    test_watering_now_discard();
    test_watering_in_no_side_effect();
    test_watering_in_reenter_shows_workcopy();
    test_watering_save_applies_schedule();
    test_watering_in_discard_keeps_schedule();
    test_now_then_in_save();
    test_in_then_now_save();
    test_now_not_in_next_session();
    test_watering_first_entry_no_arrow();
    test_in_reopen_now_not_spontaneous();
    test_new_plant_discard_removed();
    test_new_plant_save_remains();
    test_existing_plant_discard_keeps();
    test_timer_to_moisture_visibility();
    test_moisture_to_timer_visibility();
    test_workcopy_values_before_save();

    printf("\n%d tests, %d failed\n", g_run, g_failed);
    return g_failed ? 1 : 0;
}
