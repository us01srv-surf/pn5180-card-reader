/*
 * A small test harness for the tests that run on the host.
 */
#ifndef TEST_HARNESS_H
#define TEST_HARNESS_H

#include <stdio.h>
#include <string.h>

static int g_checks  = 0;
static int g_failed  = 0;
static int g_failed_checks = 0;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        g_checks++;                                                                                                    \
        if (!(condition)) {                                                                                            \
            g_failed++;                                                                                                \
            g_failed_checks++;                                                                                         \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);                                               \
        }                                                                                                              \
    } while (0)

#define CHECK_EQ_INT(actual, expected)                                                                                 \
    do {                                                                                                               \
        g_checks++;                                                                                                    \
        const long check_actual  = (long)(actual);                                                                     \
        const long check_expected = (long)(expected);                                                                  \
        if (check_actual != check_expected) {                                                                          \
            g_failed++;                                                                                                \
            g_failed_checks++;                                                                                         \
            printf("  FAIL %s:%d: %s is %ld, expected %ld\n", __FILE__, __LINE__, #actual, check_actual,               \
                   check_expected);                                                                                    \
        }                                                                                                              \
    } while (0)

#define CHECK_EQ_BYTES(actual, expected, length)                                                                       \
    do {                                                                                                               \
        g_checks++;                                                                                                    \
        if (memcmp((actual), (expected), (length)) != 0) {                                                             \
            g_failed++;                                                                                                \
            g_failed_checks++;                                                                                         \
            printf("  FAIL %s:%d: %s is not the expected bytes\n", __FILE__, __LINE__, #actual);                        \
        }                                                                                                              \
    } while (0)

#define TEST_REPORT(name)                                                                                              \
    do {                                                                                                               \
        if (g_failed == 0) {                                                                                           \
            printf("%s: %d checks passed\n", (name), g_checks);                                                         \
        } else {                                                                                                       \
            printf("%s: %d of %d checks failed\n", (name), g_failed_checks, g_checks);                                  \
        }                                                                                                              \
        return g_failed == 0 ? 0 : 1;                                                                                   \
    } while (0)

#endif
