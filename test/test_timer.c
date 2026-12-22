#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "mock_ds1302.h"
#include "../Core/Inc/timer.h"

static DateTime_t g_test_time = {0};

void DS1302_GetTime(DateTime_t *time)
{
    *time = g_test_time;
}

void test_set_time(uint8_t year, uint8_t month, uint8_t date,
                   uint8_t hour, uint8_t min, uint8_t sec)
{
    g_test_time.year = year;
    g_test_time.month = month;
    g_test_time.date = date;
    g_test_time.hour = hour;
    g_test_time.min = min;
    g_test_time.sec = sec;
    g_test_time.weekday = 0;
}

static uint8_t days_in_month(uint16_t year, uint8_t month)
{
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && (year % 400 == 0 || (year % 4 == 0 && year % 100 != 0)))
        return 29;
    return days[month - 1];
}

static uint32_t datetime_to_seconds(uint8_t year, uint8_t month, uint8_t date,
                                    uint8_t hour, uint8_t min, uint8_t sec)
{
    uint16_t full_year = year + 2000U;
    uint32_t days = 0;

    for (uint16_t y = 2000; y < full_year; y++) {
        days += (y % 400 == 0 || (y % 4 == 0 && y % 100 != 0)) ? 366 : 365;
    }

    for (uint8_t m = 1; m < month; m++) {
        days += days_in_month(full_year, m);
    }

    days += date - 1;

    return days * 86400UL + hour * 3600UL + min * 60UL + sec;
}

static int g_tests_run = 0;
static int g_tests_failed = 0;

#define ASSERT_EQ(expected, actual, msg) \
    do { \
        g_tests_run++; \
        if ((expected) != (actual)) { \
            g_tests_failed++; \
            printf("FAIL: %s (line %d): expected %lu, got %lu\n", msg, __LINE__, (unsigned long)(expected), (unsigned long)(actual)); \
        } else { \
            printf("PASS: %s\n", msg); \
        } \
    } while (0)

#define ASSERT_TRUE(expr, msg) \
    do { \
        g_tests_run++; \
        if (!(expr)) { \
            g_tests_failed++; \
            printf("FAIL: %s (line %d)\n", msg, __LINE__); \
        } else { \
            printf("PASS: %s\n", msg); \
        } \
    } while (0)

#define ASSERT_FALSE(expr, msg) \
    do { \
        g_tests_run++; \
        if ((expr)) { \
            g_tests_failed++; \
            printf("FAIL: %s (line %d)\n", msg, __LINE__); \
        } else { \
            printf("PASS: %s\n", msg); \
        } \
    } while (0)

void test_timer_init(void)
{
    Timer_t timer;
    TimerInit(&timer);
    ASSERT_EQ(0, timer.startTime, "TimerInit: startTime should be 0");
    ASSERT_EQ(0, timer.duration, "TimerInit: duration should be 0");
    ASSERT_FALSE(timer.isRunning, "TimerInit: isRunning should be false");
}

void test_timer_start_basic(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    uint32_t expected_start = datetime_to_seconds(0, 1, 1, 12, 0, 0);
    ASSERT_EQ(expected_start, timer.startTime, "TimerStart: startTime should match mock time");
    ASSERT_EQ(3600, timer.duration, "TimerStart: duration should be set");
    ASSERT_TRUE(timer.isRunning, "TimerStart: isRunning should be true");
}

void test_timer_start_updates_on_restart(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 1000);
    test_set_time(0, 1, 1, 13, 0, 0);
    TimerStart(&timer, 2000);
    uint32_t expected_start = datetime_to_seconds(0, 1, 1, 13, 0, 0);
    ASSERT_EQ(expected_start, timer.startTime, "TimerStart restart: startTime should update to new mock time");
    ASSERT_EQ(2000, timer.duration, "TimerStart restart: duration should update");
    ASSERT_TRUE(timer.isRunning, "TimerStart restart: isRunning should be true");
}

void test_timer_stop(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    TimerStop(&timer);
    ASSERT_FALSE(timer.isRunning, "TimerStop: isRunning should be false");
    ASSERT_EQ(0, TimerGetElapsed(&timer), "TimerGetElapsed after stop should return 0");
}

void test_timer_get_elapsed_zero(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    test_set_time(0, 1, 1, 12, 0, 0);
    ASSERT_EQ(0, TimerGetElapsed(&timer), "TimerGetElapsed: 0 seconds after start");
}

void test_timer_get_elapsed_partial(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    test_set_time(0, 1, 1, 12, 30, 0);
    ASSERT_EQ(1800, TimerGetElapsed(&timer), "TimerGetElapsed: 30 minutes partial");
}

void test_timer_get_elapsed_full(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    test_set_time(0, 1, 1, 13, 0, 0);
    ASSERT_EQ(3600, TimerGetElapsed(&timer), "TimerGetElapsed: 1 hour full duration");
}

void test_timer_get_elapsed_long_interval(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 0, 0, 0);
    TimerStart(&timer, 86400 * 10);
    test_set_time(0, 1, 11, 0, 0, 0);
    ASSERT_EQ(86400 * 10, TimerGetElapsed(&timer), "TimerGetElapsed: 10 days interval");
}

void test_timer_is_expired_not_expired(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    test_set_time(0, 1, 1, 12, 30, 0);
    ASSERT_FALSE(TimerIsExpired(&timer), "TimerIsExpired: not expired at 30 min of 1 hour");
}

void test_timer_is_expired_at_duration(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    test_set_time(0, 1, 1, 13, 0, 0);
    ASSERT_TRUE(TimerIsExpired(&timer), "TimerIsExpired: expired exactly at duration");
}

void test_timer_is_expired_after_duration(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    test_set_time(0, 1, 1, 13, 30, 0);
    ASSERT_TRUE(TimerIsExpired(&timer), "TimerIsExpired: expired after duration");
}

void test_timer_is_expired_stopped(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 3600);
    test_set_time(0, 1, 1, 13, 0, 0);
    TimerStop(&timer);
    ASSERT_FALSE(TimerIsExpired(&timer), "TimerIsExpired: not expired after stop");
}

void test_calendar_midnight_transition(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 23, 59, 50);
    TimerStart(&timer, 20);
    test_set_time(0, 1, 2, 0, 0, 10);
    ASSERT_EQ(20, TimerGetElapsed(&timer), "Calendar: midnight transition");
    ASSERT_TRUE(TimerIsExpired(&timer), "Calendar: expired after midnight transition");
}

void test_calendar_month_end_transition(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 31, 23, 59, 50);
    TimerStart(&timer, 20);
    test_set_time(0, 2, 1, 0, 0, 10);
    ASSERT_EQ(20, TimerGetElapsed(&timer), "Calendar: month end transition (Jan 31 -> Feb 1)");
    ASSERT_TRUE(TimerIsExpired(&timer), "Calendar: expired after month end transition");
}

void test_calendar_year_end_transition(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(99, 12, 31, 23, 59, 50);
    TimerStart(&timer, 20);
    test_set_time(100, 1, 1, 0, 0, 10);
    ASSERT_EQ(20, TimerGetElapsed(&timer), "Calendar: year end transition (year 99 -> 100)");
    ASSERT_TRUE(TimerIsExpired(&timer), "Calendar: expired after year end transition");
}

void test_calendar_feb_regular_year(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(1, 2, 28, 23, 59, 50);
    TimerStart(&timer, 20);
    test_set_time(1, 3, 1, 0, 0, 10);
    ASSERT_EQ(20, TimerGetElapsed(&timer), "Calendar: Feb 28 -> Mar 1 (non-leap year 2001)");
    ASSERT_TRUE(TimerIsExpired(&timer), "Calendar: expired after Feb regular year transition");
}

void test_calendar_feb_leap_year(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(4, 2, 29, 23, 59, 50);
    TimerStart(&timer, 20);
    test_set_time(4, 3, 1, 0, 0, 10);
    ASSERT_EQ(20, TimerGetElapsed(&timer), "Calendar: Feb 29 -> Mar 1 (leap year 2004)");
    ASSERT_TRUE(TimerIsExpired(&timer), "Calendar: expired after Feb leap year transition");
}

void test_calendar_one_week(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 86400 * 7);
    test_set_time(0, 1, 8, 12, 0, 0);
    ASSERT_EQ(86400 * 7, TimerGetElapsed(&timer), "Calendar: 1 week interval");
    ASSERT_TRUE(TimerIsExpired(&timer), "Calendar: expired after 1 week");
}

void test_calendar_two_weeks(void)
{
    Timer_t timer;
    TimerInit(&timer);
    test_set_time(0, 1, 1, 12, 0, 0);
    TimerStart(&timer, 86400 * 14);
    test_set_time(0, 1, 15, 12, 0, 0);
    ASSERT_EQ(86400 * 14, TimerGetElapsed(&timer), "Calendar: 2 weeks interval");
    ASSERT_TRUE(TimerIsExpired(&timer), "Calendar: expired after 2 weeks");
}

void test_combined_scenario(void)
{
    Timer_t timer;
    TimerInit(&timer);

    test_set_time(0, 6, 15, 10, 0, 0);
    TimerStart(&timer, 3600);

    test_set_time(0, 6, 15, 10, 30, 0);
    ASSERT_EQ(1800, TimerGetElapsed(&timer), "Combined: 30 min elapsed");
    ASSERT_FALSE(TimerIsExpired(&timer), "Combined: not expired at 30 min");

    TimerStop(&timer);
    ASSERT_FALSE(TimerIsRunning(&timer), "Combined: stopped");
    ASSERT_EQ(0, TimerGetElapsed(&timer), "Combined: elapsed 0 after stop");

    test_set_time(0, 6, 15, 11, 0, 0);
    TimerStart(&timer, 1800);

    test_set_time(0, 6, 15, 11, 15, 0);
    ASSERT_EQ(900, TimerGetElapsed(&timer), "Combined: 15 min after restart");
    ASSERT_FALSE(TimerIsExpired(&timer), "Combined: not expired at 15 min of 30 min");

    test_set_time(0, 6, 15, 11, 30, 0);
    ASSERT_EQ(1800, TimerGetElapsed(&timer), "Combined: 30 min after restart");
    ASSERT_TRUE(TimerIsExpired(&timer), "Combined: expired at 30 min after restart");
}

int main(void)
{
    printf("Running Timer tests...\n\n");

    test_timer_init();
    test_timer_start_basic();
    test_timer_start_updates_on_restart();
    test_timer_stop();
    test_timer_get_elapsed_zero();
    test_timer_get_elapsed_partial();
    test_timer_get_elapsed_full();
    test_timer_get_elapsed_long_interval();
    test_timer_is_expired_not_expired();
    test_timer_is_expired_at_duration();
    test_timer_is_expired_after_duration();
    test_timer_is_expired_stopped();
    test_calendar_midnight_transition();
    test_calendar_month_end_transition();
    test_calendar_year_end_transition();
    test_calendar_feb_regular_year();
    test_calendar_feb_leap_year();
    test_calendar_one_week();
    test_calendar_two_weeks();
    test_combined_scenario();

    printf("\n========================\n");
    printf("Tests run: %d\n", g_tests_run);
    printf("Tests failed: %d\n", g_tests_failed);
    printf("========================\n");

    return g_tests_failed ? 1 : 0;
}