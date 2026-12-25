/*
 * test_plant_editor.c — изолированный тест модуля plant_editor (host-сборка).
 *
 *   gcc -Itest -ICore/Inc test/test_plant_editor.c Core/Src/plant_editor.c -o test_plant_editor
 *
 * Стубы: EncoderResetState (encoder.c), I2C_LCD_* (драйвер).
 */
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "plant_editor.h"
#include "I2C_LCD.h"
#include "encoder.h"
#include "ds1302.h"
#include "plant_store.h"
#include "watering.h"

/* зеркало NAME_LAST_EDIT_IDX из plant_editor.c (не экспортируется) */
#define NAME_LAST_EDIT_IDX_TEST (PLANT_NAME_MAX_LEN - 2)

/* ---------- stubs ---------- */
static int g_encoder_resets = 0;
void EncoderResetState(void) { g_encoder_resets++; }

/* ---------- заглушки для зависимостей, появившихся у plant_editor.c ---------- */
static DateTime_t g_editor_now = {0, 0, 0, 1, 1, 0, 0};
void DS1302_GetTime(DateTime_t *t) { if (t) *t = g_editor_now; }
uint8_t DS1302_IsTimeValid(void) { return 1; }

static Plant_t g_editor_plants[8];
static uint8_t g_editor_count = 0;
Plant_t *PlantStore_Get(uint8_t index)
{
    if (index >= g_editor_count)
        return NULL;
    return &g_editor_plants[index];
}
uint8_t PlantStore_GetCount(void) { return g_editor_count; }
bool PlantStore_SavePlant(uint8_t index) { (void)index; return true; }

static int g_water_start_now = 0;
static int g_water_start_now_at = 0;
static int g_water_start_at = 0;
static int g_water_compute_epoch = 0;
static uint8_t g_water_last_index = 0;
static uint32_t g_water_last_t0 = 0;

void Watering_StartNow(uint8_t plantIndex) { g_water_start_now++; g_water_last_index = plantIndex; }
void Watering_StartNowAt(uint8_t plantIndex, uint32_t t0) { g_water_start_now_at++; g_water_last_index = plantIndex; g_water_last_t0 = t0; }
void Watering_StartAt(uint8_t plantIndex, uint32_t epochSeconds) { g_water_start_at++; g_water_last_index = plantIndex; g_water_last_t0 = epochSeconds; }
uint32_t Watering_ComputeEpochToday(uint8_t hour, uint8_t min) { g_water_compute_epoch++; return (uint32_t)hour * 60UL + (uint32_t)min; }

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

/* canary за name[] ловит запись за пределы структуры */
typedef struct {
    Plant_t plant;
    char canary[8];
} PlantWrapper_t;

static void reset_state(void)
{
    PlantEditor_ClearDirty();
    g_encoder_resets = 0;
    g_lcd_clears = 0;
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

static bool canary_ok(const Plant_t *p)
{
    const PlantWrapper_t *w = (const PlantWrapper_t *)p;
    for (int i = 0; i < 8; i++)
        if (w->canary[i] != (char)0xAA)
            return false;
    return true;
}

/* Войти в редактирование имени: кнопка на NAME (первый видимый пункт) */
static void enter_name_edit(Plant_t *p)
{
    (void)p;
    PlantEditor_Handle(0, 1, 0);
}

/* вращение CW до целевого символа в слоте (не более 28 шагов) */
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

/* ---------- сценарии ---------- */

static void test_lifecycle(void)
{
    printf("--- lifecycle ---\n");
    reset_state();

    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(0, 0, 0), "Handle до Enter: DONE");
    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(1, 0, 0), "delta до Enter: DONE");
    CHECK_TRUE(!PlantEditor_IsActive(), "неактивен до Enter");

    PlantEditor_Enter(NULL);
    CHECK_TRUE(!PlantEditor_IsActive(), "Enter(NULL) не активирует");
    CHECK_EQ(0, g_lcd_clears, "Enter(NULL) не рисует");
    CHECK_EQ(0, PlantEditor_IsDirty(), "Enter(NULL) не меняет plantDirty");

    Plant_t *p = new_plant("AB");
    PlantEditor_Enter(p);
    CHECK_TRUE(PlantEditor_IsActive(), "Enter активирует");
    // Режим навигации не рисует LCD (рисует меню)

    // Вход в редактирование имени: кнопка на NAME (первый видимый пункт)
    enter_name_edit(p);
    CHECK_EQ(1, g_lcd_clears, "вход в редакт имени рисует");

    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(0, 0, 1), "long press завершает");
    CHECK_TRUE(!PlantEditor_IsActive(), "после long press неактивен");
    CHECK_EQ(1, PlantEditor_IsDirty(), "long press ставит plantDirty");
    CHECK_TRUE(g_encoder_resets >= 1, "long press сбрасывает энкодер");

    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(1, 0, 0), "Handle после DONE: DONE");
    CHECK_TRUE(canary_ok(p), "canary цел после long press");
}

static void test_empty_name(void)
{
    printf("--- empty name ---\n");
    reset_state();

    Plant_t *p = new_plant("");
    PlantEditor_Enter(p);
    enter_name_edit(p);

    // Пустое имя: подтверждение завершает без грязного флага
    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(0, 1, 0), "пустое имя: подтверждение завершает");
    CHECK_TRUE(!PlantEditor_IsActive(), "после подтверждения пустого имени неактивен");
    CHECK_EQ(0, PlantEditor_IsDirty(), "подтверждение пустого имени не ставит plantDirty");

    reset_state();
    PlantEditor_Enter(p);
    enter_name_edit(p);
    CHECK_EQ(PLANT_EDITOR_ACTIVE, PlantEditor_Handle(1, 0, 0), "пустой слот: вращение редактирует");
    CHECK_STREQ("B", p->name, "первый поворот CW пустого слота ставит 'B'");
    CHECK_TRUE(p->name[1] == '\0', "терминатор после первого символа");
    CHECK_EQ(1, PlantEditor_IsDirty(), "ввод символа ставит plantDirty");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_char_cycle(void)
{
    printf("--- char cycle ---\n");
    reset_state();

    Plant_t *p = new_plant("");
    PlantEditor_Enter(p);
    enter_name_edit(p);

    PlantEditor_Handle(1, 0, 0); /* '' -> 'B' */
    PlantEditor_Handle(1, 0, 0); /* 'B' -> 'C' */
    spin_cw(p, 0, 'Z');          /* 'C' -> ... -> 'Z' */
    CHECK_STREQ("Z", p->name, "CW до 'Z'");

    PlantEditor_Handle(1, 0, 0);
    CHECK_STREQ("A", p->name, "'Z' CW -> 'A'");

    PlantEditor_Handle(1, 0, 0);
    CHECK_STREQ("B", p->name, "'A' CW -> 'B'");

    PlantEditor_Handle(-1, 0, 0);
    CHECK_STREQ("A", p->name, "'B' CCW -> 'A'");

    PlantEditor_Handle(-1, 0, 0);
    CHECK_STREQ("Z", p->name, "'A' CCW -> 'Z'");

    PlantEditor_Handle(-1, 0, 0);
    CHECK_STREQ("Y", p->name, "'Z' CCW -> 'Y'");

    CHECK_TRUE(p->name[1] == '\0', "терминатор на месте");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_max_length(void)
{
    printf("--- max length ---\n");
    reset_state();

    char full[PLANT_NAME_MAX_LEN];
    memset(full, 'A', PLANT_NAME_MAX_LEN - 1);
    full[PLANT_NAME_MAX_LEN - 1] = '\0'; /* 15 символов */

    Plant_t *p = new_plant(full);
    PlantEditor_Enter(p);
    enter_name_edit(p);

    for (uint8_t i = 0; i < NAME_LAST_EDIT_IDX_TEST; i++)
        CHECK_EQ(PLANT_EDITOR_ACTIVE, PlantEditor_Handle(0, 1, 0), "сдвиг к последнему слоту");

    /* редактирование последнего слота (idx 14): запись name[14], name[15]='\0' */
    PlantEditor_Handle(1, 0, 0);
    CHECK_EQ(15, (int)strlen(p->name), "15 символов помещаются");
    CHECK_TRUE(p->name[14] == 'B', "последний слот отредактирован");
    CHECK_TRUE(p->name[15] == '\0', "name[15] остаётся терминатором");

    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(0, 1, 0), "кнопка в последнем слоте завершает");
    CHECK_TRUE(!PlantEditor_IsActive(), "неактивен после завершения");
    CHECK_EQ(1, PlantEditor_IsDirty(), "plantDirty после правки");
    CHECK_TRUE(canary_ok(p), "canary цел при максимальной длине");
}

static void test_button_advance(void)
{
    printf("--- button advance ---\n");
    reset_state();

    Plant_t *p = new_plant("AB");
    PlantEditor_Enter(p);
    enter_name_edit(p);

    for (int i = 0; i < 14; i++)
        CHECK_EQ(PLANT_EDITOR_ACTIVE, PlantEditor_Handle(0, 1, 0), "кнопка сдвигает курсор");

    CHECK_EQ(PLANT_EDITOR_DONE, PlantEditor_Handle(0, 1, 0), "кнопка на последнем слоте завершает");
    CHECK_STREQ("AB", p->name, "имя не изменилось");
    CHECK_TRUE(canary_ok(p), "canary цел");
}

static void test_draw_cache(void)
{
    printf("--- draw cache ---\n");
    reset_state();

    Plant_t *p = new_plant("AB");
    PlantEditor_Enter(p);
    // Навигация не рисует
    CHECK_EQ(0, g_lcd_clears, "вход в навигацию не рисует");

    enter_name_edit(p);
    CHECK_EQ(1, g_lcd_clears, "вход в редакт имени: 1 перерисовка");

    PlantEditor_Handle(1, 0, 0); /* 'A'->'B', имя "BB" */
    CHECK_EQ(2, g_lcd_clears, "правка символа: перерисовка");

    PlantEditor_Handle(0, 0, 1); /* завершение */
    CHECK_EQ(2, g_lcd_clears, "завершение не рисует");

    PlantEditor_Enter(p); /* повторный вход с тем же именем и курсором */
    // Навигация не рисует, кэш инвалидирован
    CHECK_EQ(2, g_lcd_clears, "повторный Enter не рисует сам по себе");

    enter_name_edit(p);
    CHECK_EQ(3, g_lcd_clears, "повторный вход в редакт имени принудительно перерисовывает");
}

int main(void)
{
    test_lifecycle();
    test_empty_name();
    test_char_cycle();
    test_max_length();
    test_button_advance();
    test_draw_cache();

    printf("\n%d tests, %d failed\n", g_run, g_failed);
    return g_failed ? 1 : 0;
}
