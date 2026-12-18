/* t_imui.c - drives the library through its input functions, without a window. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "ctest.h"
#include "im.h"
#include "ui_int.h" /* dirty: whether a repaint is wanted */

#define THEME IMUI_FILES "/themes/dark.ini"
#define TMP(n) IMUI_TEST_DIR "/" n

static int calls;
static void cell(int row, int col, char *b, size_t cap, void *ud) { (void)ud, snprintf(b, cap, "row %d %d", row, col); }
static void quiet(ui *u, ui_rect r, void *ud) { (void)u, (void)r, (void)ud; }
static const ui_column cols[] = {{"Name", 0, false}, {"N", 60, true}};

static ui *app(void) {
    calls = 0;
    ui *u = ui_create(IMUI_FILES "/fonts", IMUI_FILES "/icons");
    if (!u) printf("ui_create failed\n"), exit(1);
    ui_resize(u, 1000, 700);
    return u;
}
static void click(ui *u, float x, float y) { ui_mouse_down(u, x, y, 1, 0), ui_mouse_up(u, x, y); }
static void click_on(ui *u, const ui_w *w) {
    ui_rect r = ui_where(w);
    click(u, r.x + r.w / 2, r.y + r.h / 2);
}
static const char *text(const ui_w *w) {
    static char b[256];
    ui_get_text(w, b, sizeof b);
    return b;
}
/* What the frame functions below show and change. Each test starts one of them with start(). */
static struct state {
    const char *id;
    float w, h;
    int flags, npanels;
    bool on[3], off[3], clickable;
    double a, b, c;
    int pick, pick2, row, rows, node, col;
    bool down;
    float bright;
    char text[256];
    ui_w *w1, *w2, *w3;
} T;
static ui *start(im_fn fn, struct state s) {
    ui *u = app();
    T = s;
    im_start(u, fn, NULL);
    return u;
}
#define STATE(...) ((struct state){__VA_ARGS__})
#define FRAME(name) static void name(ui *u, double seconds, void *app)
#define UNUSED (void)seconds, (void)app
static char *slurp(const char *path) {
    static char b[8192];
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(b, 1, sizeof b - 1, f) : 0;
    if (f) fclose(f);
    b[n] = 0;
    return b;
}
static void spit(const char *path, const char *s) {
    FILE *f = fopen(path, "wb");
    if (f) fwrite(s, 1, strlen(s), f), fclose(f);
}
/* Windows may give two quick writes the same time stamp, so move it on by hand. */
static void touch(const char *path, int seconds) {
    HANDLE h = CreateFileA(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    FILETIME t;
    GetSystemTimeAsFileTime(&t);
    ULARGE_INTEGER v = {.LowPart = t.dwLowDateTime, .HighPart = t.dwHighDateTime};
    v.QuadPart += (ULONGLONG)seconds * 10000000u;
    t.dwLowDateTime = v.LowPart, t.dwHighDateTime = v.HighPart;
    SetFileTime(h, NULL, NULL, &t);
    CloseHandle(h);
}

CTEST_SUITE("theme files") {
    CTEST("the built-in theme has the dark theme's colors") {
        ui_theme a, b;
        ui_theme_default(&a);
        memset(&b, 0, sizeof b);
        ui_theme_parse(&b, slurp(THEME));
        for (int i = 0; i < UI_COLOR_COUNT; i++) CHECK_EQ_INT(a.c[i], b.c[i]);
        CHECK(a.icon_shade == b.icon_shade && a.rainbow_steps == b.rainbow_steps);
    }
    CTEST("every key in the dark theme is understood") {
        ui_theme t;
        ui_theme_default(&t);
        CHECK_EQ_INT(ui_theme_parse(&t, slurp(THEME)), UI_COLOR_COUNT + 13 + 3);
        CHECK_EQ_INT((int)t.c[UI_window], 0x281339);
        CHECK_EQ_INT((int)t.font_size, 18);
    }
    CTEST("bad values are skipped and sizes are limited") {
        ui_theme t;
        ui_theme_default(&t);
        int n = ui_theme_parse(&t, "window = #12\nwindow = purple\nnonsense\n= 3\nline = abc\nrow_height = 9999\nstyle = plain ; note");
        CHECK_EQ_INT(n, 2);
        CHECK_EQ_INT((int)t.c[UI_window], 0x281339);
        CHECK_EQ_INT((int)t.row_height, 80);
        CHECK_EQ_INT(t.background, UI_BG_PLAIN);
    }
    CTEST("saving changes values and keeps comments") {
        spit(TMP("save.ini"), "; mine\r\n[colors]\r\nwindow = #281339   ; inside\r\nother = 1\r\nstyle = stars ; sky\r\n");
        ui_theme t;
        ui_theme_default(&t);
        t.c[UI_window] = 0xabcdef;
        t.background = UI_BG_RAINBOW;
        CHECK(ui_theme_save(&t, TMP("save.ini")));
        CHECK_EQ_STR(slurp(TMP("save.ini")), "; mine\r\n[colors]\r\nwindow = #abcdef   ; inside\r\nother = 1\r\nstyle = rainbow stars ; sky\r\n");
    }
    CTEST("colours survive the trip through hue, saturation and lightness") {
        int bad = 0;
        for (unsigned c = 0; c < 0x1000000; c += 4099) {
            float h[3];
            ui_rgb_to_hsl(c, h);
            bad += ui_hsl_to_rgb(h) != c;
        }
        CHECK_EQ_INT(bad, 0);
    }
    CTEST("an edited theme file is picked up while running") {
        spit(TMP("live.ini"), "window = #111111\n");
        ui *u = app();
        ui_use_theme_file(u, TMP("live.ini"));
        CHECK_EQ_INT((int)ui_get_theme(u)->c[UI_window], 0x111111);
        spit(TMP("live.ini"), "window = #222222\n");
        touch(TMP("live.ini"), 5);
        ui_tick(u, 0.3);
        CHECK_EQ_INT((int)ui_get_theme(u)->c[UI_window], 0x222222);
        ui_destroy(u);
    }
}

FRAME(f_panels) {
    UNUSED;
    static const char *const id[] = {"a", "b", "c"};
    for (int i = 0; i < T.npanels; i++) im_panel(u, id[i], id[i], 120, 100, T.flags, 0);
}
FRAME(f_stretchy) {
    UNUSED;
    if (!im_panel(u, "a", "A", 300, 200, UI_TITLE_BUTTONS, 0)) return;
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    im_list(u, 8, 8, 284, 166, cols, 2, 100, cell, NULL, &T.row);
    T.w1 = im_last(u);
}
FRAME(f_menu) {
    UNUSED;
    im_menu(u, "Menu");
    for (int i = 0; i < 2; i++)
        if (im_tick(u, i ? "B" : "A", T.pick == i)) T.pick = i, calls++;
    im_menu_slider(u, "Brightness", &T.bright, 0, 100);
}
CTEST_SUITE("paths") {
    CTEST("everything loads and saves in a folder with a Japanese name") {
#define JA IMUI_TEST_DIR "/\xe9\x9f\xb3\xe2\x99\xaa" /* also has a note sign, which no Windows code page for Japanese or English has */
        WCHAR dir[512], f[600];
        ui_wide(JA, dir, 512);
        CreateDirectoryW(dir, NULL);
        static const char *const files[][2] = {{"/fonts/VT323-Regular.ttf", "/VT323-Regular.ttf"}, {"/fonts/BIZUDPGothic-Regular.ttf", "/BIZUDPGothic-Regular.ttf"},
                                               {"/icons/play.svg", "/play.svg"}, {"/themes/dark.ini", "/dark.ini"}};
        for (int i = 0; i < 4; i++) {
            char from[512], to[512];
            WCHAR wf[512];
            snprintf(from, sizeof from, "%s%s", IMUI_FILES, files[i][0]), snprintf(to, sizeof to, "%s%s", JA, files[i][1]);
            ui_wide(from, wf, 512), ui_wide(to, f, 600);
            CHECK(CopyFileW(wf, f, FALSE));
        }
        ui *u = ui_create(JA, JA);
        CHECK(u != NULL);
        if (!u) return;
        ui_use_theme_file(u, JA "/dark.ini");
        ui_get_theme(u)->c[UI_window] = 0x123456;
        CHECK(ui_save_theme(u));
        ui_theme t;
        ui_theme_default(&t);
        CHECK(ui_theme_load(&t, JA "/dark.ini"));
        CHECK_EQ_INT((int)t.c[UI_window], 0x123456);
        char *svg = ui_read_file(JA "/play.svg", NULL);
        CHECK(svg != NULL);
        free(svg);
        CHECK(ui_shot(u, JA "/shot.png", 300, 200, 1));
        FILETIME ft;
        CHECK(ui_file_time(JA "/shot.png", &ft));
        ui_destroy(u);
    }
    CTEST("files next to the program are found wherever it was started from") {
        char p[PATH_CAP];
        FILETIME ft;
        CHECK(ui_file_time(ui_beside_exe("t_imui.exe", p, sizeof p), &ft));
        CHECK(!ui_file_time(ui_beside_exe("no such file", p, sizeof p), &ft));
    }
}

CTEST_SUITE("windows") {
    CTEST("panels follow the main window") {
        spit(TMP("layout.ini"), "[window]\nsize = 800 600\n[panels]\na = 10 40 100 100\nb = 600 40 100 100 right grow-y ; side\n");
        ui *u = start(f_panels, STATE(.npanels = 2));
        ui_use_layout_file(u, TMP("layout.ini"));
        ui_resize(u, 1000, 650);
        CHECK_EQ_INT((int)im_panel_where(u, "a").x, 10);
        CHECK_EQ_INT((int)im_panel_where(u, "b").x, 798); /* in whole grid steps */
        CHECK_EQ_INT((int)im_panel_where(u, "b").h, 148);
        ui_destroy(u);
    }
    CTEST("dragging lands on the fine grid, a click moves nothing, and locking stops it") {
        spit(TMP("drag.ini"), "[window]\nsize = 1000 700\n[panels]\na = 13 49 120 100 ; here\n");
        ui *u = start(f_panels, STATE(.npanels = 1));
        ui_use_layout_file(u, TMP("drag.ini"));
        click(u, 60, 56);
        CHECK_EQ_INT((int)im_panel_where(u, "a").x, 13);
        ui_mouse_down(u, 60, 56, 1, 0);
        ui_mouse_move(u, 400, 300);
        ui_mouse_up(u, 80, 60);
        CHECK_EQ_INT((int)im_panel_where(u, "a").x, 36);
        CHECK_EQ_INT((int)im_panel_where(u, "a").y, 54);
        CHECK(ui_save_layout(u));
        CHECK(strstr(slurp(TMP("drag.ini")), "a = 36 54 120 100 ; here") != NULL);
        ui_set_locked(u, true);
        ui_mouse_down(u, 80, 60, 1, 0);
        ui_mouse_up(u, 600, 300);
        CHECK_EQ_INT((int)im_panel_where(u, "a").x, 36);
        ui_destroy(u);
    }
    CTEST("every edge that lines up gets a line: tops, bottoms, touching, and the usual gap") {
        spit(TMP("guide.ini"), "[window]\nsize = 1000 700\n[panels]\na = 60 300 120 102\nb = 300 120 120 102\nc = 600 120 120 102\n");
        ui *u = start(f_panels, STATE(.npanels = 3));
        ui_use_layout_file(u, TMP("guide.ini"));
        ui_rect g;
        ui_mouse_down(u, 100, 308, 1, 0);
        CHECK(!ui_guide(u, 0, &g));
        ui_mouse_move(u, 100, 128); /* level with b and c */
        CHECK(ui_guide(u, 0, &g));
        CHECK_EQ_INT((int)g.y, 120);
        CHECK_EQ_INT((int)g.x, 60);
        CHECK_EQ_INT((int)g.w, 660); /* one line through all three */
        CHECK(ui_guide(u, 1, &g));
        CHECK_EQ_INT((int)g.y, 221);
        CHECK(!ui_guide(u, 2, &g));
        ui_mouse_move(u, 100, 230); /* top touches their bottoms */
        CHECK(ui_guide(u, 0, &g));
        CHECK_EQ_INT((int)g.y, 222);
        CHECK(!ui_guide(u, 1, &g));
        ui_mouse_move(u, 340, 254); /* one gap under b: both sides line up too */
        CHECK_EQ_INT((int)im_panel_where(u, "a").y, 246);
        bool bridge = false;
        int n = 0;
        while (ui_guide(u, n, &g)) bridge |= g.w == 1 && g.y == 222 && g.h == 24, n++;
        CHECK(bridge);
        CHECK_EQ_INT(n, 3);
        ui_mouse_up(u, 340, 254);
        CHECK(!ui_guide(u, 0, &g));
        ui_destroy(u);
    }
    CTEST("edges resize, keep the far side still and stop before widgets are cut off") {
        ui *u = start(f_stretchy, STATE(0));
        ui_w *l = T.w1;
        ui_rect r = im_panel_where(u, "a"), w = ui_where(l);
        ui_mouse_move(u, r.x + r.w - 1, r.y + r.h - 1);
        CHECK_EQ_INT(ui_cursor(u), UI_SIZE_NWSE);
        ui_mouse_down(u, r.x + r.w - 1, r.y + r.h - 1, 1, 0);
        ui_mouse_up(u, r.x + r.w + 99, r.y + r.h + 49);
        ui_rect big = im_panel_where(u, "a");
        CHECK_NEAR(big.w, 400, 3);
        CHECK_NEAR(big.h, 250, 3);
        CHECK_EQ_INT((int)(big.x + big.w) % 6, 0);
        CHECK_EQ_INT((int)(ui_where(l).w - w.w), (int)(big.w - 300));
        ui_mouse_down(u, r.x, r.y + 100, 1, 0);
        ui_mouse_up(u, r.x + 900, r.y + 100);
        CHECK_EQ_INT((int)(im_panel_where(u, "a").x + im_panel_where(u, "a").w), (int)(big.x + big.w));
        CHECK(im_panel_where(u, "a").w >= 90 && im_panel_where(u, "a").w <= 132);
        CHECK(ui_where(l).w >= 60);
        ui_destroy(u);
    }
    CTEST("the app's own title bar: buttons, caption and edges") {
        ui *u = start(f_menu, STATE(0));
        ui_set_title(u, "App");
        ui_tick(u, 0);
        for (int c = UI_MINIMIZE; c <= UI_CLOSE; c++) {
            ui_rect b = ui_window_button(u, c);
            CHECK_EQ_INT(ui_frame_hit(u, b.x + 5, b.y + 5), 0);
            click(u, b.x + 5, b.y + 5);
            CHECK_EQ_INT(ui_command(u), c);
            CHECK_EQ_INT(ui_command(u), UI_NO_COMMAND);
        }
        ui_rect b = ui_window_button(u, UI_CLOSE);
        ui_mouse_down(u, b.x + 5, b.y + 5, 1, 0);
        ui_mouse_up(u, 500, 300);
        CHECK_EQ_INT(ui_command(u), UI_NO_COMMAND);
        CHECK_EQ_INT(ui_frame_hit(u, 500, 15), UI_CAPTION);
        CHECK_EQ_INT(ui_frame_hit(u, 1, 300), UI_EDGE_L);
        CHECK_EQ_INT(ui_frame_hit(u, 999, 699), UI_EDGE_R | UI_EDGE_B);
        CHECK_EQ_INT(ui_frame_hit(u, 500, 300), 0);
        ui_destroy(u);
    }
    CTEST("title buttons collapse and close") {
        ui *u = start(f_panels, STATE(.npanels = 1, .flags = UI_TITLE_BUTTONS));
        ui_rect r = im_panel_where(u, "a");
        click(u, r.x + r.w - 24, r.y + 9);
        CHECK_EQ_INT((int)im_panel_where(u, "a").h, (int)ui_get_theme(u)->title_height);
        click(u, r.x + r.w - 8, r.y + 9);
        CHECK(!im_is_open(u, "a"));
        im_start(u, f_panels, NULL); /* another frame does not bring it back */
        CHECK(!im_is_open(u, "a"));
        ui_destroy(u);
    }
}

FRAME(f_checks) {
    UNUSED;
    if (!im_panel(u, "p", "P", 300, 200, 0, 0)) return;
    ui_w **w[] = {&T.w1, &T.w2, &T.w3};
    for (int i = 0; i < 3; i++) {
        im_disabled(u, T.off[i]);
        if (im_checkbox(u, 10, 10 + 30 * (float)i, 100, "box", &T.on[i])) calls++;
        *w[i] = im_last(u);
    }
}
FRAME(f_values) {
    UNUSED;
    static const char *const ic[] = {"play", "stop", "loop"};
    if (!im_panel(u, "p", "P", 300, 300, 0, 0)) return;
    im_slider(u, 10, 10, 200, &T.a, 0, 100, NULL);
    T.w1 = im_last(u);
    im_number(u, 10, 50, 80, &T.b, 0, 10, 1);
    T.w2 = im_last(u);
    im_choice(u, 10, 90, ic, ic, 3, &T.pick);
    T.w3 = im_last(u);
}
FRAME(f_drop) {
    UNUSED;
    static const char *const it[] = {"one", "two", "three"};
    if (!im_panel(u, "p", "P", 300, 200, 0, 0)) return;
    if (im_dropdown(u, 10, 10, 120, it, 3, &T.pick)) calls++;
    T.w1 = im_last(u);
    im_checkbox(u, 10, 60, 100, "under the list", &T.on[0]);
}
CTEST_SUITE("controls") {
    CTEST("a checkbox toggles on release, only when released over it, only when enabled") {
        ui *u = start(f_checks, STATE(0));
        ui_w *c = T.w1;
        click_on(u, c);
        CHECK_EQ_INT(T.on[0], 1);
        ui_rect r = ui_where(c);
        ui_mouse_down(u, r.x + 5, r.y + 5, 1, 0);
        ui_mouse_up(u, 900, 600);
        CHECK_EQ_INT(T.on[0], 1);
        T.off[0] = true;
        im_start(u, f_checks, NULL);
        click_on(u, c);
        CHECK_EQ_INT(T.on[0], 1);
        CHECK_EQ_INT(calls, 1);
        ui_destroy(u);
    }
    CTEST("sliders, number boxes and choices stay in range") {
        ui *u = start(f_values, STATE(.a = 50, .b = 9));
        ui_rect r = ui_where(T.w1);
        ui_mouse_down(u, r.x + 100, r.y + 5, 1, 0);
        CHECK_NEAR(T.a, 50, 1);
        ui_mouse_move(u, 5000, 0);
        ui_mouse_up(u, 5000, 0);
        CHECK_EQ_INT((int)T.a, 100);
        r = ui_where(T.w2);
        for (int i = 0; i < 4; i++) click(u, r.x + r.w - 5, r.y + 3);
        CHECK_EQ_INT((int)T.b, 10);
        r = ui_where(T.w3);
        click(u, r.x + r.w - 4, r.y + 4);
        CHECK_EQ_INT(T.pick, 2);
        ui_key(u, VK_RIGHT, 0);
        CHECK_EQ_INT(T.pick, 2);
        ui_destroy(u);
    }
    CTEST("a drop-down opens, picks and closes") {
        ui *u = start(f_drop, STATE(0));
        ui_w *d = T.w1;
        ui_rect r = ui_where(d);
        click_on(u, d);
        click(u, r.x + 20, r.y + r.h + ui_get_theme(u)->row_height * 1.5f + 4);
        CHECK_EQ_INT(T.pick, 1);
        CHECK(!T.on[0]);
        CHECK_EQ_INT(calls, 1);
        click_on(u, d);
        ui_key(u, VK_DOWN, 0);
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(T.pick, 2);
        ui_destroy(u);
    }
    CTEST("menus: a ticked item keeps the menu open, the slider moves, Escape closes") {
        ui *u = start(f_menu, STATE(.bright = 50));
        ui_key(u, VK_F10, 0);
        ui_key(u, VK_DOWN, 0);
        ui_key(u, VK_RETURN, 0);
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(calls, 2);
        CHECK_EQ_INT(T.pick, 1);
        ui_key(u, VK_DOWN, 0);
        ui_key(u, VK_RIGHT, 0);
        CHECK_EQ_INT((int)T.bright, 55);
        ui_key(u, VK_ESCAPE, 0);
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(calls, 2);
        ui_destroy(u);
    }
    CTEST("Tab visits controls in order and skips disabled ones") {
        ui *u = start(f_checks, STATE(.off = {false, true, false}));
        ui_key(u, VK_TAB, 0);
        ui_key(u, VK_TAB, 0);
        ui_key(u, VK_SPACE, 0);
        CHECK_EQ_INT(T.on[2], 1);
        ui_key(u, VK_TAB, UI_SHIFT);
        ui_key(u, VK_SPACE, 0);
        CHECK_EQ_INT(T.on[0], 1);
        ui_destroy(u);
    }
}

FRAME(f_audio) {
    UNUSED;
    if (!im_panel(u, "p", "P", 300, 300, 0, 0)) return;
    im_toggle(u, 10, 10, "loop", "Loop", &T.on[0]);
    T.w1 = im_last(u);
    im_knob(u, 60, 10, 54, &T.a, -12, 12, "Knob");
    T.w2 = im_last(u);
    im_range(u, 10, 80, 208, &T.b, &T.c, 0, 100, "Range");
    T.w3 = im_last(u);
}
FRAME(f_tabs) {
    UNUSED;
    static const char *const names[] = {"One", "Two"};
    if (!im_panel(u, "p", "P", 400, 300, 0, 0)) return;
    im_rating(u, 10, 10, &T.pick);
    T.w1 = im_last(u);
    im_tabs(u, 10, 50, 300, NULL, names, 2, &T.pick2);
    T.w2 = im_last(u);
    if (im_custom(u, 10, 100, 200, 40, quiet, NULL, T.clickable ? &T.a : NULL)) calls++;
    T.w3 = im_last(u);
}
CTEST_SUITE("audio controls") {
    CTEST("a toggle stays in, a knob follows the drag and resets on a double click") {
        ui *u = start(f_audio, STATE(.a = 3));
        ui_w *t = T.w1, *k = T.w2;
        click_on(u, t);
        CHECK_EQ_INT(T.on[0], 1);
        click_on(u, t);
        CHECK_EQ_INT(T.on[0], 0);
        ui_rect r = ui_where(k);
        ui_mouse_down(u, r.x + 20, r.y + 20, 1, 0);
        CHECK_EQ_INT((int)T.a, 3);
        ui_mouse_move(u, r.x + 20, r.y - 5);
        CHECK_NEAR(T.a, 7, 0.01);
        ui_mouse_move(u, r.x + 20, r.y - 900);
        ui_mouse_up(u, r.x + 20, r.y - 900);
        CHECK_EQ_INT((int)T.a, 12);
        ui_mouse_down(u, r.x + 20, r.y + 20, 2, 0);
        ui_mouse_up(u, r.x + 20, r.y + 20);
        CHECK_EQ_INT((int)T.a, 3);
        ui_destroy(u);
    }
    CTEST("range handles cannot cross, and Shift moves the high one") {
        ui *u = start(f_audio, STATE(.b = 20, .c = 80));
        ui_w *g = T.w3;
        ui_rect r = ui_where(g);
        ui_mouse_down(u, r.x + 44, r.y + 5, 1, 0);
        ui_mouse_move(u, r.x + 900, r.y + 5);
        CHECK_EQ_INT((int)T.b, 80);
        ui_mouse_move(u, r.x + 64, r.y + 5);
        ui_mouse_up(u, r.x + 64, r.y + 5);
        CHECK_NEAR(T.b, 30, 0.01);
        CHECK_NEAR(T.c, 80, 0.01);
        ui_key(u, VK_RIGHT, UI_SHIFT);
        ui_key(u, VK_RIGHT, 0);
        CHECK_NEAR(T.c, 81, 0.01);
        CHECK_NEAR(T.b, 31, 0.01);
        ui_destroy(u);
    }
    CTEST("ratings run from -3 to 3, tabs switch, a custom drawing can be clicked along its length") {
        ui *u = start(f_tabs, STATE(0));
        ui_w *s = T.w1, *t = T.w2, *c = T.w3;
        ui_rect r = ui_where(s);
        click(u, r.x + 5, r.y + 5);
        CHECK_EQ_INT(T.pick, -3);
        click(u, r.x + r.w - 5, r.y + 5);
        CHECK_EQ_INT(T.pick, 3);
        r = ui_where(t);
        click(u, r.x + ui_text_width(u, "One") + 30, r.y + 5);
        CHECK_EQ_INT(T.pick2, 1);
        click(u, r.x + 290, r.y + 5);
        CHECK_EQ_INT(T.pick2, 1);
        r = ui_where(c);
        click(u, r.x + 50, r.y + 5);
        CHECK_NEAR(T.a, 0, 0.001);
        CHECK_EQ_INT(calls, 0);
        T.clickable = true;
        im_start(u, f_tabs, NULL);
        click(u, r.x + 50, r.y + 5);
        CHECK_NEAR(T.a, 0.25, 0.001);
        CHECK(calls > 0);
        ui_destroy(u);
    }
}

FRAME(f_tree) {
    UNUSED;
    static const ui_node n[] = {{"a", 0, NULL}, {"b", 1, "open"}, {"c", 2, NULL}, {"d", 1, NULL}, {"e", 0, NULL}};
    if (!im_panel(u, "p", "P", 300, 300, 0, 0)) return;
    im_tree(u, 10, 10, 200, 200, n, 5, &T.node);
    T.w1 = im_last(u);
}
FRAME(f_list) {
    UNUSED;
    if (!im_panel(u, "p", "P", 400, 400, 0, 0)) return;
    im_list(u, 10, 10, 300, 300, cols, 2, T.rows, cell, NULL, &T.row);
    T.w1 = im_last(u);
    if (T.clickable && im_sort(u, &T.col, &T.down)) calls++;
    if (!T.on[0]) return;
    im_popup(u);
    if (im_item(u, "Play", "play")) calls++;
}
CTEST_SUITE("trees, sorting and right-click") {
    CTEST("folders open and close, and a hidden selection moves to its folder") {
        ui *u = start(f_tree, STATE(0));
        ui_w *t = T.w1;
        ui_rect r = ui_where(t);
        float h = ui_get_theme(u)->row_height;
        click(u, r.x + 100, r.y + h * 3.5f);
        CHECK_EQ_INT(T.node, 4); /* b starts closed */
        click(u, r.x + 27, r.y + h * 1.5f); /* its arrow */
        click(u, r.x + 100, r.y + h * 2.5f);
        CHECK_EQ_INT(T.node, 2);
        ui_key(u, VK_LEFT, 0);
        CHECK_EQ_INT(T.node, 1);
        ui_key(u, VK_DOWN, 0);
        click(u, r.x + 10, r.y + h * 0.5f); /* closes a */
        CHECK_EQ_INT(T.node, 0);
        ui_key(u, VK_END, 0);
        CHECK_EQ_INT(T.node, 4);
        CHECK(ui_shot(u, TMP("tree.png"), 1000, 700, 1));
        ui_destroy(u);
    }
    CTEST("column titles sort, and a second click turns the order round") {
        ui *u = start(f_list, STATE(.rows = 50, .col = -1));
        ui_w *l = T.w1;
        ui_rect r = ui_where(l);
        click(u, r.x + 20, r.y + 5);
        CHECK_EQ_INT(T.col, -1);
        T.clickable = true;
        im_start(u, f_list, NULL);
        click(u, r.x + 250, r.y + 5);
        CHECK_EQ_INT(T.col, 1);
        CHECK(!T.down);
        click(u, r.x + 250, r.y + 5);
        CHECK_EQ_INT(T.col, 1);
        CHECK(T.down);
        CHECK_EQ_INT(calls, 2);
        ui_destroy(u);
    }
    CTEST("a right click selects the row, opens the menu, and an empty list is safe") {
        ui *u = start(f_list, STATE(.rows = 50, .on = {true}));
        ui_w *l = T.w1;
        ui_rect r = ui_where(l);
        float h = ui_get_theme(u)->row_height;
        ui_mouse_right(u, r.x + 50, r.y + h * 4.5f);
        CHECK_EQ_INT(T.row, 3);
        CHECK(ui_shot(u, TMP("popup.png"), 1000, 700, 1));
        click(u, r.x + 60, r.y + h * 4.5f + 10);
        CHECK_EQ_INT(calls, 1);
        ui_key(u, VK_APPS, 0);
        ui_key(u, VK_DOWN, 0);
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(calls, 2);
        T.rows = 0, T.row = IM_TOP;
        im_start(u, f_list, NULL);
        ui_mouse_right(u, r.x + 50, r.y + h * 4.5f);
        ui_key(u, VK_APPS, 0);
        ui_key(u, VK_END, 0);
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(T.row, 0);
        CHECK_EQ_INT(calls, 2);
        CHECK(ui_shot(u, TMP("empty.png"), 1000, 700, 1));
        T.rows = 50, T.on[0] = false; /* no im_popup in the frame, no menu */
        im_start(u, f_list, NULL);
        ui_mouse_right(u, r.x + 50, r.y + h * 4.5f);
        ui_key(u, VK_DOWN, 0);
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(calls, 2);
        ui_destroy(u);
    }
}

FRAME(f_text) {
    UNUSED;
    if (!im_panel(u, "p", "P", 300, 200, 0, 0)) return;
    im_textbox(u, 10, 10, 200, T.text, sizeof T.text, "hint");
    T.w1 = im_last(u);
}
CTEST_SUITE("text box") {
    CTEST("typing, selecting and replacing") {
        ui *u = start(f_text, STATE(0));
        ui_w *t = T.w1;
        click_on(u, t);
        ui_type(u, L"train");
        ui_type(u, L" bell");
        CHECK_EQ_STR(T.text, "train bell");
        ui_key(u, VK_LEFT, UI_CTRL | UI_SHIFT);
        ui_type(u, L"stop");
        CHECK_EQ_STR(T.text, "train stop");
        ui_key(u, 'A', UI_CTRL);
        ui_key(u, VK_DELETE, 0);
        CHECK_EQ_STR(T.text, "");
        ui_type(u, L"two\r\nlines\x07");
        CHECK_EQ_STR(T.text, "two lines");
        ui_destroy(u);
    }
    CTEST("undo joins typing and redo brings it back") {
        ui *u = start(f_text, STATE(0));
        ui_w *t = T.w1;
        click_on(u, t);
        ui_type(u, L"a"), ui_type(u, L"b"), ui_type(u, L"c");
        ui_key(u, VK_BACK, 0);
        CHECK_EQ_STR(T.text, "ab");
        ui_key(u, 'Z', UI_CTRL);
        CHECK_EQ_STR(T.text, "abc");
        ui_key(u, 'Z', UI_CTRL);
        CHECK_EQ_STR(T.text, "");
        ui_key(u, 'Z', UI_CTRL);
        CHECK_EQ_STR(T.text, "");
        ui_key(u, 'Y', UI_CTRL);
        CHECK_EQ_STR(T.text, "abc");
        ui_key(u, 'Y', UI_CTRL);
        CHECK_EQ_STR(T.text, "ab");
        ui_key(u, 'Z', UI_CTRL);
        ui_type(u, L"d");
        CHECK_EQ_STR(T.text, "abcd");
        ui_key(u, 'Y', UI_CTRL);
        CHECK_EQ_STR(T.text, "abcd");
        for (int i = 0; i < 200; i++) ui_type(u, L"x"), ui_key(u, VK_BACK, 0);
        for (int i = 0; i < 300; i++) ui_key(u, 'Z', UI_CTRL);
        for (int i = 0; i < 300; i++) ui_key(u, 'Y', UI_CTRL);
        CHECK_EQ_STR(T.text, "abcd");
        ui_destroy(u);
    }
    CTEST("Japanese: unfinished text is not stored until it is committed") {
        ui *u = start(f_text, STATE(0));
        ui_w *t = T.w1;
        click_on(u, t);
        ui_compose(u, L"\x3048\x304d", 2);
        CHECK_EQ_STR(T.text, "");
        CHECK(ui_shot(u, TMP("ime.png"), 1000, 700, 1));
        ui_compose(u, L"", 0);
        ui_type(u, L"\x99c5");
        CHECK_EQ_STR(T.text, "\xe9\xa7\x85");
        ui_destroy(u);
    }
    CTEST("the caret never splits an emoji") {
        ui *u = start(f_text, STATE(0));
        ui_w *t = T.w1;
        click_on(u, t);
        ui_type(u, L"a\xd83d\xde00");
        ui_key(u, VK_BACK, 0);
        CHECK_EQ_STR(T.text, "a");
        ui_destroy(u);
    }
}

CTEST_SUITE("list of 100,000 rows") {
    CTEST("keys reach both ends and the wheel stops there") {
        ui *u = start(f_list, STATE(.rows = 100000));
        ui_w *l = T.w1;
        ui_rect r = ui_where(l);
        click(u, r.x + 20, r.y + ui_get_theme(u)->row_height * 2.5f);
        CHECK_EQ_INT(T.row, 1);
        ui_key(u, VK_END, 0);
        CHECK_EQ_INT(T.row, 99999);
        ui_wheel(u, -5);
        for (int i = 0; i < 200; i++) ui_tick(u, 0.02);
        click(u, r.x + 20, r.y + r.h - 4);
        CHECK_EQ_INT(T.row, 99999);
        ui_key(u, VK_HOME, 0);
        ui_wheel(u, 5);
        for (int i = 0; i < 200; i++) ui_tick(u, 0.02);
        click(u, r.x + 20, r.y + ui_get_theme(u)->row_height + 4);
        CHECK_EQ_INT(T.row, 0);
        ui_destroy(u);
    }
    CTEST("dragging the scrollbar thumb to the bottom shows the last row") {
        ui *u = start(f_list, STATE(.rows = 100000));
        ui_w *l = T.w1;
        ui_rect r = ui_where(l);
        ui_mouse_down(u, r.x + r.w - 5, r.y + 18, 1, 0);
        ui_mouse_move(u, r.x + r.w - 5, 5000);
        ui_mouse_up(u, r.x + r.w - 5, 5000);
        click(u, r.x + 20, r.y + r.h - 4);
        CHECK_EQ_INT(T.row, 99999);
        ui_destroy(u);
    }
}

FRAME(f_draw) {
    UNUSED;
    if (!im_panel(u, "p", "P", 400, 200, 0, 0)) return;
    for (int i = 0; i < 5; i++) {
        char n[64];
        snprintf(n, sizeof n, "test_icon%d", i);
        im_icon_button(u, 10 + 40 * (float)i, 10, n, "");
    }
    im_icon_button(u, 210, 10, "no_such_icon", "");
    im_progress(u, 10, 60, 200, 0.6);
    im_slider(u, 10, 90, 200, &T.a, 0, 1, NULL);
}
FRAME(f_icons) {
    UNUSED;
    if (!im_panel(u, "p", "P", 400, 200, 0, 0)) return;
    im_icon_button(u, 10, 10, "stop", "");
    im_icon_button(u, 50, 10, "palette", "");
    im_icon_button(u, 90, 10, "volume", "");
}
CTEST_SUITE("drawing") {
    CTEST("icon outlines suit what they are seen against") {
        ui *u = ui_create(IMUI_FILES "/fonts", IMUI_FILES "/icons");
        CHECK(u != NULL);
        if (!u) return;
        ui_theme *t = ui_get_theme(u);
        t->icon_shade = 100;
        ui_rgb light = t->c[UI_icon_light], dark = t->c[UI_icon_dark], yellow = 0xfbde2d;
        CHECK(light != dark);
        CHECK(ui_outline_of(u, yellow, 0x281339) == light); /* around a yellow icon on a purple button */
        CHECK(ui_outline_of(u, yellow, 0xff1493) == dark);  /* the button is pressed */
        CHECK(ui_outline_of(u, yellow, 0xe2e0da) == dark);  /* the tan theme */
        CHECK(ui_outline_of(u, yellow, yellow) == dark);    /* between two parts of it */
        CHECK(ui_outline_of(u, 0x101040, 0x101040) == light);
        im_start(u, f_icons, NULL);
        CHECK(ui_shot(u, TMP("icons.png"), 900, 600, 1));
        CHECK_EQ_INT(u->nicons, 3);
        for (int i = 0; i < u->nicons; i++)
            for (int k = 0; k < u->icons[i]->n; k++) { /* the speaker's waves are bare lines in the file */
                const icon_shape *s = &u->icons[i]->sh[k];
                CHECK(s->fill && s->inner && s->outer);
            }
        ui_destroy(u);
    }
    CTEST("odd icons and every background draw at several scales") {
        static const char *const bad[] = {"", "<svg", "<svg><path d=\"M0 0L\"/></svg>", "<svg><path d=\"zzz\"/><path d=\"L5 5 q\"/><circle r=\"0\"/></svg>",
                                          "<svg viewBox=\"0 0 0 0\"><path style=\"fill:#f00;stroke:none\" d=\"M1 1a5 5 0 015 5c1 1 2 2 3 3s1 1 2 2z\"/></svg>"};
        ui *u = ui_create(IMUI_FILES "/fonts", IMUI_TEST_DIR);
        CHECK(u != NULL);
        if (!u) return;
        for (int i = 0; i < 5; i++) {
            char f[MAX_PATH];
            snprintf(f, sizeof f, "%s/test_icon%d.svg", IMUI_TEST_DIR, i);
            spit(f, bad[i]);
        }
        im_start(u, f_draw, NULL);
        for (int i = 0; i < UI_BG_COUNT; i++) {
            ui_get_theme(u)->background = (ui_background)i;
            CHECK(ui_shot(u, TMP("draw.png"), 900, 600, 1 + 0.25f * (float)i));
        }
        ui_destroy(u);
    }
}

CTEST_MAIN()

/* ---- im.h: the UI as one function that runs for every frame ---- */
static struct frame_app {
    int runs, clicks, hits, item, row, node, sorts, col, tab;
    bool on, show, show_panel, again, down, ticked;
    double v, low, high, time;
    char text[8], seen_first[32];
    int rows;
    ui_w *button, *slider, *box, *extra, *list, *tree, *label, *range, *a, *b;
} A;
static const ui_node tree[] = {{"a", 0, NULL}, {"b", 1, NULL}, {"c", 0, NULL}};
static void frame(ui *u, double seconds, void *app) {
    struct frame_app *a = app;
    a->runs++, a->time += seconds;
    if (a->again) im_again(u);
    if (im_panel(u, "p", "P", 400, 500, UI_TITLE_BUTTONS, 0)) {
        im_label(u, 10, 5, 300, UI_text, "clicks %d", a->clicks); /* above the button, so it needs the second pass */
        a->label = im_last(u);
        if (im_icon_button(u, 10, 30, "play", "Play")) a->clicks++;
        a->button = im_last(u);
        im_slider(u, 10, 70, 208, &a->v, 0, 100, "V");
        a->slider = im_last(u);
        im_textbox(u, 10, 100, 200, a->text, sizeof a->text, "hint");
        a->box = im_last(u);
        for (int i = 0; i < 3; i++) /* no names needed in a loop */
            if (im_icon_button(u, 100 + 40 * (float)i, 30, "stop", "")) a->hits = a->hits * 10 + i + 1;
        if (a->show) {
            if (im_checkbox(u, 10, 130, 100, "Extra", &a->on)) a->show = false; /* takes itself away */
            a->extra = im_last(u);
        }
        im_range(u, 10, 160, 208, &a->low, &a->high, 0, 100, "R");
        a->range = im_last(u);
        im_list(u, 10, 200, 300, 120, cols, 2, a->rows, cell, NULL, &a->row);
        a->list = im_last(u);
        if (im_sort(u, &a->col, &a->down)) a->sorts++;
        im_popup(u);
        if (im_item(u, "One", NULL)) a->item = 1;
        im_menu_line(u);
        if (im_item(u, "Two", "play")) a->item = 2;
        im_tree(u, 10, 330, 200, 80, tree, 3, &a->node);
        a->tree = im_last(u);
    }
    if (a->show_panel && im_panel(u, "late", "Late", 100, 60, 0, 0)) im_label(u, 5, 5, 80, UI_text, "late");
    im_menu(u, "Menu");
    if (im_tick(u, "Tick", a->ticked)) a->ticked = !a->ticked;
}
static ui *frames(void) {
    ui *u = app();
    A = (struct frame_app){.v = 50, .low = 20, .high = 80, .rows = 50, .col = -1, .show = true};
    im_start(u, frame, &A);
    return u;
}

CTEST_SUITE("frames") {
    CTEST("a button is true once, and code above it shows the result at once") {
        ui *u = frames();
        click_on(u, A.button);
        CHECK_EQ_INT(A.clicks, 1);
        CHECK_EQ_STR(text(A.label), "clicks 1");
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK_EQ_INT(A.clicks, 1);
        ui_rect r = ui_where(A.button);
        for (int i = 0; i < 3; i++) click(u, r.x + 100 + 40 * (float)i, r.y + 10);
        CHECK_EQ_INT(A.hits, 123);
        ui_destroy(u);
    }
    CTEST("values go both ways, and the widget survives from frame to frame") {
        ui *u = frames();
        ui_w *same = A.slider;
        ui_rect r = ui_where(A.slider);
        click(u, r.x + 4 + 50, r.y + 5);
        CHECK_NEAR(A.v, 25, 0.01);
        A.v = 500; /* out of range: shown at the end, the variable is left alone */
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK_EQ_INT((int)ui_value(A.slider), 100);
        CHECK_EQ_INT((int)A.v, 500);
        CHECK(A.slider == same);
        r = ui_where(A.range);
        ui_mouse_down(u, r.x + 4 + 160, r.y + 5, 1, 0);
        ui_mouse_move(u, r.x + 4 + 120, r.y + 5);
        ui_mouse_up(u, r.x + 4 + 120, r.y + 5);
        CHECK_NEAR(A.low, 20, 0.01);
        CHECK_NEAR(A.high, 60, 0.01);
        ui_destroy(u);
    }
    CTEST("text goes both ways, keeps its cursor, and is cut between characters") {
        ui *u = frames();
        click_on(u, A.box);
        ui_type(u, L"ac");
        ui_key(u, VK_LEFT, 0);
        ui_type(u, L"b");
        CHECK_EQ_STR(A.text, "abc");
        ui_type(u, L"\x99c5\x99c5"); /* 3 bytes each: only one fits in the 7 there are */
        CHECK(strlen(A.text) < sizeof A.text);
        CHECK_EQ_STR(text(A.box), A.text);
        strcpy(A.text, "new");
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK_EQ_STR(text(A.box), "new");
        ui_destroy(u);
    }
    CTEST("what is not called is not there, even when it removes itself while in use") {
        ui *u = frames();
        ui_rect r = ui_where(A.extra);
        click(u, r.x + 5, r.y + 5);
        CHECK(A.on && !A.show);
        click(u, r.x + 5, r.y + 5);
        CHECK(A.on);
        CHECK(!ui_key(u, VK_SPACE, 0)); /* and it gave up the keyboard */
        A.show = true, A.on = false;
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        click(u, r.x + 5, r.y + 5);
        CHECK(A.on);
        ui_destroy(u);
    }
    CTEST("panels come and go, take their place from the layout file, and stay closed when the user closed them") {
        spit(TMP("im.ini"), "[window]\nsize = 1000 700\n[panels]\nlate = 600 120 102 60\n");
        ui *u = frames();
        ui_use_layout_file(u, TMP("im.ini"));
        CHECK(!im_is_open(u, "late"));
        A.show_panel = true;
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK(im_is_open(u, "late"));
        A.show_panel = false;
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK(!im_is_open(u, "late"));
        A.show_panel = true;
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK(im_is_open(u, "late"));
        im_open(u, "late", false);
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK(!im_is_open(u, "late"));
        ui_destroy(u);
    }
    CTEST("lists, trees, sorting and menus") {
        ui *u = frames();
        ui_rect r = ui_where(A.list);
        float h = ui_get_theme(u)->row_height;
        click(u, r.x + 20, r.y + h * 2.5f);
        CHECK_EQ_INT(A.row, 1);
        click(u, r.x + 20, r.y + 5);
        click(u, r.x + 20, r.y + 5);
        CHECK_EQ_INT(A.sorts, 2);
        CHECK_EQ_INT(A.col, 0);
        CHECK(A.down);
        ui_mouse_right(u, r.x + 50, r.y + h * 3.5f);
        CHECK_EQ_INT(A.row, 2);
        ui_key(u, VK_DOWN, 0);
        ui_key(u, VK_DOWN, 0); /* over the line */
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(A.item, 2);
        A.row = 30;
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK_EQ_INT((int)ui_value(A.list), 30);
        A.row = IM_TOP, A.rows = 0;
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK_EQ_INT(A.row, 0);
        r = ui_where(A.tree);
        click(u, r.x + 100, r.y + h * 2.5f);
        CHECK_EQ_INT(A.node, 2);
        ui_key(u, VK_F10, 0);
        ui_key(u, VK_RETURN, 0);
        CHECK(A.ticked);
        ui_key(u, VK_RETURN, 0); /* ticked items leave the menu open */
        CHECK(!A.ticked);
        ui_destroy(u);
    }
    CTEST("nothing runs while idle, and animation gets the time that really passed") {
        ui *u = frames();
        A.runs = 0;
        for (int i = 0; i < 40; i++) ui_tick(u, 0.05);
        CHECK_EQ_INT(A.runs, 0);
        CHECK_NEAR(A.time, 0, 1e-9);
        A.again = true;
        click_on(u, A.button);
        CHECK_NEAR(A.time, 0, 1e-9); /* the idle time before does not count */
        for (int i = 0; i < 40; i++) ui_tick(u, 0.05); /* as when minimized: no repaints */
        CHECK(ui_shot(u, TMP("im.png"), 1000, 700, 1));
        CHECK_NEAR(A.time, 2, 1e-6);
        ui_destroy(u);
    }
}

/* ---- automatic placement ---- */
static struct { bool extra, fit_w; double v, lo; char a[32], b[32]; int plays, stops, row, stars; ui_w *play, *label, *slider, *number, *box_a, *box_b, *stop, *list, *under, *extra_w; } L;
FRAME(f_flow) {
    UNUSED;
    if (im_panel(u, "one", "One", L.fit_w ? 0.0f : 252.0f, 0, 0, 0)) {
        if (L.extra) {
            im_textbox(u, IM_BELOW, IM_FILL, L.b, sizeof L.b, "second");
            L.box_b = im_last(u);
            if (im_icon_button(u, IM_BELOW, "save", "Save")) L.stops += 100;
            L.extra_w = im_last(u);
        }
        im_label(u, IM_BELOW, IM_FIT, UI_text, "Hi");
        L.label = im_last(u);
        if (im_icon_button(u, IM_RIGHT, "play", "Play")) L.plays++;
        L.play = im_last(u);
        im_slider(u, IM_BELOW, L.fit_w ? 100.0f : -66.0f, &L.v, 0, 100, "Volume");
        L.slider = im_last(u);
        im_number(u, IM_RIGHT, 60, &L.lo, 0, 10, 1);
        L.number = im_last(u);
        im_textbox(u, IM_BELOW, L.fit_w ? 100 : IM_FILL, L.a, sizeof L.a, "first");
        L.box_a = im_last(u);
        int stars = L.stars; /* on the stack */
        if (im_rating(u, IM_BELOW, &stars)) L.stars = stars;
    }
    if (im_panel(u, "two", "Two", 300, 200, UI_TITLE_BUTTONS, 0)) {
        im_list(u, IM_BELOW, IM_FILL, -38, cols, 2, 50, cell, NULL, &L.row);
        L.list = im_last(u);
        im_label(u, IM_BELOW, IM_FILL, UI_text, "under");
        L.under = im_last(u);
    }
}
CTEST_SUITE("automatic placement") {
    CTEST("lines, centering, filling and a panel that fits its contents") {
        ui *u = app();
        memset(&L, 0, sizeof L);
        im_start(u, f_flow, NULL);
        ui_rect p = im_panel_where(u, "one"), a = ui_where(L.label), b = ui_where(L.play), s = ui_where(L.slider), n = ui_where(L.number), t = ui_where(L.box_a);
        float title = ui_get_theme(u)->title_height;
        CHECK_NEAR(a.x - p.x, 12, 0.01);
        CHECK_NEAR(b.y - p.y, title + 12, 0.01);
        CHECK_NEAR(a.y + a.h / 2, b.y + b.h / 2, 1); /* centered, though the taller one came second */
        CHECK_NEAR(b.x, a.x + a.w + 6, 0.01);
        CHECK_NEAR(s.y + s.h / 2, n.y + n.h / 2, 1);
        CHECK_NEAR(n.y, b.y + b.h + 6, 0.01);
        CHECK_NEAR(n.x + n.w, p.x + p.w - 12, 0.01);
        CHECK_NEAR(t.w, p.w - 24, 0.01);
        CHECK_NEAR(p.y + p.h, t.y + t.h + 6 + 28 + 12, 0.01);
        ui_rect q = im_panel_where(u, "two");
        CHECK(q.x >= p.x + p.w || q.y >= p.y + p.h); /* not on top of each other */
        ui_destroy(u);
    }
    CTEST("a panel can fit its width too") {
        ui *u = app();
        memset(&L, 0, sizeof L);
        L.fit_w = true;
        im_start(u, f_flow, NULL);
        CHECK_NEAR(im_panel_where(u, "one").w, 12 + 210 + 12, 0.01); /* the rating is the widest */
        ui_destroy(u);
    }
    CTEST("filled widgets follow when the panel is resized") {
        ui *u = app();
        memset(&L, 0, sizeof L);
        im_start(u, f_flow, NULL);
        ui_rect p = im_panel_where(u, "two"), l = ui_where(L.list), w = ui_where(L.under);
        ui_mouse_down(u, p.x + p.w - 1, p.y + p.h - 1, 1, 0);
        ui_mouse_up(u, p.x + p.w + 59, p.y + p.h + 59);
        ui_rect p2 = im_panel_where(u, "two"), l2 = ui_where(L.list), w2 = ui_where(L.under);
        CHECK(p2.w > p.w && p2.h > p.h);
        CHECK_NEAR(l2.w - l.w, p2.w - p.w, 0.01);
        CHECK_NEAR(l2.h - l.h, p2.h - p.h, 0.01);
        CHECK_NEAR(w2.y - w.y, p2.h - p.h, 0.01);
        CHECK(w.y >= l.y + l.h);
        ui_destroy(u);
    }
    CTEST("widgets keep their focus, text and clicks when others appear above them") {
        ui *u = app();
        memset(&L, 0, sizeof L);
        im_start(u, f_flow, NULL);
        ui_w *box = L.box_a, *play = L.play;
        click_on(u, box);
        ui_type(u, L"ab");
        float y = ui_where(box).y;
        L.extra = true;
        im_start(u, f_flow, NULL);
        CHECK(L.box_a == box && L.play == play && L.box_b != box);
        CHECK(ui_where(box).y > y);
        ui_type(u, L"c");
        CHECK_EQ_STR(L.a, "abc");
        CHECK_EQ_STR(L.b, "");
        click_on(u, L.play);
        CHECK_EQ_INT(L.plays, 1);
        /* it appears in the very pass that reports a click: the click still belongs to Play */
        L.extra = false;
        im_start(u, f_flow, NULL);
        ui_rect r = ui_where(L.play);
        ui_mouse_down(u, r.x + 5, r.y + 5, 1, 0);
        L.extra = true;
        ui_mouse_up(u, r.x + 5, r.y + 5);
        CHECK_EQ_INT(L.plays, 2);
        CHECK_EQ_INT(L.stops, 0);
        ui_destroy(u);
    }
    CTEST("a variable on the stack works, also after a repaint") {
        ui *u = app();
        memset(&L, 0, sizeof L);
        im_start(u, f_flow, NULL);
        CHECK(ui_shot(u, TMP("flow.png"), 1000, 700, 1));
        ui_rect t = ui_where(L.box_a);
        click(u, t.x + 205, t.y + t.h + 6 + 10);
        CHECK_EQ_INT(L.stars, 3);
        CHECK(ui_shot(u, TMP("flow.png"), 1000, 700, 1));
        ui_key(u, VK_LEFT, 0);
        CHECK_EQ_INT(L.stars, 2);
        ui_destroy(u);
    }
}

/* ---- other threads ---- */
static struct { im_job *job; HANDLE go; int from, out, taken, shown, runs; double progress; ui_w *label; bool ended; } J;
static void job_twice(im_job *j, void *data) {
    (void)data;
    int v = J.from;
    im_job_report(j, 0.5);
    WaitForSingleObject(J.go, INFINITE);
    J.out = v * 2;
}
static void job_until_stopped(im_job *j, void *data) {
    (void)data;
    while (!im_job_stopping(j)) im_job_report(j, 0.1), Sleep(1);
    Sleep(30);
    J.ended = true;
}
FRAME(f_job) {
    UNUSED;
    J.runs++;
    if (!im_panel(u, "p", "P", 300, 200, 0, 0)) return;
    im_label(u, 10, 10, 200, UI_text, "result %d", J.shown); /* above the line that changes it */
    J.label = im_last(u);
    J.progress = im_job_progress(J.job);
    if (im_job_done(u, &J.job)) J.shown = J.out, J.taken++;
}
static ui *jobs(void) {
    ui *u = app();
    if (J.go) CloseHandle(J.go);
    memset(&J, 0, sizeof J);
    J.go = CreateEventW(NULL, TRUE, FALSE, NULL);
    im_start(u, f_job, NULL);
    return u;
}
static bool wait_taken(ui *u, int n) { /* as when minimized: time passes, nothing repaints */
    for (int i = 0; i < 500 && J.taken < n; i++) Sleep(1), ui_tick(u, 0.05);
    return J.taken == n;
}
static unsigned long __stdcall many_wakes(void *u) {
    for (int i = 0; i < 20000; i++) im_wake(u);
    return 0;
}
CTEST_SUITE("other threads") {
    CTEST("a job's result arrives once, is shown at once, and the job can run again") {
        ui *u = jobs();
        J.from = 21;
        CHECK(im_job_start(u, &J.job, job_twice, NULL));
        CHECK(!im_job_start(u, &J.job, job_twice, NULL)); /* still running */
        for (int i = 0; i < 2000 && im_job_progress(J.job) == 0; i++) Sleep(1);
        u->dirty = false;
        ui_tick(u, 0.05);
        CHECK(u->dirty); /* the new progress asks for a repaint */
        CHECK(ui_shot(u, TMP("job.png"), 1000, 700, 1));
        CHECK_NEAR(J.progress, 0.5, 1e-9);
        CHECK_EQ_INT(J.taken, 0);
        SetEvent(J.go);
        CHECK(wait_taken(u, 1));
        CHECK(J.job == NULL);
        CHECK_EQ_STR(text(J.label), "result 42");
        J.runs = 0;
        for (int i = 0; i < 40; i++) ui_tick(u, 0.05);
        CHECK_EQ_INT(J.runs, 0); /* idle again */
        CHECK_EQ_INT(J.taken, 1);
        J.from = 5;
        CHECK(im_job_start(u, &J.job, job_twice, NULL));
        CHECK(wait_taken(u, 2));
        CHECK_EQ_STR(text(J.label), "result 10");
        ui_destroy(u);
    }
    CTEST("a stopped job ends, and closing the app waits for a running one") {
        ui *u = jobs();
        CHECK(im_job_start(u, &J.job, job_until_stopped, NULL));
        im_job_stop(J.job);
        CHECK(wait_taken(u, 1));
        CHECK(J.ended);
        J.ended = false;
        CHECK(im_job_start(u, &J.job, job_until_stopped, NULL));
        ui_destroy(u);
        CHECK(J.ended);
    }
    CTEST("many wakes from many threads make a frame, not many, and none is lost") {
        ui *u = jobs();
        J.runs = 0;
        HANDLE t[4];
        for (int i = 0; i < 4; i++) t[i] = CreateThread(NULL, 0, many_wakes, u, 0, NULL);
        WaitForMultipleObjects(4, t, TRUE, INFINITE);
        for (int i = 0; i < 4; i++) CloseHandle(t[i]);
        CHECK_EQ_INT(J.runs, 0); /* never on their threads */
        for (int i = 0; i < 40; i++) ui_tick(u, 0.05);
        CHECK_EQ_INT(J.runs, 1);
        im_wake(u);
        for (int i = 0; i < 40; i++) ui_tick(u, 0.05);
        CHECK_EQ_INT(J.runs, 2);
        ui_destroy(u);
    }
}
