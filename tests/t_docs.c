/* t_docs.c - keeps the pages in docs/ true: their code must be in the files that are compiled, and nothing may be missing. */
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctest.h"

static char *slurp(const char *name) { /* never freed: a handful of small files */
    char path[1024];
    snprintf(path, sizeof path, IMUI_ROOT "/%s", name);
    FILE *f = fopen(path, "rb");
    if (!f) return printf("  cannot read %s\n", path), NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    char *b = calloc(1, (size_t)n + 2);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) *b = 0;
    fclose(f);
    return b;
}
/* Each line without its indent, and no \r, so a page may show a function's inside on its own. */
static char *flat(const char *s, size_t n) {
    char *b = calloc(1, n + 3), *o = b;
    if (!b) return NULL;
    *o++ = '\n';
    for (const char *e = s + n; s < e;) {
        while (s < e && (*s == ' ' || *s == '\t')) s++;
        while (s < e && *s != '\n') {
            if (*s != '\r') *o++ = *s;
            s++;
        }
        if (s < e) *o++ = '\n', s++;
    }
    if (o[-1] != '\n') *o++ = '\n';
    return b;
}
/* Every ```c block of the page, piece by piece between its empty lines, must be somewhere in the code. */
static int missing_code(const char *page, const char *code, int *pieces) {
    int bad = 0;
    for (const char *p = page; (p = strstr(p, "```c\n"));) {
        const char *e = strstr(p += 5, "\n```");
        if (!e) return bad + 1;
        char *b = flat(p, (size_t)(e - p) + 1);
        for (char *s = b + 1; *s;) {
            char *end = strstr(s, "\n\n"), was = 0;
            if (end) was = end[1], end[1] = 0;
            ++*pieces;
            s[-1] = '\n';
            if (!strstr(code, s - 1)) bad++, printf("  not in the code:\n%s", s);
            if (!end) break;
            end[1] = was;
            for (s = end + 2; *s == '\n';) s++;
        }
        free(b);
        p = e + 4;
    }
    return bad;
}
/* Links and pictures that point into the repository. */
static int dead_links(const char *page, const char *dir) {
    static const char *const start[] = {"](", "src=\""};
    int bad = 0;
    for (int k = 0; k < 2; k++)
        for (const char *p = page; (p = strstr(p, start[k]));) {
            p += strlen(start[k]);
            size_t n = strcspn(p, "#)\"\n");
            char path[1024];
            if (!n || !strncmp(p, "http", 4)) continue;
            snprintf(path, sizeof path, IMUI_ROOT "/%s%.*s", dir, (int)n, p);
            FILE *f = strchr(p, '.') && strchr(p, '.') < p + n ? fopen(path, "rb") : NULL;
            if (f) fclose(f);
            else if (memchr(p, '.', n) && path[strlen(path) - 1] != '.' && strrchr(path, '.') > strrchr(path, '/')) bad++, printf("  dead link: %s\n", path);
        }
    return bad;
}

CTEST_SUITE("docs") {
    char *widgets = slurp("docs/widgets.md"), *tutorial = slurp("docs/tutorial.md"), *slow = slurp("docs/slow_work.md"), *themes = slurp("docs/themes.md"), *im = slurp("src/im.h");
    CTEST("the code in widgets.md is compiled") {
        char *c = slurp("docs/widgets.c");
        CHECK(widgets && c);
        if (!widgets || !c) return;
        /* the explanation at the top shows the frame around the examples, so start after it */
        const char *from = strstr(widgets, "## Buttons and choices");
        char *code = flat(c, strlen(c));
        int n = 0;
        CHECK(from != NULL);
        CHECK_EQ_INT(missing_code(from ? from : widgets, code, &n), 0);
        CHECK(n >= 28);
        n = 0;
        CHECK_EQ_INT(missing_code("```c\nno_such_call(u);\n```", "\nsomething else\n", &n), 1); /* it does notice */
    }
    CTEST("the code in tutorial.md is compiled") {
        size_t cap = 1 << 17;
        char *all = calloc(1, cap);
        for (int i = 1; i <= 5 && all; i++) {
            char name[64];
            snprintf(name, sizeof name, "docs/tutorial/step%d.c", i);
            char *c = slurp(name);
            CHECK(c && strlen(all) + strlen(c) + 2 < cap);
            if (!c) return;
            char *f = flat(c, strlen(c));
            strcat(all, f);
            free(f), free(c);
        }
        int n = 0;
        CHECK(tutorial && all);
        if (!tutorial || !all) return;
        CHECK_EQ_INT(missing_code(tutorial, all, &n), 0);
        CHECK(n >= 10);
        free(all);
    }
    CTEST("the code in slow_work.md is compiled") {
        char *c = slurp("docs/tutorial/slow_work.c");
        CHECK(slow && c);
        if (!slow || !c) return;
        int n = 0;
        CHECK_EQ_INT(missing_code(slow, flat(c, strlen(c)), &n), 0);
        CHECK(n >= 4);
    }
    CTEST("every line of a theme is explained in themes.md") {
        char *ini = slurp("ui/themes/dark.ini");
        int n = 0;
        CHECK(ini && themes);
        for (const char *p = ini; p && themes && *p;) {
            size_t len = strcspn(p, "\n"), key = strspn(p, "abcdefghijklmnopqrstuvwxyz_");
            char name[64];
            if (key && p[key + strspn(p + key, " ")] == '=') {
                snprintf(name, sizeof name, "`%.*s`", (int)key, p), n++;
                CHECK(strstr(themes, name) != NULL);
                if (!strstr(themes, name)) printf("  %s is not in docs/themes.md\n", name);
            }
            p += len, p += *p == '\n';
        }
        CHECK(n > 40);
    }
    CTEST("every function in im.h is explained") {
        CHECK(im && widgets);
        if (!im || !widgets) return;
        int n = 0;
        for (const char *p = im; (p = strstr(p, "im_"));) {
            size_t len = 0;
            while (isalnum((unsigned char)p[len]) || p[len] == '_') len++;
            char name[64];
            snprintf(name, sizeof name, "%.*s", (int)len, p);
            if (p[len] == '(') {
                n++;
                CHECK(strstr(widgets, name) != NULL);
                if (!strstr(widgets, name)) printf("  %s is not in docs/widgets.md\n", name);
            }
            p += len;
        }
        CHECK(n > 40);
    }
    CTEST("links and pictures exist") {
        char *readme = slurp("README.md"), *design = slurp("DESIGN.md");
        CHECK(readme && design && widgets && tutorial && slow);
        if (!readme || !design || !widgets || !tutorial || !slow || !themes) return;
        CHECK_EQ_INT(dead_links(readme, "") + dead_links(design, "") + dead_links(widgets, "docs/") + dead_links(tutorial, "docs/") + dead_links(slow, "docs/") + dead_links(themes, "docs/"), 0);
        CHECK_EQ_INT(dead_links("[x](no_such_file.c)", ""), 1);
    }
}

CTEST_MAIN()
