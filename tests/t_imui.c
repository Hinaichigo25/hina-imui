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

/* ---- pictures ---- */
/* Draws one frame and reads it back: 0xAARRGGBB per pixel. Free it. */
static uint32_t *shot(ui *u, int w, int h, float scale) {
    WCHAR path[1024];
    uint32_t *px = calloc((size_t)w * (size_t)h, 4);
    if (!px || !ui_shot(u, TMP("shot.png"), w, h, scale) || !ui_wide(TMP("shot.png"), path, 1024)) return free(px), NULL;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IWICImagingFactory *f = NULL;
    IWICBitmapDecoder *d = NULL;
    IWICBitmapFrameDecode *fr = NULL;
    IWICFormatConverter *c = NULL;
    bool ok = SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f)) &&
              SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(f, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) &&
              SUCCEEDED(IWICBitmapDecoder_GetFrame(d, 0, &fr)) && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(f, &c)) &&
              SUCCEEDED(IWICFormatConverter_Initialize(c, (IWICBitmapSource *)fr, &GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) &&
              SUCCEEDED(IWICFormatConverter_CopyPixels(c, NULL, (UINT)w * 4, (UINT)w * (UINT)h * 4, (BYTE *)px));
    if (c) IWICFormatConverter_Release(c);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (d) IWICBitmapDecoder_Release(d);
    if (f) IWICImagingFactory_Release(f);
    if (SUCCEEDED(co)) CoUninitialize();
    if (!ok) free(px), px = NULL;
    return px;
}
static bool near_rgb(uint32_t p, uint32_t rgb, int by) {
    for (int s = 0; s < 24; s += 8)
        if (abs((int)(p >> s & 255) - (int)(rgb >> s & 255)) > by) return false;
    return true;
}
static struct { ui_picture *p; ui_pose pose; bool fit; float opacity; } P;
static void draw_pic(ui *u, ui_rect r, void *ud) {
    (void)ud;
    ui_fill(u, r, 0x000000);
    ui_opacity(u, P.opacity);
    ui_draw_picture(u, r, P.p, P.fit ? NULL : &P.pose);
}
FRAME(f_picture) { /* fills the window: 200 x 200 */
    UNUSED;
    if (im_panel(u, "p", "", 200, 200, UI_NO_TITLE, 0)) im_custom(u, 0, 0, 200, 200, draw_pic, NULL, NULL);
}
static ui *picture(const uint32_t *px, int w, int h, bool alpha) {
    ui *u = app();
    spit(TMP("pic.ini"), "[window]\nsize = 200 200\n[panels]\np = 0 0 200 200\n");
    im_start(u, f_picture, NULL);
    ui_use_layout_file(u, TMP("pic.ini"));
    P.p = ui_picture_new(u), P.opacity = 1, P.fit = false;
    P.pose = (ui_pose){.cx = 100, .cy = 100, .zoom = 1};
    ui_picture_set(P.p, (const uint8_t *)px, w, h, alpha);
    return u;
}
#define RED 0xffff0000u
#define GREEN 0xff00ff00u
#define BLUE 0xff0000ffu
#define WHITE 0xffffffffu
/* The four quarters around the middle, 20 and 10 pixels away from it. */
static bool quarters(ui *u, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    uint32_t *s = shot(u, 200, 200, 1);
    bool ok = s && near_rgb(s[90 * 200 + 90], a, 2) && near_rgb(s[90 * 200 + 110], b, 2) && near_rgb(s[110 * 200 + 90], c, 2) && near_rgb(s[110 * 200 + 110], d, 2);
    if (s && !ok) printf("  %08x %08x %08x %08x\n", s[90 * 200 + 90], s[90 * 200 + 110], s[110 * 200 + 90], s[110 * 200 + 110]);
    free(s);
    return ok;
}
CTEST_SUITE("pictures") {
    CTEST("turned, flipped, fitted, at 100% pixel for pixel, and only where they belong") {
        static uint32_t px[60 * 40];
        for (int i = 0; i < 60 * 40; i++) px[i] = i % 60 < 30 ? i / 60 < 20 ? RED : BLUE : i / 60 < 20 ? GREEN : WHITE;
        px[0] = 0xff123456;
        ui *u = picture(px, 60, 40, false);
        CHECK(quarters(u, RED, GREEN, BLUE, WHITE));
        uint32_t *s = shot(u, 200, 200, 1);
        CHECK(s != NULL);
        if (!s) return;
        CHECK_EQ_INT(s[80 * 200 + 70], 0xff123456);       /* its first pixel, untouched */
        CHECK_EQ_INT(s[80 * 200 + 69] & 0xffffff, 0);     /* and nothing beside it */
        CHECK_EQ_INT(s[80 * 200 + 71], RED);
        free(s);
        P.pose.turns = 1;
        CHECK(quarters(u, BLUE, RED, WHITE, GREEN));
        P.pose.flip_h = true;
        CHECK(quarters(u, RED, BLUE, GREEN, WHITE));
        P.pose.turns = 0, P.pose.flip_h = false, P.pose.flip_v = true;
        CHECK(quarters(u, BLUE, WHITE, RED, GREEN));
        P.fit = true;
        s = shot(u, 200, 200, 1); /* 200 x 133, so 33 left above */
        CHECK(s && near_rgb(s[30 * 200 + 5], 0, 0) && near_rgb(s[40 * 200 + 5], RED, 2) && near_rgb(s[160 * 200 + 195], WHITE, 2));
        free(s);
        s = shot(u, 400, 400, 2); /* at 200% scaling */
        CHECK(s && near_rgb(s[60 * 400 + 10], 0, 0) && near_rgb(s[80 * 400 + 10], RED, 2));
        free(s);
        ui_picture_set(P.p, NULL, 0, 0, false);
        CHECK(quarters(u, 0, 0, 0, 0));
        ui_picture_free(P.p), P.p = NULL;
        CHECK(quarters(u, 0, 0, 0, 0));
        ui_destroy(u);
    }
    CTEST("transparency, and opacity on top of it") {
        static uint32_t px[40 * 40];
        for (int i = 0; i < 40 * 40; i++) px[i] = i % 40 < 20 ? 0x80ff0000u : 0x00ffffffu;
        ui *u = picture(px, 40, 40, true);
        CHECK(quarters(u, 0x800000, 0, 0x800000, 0));
        P.opacity = 0.5f;
        CHECK(quarters(u, 0x400000, 0, 0x400000, 0));
        ui_destroy(u);
    }
    CTEST("sharp or smooth when enlarged") {
        static const uint32_t px[] = {0xff000000, WHITE};
        ui *u = picture(px, 2, 1, false);
        P.pose.zoom = 100;
        for (int sharp = 0; sharp < 2; sharp++) {
            P.pose.sharp = sharp;
            uint32_t *s = shot(u, 200, 200, 1);
            CHECK(s && near_rgb(s[100 * 200 + 90], 0, 2) == sharp && near_rgb(s[100 * 200 + 110], 0xffffff, 2) == sharp);
            free(s);
        }
        ui_destroy(u);
    }
    CTEST("larger than any graphics card takes: whole, and in full detail") {
        enum { W = 20000, H = 400 };
        uint32_t *px = malloc(W * H * 4);
        CHECK(px != NULL);
        if (!px) return;
        for (int i = 0; i < W * H; i++) px[i] = i % W < W / 2 ? RED : (i % W) & 1 ? WHITE : 0xff000000;
        ui *u = picture(px, W, H, true); /* with alpha, which takes the longer way */
        P.pose.zoom = 0.02f; /* 400 wide, 8 high: the middle is in view */
        uint32_t *s = shot(u, 200, 200, 1);
        CHECK(s && near_rgb(s[100 * 200 + 40], RED, 3) && near_rgb(s[100 * 200 + 160], 0x808080, 6));
        free(s);
        P.pose.zoom = 1, P.pose.cx = 100 - 7500; /* pixel 17500 is in the middle */
        s = shot(u, 200, 200, 1);
        CHECK(s && near_rgb(s[100 * 200 + 100], 0, 0) && near_rgb(s[100 * 200 + 101], 0xffffff, 0));
        free(s);
        P.pose.cx = 100 + 9950; /* now its left end */
        s = shot(u, 200, 200, 1);
        CHECK(s && near_rgb(s[100 * 200 + 100], RED, 0) && near_rgb(s[100 * 200 + 20], 0, 0));
        free(s);
        ui_destroy(u);
        free(px);
    }
}

/* ---- the mouse, shortcuts and the window ---- */
static struct {
    im_mouse m, last;
    int frames, taken[8], later;
    char dropped[200];
    bool typing, shortcuts, follow;
    ui *u;
} K;
static void later(void *data) { K.later++, *(int *)data += K.u->im.busy ? 100 : 1; }
FRAME(f_input) {
    UNUSED;
    K.u = u, K.frames++;
    if (K.shortcuts) {
        static const struct { int key, mods; } want[] = {{'S', UI_CTRL}, {'S', 0}, {UI_KEY_RIGHT, UI_REPEAT}, {UI_KEY_HOME, UI_ANY},
                                                         {UI_KEY_F1 + 1, 0}, {UI_KEY_SPACE, 0}, {'S', UI_ALT}, {'S', UI_CTRL}};
        for (int i = 0; i < 8; i++) K.taken[i] += im_key(u, want[i].key, want[i].mods);
    }
    if (K.follow) im_follow_mouse(u);
    for (const char *p; (p = im_dropped(u));) strcat(K.dropped, p), strcat(K.dropped, ";");
    im_menu(u, "File");
    im_item(u, "Open", NULL);
    if (im_panel(u, "a", "A", 300, 0, 0, 0)) {
        if (im_canvas(u, 10, 10, 200, 100, quiet, NULL, &K.m)) K.last = K.m, calls++;
        im_cursor(u, K.m.held ? UI_MOVE : UI_HAND);
        T.w1 = im_last(u);
        im_textbox(u, 10, 120, 200, T.text, sizeof T.text, NULL);
        T.w2 = im_last(u);
        im_checkbox(u, 10, 150, IM_FIT, "Check", &T.on[0]);
        T.w3 = im_last(u);
    }
}
static ui *input(bool shortcuts) {
    memset(&K, 0, sizeof K);
    K.shortcuts = shortcuts;
    return start(f_input, STATE(0));
}
CTEST_SUITE("input for apps") {
    CTEST("a canvas gets presses, drags, the wheel and every button, with places from its corner") {
        ui *u = input(false);
        ui_rect r = ui_where(T.w1);
        ui_mouse_move(u, r.x + 5, r.y + 6);
        CHECK_EQ_INT(calls, 0);
        CHECK_EQ_INT(ui_cursor(u), UI_HAND);
        ui_mouse_down(u, r.x + 5, r.y + 6, 1, UI_SHIFT);
        CHECK(calls == 1 && K.last.pressed && K.last.held && K.last.over && K.last.x == 5 && K.last.y == 6 && K.last.mods == UI_SHIFT);
        CHECK(K.m.held && !K.m.pressed);
        CHECK_EQ_INT(ui_cursor(u), UI_MOVE);
        ui_mouse_move(u, r.x + 15, r.y + 2);
        CHECK(calls == 2 && K.last.drag_x == 10 && K.last.drag_y == -4 && !K.last.pressed);
        ui_mouse_move(u, r.x - 85, r.y + 2); /* still, outside of it */
        CHECK(calls == 3 && K.last.drag_x == -100 && K.last.x == -85 && !K.last.over);
        ui_mouse_up(u, r.x - 85, r.y + 2);
        CHECK(calls == 4 && K.last.released && !K.last.held && K.last.drag_x == 0);
        ui_mouse_down(u, r.x + 5, r.y + 6, 1, 0), ui_mouse_up(u, r.x + 5, r.y + 6);
        ui_mouse_down(u, r.x + 5, r.y + 6, 2, 0);
        CHECK(calls == 7 && K.last.double_click && !K.last.pressed && !K.last.held);
        ui_mouse_move(u, r.x + 50, r.y + 6); /* a double click drags nothing along */
        ui_mouse_up(u, r.x + 50, r.y + 6);
        CHECK_EQ_INT(calls, 7);
        ui_set_mods(u, UI_CTRL);
        ui_wheel(u, 0.25f);
        CHECK(calls == 8 && K.last.wheel == 0.25f && K.last.mods == UI_CTRL);
        ui_mouse_middle(u, r.x + 1, r.y + 1);
        CHECK(calls == 9 && K.last.middle && K.last.x == 1);
        ui_rect q = ui_where(T.w2);
        ui_mouse_middle(u, q.x + 5, q.y + 5), ui_wheel(u, 1);
        CHECK_EQ_INT(calls, 9);
        ui_destroy(u);
    }
    CTEST("shortcuts: exact keys, held keys, and who comes first") {
        ui *u = input(true);
        CHECK(ui_key(u, 'S', UI_CTRL));
        CHECK(K.taken[0] == 1 && K.taken[1] == 0 && K.taken[7] == 0); /* one press, one taker */
        CHECK(!ui_key(u, 'S', UI_CTRL | UI_SHIFT));
        CHECK(!ui_key(u, 'S', UI_CTRL | UI_ALT)); /* AltGr types */
        CHECK(ui_key(u, 'S', UI_ALT) && K.taken[6] == 1);
        CHECK(ui_key(u, 'S', UI_CTRL | UI_REPEAT) && K.taken[0] == 1); /* held: nobody's */
        CHECK(ui_key(u, VK_RIGHT, UI_REPEAT) && K.taken[2] == 1);
        CHECK(ui_key(u, VK_HOME, UI_SHIFT | UI_CTRL) && K.taken[3] == 1);
        CHECK(!ui_key(u, VK_HOME, UI_ALT) && K.taken[3] == 1);

        click_on(u, T.w2); /* in a text box */
        CHECK(im_focused(u, "a") && !im_focused(u, "b"));
        ui_type(u, L"xy");
        CHECK(!ui_key(u, 'S', 0) && K.taken[1] == 0);
        CHECK(ui_key(u, VK_HOME, 0) && K.taken[3] == 1);
        CHECK(ui_key(u, 'S', UI_CTRL) && K.taken[0] == 2);
        CHECK(ui_key(u, VK_F2, 0) && K.taken[4] == 1);
        ui_compose(u, L"\x304b", 1);
        CHECK(ui_key(u, 'S', UI_CTRL) && K.taken[0] == 2); /* the IME is at work */
        ui_compose(u, L"", 0);
        CHECK_EQ_STR(T.text, "xy");

        click_on(u, T.w3);
        CHECK(T.on[0]);
        CHECK(ui_key(u, VK_SPACE, 0) && K.taken[5] == 1 && T.on[0]); /* clicked: the app's */
        click_on(u, T.w2);
        ui_key(u, VK_TAB, 0);
        CHECK(u->focus == T.w3);
        CHECK(ui_key(u, VK_SPACE, 0) && K.taken[5] == 1 && !T.on[0]); /* reached with Tab: the checkbox's */
        CHECK(ui_key(u, 'S', UI_CTRL) && K.taken[0] == 3);

        ui_rect b = u->menus[0]->bar;
        click(u, b.x + 3, b.y + 3);
        CHECK(im_menu_open(u));
        ui_key(u, 'S', UI_CTRL);
        CHECK_EQ_INT(K.taken[0], 3);
        ui_key(u, VK_ESCAPE, 0);
        CHECK(!im_menu_open(u));
        ui_rect r = ui_where(T.w1);
        click(u, r.x + 5, r.y + 5);
        CHECK(u->focus == NULL); /* a canvas leaves the keyboard to the shortcuts */
        K.shortcuts = false;
        ui_frame_now(u);
        int n = K.frames;
        ui_key(u, 'S', UI_CTRL);
        CHECK_EQ_INT(K.frames, n); /* no im_key, no extra frames */
        ui_destroy(u);
    }
    CTEST("dropped files come once each") {
        ui *u = input(false);
        const char *const two[] = {"C:\\a.png", "C:\\\xe5\xa3\xb0.png"};
        ui_drop(u, two, 2);
        ui_frame_now(u);
        CHECK_EQ_STR(K.dropped, "C:\\a.png;C:\\\xe5\xa3\xb0.png;");
        ui_destroy(u);
    }
    CTEST("the mouse is followed only while asked, and later comes after the frame") {
        ui *u = input(false);
        float x, y;
        CHECK(!im_mouse_at(u, &x, &y));
        int n = K.frames, ran = 0;
        ui_mouse_move(u, 900, 600);
        CHECK(im_mouse_at(u, &x, &y) && x == 900 && y == 600);
        CHECK_EQ_INT(K.frames, n);
        K.follow = true;
        ui_frame_now(u), n = K.frames;
        ui_mouse_move(u, 901, 600);
        CHECK_EQ_INT(K.frames, n + 1);
        ui_mouse_move(u, 901, 600);
        CHECK_EQ_INT(K.frames, n + 1);
        im_later(u, later, &ran);
        CHECK_EQ_INT(ran, 0);
        u->im.busy = true, ui_later_run(u), u->im.busy = false;
        CHECK_EQ_INT(ran, 0);
        ui_later_run(u), ui_later_run(u);
        CHECK_EQ_INT(ran, 1);
        ui_destroy(u);
    }
    CTEST("fullscreen hides the app's title bar and menus, and the size to remember stays") {
        ui *u = input(false);
        float w, h;
        ui_set_title(u, "App");
        ui_set_size(u, 300, 900, 500, 400);
        ui_get_size(u, &w, &h);
        CHECK(w == 500 && h == 900 && u->w == 500 && u->h == 900);
        ui_tick(u, 0);
        CHECK(ui_bar_h(u) > 0 && ui_frame_hit(u, 2, 2) != 0);
        ui_rect menu = u->menus[0]->bar;
        ui_set_fullscreen(u, true);
        CHECK(ui_is_fullscreen(u) && ui_bar_h(u) == 0 && ui_frame_w(u) == 0 && ui_frame_hit(u, 2, 2) == 0);
        click(u, menu.x + 3, menu.y + 3);
        CHECK(!im_menu_open(u));
        ui_key(u, VK_F10, 0);
        CHECK(!im_menu_open(u));
        ui_set_fullscreen(u, false);
        click(u, menu.x + 3, menu.y + 3);
        CHECK(im_menu_open(u));
        ui_get_size(u, &w, &h);
        CHECK(w == 500 && h == 900);
        ui_destroy(u);
    }
}
static char longer[3000];
FRAME(f_long) {
    UNUSED;
    if (!im_panel(u, "a", longer, 300, 0, UI_TITLE_BUTTONS, 0)) return;
    im_label(u, IM_BELOW, IM_FILL, UI_text, "%s", longer);
    T.w1 = im_last(u);
    im_icon_button(u, IM_BELOW, "play", longer);
    T.w2 = im_last(u);
}
CTEST_SUITE("long text") {
    CTEST("is cut between characters, and does not repaint for ever") {
        for (int shift = 0; shift < 3; shift++) { /* whichever byte of a character is at the end */
            memset(longer, 'x', (size_t)shift);
            for (int i = 0; i < 900; i++) memcpy(longer + shift + i * 3, "\xe5\xa3\xb0", 4);
            ui *u = start(f_long, STATE(0));
            char b[2000];
            size_t n = ui_get_text(T.w1, b, sizeof b);
            CHECK_EQ_INT((int)((n - (size_t)shift) % 3), 0);
            CHECK(n > 1015 && n < 1024);
            CHECK(!strncmp(b, longer, n));
            n = strlen(u->panels[0]->title);
            CHECK(n > 250 && (n - (size_t)shift) % 3 == 0);
            ui_mouse_move(u, ui_where(T.w2).x + 5, ui_where(T.w2).y + 5);
            CHECK(strlen(u->tip) > 250 && (strlen(u->tip) - (size_t)shift) % 3 == 0);
            ui_set_title(u, longer);
            ui_frame_now(u); /* the title bar is new: the panel makes room for it */
            u->dirty = false;
            ui_frame_now(u), ui_set_title(u, longer);
            CHECK(!u->dirty);
            ui_destroy(u);
        }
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

/* ---- dialogs, panels placed by the app, rows and waiting ---- */
static struct {
    bool ask, tool, nested, opened_focus, no_call;
    char name[64], out[64];
    int keys, inner, opened, saves, drops, did, changes, row, rows, part, frames;
    double waited, want;
    ui_rect at;
    ui_w *button, *box, *ok, *list, *other;
} D;
FRAME(f_dialog) {
    (void)app;
    D.frames++, D.waited += seconds;
    if (D.want > 0) im_again_in(u, D.want);
    D.keys += im_key(u, 'S', UI_CTRL) + im_key(u, UI_KEY_ENTER, 0) + im_key(u, UI_KEY_ESCAPE, 0);
    while (im_dropped(u)) D.drops++;
    im_menu(u, "File");
    im_item(u, "Open", NULL);
    if (D.at.w > 0) im_place(u, D.at);
    if (im_panel(u, "main", "Main", 300, 0, UI_TITLE_BUTTONS, 0)) {
        if (im_icon_button(u, IM_BELOW, "play", "Ask")) D.ask = true;
        D.button = im_last(u);
        im_textbox(u, IM_BELOW, IM_FILL, D.out, sizeof D.out, "Outside");
        D.other = im_last(u);
        D.changes += im_list(u, IM_BELOW, IM_FILL, 160, cols, 2, D.rows, cell, NULL, &D.row);
        D.list = im_last(u);
        if (im_row(u)) D.did = im_row(u);
    }
    if (!D.no_call && im_dialog(u, "ask", "Ask", 240, 0, UI_MODAL, 0, &D.ask)) {
        im_textbox(u, IM_BELOW, IM_FILL, D.name, sizeof D.name, "Name");
        D.box = im_last(u);
        D.opened += im_opened(u);
        if (im_opened(u)) im_focus(u, D.part);
        D.inner += im_key(u, 'S', UI_CTRL);
        bool ok = im_key(u, UI_KEY_ENTER, 0);
        ok |= im_icon_button(u, IM_BELOW, "save", "OK");
        D.ok = im_last(u);
        if (ok) D.saves++, D.ask = false;
    }
    if (im_dialog(u, "more", "More", 200, 100, UI_MODAL, 0, &D.nested)) im_label(u, IM_BELOW, IM_FILL, UI_text, "more");
    if (im_dialog(u, "tool", "Tool", 200, 100, 0, 0, &D.tool)) im_label(u, IM_BELOW, IM_FILL, UI_text, "tool");
}
static ui *dialogs(void) {
    ui *u = app();
    memset(&D, 0, sizeof D);
    D.rows = 5, D.part = -1;
    strcpy(D.name, "\xe5\xa3\xb0.png"); /* one Japanese character, three bytes */
    im_start(u, f_dialog, NULL);
    return u;
}
static void click_row(ui *u, int row, int clicks) {
    ui_rect b = ui_list_body(D.list);
    float x = b.x + 20, y = b.y + ((float)row + 0.5f) * u->th.row_height;
    ui_mouse_down(u, x, y, clicks, 0), ui_mouse_up(u, x, y);
}
CTEST_SUITE("dialogs") {
    CTEST("opens once, in the middle, with its text selected") {
        ui *u = dialogs();
        CHECK(!im_is_open(u, "ask"));
        click_on(u, D.button);
        CHECK(D.ask && im_is_open(u, "ask"));
        CHECK_EQ_INT(D.opened, 1);
        ui_rect r = im_panel_where(u, "ask"), b = ui_body(u);
        CHECK_NEAR(r.x + r.w / 2, b.x + b.w / 2, 6);
        CHECK(r.y > b.y && r.y + r.h / 2 < b.y + b.h / 2);
        ui_type(u, L"x");
        CHECK_EQ_STR(D.name, "x");
        ui_key(u, VK_ESCAPE, 0);
        CHECK(!D.ask && !im_is_open(u, "ask"));
        CHECK_EQ_INT(D.saves, 0);
        D.part = 3; /* the bytes before the dot */
        strcpy(D.name, "\xe5\xa3\xb0.png");
        click_on(u, D.button);
        CHECK_EQ_INT(D.opened, 2);
        ui_type(u, L"y");
        CHECK_EQ_STR(D.name, "y.png");
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(D.saves, 1);
        CHECK(!D.ask && !im_is_open(u, "ask"));
        CHECK_EQ_INT(D.keys, 0);
        ui_destroy(u);
    }
    CTEST("nothing else reacts while it is open") {
        ui *u = dialogs();
        ui_key(u, 'S', UI_CTRL);
        CHECK_EQ_INT(D.keys, 1);
        click_on(u, D.button);
        ui_key(u, 'S', UI_CTRL);
        CHECK_EQ_INT(D.keys, 1);
        CHECK_EQ_INT(D.inner, 1);
        click_row(u, 3, 1);
        CHECK_EQ_INT(D.row, 0);
        click_on(u, D.other);
        ui_type(u, L"!"); /* the keyboard is still in the dialog */
        CHECK_EQ_STR(D.out, "");
        CHECK(im_focused(u, "ask"));
        ui_rect r = im_panel_where(u, "main"), bar = u->menus[0]->bar;
        ui_mouse_down(u, r.x + 60, r.y + 5, 1, 0), ui_mouse_up(u, r.x + 160, r.y + 5);
        CHECK_NEAR(im_panel_where(u, "main").x, r.x, 0.01);
        click(u, bar.x + 3, bar.y + 3);
        CHECK(!im_menu_open(u));
        ui_key(u, VK_F10, 0);
        CHECK(!im_menu_open(u));
        ui_mouse_move(u, ui_where(D.list).x + 20, ui_where(D.list).y + 60);
        CHECK(u->hot == NULL && ui_cursor(u) == UI_ARROW);
        for (int i = 0; i < 6; i++) {
            ui_key(u, VK_TAB, 0);
            CHECK(im_focused(u, "ask"));
        }
        const char *files[] = {"a.png"};
        ui_drop(u, files, 1);
        CHECK_EQ_INT(D.drops, 0);
        r = im_panel_where(u, "ask"); /* a double click on its title does not fold it */
        ui_mouse_down(u, r.x + 60, r.y + 5, 2, 0), ui_mouse_up(u, r.x + 60, r.y + 5);
        CHECK_NEAR(im_panel_where(u, "ask").h, r.h, 0.01);
        ui_rect q = ui_title_button(u->panels[u->npanels - 1], 1);
        click(u, q.x + 3, q.y + 3);
        ui_frame_now(u);
        CHECK(!D.ask && !im_is_open(u, "ask"));
        ui_drop(u, files, 1);
        CHECK_EQ_INT(D.drops, 1);
        click_row(u, 3, 1);
        CHECK_EQ_INT(D.row, 3);
        ui_destroy(u);
    }
    CTEST("the keyboard goes back, one dialog can open another, and one that is not called is closed") {
        ui *u = dialogs();
        click_on(u, D.other);
        ui_type(u, L"a");
        D.ask = true, ui_frame_now(u);
        CHECK(im_focused(u, "ask"));
        D.nested = true, ui_frame_now(u);
        ui_key(u, VK_ESCAPE, 0);
        CHECK(!D.nested && D.ask);
        CHECK(im_focused(u, "ask"));
        ui_key(u, VK_ESCAPE, 0);
        CHECK(!D.ask && im_focused(u, "main"));
        ui_type(u, L"b");
        CHECK_EQ_STR(D.out, "ab");
        CHECK_EQ_INT(D.keys, 0);
        D.ask = true, ui_frame_now(u);
        D.no_call = true, ui_frame_now(u);
        CHECK(!im_is_open(u, "ask"));
        click_row(u, 2, 1);
        CHECK_EQ_INT(D.row, 2);
        D.no_call = false, D.opened = 0, ui_frame_now(u);
        CHECK(im_is_open(u, "ask"));
        CHECK_EQ_INT(D.opened, 1);
        ui_destroy(u);
    }
    CTEST("it stays in the middle of the window until it is moved, and in the window after that") {
        ui *u = dialogs();
        D.ask = true, ui_frame_now(u);
        ui_resize(u, 600, 400), ui_frame_now(u);
        ui_rect r = im_panel_where(u, "ask");
        CHECK_NEAR(r.x + r.w / 2, 300, 6);
        ui_mouse_down(u, r.x + 60, r.y + 5, 1, 0), ui_mouse_up(u, r.x + 260, r.y + 105);
        ui_rect m = im_panel_where(u, "ask");
        CHECK(m.x > r.x + 150 && m.y > r.y + 50);
        ui_resize(u, 620, 400), ui_frame_now(u);
        CHECK_NEAR(im_panel_where(u, "ask").x, m.x, 0.01);
        ui_resize(u, 300, 200), ui_frame_now(u);
        CHECK(im_panel_where(u, "ask").x <= 260 && im_panel_where(u, "ask").y <= 200 - u->th.title_height);
        ui_destroy(u);
    }
    CTEST("without UI_MODAL the rest goes on, and Esc closes it while it is the active one") {
        ui *u = dialogs();
        D.tool = true, ui_frame_now(u);
        CHECK(im_is_open(u, "tool"));
        click_row(u, 3, 1);
        CHECK_EQ_INT(D.row, 3);
        ui_key(u, VK_ESCAPE, 0);
        CHECK(D.tool); /* the list is the active one, so the app gets the key */
        CHECK_EQ_INT(D.keys, 1);
        im_open(u, "tool", true), ui_frame_now(u);
        CHECK(u->panels[u->npanels - 1] == u->active);
        D.ask = true, ui_frame_now(u);
        im_open(u, "tool", true), ui_frame_now(u);
        CHECK(!strcmp(u->panels[u->npanels - 1]->id, "ask")); /* not in front of a question */
        ui_destroy(u);
    }
}
CTEST_SUITE("placing, rows and waiting") {
    CTEST("a placed panel stays where the app says, and out of the layout file") {
        ui *u = dialogs();
        FILE *f = fopen(TMP("placed.ini"), "wb");
        CHECK(f != NULL);
        if (f) fputs("size = 1000 700\nmain = 300 300 300 200\nask = 1 2 300 200\n", f), fclose(f);
        D.at = (ui_rect){7, 51, 500, 321};
        D.ask = true;
        ui_use_layout_file(u, TMP("placed.ini"));
        ui_frame_now(u);
        ui_rect r = im_panel_where(u, "main");
        CHECK(r.x == 7 && r.y == 51 && r.w == 500 && r.h == 321);
        CHECK_NEAR(ui_where(D.other).w, 500 - 24, 0.01);
        CHECK(im_panel_where(u, "ask").x > 100);
        D.ask = false, ui_frame_now(u);
        ui_mouse_down(u, r.x + 60, r.y + 5, 1, 0), ui_mouse_up(u, r.x + 160, r.y + 65);
        ui_mouse_down(u, r.x + r.w - 1, r.y + 99, 1, 0), ui_mouse_up(u, r.x + r.w + 59, r.y + 99);
        r = im_panel_where(u, "main");
        CHECK(r.x == 7 && r.y == 51 && r.w == 500 && r.h == 321);
        ui_resize(u, 1200, 900), ui_frame_now(u);
        CHECK(im_panel_where(u, "main").w == 500);
        CHECK(ui_save_layout(u));
        CHECK(strstr(slurp(TMP("placed.ini")), "main = 300 300 300 200") != NULL);
        ui_destroy(u);
    }
    CTEST("the room for panels follows the title bar, menus and fullscreen") {
        ui *u = dialogs();
        CHECK_NEAR(ui_body(u).y, ui_bar_h(u), 0.01);
        CHECK_NEAR(ui_body(u).h, 700 - ui_bar_h(u), 0.01);
        ui_set_title(u, "Title");
        CHECK(ui_body(u).x > 0);
        CHECK_NEAR(ui_body(u).w, 1000 - 2 * ui_body(u).x, 0.01);
        ui_set_fullscreen(u, true);
        CHECK(ui_body(u).x == 0 && ui_body(u).y == 0 && ui_body(u).w == 1000 && ui_body(u).h == 700);
        ui_destroy(u);
    }
    CTEST("im_row tells a click, a double click, a right click, arrows and Enter apart") {
        ui *u = dialogs();
        click_row(u, 2, 1);
        CHECK_EQ_INT(D.did, UI_ROW_CLICK);
        CHECK_EQ_INT(D.changes, 1);
        D.did = 0, click_row(u, 2, 1); /* the same one again */
        CHECK_EQ_INT(D.did, UI_ROW_CLICK);
        CHECK_EQ_INT(D.changes, 1);
        click_row(u, 2, 2);
        CHECK_EQ_INT(D.did, UI_ROW_DOUBLE);
        ui_key(u, VK_DOWN, 0);
        CHECK_EQ_INT(D.did, UI_ROW_KEY);
        CHECK_EQ_INT(D.row, 3);
        ui_key(u, VK_DOWN, 0);
        D.did = 0, ui_key(u, VK_DOWN, 0); /* already the last one */
        CHECK_EQ_INT(D.did, 0);
        ui_mouse_up(u, 0, 0);
        u->by_tab = true; /* as if reached with Tab: then Enter is for the list, not the app's shortcut */
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(D.did, UI_ROW_ENTER);
        CHECK_EQ_INT(D.keys, 0);
        D.did = 0, click_row(u, 6, 1); /* below the last row */
        CHECK_EQ_INT(D.did, 0);
        D.rows = 0, ui_frame_now(u);
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(D.did, 0);
        ui_destroy(u);
    }
    CTEST("im_again_in sleeps until its time, loses none, and gives a new wait its full length") {
        ui *u = dialogs();
        D.want = 1, ui_frame_now(u);
        D.frames = 0, D.waited = 0;
        for (int i = 0; i < 19; i++) ui_tick(u, 0.05);
        CHECK_EQ_INT(D.frames, 0);
        ui_tick(u, 0.05);
        CHECK(D.frames > 0);
        CHECK(u->dirty);
        CHECK_NEAR(D.waited, 1, 1e-6);
        for (int i = 0; i < 8; i++) ui_tick(u, 0.05);
        click_row(u, 1, 1); /* any input hands over the time so far */
        CHECK_NEAR(D.waited, 1.4, 1e-6);
        D.frames = 0;
        for (int i = 0; i < 18; i++) ui_tick(u, 0.05);
        CHECK_EQ_INT(D.frames, 0);
        for (int i = 0; i < 2; i++) ui_tick(u, 0.05);
        CHECK(D.frames > 0);
        CHECK_NEAR(D.waited, 2.4, 1e-6);
        D.want = 0, ui_frame_now(u);
        D.frames = 0;
        for (int i = 0; i < 100; i++) ui_tick(u, 0.05);
        CHECK_EQ_INT(D.frames, 0);
        CHECK_NEAR(D.waited, 2.4, 1e-6);
        ui_destroy(u);
    }
}
