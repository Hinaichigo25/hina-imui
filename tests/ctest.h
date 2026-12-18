/*
 * ctest.h - Tiny single-header C17 unit test harness.
 *
 * Output lines match tools/runtests.ps1:
 *   [OK] <name>
 *   [FAILED] <name>
 *   [SKIPPED] <name>
 *
 * Usage:
 *   #include "ctest.h"
 *
 *   CTEST_SUITE("my suite") {
 *       CTEST("addition") {
 *           CHECK_EQ_INT(1 + 1, 2);
 *       }
 *       CTEST("later") {
 *           CTEST_SKIP("not ready");
 *       }
 *   }
 *
 *   CTEST_MAIN()
 */
#ifndef HINA_IMUI_CTEST_H
#define HINA_IMUI_CTEST_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void (*ctest_suite_fn)(void);

typedef struct ctest_state {
    const char *filter;
    const char *current_name;
    int test_active;
    int test_failed;
    int test_skipped;
    int passed;
    int failed;
    int skipped;
    ctest_suite_fn suites[64];
    const char *suite_names[64];
    int suite_count;
} ctest_state;

static ctest_state g_ctest = {0};

static inline void ctest_finish_current(void) {
    if (!g_ctest.test_active) {
        return;
    }
    if (g_ctest.test_skipped) {
        printf("[SKIPPED] %s\n", g_ctest.current_name);
        g_ctest.skipped++;
    } else if (g_ctest.test_failed) {
        printf("[FAILED] %s\n", g_ctest.current_name);
        g_ctest.failed++;
    } else {
        printf("[OK] %s\n", g_ctest.current_name);
        g_ctest.passed++;
    }
    fflush(stdout);
    g_ctest.test_active = 0;
}

static inline int ctest_begin_test(const char *name) {
    ctest_finish_current();
    if (g_ctest.filter && g_ctest.filter[0] != '\0') {
        if (!strstr(name, g_ctest.filter)) {
            return 0;
        }
    }
    g_ctest.current_name = name;
    g_ctest.test_active = 1;
    g_ctest.test_failed = 0;
    g_ctest.test_skipped = 0;
    return 1;
}

static inline void ctest_register_suite(const char *name, ctest_suite_fn fn) {
    if (g_ctest.suite_count < (int)(sizeof(g_ctest.suites) / sizeof(g_ctest.suites[0]))) {
        g_ctest.suite_names[g_ctest.suite_count] = name;
        g_ctest.suites[g_ctest.suite_count] = fn;
        g_ctest.suite_count++;
    }
}

static inline int ctest_run_all(int argc, char **argv) {
    g_ctest.filter = (argc > 1 && argv && argv[1]) ? argv[1] : NULL;
    for (int i = 0; i < g_ctest.suite_count; i++) {
        printf("Suite: %s\n", g_ctest.suite_names[i]);
        fflush(stdout);
        g_ctest.suites[i]();
        ctest_finish_current();
    }
    printf("Summary: %d passed, %d failed, %d skipped\n",
           g_ctest.passed, g_ctest.failed, g_ctest.skipped);
    fflush(stdout);
    return g_ctest.failed == 0 ? 0 : 1;
}

#define CTEST_CAT_INNER(a, b) a##b
#define CTEST_CAT(a, b) CTEST_CAT_INNER(a, b)

/* Runs fn before main, which is how suites register themselves. */
#ifdef _MSC_VER
#pragma section(".CRT$XCU", read)
#define CTEST_BEFORE_MAIN(fn)                                                   \
    static void fn(void);                                                       \
    __declspec(allocate(".CRT$XCU")) void (*CTEST_CAT(fn, _at))(void) = fn;     \
    static void fn(void)
#else
#define CTEST_BEFORE_MAIN(fn) __attribute__((constructor)) static void fn(void)
#endif

#define CTEST_SUITE(name)                                                       \
    static void CTEST_CAT(ctest_suite_fn_, __LINE__)(void);                     \
    CTEST_BEFORE_MAIN(CTEST_CAT(ctest_reg_, __LINE__)) {                        \
        ctest_register_suite((name), CTEST_CAT(ctest_suite_fn_, __LINE__));     \
    }                                                                           \
    static void CTEST_CAT(ctest_suite_fn_, __LINE__)(void)

#define CTEST(name) \
    for (int ctest_once_ = ctest_begin_test(name); ctest_once_; ctest_once_ = 0)

#define CTEST_SKIP(reason)                                                      \
    do {                                                                        \
        printf("  skip: %s (%s:%d)\n", (reason), __FILE__, __LINE__);           \
        g_ctest.test_skipped = 1;                                               \
        break;                                                                  \
    } while (0)

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            printf("  %s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond);   \
            g_ctest.test_failed = 1;                                            \
        }                                                                       \
    } while (0)

#define CHECK_EQ_INT(a, b)                                                      \
    do {                                                                        \
        long long ctest_a_ = (long long)(a);                                    \
        long long ctest_b_ = (long long)(b);                                    \
        if (ctest_a_ != ctest_b_) {                                             \
            printf("  %s:%d: expected %lld, got %lld (%s == %s)\n",             \
                   __FILE__, __LINE__, ctest_b_, ctest_a_, #a, #b);             \
            g_ctest.test_failed = 1;                                            \
        }                                                                       \
    } while (0)

#define CHECK_EQ_STR(a, b)                                                      \
    do {                                                                        \
        const char *ctest_a_ = (a);                                             \
        const char *ctest_b_ = (b);                                             \
        if (!ctest_a_ || !ctest_b_ || strcmp(ctest_a_, ctest_b_) != 0) {        \
            printf("  %s:%d: expected \"%s\", got \"%s\" (%s == %s)\n",         \
                   __FILE__, __LINE__,                                          \
                   ctest_b_ ? ctest_b_ : "(null)",                              \
                   ctest_a_ ? ctest_a_ : "(null)",                              \
                   #a, #b);                                                     \
            g_ctest.test_failed = 1;                                            \
        }                                                                       \
    } while (0)

#define CHECK_NEAR(a, b, eps)                                                   \
    do {                                                                        \
        double ctest_a_ = (double)(a);                                          \
        double ctest_b_ = (double)(b);                                          \
        double ctest_e_ = (double)(eps);                                        \
        if (isnan(ctest_a_) || isnan(ctest_b_) ||                               \
            fabs(ctest_a_ - ctest_b_) > ctest_e_) {                             \
            printf("  %s:%d: expected %.17g +/- %.3g, got %.17g\n",             \
                   __FILE__, __LINE__, ctest_b_, ctest_e_, ctest_a_);           \
            g_ctest.test_failed = 1;                                            \
        }                                                                       \
    } while (0)

#define CTEST_MAIN()                                                            \
    int main(int argc, char **argv) {                                           \
        return ctest_run_all(argc, argv);                                       \
    }

#endif /* HINA_IMUI_CTEST_H */
