#ifndef __SWUT_UNITY_MINI_H__
#define __SWUT_UNITY_MINI_H__

#include <stdio.h>
#include <math.h>

static int g_swut_total  = 0;
static int g_swut_passed = 0;
static int g_swut_failed = 0;
static int g_swut_cur_failed = 0;

#define TEST_ASSERT_TRUE(cond) do { \
    if (!(cond)) { \
        printf("  [FAIL] %s:%d: expected TRUE: %s\n", __FILE__, __LINE__, #cond); \
        g_swut_cur_failed = 1; \
        return; \
    } \
} while (0)

#define TEST_ASSERT_EQUAL_INT(expected, actual) do { \
    int _e = (int)(expected); \
    int _a = (int)(actual); \
    if (_e != _a) { \
        printf("  [FAIL] %s:%d: expected %d, got %d\n", __FILE__, __LINE__, _e, _a); \
        g_swut_cur_failed = 1; \
        return; \
    } \
} while (0)

#define TEST_ASSERT_FLOAT_WITHIN(delta, expected, actual) do { \
    double _d = fabs((double)(expected) - (double)(actual)); \
    if (_d > (double)(delta)) { \
        printf("  [FAIL] %s:%d: expected %.4f +/- %.4f, got %.4f\n", \
               __FILE__, __LINE__, (double)(expected), (double)(delta), (double)(actual)); \
        g_swut_cur_failed = 1; \
        return; \
    } \
} while (0)

#define RUN_TEST(fn) do { \
    g_swut_total++; \
    g_swut_cur_failed = 0; \
    setUp(); \
    fn(); \
    if (g_swut_cur_failed == 0) { \
        g_swut_passed++; \
        printf("[PASS] %02d. %s\n", g_swut_total, #fn); \
    } else { \
        g_swut_failed++; \
        printf("[FAIL] %02d. %s\n", g_swut_total, #fn); \
    } \
} while (0)

#endif
