/*
 * Minimal unit-test harness for host builds.
 */
#ifndef TEST_H
#define TEST_H

#include <math.h>
#include <stdio.h>

extern int g_test_checks;
extern int g_test_failures;

#define CHECK(cond)                                                              \
    do {                                                                         \
        g_test_checks++;                                                         \
        if (!(cond)) {                                                           \
            g_test_failures++;                                                   \
            printf("    FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                        \
    } while (0)

#define CHECK_EQ(a, b)                                                           \
    do {                                                                         \
        long long va_ = (long long)(a);                                          \
        long long vb_ = (long long)(b);                                          \
        g_test_checks++;                                                         \
        if (va_ != vb_) {                                                        \
            g_test_failures++;                                                   \
            printf("    FAIL %s:%d: %s == %s (%lld != %lld)\n", __FILE__,        \
                   __LINE__, #a, #b, va_, vb_);                                  \
        }                                                                        \
    } while (0)

#define CHECK_NEAR(a, b, tol)                                                    \
    do {                                                                         \
        double va_ = (double)(a);                                                \
        double vb_ = (double)(b);                                                \
        g_test_checks++;                                                         \
        if (!(fabs(va_ - vb_) <= (double)(tol))) {                               \
            g_test_failures++;                                                   \
            printf("    FAIL %s:%d: %s ~= %s (%.9g vs %.9g)\n", __FILE__,       \
                   __LINE__, #a, #b, va_, vb_);                                  \
        }                                                                        \
    } while (0)

#define RUN(fn)                                                                  \
    do {                                                                         \
        printf("  %s\n", #fn);                                                   \
        fn();                                                                    \
    } while (0)

/* Suites */
void suite_protocol(void);
void suite_conditioning(void);
void suite_tapers(void);
void suite_tap_tempo(void);
void suite_display(void);
void suite_fmt(void);
void suite_mixer(void);
void suite_session(void);

#endif /* TEST_H */
