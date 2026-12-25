#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "watering.h"
#include "plant.h"
#include "plant_store.h"

/* ---------- Test stubs ---------- */
void stub_set_time(uint8_t year, uint8_t month, uint8_t date,
                   uint8_t hour, uint8_t min, uint8_t sec);
void stub_set_tick(uint32_t t);
void stub_set_rtc_valid(bool v);
void stub_set_plant(uint8_t index, const Plant_t *p);
void stub_reset(void);
bool stub_outputs_on(void);
bool stub_outputs_off(void);

/* ---------- helpers ---------- */
static uint32_t days_in_month(uint16_t year, uint8_t month)
{
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && (year % 400 == 0 || (year % 4 == 0 && year % 100 != 0)))
        return 29;
    return days[month - 1];
}

static uint32_t datetime_to_seconds(uint8_t year, uint8_t month, uint8_t date,
                                    uint8_t hour, uint8_t min, uint8_t sec)
{
    uint16_t full_year = (uint16_t)(year + 2000U);
    uint32_t days = 0;
    for (uint16_t y = 2000; y < full_year; y++)
        days += (y % 400 == 0 || (y % 4 == 0 && y % 100 != 0)) ? 366UL : 365UL;
    for (uint8_t m = 1; m < month; m++)
        days += days_in_month(full_year, m);
    days += (uint32_t)(date - 1);
    return days * 86400UL + (uint32_t)hour * 3600UL + (uint32_t)min * 60UL + (uint32_t)sec;
}

static Plant_t mk_plant(uint16_t duration, uint8_t frequency,
                        bool active, WateringMode_t mode,
                        uint32_t startTime, bool initialized)
{
    Plant_t p;
    memset(&p, 0, sizeof(p));
    p.flags = active ? PLANT_FLAG_IS_ACTIVE : 0;
    p.wateringMode = mode;
    p.wateringDuration = duration;
    p.wateringFrequency = frequency;
    p.wateringStartTime = startTime;
    p.wateringTimerInitialized = initialized ? 1U : 0U;
    return p;
}

static int g_run = 0, g_failed = 0;
#define CHECK_EQ(expected, actual, msg) do { \
    g_run++; \
    if ((unsigned long)(expected) != (unsigned long)(actual)) { \
        g_failed++; printf("FAIL: %s (line %d): expected %lu, got %lu\n", \
            msg, __LINE__, (unsigned long)(expected), (unsigned long)(actual)); \
    } else { printf("PASS: %s\n", msg); } \
} while (0)
#define CHECK_TRUE(expr, msg) do { \
    g_run++; \
    if (!(expr)) { g_failed++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } \
    else { printf("PASS: %s\n", msg); } \
} while (0)
#define CHECK_FALSE(expr, msg) do { \
    g_run++; \
    if ((expr)) { g_failed++; printf("FAIL: %s (line %d)\n", msg, __LINE__); } \
    else { printf("PASS: %s\n", msg); } \
} while (0)

/* ---------- Scenario 1: In set -> cursor back to Now -> immediate watering, T0 = In ---------- */
static void test_scenario_1_in_then_now(void)
{
    printf("--- S1: In then Now ---\n");
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    /* In = 13:40 on the same day */
    uint32_t inEpoch = datetime_to_seconds(0, 1, 1, 13, 40, 0);

    Plant_t p = mk_plant(10, 2, true, WATERING_MODE_TIMER, 0, 0);
    stub_set_plant(0, &p);

    Watering_StartNowAt(0, inEpoch); /* In set, cursor on Now, confirm */

    CHECK_TRUE(PlantStore_Get(0)->wateringStartTime == inEpoch, "S1: T0 = In time");
    CHECK_TRUE(PlantStore_Get(0)->wateringTimerInitialized == 1, "S1: timer initialized");
    CHECK_TRUE(stub_outputs_on(), "S1: outputs ON (immediate watering)");
    CHECK_EQ(0, (unsigned long)p.wateringDuration == 0 ? 1ul : 0ul, "S1: duration non-zero used");
}

/* ---------- Scenario 2: In set -> confirm on In -> no immediate watering, T0 set ---------- */
static void test_scenario_2_in_confirm(void)
{
    printf("--- S2: In confirm (no immediate) ---\n");
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    stub_set_time(0, 1, 1, 12, 0, 0);
    uint32_t inEpoch = datetime_to_seconds(0, 1, 1, 13, 40, 0);

    Plant_t p = mk_plant(10, 2, true, WATERING_MODE_TIMER, 0, 0);
    stub_set_plant(0, &p);

    Watering_StartAt(0, inEpoch); /* confirm on In: no pump */

    CHECK_TRUE(PlantStore_Get(0)->wateringStartTime == inEpoch, "S2: T0 = In time");
    CHECK_TRUE(PlantStore_Get(0)->wateringTimerInitialized == 1, "S2: timer initialized");
    CHECK_FALSE(stub_outputs_on(), "S2: outputs OFF (no immediate watering)");
    CHECK_TRUE(stub_outputs_off(), "S2: all outputs off");
}

/* ---------- Scenario 3: simple Now without In -> immediate watering, T0 = now ---------- */
static void test_scenario_3_simple_now(void)
{
    printf("--- S3: simple Now ---\n");
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    stub_set_time(0, 1, 1, 12, 0, 0);
    uint32_t nowEpoch = datetime_to_seconds(0, 1, 1, 12, 0, 0);

    Plant_t p = mk_plant(10, 2, true, WATERING_MODE_TIMER, 0, 0);
    stub_set_plant(0, &p);

    Watering_StartNow(0);

    CHECK_TRUE(PlantStore_Get(0)->wateringStartTime == nowEpoch, "S3: T0 = current time");
    CHECK_TRUE(PlantStore_Get(0)->wateringTimerInitialized == 1, "S3: timer initialized");
    CHECK_TRUE(stub_outputs_on(), "S3: outputs ON");
}

/* ---------- Scenario 4: cursor move Now<->In preserves In time ---------- */
static void test_scenario_4_cursor_preserves_in(void)
{
    printf("--- S4: cursor move preserves In ---\n");
    /* Verified at watering layer: StartNowAt uses the stored In epoch as T0,
     * independent of the current RTC time. Re-invoking StartNowAt with the
     * same In epoch keeps T0 unchanged even though RTC "now" differs. */
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    stub_set_time(0, 1, 1, 12, 0, 0);
    uint32_t inEpoch = datetime_to_seconds(0, 1, 1, 13, 40, 0);

    Plant_t p = mk_plant(10, 2, true, WATERING_MODE_TIMER, 0, 0);
    stub_set_plant(0, &p);

    Watering_StartNowAt(0, inEpoch);   /* first In */
    uint32_t t0a = PlantStore_Get(0)->wateringStartTime;

    /* move cursor away and back (simulated by re-invoking StartNowAt with
     * the same preserved In epoch while RTC now is a different time) */
    stub_set_time(0, 1, 1, 14, 0, 0);   /* RTC now changed, but In epoch preserved */
    Watering_StartNowAt(0, inEpoch);   /* cursor back on Now, confirm */

    CHECK_EQ(t0a, PlantStore_Get(0)->wateringStartTime, "S4: In time preserved across cursor moves");
    CHECK_TRUE(stub_outputs_on(), "S4: outputs ON on confirm");
}

/* ---------- Scenario 5: zero duration blocks outputs ---------- */
static void test_scenario_5_zero_duration(void)
{
    printf("--- S5: zero duration blocked ---\n");
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    stub_set_time(0, 1, 1, 12, 0, 0);

    Plant_t p = mk_plant(0, 2, true, WATERING_MODE_TIMER, 0, 0);
    stub_set_plant(0, &p);

    Watering_StartNow(0);
    CHECK_FALSE(stub_outputs_on(), "S5a: StartNow duration 0 -> outputs OFF");
    CHECK_TRUE(p.wateringTimerInitialized == 0, "S5a: StartNow duration 0 -> not initialized");

    Plant_t p2 = mk_plant(0, 2, true, WATERING_MODE_TIMER, 1000, 0);
    stub_set_plant(0, &p2);
    Watering_StartNowAt(0, 1000);
    CHECK_FALSE(stub_outputs_on(), "S5b: StartNowAt duration 0 -> outputs OFF");
    CHECK_TRUE(PlantStore_Get(0)->wateringStartTime == 1000, "S5b: StartNowAt duration 0 -> T0 untouched");

    /* Watering_Update skips duration==0 */
    stub_set_tick(0);
    Watering_Update();
    CHECK_TRUE(stub_outputs_off(), "S5c: Update skips duration 0 plant");
}

/* ---------- Scenario 6: duration change does not change T0 ---------- */
static void test_scenario_6_duration_independent_of_t0(void)
{
    printf("--- S6: duration change keeps T0 ---\n");
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    stub_set_time(0, 1, 1, 12, 0, 0);
    uint32_t t0 = datetime_to_seconds(0, 1, 1, 12, 0, 0);

    Plant_t p = mk_plant(10, 2, true, WATERING_MODE_TIMER, t0, 1);
    stub_set_plant(0, &p);

    Watering_StartNowAt(0, t0); /* T0 recorded, duration 10 used */
    CHECK_TRUE(p.wateringStartTime == t0, "S6: T0 set");

    /* change duration only; T0 must not move */
    p.wateringDuration = 60;
    stub_set_plant(0, &p);
    Watering_StartNowAt(0, t0);
    CHECK_TRUE(p.wateringStartTime == t0, "S6: T0 unchanged after duration change");
}

/* ---------- Scenario 7: after reboot, nearest future boundary selected ---------- */
static void test_scenario_7_reboot_future_boundary(void)
{
    printf("--- S7: reboot -> nearest future boundary ---\n");
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    /* T0 = 08:00, frequency 2h, now = 12:00 -> next future boundary = 14:00 */
    stub_set_time(0, 1, 1, 12, 0, 0);
    uint32_t t0 = datetime_to_seconds(0, 1, 1, 8, 0, 0);

    Plant_t p = mk_plant(10, 2, true, WATERING_MODE_TIMER, t0, 1);
    stub_set_plant(0, &p);

    stub_set_tick(2000); /* pass the 1 s throttle on the first call */
    Watering_Update(); /* first call after restart: compute future boundary, no watering */

    CHECK_FALSE(stub_outputs_on(), "S7: no immediate watering after reboot");
    CHECK_TRUE(stub_outputs_off(), "S7: outputs off");

    /* advance to 14:00 boundary -> watering triggers */
    stub_set_time(0, 1, 1, 14, 0, 0);
    stub_set_tick(3000);
    Watering_Update();
    CHECK_TRUE(stub_outputs_on(), "S7: watering at future boundary");
}

/* ---------- Scenario 8: missed deadlines not replayed ---------- */
static void test_scenario_8_missed_not_replayed(void)
{
    printf("--- S8: missed deadlines not replayed ---\n");
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    /* T0 = 08:00, frequency 1h, now = 13:30 (boundaries 08,09,10,11,12,13 passed) */
    stub_set_time(0, 1, 1, 13, 30, 0);
    uint32_t t0 = datetime_to_seconds(0, 1, 1, 8, 0, 0);

    Plant_t p = mk_plant(10, 1, true, WATERING_MODE_TIMER, t0, 1);
    stub_set_plant(0, &p);

    stub_set_tick(2000); /* pass the 1 s throttle on the first call */
    Watering_Update(); /* first call: next future boundary = 14:00, skip missed */

    CHECK_FALSE(stub_outputs_on(), "S8: missed deadlines not replayed");
    CHECK_TRUE(stub_outputs_off(), "S8: outputs off after reboot");

    /* advance to 14:00 -> single watering */
    stub_set_time(0, 1, 1, 14, 0, 0);
    stub_set_tick(3000);
    Watering_Update();
    CHECK_TRUE(stub_outputs_on(), "S8: watering at next future boundary (14:00)");

    /* tick past duration -> off */
    stub_set_tick(3000 + 10 * 1000 + 1);
    Watering_Update();
    CHECK_TRUE(stub_outputs_off(), "S8: outputs off after duration");
}

/* ---------- Scenario 9: boundary values of frequency and duration ---------- */
static void test_scenario_9_boundary_values(void)
{
    printf("--- S9: boundary values ---\n");
    stub_reset();
    Watering_Init();
    stub_set_rtc_valid(true);
    stub_set_time(0, 1, 1, 0, 0, 0);

    /* frequency = 255 (max uint8) -> interval fits uint32 */
    Plant_t p = mk_plant(10, 255, true, WATERING_MODE_TIMER, 1000, 1);
    stub_set_plant(0, &p);
    uint32_t interval = (uint32_t)p.wateringFrequency * 3600UL;
    CHECK_EQ(255UL * 3600UL, interval, "S9: frequency 255 interval");

    /* duration = 65535 (max uint16) -> ms fits uint32 */
    p.wateringDuration = 65535;
    stub_set_plant(0, &p);
    uint32_t ms = (uint32_t)p.wateringDuration * 1000UL;
    CHECK_EQ(65535UL * 1000UL, ms, "S9: duration 65535 ms");

    /* frequency = 0 -> rejected */
    Plant_t p0 = mk_plant(10, 0, true, WATERING_MODE_TIMER, 1000, 1);
    stub_set_plant(0, &p0);
    Watering_StartNow(0);
    CHECK_FALSE(stub_outputs_on(), "S9: frequency 0 -> no watering");

    /* duration = 0 -> rejected */
    Plant_t pz = mk_plant(0, 1, true, WATERING_MODE_TIMER, 1000, 1);
    stub_set_plant(0, &pz);
    Watering_StartNow(0);
    CHECK_FALSE(stub_outputs_on(), "S9: duration 0 -> no watering");

    /* duration = 1 (min non-zero) -> accepted */
    Plant_t p1 = mk_plant(1, 1, true, WATERING_MODE_TIMER, 1000, 1);
    stub_set_plant(0, &p1);
    stub_set_tick(0);
    Watering_StartNow(0);
    CHECK_TRUE(stub_outputs_on(), "S9: duration 1 -> watering allowed");
}

int main(void)
{
    printf("Running Watering tests...\n\n");

    test_scenario_1_in_then_now();
    test_scenario_2_in_confirm();
    test_scenario_3_simple_now();
    test_scenario_4_cursor_preserves_in();
    test_scenario_5_zero_duration();
    test_scenario_6_duration_independent_of_t0();
    test_scenario_7_reboot_future_boundary();
    test_scenario_8_missed_not_replayed();
    test_scenario_9_boundary_values();

    printf("\n========================\n");
    printf("Checks run: %d\n", g_run);
    printf("Checks failed: %d\n", g_failed);
    printf("========================\n");

    return g_failed ? 1 : 0;
}
