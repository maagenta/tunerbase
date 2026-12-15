/* Minimal test helpers, usable from C and C++. */
#ifndef TB_TESTS_CHECK_H
#define TB_TESTS_CHECK_H

#include <stdio.h>

static int check_failures = 0;
static int check_count = 0;

#define CHECK(cond, ...)                                        \
    do {                                                        \
        ++check_count;                                          \
        if (!(cond)) {                                          \
            ++check_failures;                                   \
            printf("  FAIL %s:%d: ", __FILE__, __LINE__);       \
            printf(__VA_ARGS__);                                \
            printf("\n");                                       \
        }                                                       \
    } while (0)

#define CHECK_SUMMARY(name)                                                      \
    (printf("%s: %d checks, %d failed\n", (name), check_count, check_failures), \
     check_failures == 0 ? 0 : 1)

#endif
