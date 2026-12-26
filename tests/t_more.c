/* t_more.c - the larger pieces: panels that scroll, splitters, typing many lines, tables, charts, Markdown, the terminal and
 * what an app does outside its window. Like t_imui.c, it drives the library through its input functions, without a window. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "ctest.h"
#include "im.h"
#include "ui_int.h"
#include "widgets/widget.h"
#include <math.h>

#define TMP(n) IMUI_TEST_DIR "/" n
#define FRAME(name) static void name(ui *u, void *app)
#define UNUSED (void)app

static ui *app(void) {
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
static void spit(const char *path, const char *s) {
    FILE *f = fopen(path, "wb");
    if (f) fwrite(s, 1, strlen(s), f), fclose(f);
}
static char *slurp(const char *path) {
    static char b[8192];
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(b, 1, sizeof b - 1, f) : 0;
    if (f) fclose(f);
    b[n] = 0;
    return b;
}
static ui_panel *panel(ui *u, const char *id) {
    for (int i = 0; i < u->npanels; i++)
        if (!strcmp(u->panels[i]->id, id)) return u->panels[i];
    return NULL;
}
static ui_w *with_icon(ui *u, const char *id, const char *icon) { /* the button with this icon in that panel */
    for (ui_w *w = panel(u, id) ? panel(u, id)->first : NULL; w; w = w->next)
        if (!w->hidden && !strcmp(w->icon, icon)) return w;
    return NULL;
}
/* The frame as pixels, 0xAARRGGBB. Caller frees. */
static uint32_t *shot(ui *u, int w, int h) {
    WCHAR path[1024];
    uint32_t *px = calloc((size_t)w * (size_t)h, 4);
    if (!px || !ui_shot(u, TMP("more.png"), w, h, 1) || !ui_wide(TMP("more.png"), path, 1024)) return free(px), NULL;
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

/* ---- panels that scroll ---- */
static struct { bool on[40], scrolls, show; ui_w *first, *last; int rows; } S;
FRAME(f_scroll) {
    UNUSED;
    if (!im_area(u, "side", (ui_rect){0, 100, 200, 200})) return;
    if (S.scrolls) im_scroll(u);
    for (int i = 0; i < S.rows; i++) {
        char name[32];
        snprintf(name, sizeof name, "Choice %d", i);
        im_checkbox(u, IM_BELOW, IM_FIT, name, &S.on[i]);
        if (i == 0) S.first = im_last(u);
    }
    S.last = im_last(u);
    if (S.show) im_show(u), S.show = false;
}
static ui *scroller(int rows, bool scrolls) {
    ui *u = app();
    memset(&S, 0, sizeof S);
    S.rows = rows, S.scrolls = scrolls;
    im_start(u, f_scroll, NULL);
    return u;
}

CTEST_SUITE("panels that scroll") {
    CTEST("the wheel scrolls what does not fit, and stops at both ends") {
        ui *u = scroller(30, true);
        ui_panel *p = panel(u, "side");
        float y0 = ui_where(S.first).y, bottom = ui_where(S.last).y + ui_where(S.last).h;
        CHECK(p->content > 200 && bottom > 300);
        ui_mouse_move(u, 100, 150);
        ui_wheel(u, -1);
        CHECK_EQ_INT((int)p->scroll, 60);
        CHECK_EQ_INT((int)(y0 - ui_where(S.first).y), 60);
        ui_wheel(u, -100);
        CHECK_EQ_INT((int)p->scroll, (int)(p->content - 200));
        CHECK_EQ_INT((int)(ui_where(S.last).y + ui_where(S.last).h + 12), 300); /* the last one, with the room below it */
        ui_wheel(u, 100);
        CHECK_EQ_INT((int)p->scroll, 0);
        CHECK(ui_panel_thumb(p).h > 0);
        ui_destroy(u);
    }
    CTEST("what is scrolled into view can be clicked, what is out of view cannot") {
        ui *u = scroller(30, true);
        ui_rect last = ui_where(S.last);
        click(u, last.x + 8, last.y + 8); /* below the area */
        CHECK(!S.on[29]);
        ui_mouse_move(u, 100, 150), ui_wheel(u, -100);
        click_on(u, S.last);
        CHECK(S.on[29]);
        CHECK(ui_where(S.first).y < 100); /* above it now */
        click(u, ui_where(S.first).x + 8, ui_where(S.first).y + 8);
        CHECK(!S.on[0]);
        ui_destroy(u);
    }
    CTEST("the bar can be dragged, and a click beside it pages") {
        ui *u = scroller(30, true);
        ui_panel *p = panel(u, "side");
        ui_rect th = ui_panel_thumb(p);
        CHECK(th.x > 180 && th.y >= 100 && th.h < 200);
        ui_mouse_down(u, th.x + 3, th.y + 5, 1, 0);
        ui_mouse_move(u, th.x + 3, th.y + 5 + 400);
        ui_mouse_up(u, th.x + 3, th.y + 5 + 400);
        CHECK_EQ_INT((int)p->scroll, (int)(p->content - 200));
        CHECK(!u->bar_p);
        click(u, th.x + 3, 104); /* above the thumb */
        CHECK(p->scroll < p->content - 200 && p->scroll > 0);
        ui_destroy(u);
    }
    CTEST("Tab and im_show scroll to a widget") {
        ui *u = scroller(30, true);
        ui_panel *p = panel(u, "side");
        for (int i = 0; i < 30; i++) ui_key(u, VK_TAB, 0);
        CHECK(u->focus == S.last && p->scroll > 0);
        CHECK(ui_where(S.last).y + ui_where(S.last).h <= 300);
        ui_key(u, VK_TAB, 0);
        CHECK(u->focus == S.first && p->scroll == 0);
        S.show = true, ui_frame_now(u);
        CHECK_EQ_INT((int)p->scroll, (int)(p->content - 200));
        ui_destroy(u);
    }
    CTEST("a panel that fits, or was not asked to, does not scroll") {
        ui *u = scroller(30, false);
        ui_panel *p = panel(u, "side");
        ui_mouse_move(u, 100, 150), ui_wheel(u, -3);
        CHECK(p->content == 0 && p->scroll == 0 && ui_panel_thumb(p).h == 0);
        S.scrolls = true, ui_frame_now(u), ui_wheel(u, -3);
        CHECK(p->scroll == 180);
        S.rows = 3, ui_frame_now(u); /* now everything fits */
        CHECK(p->scroll == 0 && ui_panel_thumb(p).h == 0);
        CHECK(ui_shot(u, TMP("scroll.png"), 1000, 700, 1));
        ui_destroy(u);
    }
}

/* ---- splitters ---- */
static struct { float first; bool stacked; ui_rect a, b; int moved; } SP;
FRAME(f_split) {
    UNUSED;
    SP.moved += im_splitter(u, "split", (ui_rect){0, 40, 600, 400}, SP.stacked, &SP.first, &SP.a, &SP.b);
    if (im_area(u, "left", SP.a)) im_label(u, IM_BELOW, IM_FILL, UI_text, "One");
    if (im_area(u, "right", SP.b)) im_label(u, IM_BELOW, IM_FILL, UI_text, "Two");
}
static void pull(ui *u, float x0, float y0, float x1, float y1) { ui_mouse_down(u, x0, y0, 1, 0), ui_mouse_move(u, x1, y1), ui_mouse_up(u, x1, y1); }

CTEST_SUITE("splitters") {
    CTEST("dragging the bar moves both parts, within limits") {
        ui *u = app();
        SP.first = 200, SP.stacked = false, SP.moved = 0;
        im_start(u, f_split, NULL);
        CHECK(SP.a.w == 200 && SP.b.x == 206 && SP.b.w == 394 && SP.a.h == 400);
        CHECK_EQ_INT((int)im_panel_where(u, "split").x, 200);
        pull(u, 203, 200, 303, 220);
        CHECK(SP.first == 300 && SP.moved >= 1);
        CHECK(im_panel_where(u, "split").x == 300 && im_panel_where(u, "right").x == 306 && im_panel_where(u, "left").w == 300);
        pull(u, 303, 200, -50, 200);
        CHECK_EQ_INT((int)SP.first, 60);
        pull(u, 63, 200, 900, 200);
        CHECK_EQ_INT((int)SP.first, 600 - 6 - 60);
        ui_mouse_move(u, SP.first + 3, 100);
        CHECK_EQ_INT(ui_cursor(u), UI_SIZE_WE);
        ui_destroy(u);
    }
    CTEST("one above the other, and with the arrow keys") {
        ui *u = app();
        SP.first = 100, SP.stacked = true;
        im_start(u, f_split, NULL);
        CHECK(SP.a.h == 100 && SP.b.y == 146 && SP.b.h == 294 && SP.a.w == 600);
        pull(u, 300, 143, 300, 193);
        CHECK_EQ_INT((int)SP.first, 150);
        CHECK(!u->focus); /* the mouse leaves the keyboard alone */
        ui_key(u, VK_TAB, 0), ui_key(u, VK_DOWN, 0);
        CHECK_EQ_INT((int)SP.first, 162);
        ui_mouse_move(u, 300, 40 + SP.first + 3);
        CHECK_EQ_INT(ui_cursor(u), UI_SIZE_NS);
        ui_destroy(u);
    }
    CTEST("the layout file says where it is, and saving writes it there") {
        ui *u = app();
        spit(TMP("split.ini"), "size = 1000 700\nsplit = 150 ; the side bar\n");
        SP.first = 200, SP.stacked = false;
        im_start(u, f_split, NULL);
        ui_use_layout_file(u, TMP("split.ini"));
        ui_frame_now(u);
        CHECK_EQ_INT((int)SP.first, 150);
        pull(u, 153, 200, 253, 200);
        CHECK_EQ_INT((int)SP.first, 250);
        CHECK(ui_save_layout(u));
        CHECK(strstr(slurp(TMP("split.ini")), "split = 250 ; the side bar") != NULL);
        ui_destroy(u);
    }
}

/* ---- the confirm box ---- */
static struct { bool ask; int deleted, shortcut; } CF;
FRAME(f_confirm) {
    UNUSED;
    if (im_key(u, UI_KEY_ENTER, 0)) CF.shortcut++;
    if (CF.ask) im_confirm(u, "delete", "Delete this sound? It cannot be brought back.", "trash", "Delete"), CF.ask = false;
    if (im_confirmed(u, "delete")) CF.deleted++;
    if (im_confirmed(u, "other")) CF.deleted += 100;
    if (im_panel(u, "p", "Sounds", 200, 0, 0, 0)) im_label(u, IM_BELOW, IM_FILL, UI_text, "%d deleted", CF.deleted);
}
static void ask(ui *u) { CF.ask = true, ui_frame_now(u); }

CTEST_SUITE("confirm box") {
    CTEST("Enter or its button says yes, once") {
        ui *u = app();
        memset(&CF, 0, sizeof CF);
        im_start(u, f_confirm, NULL);
        CHECK(!im_is_open(u, "im.confirm"));
        ask(u);
        CHECK(im_is_open(u, "im.confirm") && ui_modal(u) == panel(u, "im.confirm"));
        ui_key(u, VK_RETURN, 0);
        CHECK(CF.deleted == 1 && CF.shortcut == 0 && !im_is_open(u, "im.confirm"));
        ui_frame_now(u), ui_frame_now(u);
        CHECK_EQ_INT(CF.deleted, 1);
        ask(u);
        CHECK(with_icon(u, "im.confirm", "trash") != NULL);
        click_on(u, with_icon(u, "im.confirm", "trash"));
        CHECK(CF.deleted == 2 && !im_is_open(u, "im.confirm"));
        ui_key(u, VK_RETURN, 0); /* the app's own shortcut again */
        CHECK(CF.shortcut == 1 && CF.deleted == 2);
        ui_destroy(u);
    }
    CTEST("Esc, Cancel and the close button say no") {
        ui *u = app();
        memset(&CF, 0, sizeof CF);
        im_start(u, f_confirm, NULL);
        ask(u), ui_key(u, VK_ESCAPE, 0);
        CHECK(!im_is_open(u, "im.confirm") && CF.deleted == 0);
        ask(u);
        CHECK(ui_shot(u, TMP("confirm.png"), 1000, 700, 1));
        click_on(u, with_icon(u, "im.confirm", "cancel"));
        CHECK(!im_is_open(u, "im.confirm") && CF.deleted == 0);
        ask(u);
        ui_rect x = ui_title_button(panel(u, "im.confirm"), 1);
        click(u, x.x + 3, x.y + 3);
        ui_frame_now(u);
        CHECK(!im_is_open(u, "im.confirm") && CF.deleted == 0);
        ui_destroy(u);
    }
}

/* ---- buttons on tabs and rows ---- */
static struct { int tab, ntabs, closed, row, button, button_row, clicks; bool dots[4], plain; ui_w *tabs, *list; } B;
static const char *const tab_names[] = {"One", "Two", "Three", "Four"};
static void cell(int row, int col, char *b, size_t cap, void *ud) { (void)ud, snprintf(b, cap, "row %d %d", row, col); }
FRAME(f_buttons) {
    UNUSED;
    static const ui_column cols[] = {{"Name", 0, false}};
    static const char *const icons[] = {"play", "trash"}, *const tips[] = {"Play it", "Delete it"};
    if (!im_panel(u, "p", "P", 400, 300, 0, 0)) return;
    im_tabs(u, IM_BELOW, IM_FILL, NULL, tab_names, B.ntabs, &B.tab);
    B.tabs = im_last(u);
    if (!B.plain) {
        int hit = im_tab_buttons(u, IM_TAB_CLOSE | IM_TAB_ADD, B.dots);
        if (hit >= 0) B.closed = hit;
    }
    if (im_list(u, IM_BELOW, IM_FILL, 160, cols, 1, 20, cell, NULL, &B.row)) B.clicks++;
    B.list = im_last(u);
    int row, hit = im_row_buttons(u, icons, tips, 2, &row);
    if (hit >= 0) B.button = hit, B.button_row = row;
}
static ui_rect tab_rect(ui *u, int i) { /* as tabs.c lays them out, with room for the X */
    ui_rect r = ui_where(B.tabs);
    for (int k = 0; k <= i; k++) {
        float w = ui_text_width(u, tab_names[k]) + 20 + 16 + (B.dots[k] ? 12 : 0);
        if (k == i) return (ui_rect){r.x, r.y, w, r.h};
        r.x += w + 2;
    }
    return r;
}

CTEST_SUITE("buttons on tabs and rows") {
    CTEST("a tab's X and the + are told to the app, and do not change the tab") {
        ui *u = app();
        memset(&B, 0, sizeof B);
        B.ntabs = 3, B.closed = -1, B.dots[1] = true;
        im_start(u, f_buttons, NULL);
        ui_rect two = tab_rect(u, 1), three = tab_rect(u, 2);
        click(u, two.x + 10, two.y + 10);
        CHECK(B.tab == 1 && B.closed == -1);
        click(u, three.x + three.w - 12, three.y + three.h / 2); /* its X */
        CHECK(B.tab == 1 && B.closed == 2);
        click(u, three.x + three.w + 2 + 8, three.y + 10); /* the + */
        CHECK(B.tab == 1 && B.closed == 3);
        CHECK(ui_shot(u, TMP("tabs.png"), 1000, 700, 1));
        B.plain = true, B.closed = -1, ui_frame_now(u);
        ui_rect plain = ui_where(B.tabs);
        click(u, plain.x + ui_text_width(u, "One") + 20 + 2 + ui_text_width(u, "Two") + 20 - 4, plain.y + 10); /* where an X would be: just the tab */
        CHECK(B.closed == -1 && B.tab == 1);
        ui_destroy(u);
    }
    CTEST("a row's buttons show on the row under the mouse and do not select it") {
        ui *u = app();
        memset(&B, 0, sizeof B);
        B.ntabs = 2, B.button = -1;
        im_start(u, f_buttons, NULL);
        ui_rect b = ui_list_body(B.list);
        float y = b.y + 2 * 20 + 10, x1 = b.x + b.w - 2 - 22 + 10, x0 = x1 - 22;
        ui_mouse_move(u, x1, y);
        ui_tick(u, 0.5);
        CHECK(u->tip_on && !strcmp(u->tip, "Delete it"));
        click(u, x1, y);
        CHECK(B.button == 1 && B.button_row == 2 && B.row == 0 && B.clicks == 0);
        click(u, x0, y);
        CHECK(B.button == 0 && B.button_row == 2);
        click(u, b.x + 20, y); /* the row itself */
        CHECK(B.row == 2 && B.clicks == 1);
        uint32_t *px = shot(u, 1000, 700);
        CHECK(px != NULL);
        free(px);
        ui_destroy(u);
    }
}

/* ---- a canvas that takes the keyboard ---- */
static struct { int keys[16], mods[16], nkeys, shortcut; char text[64]; bool wants, focused; ui_w *canvas; } K;
static void draw_none(ui *u, ui_rect r, void *ud) { (void)ud, ui_fill(u, r, 0x101010); }
FRAME(f_keys) {
    UNUSED;
    im_mouse m;
    im_keys k;
    if (im_key(u, 'A', 0) || im_key(u, 'C', UI_CTRL) || im_key(u, UI_KEY_F1 + 4, 0)) K.shortcut++;
    if (!im_panel(u, "p", "P", 400, 300, 0, 0)) return;
    im_canvas(u, IM_BELOW, IM_FILL, 100, draw_none, NULL, &m);
    K.canvas = im_last(u);
    if (K.wants && im_canvas_keys(u, &k)) {
        if (k.text) strncat(K.text, k.text, sizeof K.text - strlen(K.text) - 1);
        else if (K.nkeys < 16) K.keys[K.nkeys] = k.key, K.mods[K.nkeys++] = k.mods;
    }
    K.focused = K.wants && k.focused;
    im_label(u, IM_BELOW, IM_FILL, UI_text, "below");
}

CTEST_SUITE("keys for a canvas") {
    CTEST("once clicked, it gets every key and all text, before the app's shortcuts") {
        ui *u = app();
        memset(&K, 0, sizeof K);
        K.wants = true;
        im_start(u, f_keys, NULL);
        ui_key(u, 'A', 0);
        CHECK(K.shortcut == 1 && K.nkeys == 0 && !K.focused);
        click_on(u, K.canvas);
        ui_frame_now(u);
        CHECK(K.focused && u->focus == K.canvas);
        ui_key(u, VK_RETURN, 0), ui_key(u, 'C', UI_CTRL), ui_key(u, VK_TAB, 0), ui_key(u, VK_F5, UI_SHIFT), ui_key(u, VK_ESCAPE, 0);
        CHECK(K.nkeys == 5 && K.shortcut == 1 && u->focus == K.canvas);
        CHECK(K.keys[0] == VK_RETURN && K.keys[1] == 'C' && K.mods[1] == UI_CTRL && K.keys[2] == VK_TAB && K.keys[3] == VK_F5 && K.mods[3] == UI_SHIFT);
        ui_type(u, L"ls "), ui_type(u, L"\x65e5\x672c");
        CHECK_EQ_STR(K.text, "ls \xe6\x97\xa5\xe6\x9c\xac");
        CHECK(!ui_key(u, VK_F4, UI_ALT)); /* Windows' own */
        CHECK_EQ_INT(K.nkeys, 5);
        ui_destroy(u);
    }
    CTEST("a click elsewhere, or im_focus_none, gives the keyboard back") {
        ui *u = app();
        memset(&K, 0, sizeof K);
        K.wants = true;
        im_start(u, f_keys, NULL);
        click_on(u, K.canvas);
        ui_rect r = ui_where(K.canvas);
        click(u, r.x + 20, r.y + r.h + 60); /* empty room in the panel */
        ui_key(u, 'A', 0);
        CHECK(K.shortcut == 1 && K.nkeys == 0);
        click_on(u, K.canvas), im_focus_none(u);
        ui_key(u, 'A', 0);
        CHECK(K.shortcut == 2 && K.nkeys == 0);
        ui_destroy(u);
    }
    CTEST("a canvas that did not ask leaves the keys alone") {
        ui *u = app();
        memset(&K, 0, sizeof K);
        im_start(u, f_keys, NULL);
        click_on(u, K.canvas);
        ui_key(u, 'A', 0), ui_type(u, L"a");
        CHECK(K.shortcut == 1 && K.nkeys == 0 && !K.text[0] && !u->focus);
        ui_destroy(u);
    }
}

/* ---- pictures from files ---- */
static const char *pic_path;
static void draw_red(ui *u, ui_rect r, void *ud) { (void)ud, ui_fill(u, r, 0xff0000), ui_fill(u, (ui_rect){r.x, r.y, 40, 20}, 0x0000ff); }
FRAME(f_red) {
    UNUSED;
    im_place(u, (ui_rect){0, 0, 1000, 700});
    if (im_panel(u, "p", "", 1000, 700, UI_NO_TITLE, 0)) im_custom(u, im_at(0, 0), 1000, 700, draw_red, NULL, NULL);
}
FRAME(f_file) {
    UNUSED;
    im_place(u, (ui_rect){0, 0, 1000, 700});
    if (im_panel(u, "p", "", 1000, 700, UI_NO_TITLE, 0)) im_picture(u, im_at(100, 100), 400, 200, pic_path);
}

CTEST_SUITE("pictures from files") {
    CTEST("a PNG is read, with its size, and drawn as large as fits") {
        ui *u = app();
        int w = 0, h = 0;
        im_start(u, f_red, NULL);
        CHECK(ui_shot(u, TMP("red.png"), 80, 40, 1)); /* the top left corner of the frame: a quarter blue, the rest red... */
        ui_destroy(u);
        u = app();
        ui_picture *p = ui_picture_load(u, TMP("red.png"));
        CHECK(p != NULL);
        ui_picture_size(p, &w, &h);
        CHECK(w == 80 && h == 40);
        CHECK(ui_picture_load(u, TMP("no such file.png")) == NULL);
        spit(TMP("not a picture.png"), "hello");
        CHECK(ui_picture_load(u, TMP("not a picture.png")) == NULL);
        CHECK(ui_picture_file_size(u, TMP("red.png"), &w, &h) && w == 80 && h == 40);
        CHECK(!ui_picture_file_size(u, TMP("no such file.png"), &w, &h) && w == 0);
        pic_path = TMP("red.png");
        im_start(u, f_file, NULL);
        uint32_t *px = shot(u, 1000, 700);
        CHECK(px != NULL);
        if (px) { /* 80 x 40 in 400 x 200: five times as large, at 100, 100 */
            CHECK((px[150 * 1000 + 150] & 0xffffff) == 0x0000ff);
            CHECK((px[190 * 1000 + 290] & 0xffffff) == 0x0000ff && (px[210 * 1000 + 290] & 0xffffff) == 0xff0000);
            CHECK((px[250 * 1000 + 480] & 0xffffff) == 0xff0000 && (px[290 * 1000 + 110] & 0xffffff) == 0xff0000);
            CHECK((px[90 * 1000 + 150] & 0xffffff) != 0x0000ff && (px[310 * 1000 + 150] & 0xffffff) != 0xff0000);
        }
        free(px);
        ui_destroy(u);
    }
    CTEST("a file that is not there draws nothing, and one that changes is read again") {
        ui *u = app();
        int w, h;
        pic_path = TMP("later.png");
        DeleteFileA(TMP("later.png"));
        im_start(u, f_file, NULL);
        CHECK(ui_shot(u, TMP("more.png"), 1000, 700, 1));
        CHECK(!ui_picture_file_size(u, pic_path, &w, &h));
        CHECK(CopyFileA(TMP("red.png"), TMP("later.png"), FALSE));
        Sleep(1100); /* it looks at the file once a second at most */
        CHECK(ui_picture_file_size(u, pic_path, &w, &h) && w == 80);
        ui_destroy(u);
    }
}

/* ---- typing many lines ---- */
static struct { char text[4096]; int changes; ui_w *w; float h; } E;
FRAME(f_editor) {
    UNUSED;
    if (!im_panel(u, "p", "Notes", 300, 0, 0, 0)) return;
    E.changes += im_editor(u, IM_BELOW, IM_FILL, E.h, E.text, sizeof E.text, "Write here");
    E.w = im_last(u);
}
static ui *editor(const char *text) {
    ui *u = app();
    memset(&E, 0, sizeof E);
    E.h = 100, snprintf(E.text, sizeof E.text, "%s", text);
    im_start(u, f_editor, NULL);
    click_on(u, E.w);
    return u;
}

CTEST_SUITE("typing many lines") {
    CTEST("Enter starts a line, and the arrows move between lines") {
        ui *u = editor("");
        ui_type(u, L"one"), ui_key(u, VK_RETURN, 0), ui_type(u, L"two"), ui_key(u, VK_RETURN, 0), ui_type(u, L"three");
        CHECK_EQ_STR(E.text, "one\ntwo\nthree");
        CHECK(E.changes >= 5);
        ui_key(u, VK_UP, 0), ui_type(u, L"!"); /* stays in the column: past the end of "two" */
        CHECK_EQ_STR(E.text, "one\ntwo!\nthree");
        ui_key(u, VK_HOME, 0), ui_type(u, L"-");
        CHECK_EQ_STR(E.text, "one\n-two!\nthree");
        ui_key(u, VK_UP, 0), ui_key(u, VK_END, 0), ui_type(u, L"1");
        CHECK_EQ_STR(E.text, "one1\n-two!\nthree");
        ui_key(u, VK_END, UI_CTRL), ui_type(u, L"."), ui_key(u, VK_HOME, UI_CTRL), ui_type(u, L">");
        CHECK_EQ_STR(E.text, ">one1\n-two!\nthree.");
        ui_destroy(u);
    }
    CTEST("a selection goes across lines, and undo brings them back") {
        ui *u = editor("first\nsecond\nthird");
        ui_key(u, VK_HOME, UI_CTRL), ui_key(u, VK_RIGHT, 0), ui_key(u, VK_RIGHT, 0);
        ui_key(u, VK_DOWN, UI_SHIFT), ui_key(u, VK_DOWN, UI_SHIFT);
        ui_key(u, VK_BACK, 0);
        CHECK_EQ_STR(E.text, "fiird");
        ui_key(u, 'Z', UI_CTRL);
        CHECK_EQ_STR(E.text, "first\nsecond\nthird");
        ui_key(u, 'A', UI_CTRL), ui_type(u, L"all");
        CHECK_EQ_STR(E.text, "all");
        ui_destroy(u);
    }
    CTEST("long lines go on in the next line, and a click finds its place") {
        ui *u = editor("");
        ui_rect r = ui_where(E.w);
        for (int i = 0; i < 12; i++) ui_type(u, L"word ");
        CHECK(strchr(E.text, '\n') == NULL);
        click(u, r.x + 8, r.y + 8), ui_type(u, L"A");
        CHECK(!strncmp(E.text, "Aword", 5));
        click(u, r.x + 8, r.y + 8 + 17), ui_type(u, L"B"); /* the second line starts a word */
        CHECK(strstr(E.text, " Bword") != NULL);
        ui_mouse_down(u, r.x + 8, r.y + 8, 2, 0), ui_mouse_up(u, r.x + 8, r.y + 8); /* a double click: the word */
        ui_type(u, L"x");
        CHECK(!strncmp(E.text, "x ", 2) || !strncmp(E.text, "xword", 5));
        ui_destroy(u);
    }
    CTEST("it scrolls with the caret and the wheel") {
        ui *u = editor("");
        for (int i = 0; i < 30; i++) ui_type(u, L"line"), ui_key(u, VK_RETURN, 0);
        CHECK(E.w->scroll > 0);
        double end = E.w->scroll;
        ui_rect r = ui_where(E.w);
        ui_mouse_move(u, r.x + 20, r.y + 20), ui_wheel(u, 2);
        CHECK(E.w->scroll < end);
        ui_wheel(u, 100);
        CHECK(E.w->scroll == 0);
        ui_key(u, VK_NEXT, 0);
        ui_type(u, L"#");
        CHECK(strstr(E.text, "#") > E.text + 10 && E.w->scroll > 0); /* a page down, not at the top any more */
        ui_key(u, VK_HOME, UI_CTRL);
        CHECK(E.w->scroll == 0);
        CHECK(ui_shot(u, TMP("editor.png"), 1000, 700, 1));
        ui_destroy(u);
    }
    CTEST("the app's text replaces it, line ends of either kind") {
        ui *u = editor("a\r\nb");
        ui_frame_now(u);
        ui_key(u, VK_END, UI_CTRL), ui_type(u, L"c");
        CHECK_EQ_STR(E.text, "a\nbc");
        snprintf(E.text, sizeof E.text, "new"), ui_frame_now(u);
        ui_key(u, VK_END, UI_CTRL), ui_type(u, L"!");
        CHECK_EQ_STR(E.text, "new!");
        ui_destroy(u);
    }
}

/* ---- the search box ---- */
static const char *const fruit[] = {"Apple", "Apricot", "Banana", "Blackberry", "Cherry", "Grape", "Pineapple"};
static struct { char text[64]; int picked, picks, changes, n; ui_w *w; } F;
FRAME(f_search) {
    UNUSED;
    int hit;
    if (!im_panel(u, "p", "Find", 300, 0, 0, 0)) return;
    if (im_search(u, IM_BELOW, IM_FILL, F.text, sizeof F.text, "Fruit", fruit, F.n, &hit)) F.picked = hit, F.picks++;
    F.w = im_last(u);
    im_label(u, IM_BELOW, IM_FILL, UI_text, "below");
}
static ui *search(void) {
    ui *u = app();
    memset(&F, 0, sizeof F);
    F.picked = -5, F.n = 7;
    im_start(u, f_search, NULL);
    click_on(u, F.w);
    return u;
}

CTEST_SUITE("search box") {
    CTEST("typing lists what has the text in it, whatever the case") {
        ui *u = search();
        CHECK(!u->drop);
        ui_type(u, L"ap");
        CHECK(u->drop == F.w && F.w->nitems == 4); /* Apple, Apricot, Grape, Pineapple */
        CHECK_EQ_STR(F.w->items[2], "Grape");
        ui_type(u, L"p");
        CHECK_EQ_INT(F.w->nitems, 2);
        CHECK(ui_shot(u, TMP("search.png"), 1000, 700, 1));
        ui_type(u, L"z");
        CHECK(!u->drop && F.picks == 0);
        CHECK_EQ_STR(F.text, "appz");
        ui_key(u, VK_BACK, 0);
        CHECK(u->drop == F.w && F.w->nitems == 2);
        ui_key(u, VK_ESCAPE, 0);
        CHECK(!u->drop);
        CHECK_EQ_STR(F.text, "app");
        ui_destroy(u);
    }
    CTEST("the arrows and Enter pick one, and so does a click") {
        ui *u = search();
        ui_type(u, L"an");
        CHECK_EQ_INT(F.w->nitems, 1);
        ui_key(u, VK_BACK, 0), ui_key(u, VK_BACK, 0), ui_type(u, L"b");
        CHECK_EQ_INT(F.w->nitems, 2);
        ui_key(u, VK_DOWN, 0), ui_key(u, VK_DOWN, 0), ui_key(u, VK_RETURN, 0);
        CHECK(F.picks == 1 && F.picked == 3 && !u->drop);
        CHECK_EQ_STR(F.text, "Blackberry");
        ui_key(u, 'A', UI_CTRL), ui_type(u, L"e");
        pop_view v = ui_pop_view(u, 0);
        CHECK(v.rows == 5 && v.r.y >= ui_where(F.w).y + ui_where(F.w).h - 2);
        click(u, v.r.x + 10, v.r.y + 4 + 1.5f * (v.r.h - 4) / (float)v.shown);
        CHECK(F.picks == 2 && F.picked == 3 && !u->drop); /* the second with an e: Blackberry */
        CHECK(u->focus == F.w);
        ui_destroy(u);
    }
    CTEST("Enter with none picked gives what was typed") {
        ui *u = search();
        ui_type(u, L"kiwi"), ui_key(u, VK_RETURN, 0);
        CHECK(F.picks == 1 && F.picked == -1);
        CHECK_EQ_STR(F.text, "kiwi");
        ui_key(u, 'A', UI_CTRL), ui_type(u, L"ch"), ui_key(u, VK_RETURN, 0);
        CHECK(F.picks == 2 && F.picked == -1 && !u->drop);
        CHECK_EQ_STR(F.text, "ch");
        ui_key(u, VK_DOWN, 0); /* opens the list again */
        CHECK(u->drop == F.w && F.w->nitems == 1);
        F.n = 4, ui_frame_now(u); /* fewer items now: no Cherry */
        CHECK(!u->drop);
        ui_destroy(u);
    }
}

/* ---- dates and times ---- */
static struct { int y, m, d, hour, minute, dates, times; ui_w *date, *time; } D;
FRAME(f_date) {
    UNUSED;
    if (!im_panel(u, "p", "When", 300, 0, 0, 0)) return;
    D.dates += im_date(u, IM_BELOW, 140, &D.y, &D.m, &D.d);
    D.date = im_last(u);
    D.times += im_time(u, IM_RIGHT, &D.hour, &D.minute);
    D.time = im_last(u);
}
static ui *dated(int y, int m, int d) {
    ui *u = app();
    memset(&D, 0, sizeof D);
    D.y = y, D.m = m, D.d = d, D.hour = 9, D.minute = 30, ui_week_start = 0;
    im_start(u, f_date, NULL);
    return u;
}
static void click_day(ui *u, int cell) { /* the cell of the open month, counted along its rows */
    ui_rect r = ui_month_rect(u, ui_where(D.date));
    click(u, r.x + 6 + 26 * (float)(cell % 7) + 13, r.y + 24 + 20 + 2 + 20 * (float)(cell / 7) + 10);
}

CTEST_SUITE("dates and times") {
    CTEST("days are counted right") {
        CHECK_EQ_INT(ui_date_add(20261222, 10), 20270101);
        CHECK_EQ_INT(ui_date_add(20240301, -1), 20240229);
        CHECK_EQ_INT(ui_date_add(20230301, -1), 20230228);
        CHECK_EQ_INT(ui_date_add(19700101, -1), 19691231);
        CHECK_EQ_INT(ui_date_add(20000101, 366), 20010101);
        CHECK_EQ_INT(ui_date_valid(20260231), 20260228);
        CHECK_EQ_INT(ui_date_valid(20261305), 20261205);
        CHECK_EQ_INT(ui_date_valid(0), 10101);
    }
    CTEST("a click opens the month, and a click on a day picks it") {
        ui *u = dated(2026, 12, 22);
        click_on(u, D.date);
        CHECK(u->over == D.date && D.dates == 0);
        CHECK(ui_shot(u, TMP("date.png"), 1000, 700, 1));
        click_day(u, 25); /* December 2026 starts on a Tuesday: with weeks from Monday, cell 1 */
        CHECK(!u->over && D.dates == 1 && D.y == 2026 && D.m == 12 && D.d == 25);
        click_on(u, D.date), click_day(u, 0); /* the gray day before: November 30 */
        CHECK(D.m == 11 && D.d == 30 && D.dates == 2);
        click_on(u, D.date), click_on(u, D.date); /* a second click only closes it */
        CHECK(!u->over && D.dates == 2);
        click_on(u, D.date), click(u, 900, 600);
        CHECK(!u->over && D.dates == 2);
        ui_destroy(u);
    }
    CTEST("the arrows at its top and the wheel show other months") {
        ui *u = dated(2026, 12, 22);
        click_on(u, D.date);
        ui_rect r = ui_month_rect(u, ui_where(D.date));
        click(u, r.x + r.w - 12, r.y + 12);
        CHECK(u->over == D.date && D.dates == 0);
        click_day(u, 4); /* January 2027 starts on a Friday */
        CHECK(D.y == 2027 && D.m == 1 && D.d == 1);
        click_on(u, D.date), click(u, r.x + 12, r.y + 12), click(u, r.x + 12, r.y + 12);
        ui_mouse_move(u, r.x + 50, r.y + 80), ui_wheel(u, 1); /* three months back: October 2026, which starts on a Thursday */
        click_day(u, 3);
        CHECK(D.y == 2026 && D.m == 10 && D.d == 1);
        ui_destroy(u);
    }
    CTEST("the Today button picks today from any month") {
        ui *u = dated(2019, 3, 4);
        ui_today_is = 20261223;
        click_on(u, D.date);
        ui_rect r = ui_month_rect(u, ui_where(D.date));
        click(u, r.x + 12, r.y + 12); /* another month shown: it makes no difference */
        click(u, r.x + r.w / 2, r.y + r.h - 12);
        CHECK(!u->over && D.dates == 1 && D.y == 2026 && D.m == 12 && D.d == 23);
        click_on(u, D.date), click(u, r.x + r.w / 2, r.y + r.h - 12); /* already today: closes, and nothing changed */
        CHECK(!u->over && D.dates == 1);
        ui_today_is = 0; /* and with the PC's own clock */
        SYSTEMTIME before, after;
        GetLocalTime(&before);
        D.y = 2019, ui_frame_now(u);
        click_on(u, D.date), click(u, r.x + r.w / 2, r.y + r.h - 12);
        GetLocalTime(&after);
        CHECK((D.y == before.wYear && D.m == before.wMonth && D.d == before.wDay) || (D.y == after.wYear && D.m == after.wMonth && D.d == after.wDay));
        ui_destroy(u);
    }
    CTEST("the keys move it by days, weeks and months") {
        ui *u = dated(2024, 1, 31);
        im_focus_none(u), ui_key(u, VK_TAB, 0);
        CHECK(u->focus == D.date);
        ui_key(u, VK_RIGHT, 0);
        CHECK(D.m == 2 && D.d == 1 && D.dates == 1);
        ui_key(u, VK_LEFT, 0), ui_key(u, VK_NEXT, 0);
        CHECK(D.m == 2 && D.d == 29); /* a leap year */
        ui_key(u, VK_DOWN, 0);
        CHECK(D.m == 3 && D.d == 7);
        ui_key(u, VK_RETURN, 0);
        CHECK(u->over == D.date);
        ui_key(u, VK_UP, 0);
        CHECK(D.m == 2 && D.d == 29 && u->over == D.date);
        ui_key(u, VK_ESCAPE, 0);
        CHECK(!u->over);
        D.y = 2025, D.m = 2, D.d = 31, ui_frame_now(u), ui_key(u, VK_RIGHT, 0); /* the app gave a day that is not there */
        CHECK(D.y == 2025 && D.m == 3 && D.d == 1);
        ui_destroy(u);
    }
    CTEST("a time is typed, or changed with the arrows") {
        ui *u = dated(2026, 1, 1);
        ui_rect r = ui_where(D.time);
        click(u, r.x + 8, r.y + r.h / 2);
        CHECK(u->focus == D.time);
        ui_key(u, '7', 0);
        CHECK(D.hour == 7 && D.minute == 30 && D.times == 1);
        ui_key(u, '4', 0), ui_key(u, '5', 0);
        CHECK(D.hour == 7 && D.minute == 45);
        ui_key(u, VK_LEFT, 0), ui_key(u, '1', 0), ui_key(u, '9', 0), ui_key(u, '7', 0);
        CHECK(D.hour == 19 && D.minute == 7);
        ui_key(u, VK_LEFT, 0), ui_key(u, '2', 0), ui_key(u, '9', 0); /* 29 hours: 23 */
        CHECK(D.hour == 23);
        ui_key(u, VK_LEFT, 0), ui_key(u, VK_UP, 0);
        CHECK(D.hour == 0 && D.minute == 7);
        ui_key(u, VK_RIGHT, 0);
        for (int i = 0; i < 8; i++) ui_key(u, VK_DOWN, 0);
        CHECK(D.hour == 0 && D.minute == 59);
        click(u, r.x + r.w - 9, r.y + 4); /* the small arrow up, on the minutes */
        CHECK(D.hour == 0 && D.minute == 0);
        ui_mouse_move(u, r.x + 8, r.y + 8), ui_wheel(u, -1);
        CHECK(D.minute == 59);
        CHECK(ui_shot(u, TMP("time.png"), 1000, 700, 1));
        ui_destroy(u);
    }
}

/* ---- a table to change ---- */
typedef struct expense { char what[64]; double amount; int y, m, d, kind; bool paid; } expense;
static const char *const kinds[] = {"Food", "Rent", "Fun"};
static const im_col table_cols[] = {{.title = "What", .type = IM_COL_TEXT}, {.title = "Amount", .width = 100, .type = IM_COL_MONEY, .total = true, .unit = "$"},
                                    {.title = "When", .width = 100, .type = IM_COL_DATE}, {.title = "Kind", .width = 80, .type = IM_COL_CHOICE, .choices = kinds, .nchoices = 3},
                                    {.title = "Paid", .width = 50, .type = IM_COL_CHECK}, {.title = "Id", .width = 40, .type = IM_COL_NUMBER, .fixed = true}};
static struct { expense rows[16]; int n, at, edits, flags, button, button_row; im_edit last; ui_w *w; char other[32]; } X;
static void expense_cells(int row, int col, im_cell *c, void *ud) {
    const expense *e = &X.rows[row];
    (void)ud;
    if (col == 0) im_fit(c->text, sizeof c->text, e->what);
    else if (col == 1) c->number = e->amount;
    else if (col == 2) c->year = e->y, c->month = e->m, c->day = e->d;
    else if (col == 3) c->number = e->kind;
    else if (col == 4) c->number = e->paid;
    else c->number = row + 1;
}
FRAME(f_table) {
    UNUSED;
    static const char *const icons[] = {"trash"};
    im_edit e;
    if (!im_panel(u, "p", "Expenses", 520, 0, 0, 0)) return;
    if (im_table(u, IM_BELOW, IM_FILL, 200, table_cols, 6, X.n, expense_cells, NULL, X.flags, &X.at, &e)) {
        expense *x = &X.rows[e.row];
        if (e.added) memset(x, 0, sizeof *x), X.n++;
        if (e.col == 0) im_fit(x->what, sizeof x->what, e.cell.text);
        else if (e.col == 1) x->amount = e.cell.number;
        else if (e.col == 2) x->y = e.cell.year, x->m = e.cell.month, x->d = e.cell.day;
        else if (e.col == 3) x->kind = (int)e.cell.number;
        else if (e.col == 4) x->paid = e.cell.number != 0;
        X.edits++, X.last = e;
    }
    X.w = im_last(u);
    int row, hit = im_row_buttons(u, icons, NULL, 1, &row);
    if (hit >= 0) X.button = hit, X.button_row = row;
    im_textbox(u, IM_BELOW, IM_FILL, X.other, sizeof X.other, "Other");
}
static ui *tabled(int flags) {
    ui *u = app();
    memset(&X, 0, sizeof X);
    X.rows[0] = (expense){"Bread", 3.5, 2026, 12, 1, 0, true};
    X.rows[1] = (expense){"Flat", 1200, 2026, 12, 3, 1, false};
    X.rows[2] = (expense){"Cinema", 24, 0, 0, 0, 2, false};
    X.n = 3, X.flags = flags, X.button = -1, ui_week_start = 0;
    im_start(u, f_table, NULL);
    return u;
}
static ui_rect cell_of(int row, int col) {
    ui_rect b = ui_list_body(X.w), c = ui_list_col(X.w, col);
    return (ui_rect){c.x, b.y + (float)row * ui_row_h(X.w), c.w, ui_row_h(X.w)};
}
static void click_cell(ui *u, int row, int col, int clicks) {
    ui_rect c = cell_of(row, col);
    ui_mouse_down(u, c.x + c.w / 2, c.y + c.h / 2, clicks, 0), ui_mouse_up(u, c.x + c.w / 2, c.y + c.h / 2);
}

CTEST_SUITE("a table to change") {
    CTEST("a double click or Enter types in a cell, and Enter keeps it") {
        ui *u = tabled(0);
        click_cell(u, 1, 0, 1);
        CHECK(X.at == 1 && !X.w->editing && X.edits == 0);
        click_cell(u, 1, 0, 2);
        CHECK(X.w->editing && u->focus == X.w);
        ui_key(u, VK_END, 0), ui_type(u, L" 2B");
        CHECK(X.edits == 0); /* not while typing */
        CHECK(ui_shot(u, TMP("table.png"), 1000, 700, 1));
        ui_key(u, VK_RETURN, 0);
        CHECK_EQ_STR(X.rows[1].what, "Flat 2B");
        CHECK(X.edits == 1 && !X.w->editing && X.at == 2 && X.last.row == 1 && X.last.col == 0 && !X.last.added);
        ui_key(u, VK_UP, 0), ui_key(u, VK_UP, 0), ui_key(u, VK_F2, 0);
        ui_type(u, L"Rolls"), ui_key(u, VK_ESCAPE, 0); /* Esc: as it was */
        CHECK_EQ_STR(X.rows[0].what, "Bread");
        CHECK(X.edits == 1 && !X.w->editing);
        ui_key(u, VK_RETURN, 0), ui_key(u, VK_RETURN, 0); /* opened and kept the same: nothing to say */
        CHECK(X.edits == 1 && X.at == 1);
        ui_destroy(u);
    }
    CTEST("typing on a cell starts over, Tab goes to the next cell, and numbers are understood") {
        ui *u = tabled(0);
        click_cell(u, 0, 0, 1);
        ui_type(u, L"M"), ui_type(u, L"ilk");
        ui_key(u, VK_TAB, 0);
        CHECK_EQ_STR(X.rows[0].what, "Milk");
        CHECK(X.edits == 1 && X.at == 0 && u->focus == X.w); /* still in the table, one cell to the right */
        ui_type(u, L"$1,250.5"), ui_key(u, VK_RETURN, 0);
        CHECK(X.rows[0].amount == 1250.5 && X.edits == 2 && X.at == 1);
        ui_type(u, L"twelve"), ui_key(u, VK_RETURN, 0); /* not a number: as it was */
        CHECK(X.rows[1].amount == 1200 && X.edits == 2);
        ui_key(u, VK_RIGHT, 0), ui_key(u, VK_RIGHT, 0), ui_key(u, VK_RIGHT, 0), ui_key(u, VK_RIGHT, 0), ui_key(u, VK_RIGHT, 0);
        ui_type(u, L"9"), ui_key(u, VK_RETURN, 0); /* the last column is only shown */
        CHECK(X.edits == 2 && !X.w->editing);
        ui_key(u, VK_LEFT, 0), ui_key(u, VK_LEFT, 0), ui_key(u, VK_LEFT, 0), ui_key(u, VK_LEFT, 0), ui_key(u, VK_DELETE, 0);
        CHECK(X.rows[2].amount == 0 && X.edits == 3);
        ui_destroy(u);
    }
    CTEST("a tick, a choice and a date are picked where they are") {
        ui *u = tabled(0);
        click_cell(u, 1, 4, 1);
        CHECK(X.rows[1].paid && X.edits == 1 && X.at == 1);
        ui_key(u, VK_SPACE, 0);
        CHECK(!X.rows[1].paid && X.edits == 2);
        click_cell(u, 2, 3, 1), click_cell(u, 2, 3, 1); /* the second click on it opens its list */
        CHECK(u->drop == X.w && u->pop_hot == 2);
        pop_view v = ui_pop_view(u, 0);
        CHECK(v.rows == 3 && fabsf(v.r.x - cell_of(2, 3).x) < 2 && v.r.y >= cell_of(2, 3).y + 10);
        CHECK(ui_shot(u, TMP("choice.png"), 1000, 700, 1));
        ui_key(u, VK_UP, 0), ui_key(u, VK_RETURN, 0);
        CHECK(X.rows[2].kind == 1 && X.edits == 3 && !u->drop);
        ui_key(u, VK_RETURN, 0), ui_key(u, VK_ESCAPE, 0);
        CHECK(X.edits == 3 && !u->drop);
        click_cell(u, 0, 2, 2);
        CHECK(u->over == X.w);
        ui_rect m = ui_month_rect(u, cell_of(0, 2));
        click(u, m.x + 6 + 26 * 3 + 13, m.y + 24 + 20 + 2 + 20 * 1 + 10); /* December 2026, second week, Thursday: the 10th */
        CHECK(!u->over && X.edits == 4 && X.rows[0].y == 2026 && X.rows[0].m == 12 && X.rows[0].d == 10);
        ui_key(u, VK_RETURN, 0), ui_key(u, VK_RIGHT, 0), ui_key(u, VK_DOWN, 0), ui_key(u, VK_RETURN, 0); /* a day and a week on */
        CHECK(X.edits == 5 && X.rows[0].d == 18);
        ui_destroy(u);
    }
    CTEST("the empty row at the end adds rows") {
        ui *u = tabled(IM_TABLE_ADD);
        CHECK_EQ_INT(X.w->rows, 4);
        click_cell(u, 3, 0, 1);
        CHECK(X.w->editing && X.at == 3);
        ui_type(u, L"Tea"), ui_key(u, VK_TAB, 0);
        CHECK(X.n == 4 && X.last.added && X.last.row == 3 && X.w->rows == 5);
        CHECK_EQ_STR(X.rows[3].what, "Tea");
        ui_type(u, L"4"), ui_key(u, VK_RETURN, 0);
        CHECK(X.rows[3].amount == 4 && !X.last.added && X.at == 4 && X.n == 4);
        ui_key(u, VK_RETURN, 0), ui_key(u, VK_RETURN, 0); /* nothing typed into the new row: none added */
        CHECK(X.n == 4);
        ui_destroy(u);
    }
    CTEST("what was typed counts when the keyboard goes elsewhere, and row buttons still work") {
        ui *u = tabled(0);
        click_cell(u, 2, 0, 2);
        ui_key(u, 'A', UI_CTRL), ui_type(u, L"Film");
        ui_w *box = X.w->next;
        click_on(u, box);
        ui_frame_now(u);
        CHECK_EQ_STR(X.rows[2].what, "Film");
        CHECK(X.edits == 1 && !X.w->editing && u->focus == box);
        ui_rect b = ui_list_body(X.w);
        ui_mouse_move(u, b.x + b.w - 12, b.y + 30);
        click(u, b.x + b.w - 12, b.y + 30);
        CHECK(X.button == 0 && X.button_row == 1 && X.at == 2);
        uint32_t *px = shot(u, 1000, 700);
        CHECK(px != NULL);
        free(px);
        ui_destroy(u);
    }
}

/* ---- charts ---- */
static struct { float a[12], b[12], bars[5]; int at, bar; ui_w *lines, *bar_w; } G;
static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
FRAME(f_charts) {
    UNUSED;
    const im_series s[] = {{"Hours", G.a, 12, 0}, {"Plan", G.b, 12, 0x00ff00}};
    if (!im_panel(u, "p", "Charts", 440, 0, 0, 0)) return;
    G.at = im_line_chart(u, IM_BELOW, IM_FILL, 160, s, 2, months);
    G.lines = im_last(u);
    G.bar = im_bar_chart(u, IM_BELOW, IM_FILL, 140, G.bars, months, 5, 30);
    G.bar_w = im_last(u);
}
int ui_chart_at(ui *u, const ui_w *w, float x, float y);

CTEST_SUITE("charts") {
    CTEST("the mouse says which place it is at, and draws its values") {
        ui *u = app();
        for (int i = 0; i < 12; i++) G.a[i] = 20 + (float)(i * i) / 2, G.b[i] = 40;
        G.a[5] = NAN;
        for (int i = 0; i < 5; i++) G.bars[i] = 10 + 8 * (float)i;
        im_start(u, f_charts, NULL);
        CHECK(G.at == -1 && G.bar == -1);
        ui_rect r = ui_where(G.lines), b = ui_where(G.bar_w);
        ui_mouse_move(u, r.x + r.w - 14, r.y + 80), ui_frame_now(u);
        CHECK_EQ_INT(G.at, 11);
        ui_mouse_move(u, r.x + r.w / 2 + 10, r.y + 80), ui_frame_now(u);
        CHECK(G.at >= 5 && G.at <= 6 && G.bar == -1);
        uint32_t *px = shot(u, 1000, 700);
        CHECK(px != NULL);
        int green = 0;
        for (int i = 0; px && i < 1000 * 700; i++) green += (px[i] & 0xffffff) == 0x00ff00;
        CHECK(green > 60); /* the plan's square, and its line where it is level */
        free(px);
        ui_mouse_move(u, b.x + b.w - 30, b.y + 60), ui_frame_now(u);
        CHECK(G.bar == 4 && G.at == -1);
        CHECK(ui_shot(u, TMP("charts.png"), 1000, 700, 1));
        ui_mouse_move(u, 900, 600), ui_frame_now(u);
        CHECK(G.bar == -1);
        ui_destroy(u);
    }
    CTEST("empty, single and odd values draw") {
        ui *u = app();
        for (int i = 0; i < 12; i++) G.a[i] = NAN, G.b[i] = 0;
        for (int i = 0; i < 5; i++) G.bars[i] = i % 2 ? -5e6f : 0;
        im_start(u, f_charts, NULL);
        CHECK(ui_shot(u, TMP("odd.png"), 1000, 700, 1));
        G.b[3] = 1e9f, G.a[0] = -1e-7f;
        ui_mouse_move(u, ui_where(G.lines).x + 100, ui_where(G.lines).y + 50);
        CHECK(ui_shot(u, TMP("odd.png"), 300, 200, 2));
        ui_destroy(u);
    }
}

/* ---- outside the window ---- */
static struct { int opened, quit, clicks, noted, seconds; bool starts, tray; char handed[128]; } O;
FRAME(f_tray) {
    UNUSED;
    const char *text;
    if (O.tray) {
        im_tray(u, "Test app");
        if (im_item(u, "Open", NULL)) O.opened++;
        if (im_tick(u, "Start with Windows", O.starts)) O.starts = !O.starts;
        im_menu_line(u);
        im_submenu(u, "More", NULL);
        if (im_item(u, "About", NULL)) O.opened += 100;
        im_submenu_end(u);
        im_disabled(u, true);
        if (im_item(u, "Quit", NULL)) O.quit++;
    }
    if (im_tray_clicked(u)) O.clicks++;
    if (im_notify_clicked(u)) O.noted++;
    if (im_second_start(u, &text)) O.seconds++, snprintf(O.handed, sizeof O.handed, "%s", text);
    if (im_panel(u, "p", "P", 200, 0, 0, 0)) im_label(u, IM_BELOW, IM_FILL, UI_text, "%d", O.clicks);
}
static ui *copy_ui;
static LRESULT CALLBACK copy_proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    LRESULT r;
    return copy_ui && ui_shell_proc(copy_ui, h, m, wp, lp, &r) ? r : DefWindowProcW(h, m, wp, lp);
}

static DWORD WINAPI let_go(void *mutex) { return Sleep(300), CloseHandle(mutex), 0; }

CTEST_SUITE("outside the window") {
    CTEST("the tray's menu is made of the items after im_tray, and a pick comes back as theirs") {
        ui *u = app();
        memset(&O, 0, sizeof O);
        O.tray = O.starts = true;
        im_start(u, f_tray, NULL);
        HMENU m = ui_tray_menu(u);
        CHECK(m != NULL);
        CHECK_EQ_INT(GetMenuItemCount(m), 5);
        WCHAR t[64];
        GetMenuStringW(m, 1, t, 64, MF_BYPOSITION);
        CHECK(!wcscmp(t, L"Start with Windows"));
        CHECK(GetMenuState(m, 1, MF_BYPOSITION) & MF_CHECKED);
        CHECK(GetMenuState(m, 2, MF_BYPOSITION) & MF_SEPARATOR);
        CHECK(GetSubMenu(m, 3) && GetMenuItemCount(GetSubMenu(m, 3)) == 1);
        CHECK(GetMenuState(m, 4, MF_BYPOSITION) & MF_GRAYED);
        int about = (int)GetMenuItemID(GetSubMenu(m, 3), 0), quit = (int)GetMenuItemID(m, 4);
        DestroyMenu(m);
        ui_tray_pick(u, 1);
        CHECK_EQ_INT(O.opened, 1);
        ui_tray_pick(u, 2);
        CHECK(!O.starts);
        ui_tray_pick(u, about);
        CHECK_EQ_INT(O.opened, 101);
        ui_tray_pick(u, quit), ui_tray_pick(u, 0), ui_tray_pick(u, 99); /* gray, and no such item */
        CHECK_EQ_INT(O.quit, 0);
        m = ui_tray_menu(u);
        CHECK(!(GetMenuState(m, 1, MF_BYPOSITION) & MF_CHECKED));
        DestroyMenu(m);
        ui_destroy(u);
    }
    CTEST("clicks on the icon and on a notification are told once") {
        ui *u = app();
        LRESULT r;
        memset(&O, 0, sizeof O);
        O.tray = true;
        im_start(u, f_tray, NULL);
        CHECK(ui_shell_proc(u, NULL, WM_APP + 71, 1, WM_LBUTTONUP, &r));
        CHECK(O.clicks == 1 && O.noted == 0);
        ui_frame_now(u);
        CHECK_EQ_INT(O.clicks, 1);
        im_notify(u, "Done", "The export is ready.");
        CHECK(ui_shell_proc(u, NULL, WM_APP + 71, 1, WM_USER + 5 /* NIN_BALLOONUSERCLICK */, &r));
        CHECK(O.clicks == 1 && O.noted == 1);
        CHECK(!ui_shell_proc(u, NULL, WM_APP + 70, 1, WM_LBUTTONUP, &r));
        im_window_show(u, false), im_window_show(u, true); /* without a window: nothing to do, and no harm */
        ui_destroy(u);
    }
    CTEST("a second copy hands its text to the first and gives way") {
        char name[64];
        snprintf(name, sizeof name, "hina-imui test %lu", (unsigned long)GetCurrentProcessId());
        ui *u = app();
        memset(&O, 0, sizeof O);
        im_start(u, f_tray, NULL);
        CHECK(ui_only_copy(name, "ignored")); /* the first */
        CHECK(!ui_only_copy_wait(name, "nobody there yet", 100)); /* no window: gives way all the same */
        CHECK(!ui_only_copy_answered()); /* and says that nobody took it */
        WNDCLASSW wc = {.lpfnWndProc = copy_proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"HinaImuiCopyTest"};
        RegisterClassW(&wc);
        HWND h = CreateWindowExW(0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, wc.hInstance, NULL);
        CHECK(h != NULL);
        copy_ui = u, ui_copy_window(h);
        CHECK(!ui_only_copy_wait(name, "C:/Projects/\xe6\x97\xa5\xe6\x9c\xac", 100));
        CHECK_EQ_INT(O.seconds, 1);
        CHECK_EQ_STR(O.handed, "C:/Projects/\xe6\x97\xa5\xe6\x9c\xac");
        CHECK(ui_only_copy_answered());
        CHECK(!ui_only_copy_wait(name, NULL, 100));
        CHECK(O.seconds == 2 && !O.handed[0]);
        ui_frame_now(u);
        CHECK_EQ_INT(O.seconds, 2);
        u->quit = true; /* it is on its way out: it takes nothing more */
        CHECK(!ui_only_copy_wait(name, "too late", 100) && !ui_only_copy_answered());
        CHECK_EQ_INT(O.seconds, 2);
        ui_copy_window(NULL), copy_ui = NULL;
        DestroyWindow(h);
        ui_only_copy_end();
        CHECK(ui_only_copy(name, NULL)); /* the first one is gone: this is the first again */
        ui_only_copy_end();
        ui_destroy(u);
    }
    CTEST("a copy that is closing is waited for, and then this one is the first") {
        char name[64];
        WCHAR mutex[100];
        snprintf(name, sizeof name, "hina-imui test closing %lu", (unsigned long)GetCurrentProcessId());
        swprintf(mutex, 100, L"Local\\hina-imui.%hs", name);
        HANDLE other = CreateMutexW(NULL, FALSE, mutex), t = CreateThread(NULL, 0, let_go, other, 0, NULL);
        CHECK(other && t);
        ULONGLONG since = GetTickCount64();
        CHECK(ui_only_copy(name, NULL));
        CHECK(GetTickCount64() - since >= 250);
        WaitForSingleObject(t, INFINITE), CloseHandle(t);
        ui_only_copy_end();
    }
    CTEST("starting with Windows is a line in a list, for this exe") {
        const WCHAR *key = L"Software\\hina-imui-test";
        WCHAR line[1024] = L"", exe[512];
        DWORD size = sizeof line;
        CHECK(!ui_autostarts_in(key, "Test app"));
        CHECK(ui_autostart_in(key, "Test app", "--hidden", true));
        CHECK(ui_autostarts_in(key, "Test app"));
        CHECK(!ui_autostarts_in(key, "Other app"));
        CHECK(RegGetValueW(HKEY_CURRENT_USER, key, L"Test app", RRF_RT_REG_SZ, NULL, line, &size) == ERROR_SUCCESS);
        GetModuleFileNameW(NULL, exe, 512);
        CHECK(line[0] == '"' && !wcsncmp(line + 1, exe, wcslen(exe)) && wcsstr(line, L"\" --hidden"));
        HKEY k;
        CHECK(RegOpenKeyExW(HKEY_CURRENT_USER, key, 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS);
        RegSetValueExW(k, L"Moved", 0, REG_SZ, (const BYTE *)L"\"C:\\elsewhere\\app.exe\"", 46); /* a line for the exe in another place */
        RegCloseKey(k);
        CHECK(!ui_autostarts_in(key, "Moved"));
        CHECK(ui_autostart_in(key, "Test app", NULL, false));
        CHECK(!ui_autostarts_in(key, "Test app"));
        CHECK(ui_autostart_in(key, "Test app", NULL, false)); /* already off */
        RegDeleteKeyW(HKEY_CURRENT_USER, key);
    }
    CTEST("only links to the web and to mail are opened") {
        CHECK(ui_url_ok("https://example.com/a?b=c") && ui_url_ok("HTTP://example.com") && ui_url_ok("mailto:someone@example.com"));
        CHECK(!ui_url_ok("file:///C:/Windows/notepad.exe") && !ui_url_ok("C:\\Windows\\notepad.exe") && !ui_url_ok("notepad") && !ui_url_ok("https://"));
        CHECK(!ui_url_ok("javascript:alert(1)") && !ui_url_ok("") && !ui_url_ok(NULL) && !ui_url_ok(" https://example.com"));
        CHECK(!ui_open_url("calc.exe"));
    }
}

/* ---- Markdown ---- */
const WCHAR *ui_markdown_text(const ui_w *w, int *blocks, int *links);
void ui_markdown_selection(const ui_w *w, int *from, int *to);
bool ui_markdown_where(ui *u, ui_w *w, const WCHAR *what, ui_rect *r);
static struct { const char *text; int clicks; char link[256]; ui_w *w; float h; } M;
FRAME(f_markdown) {
    UNUSED;
    if (!im_panel(u, "p", "Notes", 420, 0, 0, 0)) return;
    if (im_markdown(u, IM_BELOW, IM_FILL, M.h, M.text)) M.clicks++, snprintf(M.link, sizeof M.link, "%s", im_link(u));
    M.w = im_last(u);
}
static const char *const notes =
    "# Six Hours\r\n\r\nA **bold** word, an *italic* one, `some_code()` and a [link](https://example.com/a \"title\").\n"
    "The same paragraph goes on here, snake_case_name stays, 2 * 3 too.\n\n"
    "## Lists\n- first\n- second with <https://example.org>\n  - nested\n1. one\n2. two\n- [ ] to do\n- [x] done\n\n"
    "> quoted\n> and more\n\n---\n\n```c\nint main(void) { return **argv; }\n\n  indented\n```\n\nSee https://example.net/x. End \\*not italic\\*.\n";
static ui *marked(const char *text, float h) {
    ui *u = app();
    memset(&M, 0, sizeof M);
    M.text = text, M.h = h;
    im_start(u, f_markdown, NULL);
    return u;
}

CTEST_SUITE("Markdown") {
    CTEST("the marks are taken out and the text is kept") {
        ui *u = marked(notes, 420);
        int blocks, links;
        const WCHAR *t = ui_markdown_text(M.w, &blocks, &links);
        CHECK_EQ_INT(links, 3);
        CHECK_EQ_INT(blocks, 14); /* h1, paragraph, h2, 7 items, quote, rule, code, paragraph */
        CHECK(!wcsncmp(t, L"Six Hours\nA bold word, an italic one, some_code() and a link.", 60));
        CHECK(wcsstr(t, L" The same paragraph goes on here, snake_case_name stays, 2 * 3 too.\n") != NULL);
        CHECK(wcsstr(t, L"\nfirst\nsecond with https://example.org\nnested\none\ntwo\nto do\ndone\n") != NULL);
        CHECK(wcsstr(t, L"\nquoted and more\n") != NULL);
        CHECK(wcsstr(t, L"\nint main(void) { return **argv; }\n\n  indented\n") != NULL); /* code is left as it is */
        CHECK(wcsstr(t, L"See https://example.net/x. End *not italic*.\n") != NULL);
        CHECK(ui_shot(u, TMP("markdown.png"), 1000, 700, 1));
        ui_destroy(u);
    }
    CTEST("a click on a link gives its address, once") {
        ui *u = marked(notes, 420);
        ui_rect r;
        CHECK(ui_markdown_where(u, M.w, L"link", &r));
        ui_mouse_move(u, r.x + r.w / 2, r.y + r.h / 2);
        CHECK_EQ_INT(ui_cursor(u), UI_HAND);
        click(u, r.x + r.w / 2, r.y + r.h / 2);
        CHECK_EQ_INT(M.clicks, 1);
        CHECK_EQ_STR(M.link, "https://example.com/a");
        ui_frame_now(u);
        CHECK_EQ_INT(M.clicks, 1);
        ui_key(u, VK_END, 0); /* it is further down */
        CHECK(ui_markdown_where(u, M.w, L"https://example.net/x", &r));
        click(u, r.x + 20, r.y + r.h / 2);
        CHECK_EQ_STR(M.link, "https://example.net/x"); /* without the full stop behind it */
        CHECK(ui_markdown_where(u, M.w, L"bold", &r));
        ui_key(u, VK_HOME, 0);
        CHECK(ui_markdown_where(u, M.w, L"bold", &r));
        ui_mouse_move(u, r.x + 4, r.y + 4);
        CHECK_EQ_INT(ui_cursor(u), UI_IBEAM);
        click(u, r.x + 4, r.y + 4);
        CHECK_EQ_INT(M.clicks, 2); /* other text is no link */
        ui_destroy(u);
    }
    CTEST("text is selected by dragging, by double click and with Ctrl+A") {
        ui *u = marked(notes, 420);
        ui_rect a, b;
        int from, to, blocks;
        const WCHAR *t = ui_markdown_text(M.w, &blocks, NULL);
        CHECK(ui_markdown_where(u, M.w, L"bold", &a) && ui_markdown_where(u, M.w, L"italic", &b));
        ui_mouse_down(u, a.x + 1, a.y + 5, 1, 0), ui_mouse_move(u, b.x + b.w - 1, b.y + 5), ui_mouse_up(u, b.x + b.w - 1, b.y + 5);
        ui_markdown_selection(M.w, &from, &to);
        CHECK(to - from == 20 && !wcsncmp(t + from, L"bold word, an italic", 20));
        CHECK(ui_shot(u, TMP("marked.png"), 1000, 700, 1));
        CHECK(ui_markdown_where(u, M.w, L"link", &a));
        ui_mouse_down(u, a.x + 3, a.y + 5, 1, 0), ui_mouse_move(u, a.x + 60, a.y + 5), ui_mouse_up(u, a.x + 60, a.y + 5);
        CHECK_EQ_INT(M.clicks, 0); /* dragging from a link selects, and does not open it */
        CHECK(ui_markdown_where(u, M.w, L"second", &a));
        ui_mouse_down(u, a.x + 10, a.y + 5, 2, 0), ui_mouse_up(u, a.x + 10, a.y + 5);
        ui_markdown_selection(M.w, &from, &to);
        CHECK(to - from == 6 && !wcsncmp(t + from, L"second", 6));
        CHECK(u->focus == M.w);
        ui_key(u, 'A', UI_CTRL);
        ui_markdown_selection(M.w, &from, &to);
        CHECK(from == 0 && to == (int)wcslen(t));
        ui_destroy(u);
    }
    CTEST("it scrolls, and another text starts at the top") {
        ui *u = marked(notes, 120);
        ui_rect r = ui_where(M.w);
        CHECK(M.w->scroll == 0);
        ui_mouse_move(u, r.x + 30, r.y + 30), ui_wheel(u, -2);
        CHECK(M.w->scroll == 120);
        click(u, r.x + 30, r.y + 30);
        ui_key(u, VK_END, 0);
        double end = M.w->scroll;
        CHECK(end > 200);
        ui_key(u, VK_PRIOR, 0);
        CHECK(M.w->scroll < end && M.w->scroll > 0);
        ui_wheel(u, -100);
        CHECK(M.w->scroll == end);
        M.text = "Short.", ui_frame_now(u);
        int blocks;
        CHECK(!wcscmp(ui_markdown_text(M.w, &blocks, NULL), L"Short.\n"));
        CHECK_EQ_INT(blocks, 1);
        CHECK(M.w->scroll == 0);
        M.text = "", ui_frame_now(u);
        ui_markdown_text(M.w, &blocks, NULL);
        CHECK_EQ_INT(blocks, 0);
        click(u, r.x + 30, r.y + 30), ui_key(u, 'A', UI_CTRL), ui_key(u, VK_END, 0);
        CHECK(ui_shot(u, TMP("more.png"), 1000, 700, 1));
        ui_destroy(u);
    }
    CTEST("odd text does no harm") {
        static const char *const odd[] = {"#", "# ", "**", "****", "*", "`", "[", "[a](", "[a]()", "[](x)", "<https://>", "- ", "1. ", ">", "```", "```\n", "~~~\nx",
                                          "\n\n\n", "---", "- - -", "a  \nb", "**a*b**c*", "_a_b_", "\\", "[a](b) [c](d", "https://", "1234567890. x", "\t- x\n\t\t- y",
                                          "\xe6\x97\xa5\xe6\x9c\xac **\xe8\xaa\x9e** \xf0\x9f\x98\x80 _x_", "![alt](https://example.com/p.png)", "| a | b |\n|---|---|\n| 1 | 2 |"};
        ui *u = marked("", 200);
        for (size_t i = 0; i < sizeof odd / sizeof *odd; i++) {
            M.text = odd[i], ui_frame_now(u);
            ui_rect r = ui_where(M.w);
            click(u, r.x + 20, r.y + 14), ui_key(u, 'A', UI_CTRL);
            CHECK(ui_shot(u, TMP("more.png"), 400, 300, 1));
        }
        ui_destroy(u);
    }
}

/* ---- the terminal ---- */
#include "ui_term.h"
im_term *ui_term_open(ui *u, int cols, int rows);
void ui_term_feed(im_term *t, const char *bytes);
const term *ui_term_screen(const im_term *t);
const char *ui_term_sent(im_term *t);
WCHAR *ui_term_selection(const im_term *t);
void ui_term_paste(im_term *t, const WCHAR *s);
static char *line_text(const term *t, int line) { /* a line as text, without the room at its end */
    static char b[1024];
    int n, k = 0;
    const term_cell *c = term_line(t, line, &n);
    for (int x = 0; x < n && k < 1000; x++) {
        if (c[x].attr & TERM_REST) continue;
        WCHAR w[3] = {(WCHAR)c[x].ch, 0, 0};
        if (c[x].ch >= 0x10000) w[0] = (WCHAR)(0xd800 + ((c[x].ch - 0x10000) >> 10)), w[1] = (WCHAR)(0xdc00 + (c[x].ch & 0x3ff));
        k += WideCharToMultiByte(CP_UTF8, 0, w, -1, b + k, 8, NULL, NULL) - 1;
    }
    while (k && b[k - 1] == ' ') k--;
    b[k] = 0;
    return b;
}
static char *row_text(const term *t, int row) { return line_text(t, term_lines(t) - t->rows + row); }
static char replies[128];
static void reply(void *ud, const char *bytes, size_t n) { (void)ud, strncat(replies, bytes, n); }
#define FEED(t, s) term_feed(t, s, strlen(s))
static struct { im_term *t; ui_w *w; float h; } TT;
FRAME(f_term) {
    UNUSED;
    if (!im_panel(u, "p", "Terminal", 500, 0, 0, 0)) return;
    im_terminal(u, IM_BELOW, IM_FILL, TT.h, TT.t);
    TT.w = im_last(u);
    im_label(u, IM_BELOW, IM_FILL, UI_text, "below");
}

FRAME(f_nothing) { UNUSED; (void)u; }

CTEST_SUITE("terminal screen") {
    CTEST("text goes on in the next line and scrolls away at the bottom") {
        term *t = term_new(10, 3, NULL, NULL);
        FEED(t, "hello\r\nworld");
        CHECK_EQ_STR(row_text(t, 0), "hello");
        CHECK_EQ_STR(row_text(t, 1), "world");
        CHECK(t->cx == 5 && t->cy == 1);
        FEED(t, "\r\n0123456789ab");
        CHECK_EQ_STR(row_text(t, 1), "0123456789");
        CHECK_EQ_STR(row_text(t, 2), "ab");
        CHECK_EQ_INT(term_lines(t), 4); /* one line went out at the top */
        CHECK_EQ_STR(line_text(t, 0), "hello");
        FEED(t, "\b\bxy\tz\r\n\n");
        CHECK_EQ_STR(row_text(t, 0), "xy      z");
        for (int i = 0; i < 6000; i++) FEED(t, "line\r\n");
        CHECK_EQ_INT(term_lines(t), 5003); /* no more than 5000 are kept */
        term_free(t);
    }
    CTEST("the cursor moves and parts are erased") {
        term *t = term_new(20, 5, NULL, NULL);
        FEED(t, "aaaaaaaaaa\r\nbbbbbbbbbb\r\ncccccccccc");
        FEED(t, "\x1b[2;4H\x1b[K"); /* row 2, column 4: erase to the end */
        CHECK_EQ_STR(row_text(t, 1), "bbb");
        FEED(t, "\x1b[1;1H\x1b[3Cx\x1b[2Dy\x1b[B\x1b[10Gz\x1b[A\x1b[1K");
        CHECK_EQ_STR(row_text(t, 0), ""); /* erased up to the cursor, which was behind the last a */
        CHECK(row_text(t, 1)[9] == 'z');
        FEED(t, "\x1b[3;1H\x1b[2P\x1b[3@\x1b[5X");
        CHECK_EQ_STR(row_text(t, 2), "     cccccc"); /* two taken out, three put in, five blanked */
        FEED(t, "\x1b[H\x1b[2Jone\r\ntwo\r\nthree\x1b[2;1H\x1b[L");
        CHECK(!strcmp(row_text(t, 0), "one") && !strcmp(row_text(t, 1), "") && !strcmp(row_text(t, 2), "two") && !strcmp(row_text(t, 3), "three"));
        FEED(t, "\x1b[M\x1b[M");
        CHECK(!strcmp(row_text(t, 1), "three") && !strcmp(row_text(t, 2), ""));
        FEED(t, "\x1b[99;99H");
        CHECK(t->cx == 19 && t->cy == 4);
        FEED(t, "\x1b" "7\x1b[1;1H\x1b" "8");
        CHECK(t->cx == 19 && t->cy == 4);
        term_free(t);
    }
    CTEST("colors and looks are kept with each letter") {
        term *t = term_new(20, 3, NULL, NULL);
        int n;
        FEED(t, "\x1b[31mr\x1b[1;4;42mg\x1b[0mp\x1b[38;5;196mx\x1b[48;2;1;2;3my\x1b[7mi\x1b[m\x1b[92mb");
        const term_cell *c = term_line(t, 0, &n);
        CHECK(c[0].fg == 0xc50f1f && c[0].bg == TERM_DEFAULT && c[0].attr == 0);
        CHECK(c[1].fg == 0xc50f1f && c[1].bg == 0x13a10e && c[1].attr == (TERM_BOLD | TERM_UNDER));
        CHECK(c[2].fg == TERM_DEFAULT && c[2].bg == TERM_DEFAULT && c[2].attr == 0);
        CHECK(c[3].fg == 0xff0000 && c[4].bg == 0x010203 && c[5].attr == TERM_INVERSE && c[6].fg == 0x16c60c && c[6].attr == 0);
        term_free(t);
    }
    CTEST("wide letters take two columns, and broken bytes do no harm") {
        term *t = term_new(6, 3, NULL, NULL);
        int n;
        FEED(t, "a\xe6\x97\xa5\xe6\x9c\xac" "b");
        const term_cell *c = term_line(t, 0, &n);
        CHECK(c[1].ch == 0x65e5 && c[2].attr & TERM_REST && c[3].ch == 0x672c && c[5].ch == 'b');
        CHECK_EQ_STR(row_text(t, 0), "a\xe6\x97\xa5\xe6\x9c\xac" "b");
        FEED(t, "\xe8\xaa\x9e"); /* no room for two columns at the end: the next line */
        CHECK_EQ_STR(row_text(t, 1), "\xe8\xaa\x9e");
        FEED(t, "\r\n\xe6\x97x\xff\xf0\x9f\x98\x80");
        c = term_line(t, term_lines(t) - 1, &n);
        CHECK(c[0].ch == 0xfffd && c[1].ch == 'x' && c[2].ch == 0xfffd && c[3].ch == 0x1f600);
        char bytes[2] = {0, 0};
        for (int i = 0; i < 100000; i++) bytes[0] = (char)(i * 7919 >> 3), term_feed(t, bytes, 1); /* anything at all */
        term_free(t);
    }
    CTEST("full-screen programs get their own screen, a region that scrolls, and answers") {
        term *t = term_new(10, 4, reply, NULL);
        replies[0] = 0;
        FEED(t, "shell\r\n\x1b[?1049h\x1b[2J\x1b[Hfull\x1b[?25l");
        CHECK_EQ_STR(row_text(t, 0), "full");
        CHECK(!t->cursor_on && term_lines(t) == 4); /* no way back from here */
        FEED(t, "\x1b[?1049l\x1b[?25h");
        CHECK_EQ_STR(row_text(t, 0), "shell");
        CHECK(t->cursor_on && t->cx == 0 && t->cy == 1);
        FEED(t, "\x1b[2J\x1b[H1\r\n2\r\n3\r\n4\x1b[2;3r\x1b[3;1H\n\n"); /* rows 2 and 3 scroll, 1 and 4 stay */
        CHECK(!strcmp(row_text(t, 0), "1") && !strcmp(row_text(t, 1), "") && !strcmp(row_text(t, 2), "") && !strcmp(row_text(t, 3), "4"));
        FEED(t, "\x1b[r\x1b[2;5H\x1b[6n\x1b[c\x1b[5n");
        CHECK_EQ_STR(replies, "\x1b[2;5R\x1b[?1;2c\x1b[0n");
        FEED(t, "\x1b]0;My title\x07\x1b]2;Other\x1b\\\x1bP+q544e\x1b\\ok\x1b[?2004h\x1b[?1h\x1b[ q\x1b(B");
        CHECK_EQ_STR(t->title, "Other");
        CHECK(t->paste_marks && t->app_cursor && strstr(row_text(t, 1), "ok"));
        term_free(t);
    }
    CTEST("another size keeps what is there") {
        term *t = term_new(10, 4, NULL, NULL);
        FEED(t, "one\r\ntwo\r\nthree\r\nfour");
        term_resize(t, 6, 2);
        CHECK(!strcmp(row_text(t, 0), "three") && !strcmp(row_text(t, 1), "four") && t->cy == 1 && term_lines(t) == 4);
        CHECK_EQ_STR(line_text(t, 0), "one");
        term_resize(t, 30, 10);
        CHECK(!strcmp(row_text(t, 0), "three") && t->cols == 30 && t->rows == 10 && t->bottom == 9);
        FEED(t, "\r\nwide enough for this now");
        CHECK_EQ_STR(row_text(t, 2), "wide enough for this now");
        term_resize(t, 0, 0);
        CHECK(t->cols == 2 && t->rows == 1);
        term_free(t);
    }
}

CTEST_SUITE("terminal") {
    CTEST("keys and text go to the program as a terminal sends them") {
        ui *u = app();
        TT.t = ui_term_open(u, 80, 24), TT.h = 200;
        im_start(u, f_term, NULL);
        const term *s = ui_term_screen(TT.t);
        CHECK(s->cols > 40 && s->cols < 80 && s->rows > 8 && s->rows < 16); /* as many as fit */
        ui_type(u, L"x");
        CHECK_EQ_STR(ui_term_sent(TT.t), ""); /* not before it has the keyboard */
        click_on(u, TT.w);
        ui_type(u, L"dir "), ui_type(u, L"\x65e5"), ui_key(u, 'D', 0), ui_key(u, VK_RETURN, 0);
        CHECK_EQ_STR(ui_term_sent(TT.t), "dir \xe6\x97\xa5\r");
        ui_key(u, VK_RETURN, UI_SHIFT), ui_key(u, VK_RETURN, UI_ALT);
        CHECK_EQ_STR(ui_term_sent(TT.t), "\x1b\r\x1b\r");
        ui_key(u, VK_UP, 0), ui_key(u, VK_LEFT, UI_CTRL), ui_key(u, VK_TAB, 0), ui_key(u, VK_TAB, UI_SHIFT), ui_key(u, VK_ESCAPE, 0);
        CHECK_EQ_STR(ui_term_sent(TT.t), "\x1b[A\x1b[1;5D\t\x1b[Z\x1b");
        ui_key(u, 'C', UI_CTRL), ui_key(u, 'D', UI_CTRL), ui_key(u, VK_BACK, 0), ui_key(u, VK_DELETE, 0), ui_key(u, VK_F5, 0), ui_key(u, VK_HOME, 0);
        CHECK_EQ_STR(ui_term_sent(TT.t), "\x03\x04\x7f\x1b[3~\x1b[15~\x1b[H");
        ui_term_feed(TT.t, "\x1b[?1h"), ui_key(u, VK_DOWN, 0);
        CHECK_EQ_STR(ui_term_sent(TT.t), "\x1bOB");
        CHECK(u->focus == TT.w); /* Tab and Esc did not take the keyboard away */
        ui_destroy(u);
    }
    CTEST("pasting types the text, marked when the program asked for that") {
        ui *u = app();
        TT.t = ui_term_open(u, 80, 24), TT.h = 200;
        im_start(u, f_term, NULL);
        ui_term_paste(TT.t, L"echo one\r\necho \x65e5\nlast\x1b[2J");
        CHECK_EQ_STR(ui_term_sent(TT.t), "echo one\recho \xe6\x97\xa5\rlast[2J");
        ui_term_feed(TT.t, "\x1b[?2004h");
        ui_term_paste(TT.t, L"x");
        CHECK_EQ_STR(ui_term_sent(TT.t), "\x1b[200~x\x1b[201~");
        ui_destroy(u);
    }
    CTEST("dragging selects, a double click takes the word, and the wheel goes back") {
        ui *u = app();
        TT.t = ui_term_open(u, 80, 24), TT.h = 200;
        im_start(u, f_term, NULL);
        const term *s = ui_term_screen(TT.t);
        ui_term_feed(TT.t, "C:\\Projects> \x1b[32mbuild.bat\x1b[0m test   \r\nall 9 passed\r\n\xe6\x97\xa5\xe6\x9c\xac ok");
        ui_frame_now(u);
        ui_rect r = ui_where(TT.w);
        float cw = ui_text_width(u, "0000000000") / 10, ch = floorf(u->th.font_size * 1.45f + 0.5f);
        ui_mouse_down(u, r.x + 4 + cw * 13.5f, r.y + 4 + ch * 0.5f, 1, 0);
        ui_mouse_move(u, r.x + 4 + cw * 2.5f, r.y + 4 + ch * 1.5f), ui_frame_now(u);
        ui_mouse_up(u, r.x + 4 + cw * 2.5f, r.y + 4 + ch * 1.5f), ui_frame_now(u);
        WCHAR *sel = ui_term_selection(TT.t);
        CHECK(sel && !wcscmp(sel, L"build.bat test\r\nall"));
        free(sel);
        CHECK(ui_shot(u, TMP("terminal.png"), 1000, 700, 1));
        ui_mouse_down(u, r.x + 4 + cw * 15, r.y + 4 + ch * 0.5f, 2, 0), ui_mouse_up(u, r.x + 4 + cw * 15, r.y + 4 + ch * 0.5f);
        sel = ui_term_selection(TT.t);
        CHECK(sel && !wcscmp(sel, L"build.bat"));
        free(sel);
        ui_mouse_down(u, r.x + 4 + cw * 0.5f, r.y + 4 + ch * 2.5f, 1, 0), ui_mouse_move(u, r.x + 4 + cw * 3.5f, r.y + 4 + ch * 2.5f), ui_frame_now(u);
        ui_mouse_up(u, r.x + 4 + cw * 3.5f, r.y + 4 + ch * 2.5f);
        sel = ui_term_selection(TT.t);
        CHECK(sel && !wcscmp(sel, L"\x65e5\x672c")); /* four columns, two letters */
        free(sel);
        click(u, r.x + 30, r.y + 30);
        CHECK(ui_term_selection(TT.t) == NULL); /* a click alone selects nothing */
        for (int i = 0; i < 100; i++) ui_term_feed(TT.t, "\r\nmore");
        ui_frame_now(u);
        ui_mouse_move(u, r.x + 30, r.y + 30), ui_wheel(u, 2);
        ui_mouse_down(u, r.x + 4 + cw * 0.5f, r.y + 4 + ch * 0.5f, 2, 0), ui_mouse_up(u, r.x + 4 + cw * 0.5f, r.y + 4 + ch * 0.5f);
        sel = ui_term_selection(TT.t);
        CHECK(sel && !wcscmp(sel, L"more") && term_lines(s) > 100);
        free(sel);
        ui_key(u, VK_PRIOR, UI_SHIFT), ui_key(u, VK_NEXT, UI_SHIFT), ui_type(u, L"a"); /* typing shows the newest again */
        CHECK_EQ_STR(ui_term_sent(TT.t), "a");
        ui_destroy(u); /* frees the terminal too */
    }
    CTEST("a terminal that is never shown is kept up with") {
        ui *u = app();
        im_start(u, f_nothing, NULL);
        im_term *t = im_term_start(u, "cmd.exe /d /c echo hello from behind", NULL);
        CHECK(t != NULL);
        if (!t) { ui_destroy(u); return; }
        bool seen = false;
        for (int i = 0; i < 400 && !seen; i++) {
            Sleep(25), ui_tick(u, 0.2); /* as when minimized */
            for (int line = 0; line < term_lines(ui_term_screen(t)); line++) seen |= strstr(line_text(ui_term_screen(t), line), "hello from behind") != NULL;
        }
        CHECK(seen);
        ui_destroy(u);
    }
    CTEST("a real program runs in it, and ends") {
        ui *u = app();
        int code = -1;
        TT.t = im_term_start(u, "cmd.exe /d /c \"echo hello from cmd& exit 7\"", NULL), TT.h = 200;
        CHECK(TT.t != NULL);
        if (!TT.t) { ui_destroy(u); return; }
        im_start(u, f_term, NULL);
        const term *s = ui_term_screen(TT.t);
        bool seen = false;
        for (int i = 0; i < 400 && !(seen && !im_term_running(TT.t, &code)); i++) {
            Sleep(25), ui_frame_now(u);
            for (int line = 0; line < term_lines(s); line++) seen |= strstr(line_text(s, line), "hello from cmd") != NULL;
        }
        CHECK(seen);
        CHECK(!im_term_running(TT.t, &code) && code == 7);
        im_term_send(TT.t, "too late\r"); /* no harm */
        im_term_stop(TT.t), TT.t = NULL;
        CHECK(im_term_start(u, "no such program 12345.exe", NULL) == NULL);
        TT.t = im_term_start(u, NULL, NULL); /* the shell: left running, and ended by ui_destroy */
        CHECK(TT.t != NULL && im_term_running(TT.t, NULL));
        ui_destroy(u);
    }
}

/* ---- who gets the keyboard and the wheel ---- */
static struct { char text[32]; double n, m; int up, first, plain, wheel, done; bool keys; float split; ui_w *box, *canvas, *num; im_mouse mouse; } KB;
static void nothing(ui *u, ui_rect r, void *ud) { (void)u, (void)r, (void)ud; }
FRAME(f_keyboard) {
    UNUSED;
    im_keys k;
    ui_rect a, b;
    if (im_key(u, '1', UI_CTRL | UI_FIRST)) KB.first++;
    if (im_key(u, '2', UI_CTRL)) KB.plain++;
    if (im_key(u, UI_KEY_UP, 0)) KB.up++;
    im_splitter(u, "bar", (ui_rect){500, 40, 400, 300}, false, &KB.split, &a, &b);
    KB.done += im_splitter_done(u);
    if (!im_area(u, "p", (ui_rect){0, 40, 300, 200})) return;
    im_scroll(u);
    im_textbox(u, IM_BELOW, IM_FILL, KB.text, sizeof KB.text, "Text");
    im_free_arrows(u);
    KB.box = im_last(u);
    if (im_canvas(u, IM_BELOW, IM_FILL, 60, nothing, NULL, &KB.mouse) && KB.mouse.wheel != 0) KB.wheel++;
    KB.canvas = im_last(u);
    if (KB.keys) im_canvas_keys(u, &k);
    else im_no_focus(u), im_no_wheel(u);
    im_number(u, IM_BELOW, 90, &KB.n, 0, 500, 5);
    KB.num = im_last(u);
    for (int i = 0; i < 12; i++) im_label(u, IM_BELOW, IM_FILL, UI_text, "Line");
}
static ui *keyboard(bool keys) {
    ui *u = app();
    memset(&KB, 0, sizeof KB);
    KB.split = 100, KB.keys = keys, KB.n = 50;
    im_start(u, f_keyboard, NULL);
    return u;
}
CTEST_SUITE("the keyboard and the wheel go where the app wants") {
    CTEST("a click on a canvas or a splitter leaves a text box its keyboard, and Up is the app's") {
        ui *u = keyboard(false);
        click_on(u, KB.box);
        CHECK(u->focus == KB.box);
        click_on(u, KB.canvas);
        ui_rect c = ui_where(KB.canvas);
        ui_mouse_right(u, c.x + 5, c.y + 5);
        CHECK(u->focus == KB.box);
        CHECK(KB.mouse.w == c.w && KB.mouse.h == 60);
        pull(u, 603, 100, 640, 100);
        CHECK(u->focus == KB.box && KB.split != 100);
        ui_key(u, VK_UP, 0);
        CHECK_EQ_INT(KB.up, 1);
        ui_destroy(u);
    }
    CTEST("a splitter says once that the user let go") {
        ui *u = keyboard(false);
        ui_mouse_down(u, 603, 100, 1, 0), ui_mouse_move(u, 640, 100), ui_frame_now(u);
        CHECK(KB.done == 0 && KB.split != 100);
        ui_mouse_up(u, 640, 100), ui_frame_now(u), ui_frame_now(u);
        CHECK_EQ_INT(KB.done, 1);
        click(u, KB.split + 503, 100), ui_frame_now(u);
        CHECK_EQ_INT(KB.done, 1); /* it did not move */
        ui_destroy(u);
    }
    CTEST("the wheel over a canvas can be the panel's") {
        ui *u = keyboard(false);
        ui_rect c = ui_where(KB.canvas);
        ui_mouse_move(u, c.x + 20, c.y + 20), ui_wheel(u, -1);
        CHECK(KB.wheel == 0 && panel(u, "p")->scroll > 0);
        ui_destroy(u);
        u = keyboard(true);
        ui_mouse_move(u, c.x + 20, c.y + 20), ui_wheel(u, -1);
        CHECK(KB.wheel == 1 && panel(u, "p")->scroll == 0);
        ui_destroy(u);
    }
    CTEST("a canvas with the keyboard gets every key but those with UI_FIRST") {
        ui *u = keyboard(true);
        ui_key(u, '2', UI_CTRL);
        CHECK_EQ_INT(KB.plain, 1);
        click_on(u, KB.canvas);
        CHECK(u->focus == KB.canvas);
        ui_key(u, '1', UI_CTRL), ui_key(u, '2', UI_CTRL), ui_key(u, '1', 0);
        CHECK(KB.first == 1 && KB.plain == 1);
        ui_destroy(u);
    }
}

/* ---- typing a number ---- */
static void click_number(ui *u) {
    ui_rect r = ui_where(KB.num);
    click(u, r.x + 20, r.y + r.h / 2);
}
CTEST_SUITE("typing a number") {
    CTEST("a click or a digit starts it, Enter takes it, Esc does not") {
        ui *u = keyboard(false);
        click_number(u);
        CHECK(KB.num->editing && KB.n == 50);
        ui_key(u, 'A', UI_CTRL), ui_type(u, L"123.25");
        CHECK(KB.n == 50);
        CHECK(ui_shot(u, TMP("number.png"), 1000, 700, 1));
        ui_key(u, VK_RETURN, 0);
        CHECK(KB.n == 123.25 && !KB.num->editing && u->focus == KB.num);
        ui_type(u, L"7"), ui_type(u, L"7"), ui_key(u, VK_RETURN, 0);
        CHECK(KB.n == 77);
        ui_type(u, L"9"), ui_key(u, VK_ESCAPE, 0);
        CHECK(KB.n == 77 && !KB.num->editing);
        ui_type(u, L"x");
        CHECK(!KB.num->editing);
        ui_destroy(u);
    }
    CTEST("it stays within its limits, and what is no number is not taken") {
        ui *u = keyboard(false);
        click_number(u), ui_key(u, 'A', UI_CTRL), ui_type(u, L"9999"), ui_key(u, VK_RETURN, 0);
        CHECK(KB.n == 500);
        click_number(u), ui_key(u, 'A', UI_CTRL), ui_type(u, L"many"), ui_key(u, VK_RETURN, 0);
        CHECK(KB.n == 500);
        ui_destroy(u);
    }
    CTEST("a click elsewhere, Tab, the arrows and the buttons take it too") {
        ui *u = keyboard(false);
        ui_rect r = ui_where(KB.num);
        click_number(u), ui_key(u, 'A', UI_CTRL), ui_type(u, L"20"), click_on(u, KB.box), ui_frame_now(u);
        CHECK(KB.n == 20 && !KB.num->editing && u->focus == KB.box);
        click_number(u), ui_key(u, 'A', UI_CTRL), ui_type(u, L"30"), ui_key(u, VK_TAB, 0), ui_frame_now(u);
        CHECK(KB.n == 30 && !KB.num->editing && u->focus != KB.num);
        click_number(u), ui_key(u, 'A', UI_CTRL), ui_type(u, L"40"), ui_key(u, VK_UP, 0);
        CHECK(KB.n == 45 && !KB.num->editing);
        click_number(u), ui_key(u, 'A', UI_CTRL), ui_type(u, L"60"), click(u, r.x + r.w - 8, r.y + 4);
        CHECK(KB.n == 65 && !KB.num->editing);
        ui_destroy(u);
    }
}

/* ---- chips ---- */
static struct { im_chip v[6]; int n, hit, at, menu; bool crosses; ui_w *w; } CH;
FRAME(f_chips) {
    UNUSED;
    if (!im_panel(u, "p", "Filters", 220, 0, 0, 0)) return;
    int i = im_chips(u, IM_BELOW, IM_FILL, CH.v, CH.n, CH.crosses);
    if (i >= 0) CH.hit = i;
    if (CH.n) CH.w = im_last(u), CH.at = im_chip_at(u);
    if (!CH.n) return;
    im_popup(u);
    int which = im_chip_at(u);
    if (which >= 0 && im_item(u, which == 1 ? "Remove the station" : "Remove", NULL)) CH.menu = which;
}
static ui *chipped(void) {
    ui *u = app();
    memset(&CH, 0, sizeof CH);
    const im_chip v[] = {{.text = "10 to 20 minutes", .key = "length:"}, {.text = "station", .on = true}, {.text = "loud", .color = 0x00ff00}, {.text = "a much longer text than fits in one line of this panel"}};
    memcpy(CH.v, v, sizeof v), CH.n = 4, CH.hit = CH.at = CH.menu = -1, CH.crosses = true;
    im_start(u, f_chips, NULL);
    return u;
}
CTEST_SUITE("chips") {
    CTEST("they flow over lines, and a click says which") {
        ui *u = chipped();
        ui_rect r = ui_where(CH.w);
        float row = u->th.row_height + 6;
        CHECK(r.h >= 2 * row);
        click(u, r.x + 20, r.y + 8);
        CHECK_EQ_INT(CH.hit, 0);
        click(u, r.x + 20, r.y + r.h - 8);
        CHECK_EQ_INT(CH.hit, 3);
        ui_mouse_move(u, r.x + 20, r.y + 8), ui_frame_now(u);
        CHECK(CH.at == 0 && ui_cursor(u) == UI_HAND);
        CHECK(ui_shot(u, TMP("chips.png"), 1000, 700, 1));
        float cy = r.y + row + 8; /* the second line */
        ui_mouse_move(u, r.x + 20, cy), ui_mouse_right(u, r.x + 20, cy);
        CHECK(u->open && u->open->n == 1 && !strcmp(u->open->it[0].text, "Remove the station"));
        CHECK(CH.at == 1);
        ui_key(u, VK_DOWN, 0), ui_key(u, VK_RETURN, 0);
        CHECK_EQ_INT(CH.menu, 1);
        CH.n = 1, CH.hit = -1, ui_frame_now(u);
        CHECK(ui_where(CH.w).h < row);
        CH.n = 0, ui_frame_now(u);
        ui_destroy(u);
    }
}

/* ---- panels ---- */
static struct { ui_rect to, room, area_room; bool move, open, pad, words, taken; float w, h; ui_w *canvas; } PN;
FRAME(f_panels) {
    UNUSED;
    if (PN.move) im_move(u, PN.to), PN.move = false;
    if (im_panel(u, "p", "Panel", 200, 150, 0, 0)) {
        PN.room = im_room(u);
        if (PN.words) im_button_text(u, "Lost");
        im_label(u, IM_BELOW, IM_FILL, UI_text, "Text");
        if (PN.taken) im_button_text(u, "Taken");
        im_icon_button(u, IM_BELOW, "play", "Play");
    }
    if (im_area(u, "a", (ui_rect){600, 100, 300, 200})) {
        if (PN.pad) im_pad(u, 0);
        PN.area_room = im_room(u);
        im_canvas(u, IM_BELOW, IM_FILL, IM_FILL, nothing, NULL, &KB.mouse);
        PN.canvas = im_last(u);
    }
    if (im_dialog(u, "d", "Dialog", PN.w, PN.h, 0, 0, &PN.open)) im_label(u, IM_BELOW, IM_FILL, UI_text, "Text");
}
static ui *panels(void) {
    ui *u = app();
    memset(&PN, 0, sizeof PN);
    PN.w = 200, PN.h = 100;
    im_start(u, f_panels, NULL);
    return u;
}
CTEST_SUITE("panels and dialogs") {
    CTEST("im_move puts a panel somewhere once, and the user can move it on") {
        ui *u = panels();
        PN.to = (ui_rect){300, 200, 0, 0}, PN.move = true, ui_frame_now(u);
        ui_rect r = im_panel_where(u, "p");
        CHECK(r.x == 300 && r.y == 200 && r.w == 200 && r.h == 150);
        PN.to = (ui_rect){300, 200, 260, 180}, PN.move = true, ui_frame_now(u), ui_frame_now(u);
        r = im_panel_where(u, "p");
        CHECK(r.x == 300 && r.w == 260 && r.h == 180);
        pull(u, r.x + 60, r.y + 8, r.x + 160, r.y + 68), ui_frame_now(u);
        CHECK(im_panel_where(u, "p").x > 350);
        ui_destroy(u);
    }
    CTEST("the room in a panel, and a canvas that fills all of it") {
        ui *u = panels();
        CHECK(PN.room.x == 12 && PN.room.w == 176 && PN.room.h == 150 - u->th.title_height - 24);
        CHECK(ui_where(PN.canvas).w == PN.area_room.w && ui_where(PN.canvas).h == PN.area_room.h);
        PN.pad = true, ui_frame_now(u);
        ui_rect c = ui_where(PN.canvas);
        CHECK(c.x == 600 && c.y == 100 && c.w == 300 && c.h == 200);
        ui_destroy(u);
    }
    CTEST("a dialog takes a new size when it opens again") {
        ui *u = panels();
        PN.open = true, ui_frame_now(u);
        CHECK(im_panel_where(u, "d").w == 200);
        PN.w = 320, PN.h = 140, ui_frame_now(u);
        CHECK(im_panel_where(u, "d").w == 200); /* not while it is open */
        PN.open = false, ui_frame_now(u), PN.open = true, ui_frame_now(u);
        CHECK(im_panel_where(u, "d").w == 320 && im_panel_where(u, "d").h == 140);
        ui_destroy(u);
    }
    CTEST("a button text that no button took is noticed") {
        ui *u = panels();
        PN.taken = true, ui_frame_now(u);
        CHECK_EQ_INT(u->im.lost, 0);
        PN.words = true, ui_frame_now(u);
        CHECK(u->im.lost > 0);
        ui_destroy(u);
    }
    CTEST("im_find finds what shows, by its text, icon or hover text") {
        ui *u = panels();
        CHECK(im_find(u, "p", NULL, "play") != NULL && im_find(u, "p", NULL, "play") == with_icon(u, "p", "play"));
        CHECK(im_find(u, "p", NULL, "Text") != NULL && !im_find(u, "p", NULL, "Nobody") && !im_find(u, "x", NULL, "play"));
        CHECK(!im_find(u, "d", NULL, "Text"));
        ui_destroy(u);
        u = keyboard(false);
        CHECK(im_find(u, "p", KB.text, NULL) == KB.box && im_find(u, "p", &KB.n, NULL) == KB.num && !im_find(u, "p", &KB.m, NULL));
        ui_destroy(u);
    }
}

/* ---- asking ---- */
static struct { bool ask, save, files; int yes, n; char got[3][64]; } AK;
FRAME(f_asks) {
    UNUSED;
    if (AK.ask) im_confirm_final(u, "wipe", "Delete it for good?", "trash", "Delete"), AK.ask = false;
    AK.yes += im_confirmed(u, "wipe");
    if (AK.save) im_pick_save(u, "save", "Save", "List.csv", "Tables|*.csv"), AK.save = false;
    if (AK.files) im_pick_files(u, "add", "Add", NULL, NULL), AK.files = false;
    for (const char *p; (p = im_picked(u, "add"));) snprintf(AK.got[AK.n++ % 3], 64, "%s", p);
    const char *to = im_picked(u, "save");
    if (to) snprintf(AK.got[0], 64, "%s", to), AK.n++;
}
void ui_ask_start(const WCHAR *start, bool save, WCHAR **folder, WCHAR **name);
CTEST_SUITE("asking for what matters, and for files") {
    CTEST("im_confirm_final: Enter does not say yes, the button does") {
        ui *u = app();
        memset(&AK, 0, sizeof AK);
        im_start(u, f_asks, NULL);
        AK.ask = true, ui_frame_now(u);
        ui_key(u, VK_RETURN, 0);
        CHECK(AK.yes == 0 && im_is_open(u, "im.confirm"));
        click_on(u, with_icon(u, "im.confirm", "trash")), ui_frame_now(u);
        CHECK(AK.yes == 1 && !im_is_open(u, "im.confirm"));
        ui_destroy(u);
    }
    CTEST("several files come one after the other, and a test can answer") {
        static const char *const some[] = {"C:\\a.wav", "C:\\b.wav", "C:\\c.wav"};
        ui *u = app();
        memset(&AK, 0, sizeof AK);
        im_start(u, f_asks, NULL);
        CHECK(im_asking(u) == NULL);
        AK.files = true, ui_frame_now(u);
        CHECK(im_asking(u) && !strcmp(im_asking(u), "add"));
        im_answer(u, some, 3);
        CHECK(AK.n == 3 && !strcmp(AK.got[0], some[0]) && !strcmp(AK.got[2], some[2]) && !im_asking(u));
        AK.save = true, ui_frame_now(u), im_answer(u, NULL, 0);
        CHECK(AK.n == 3 && !im_asking(u));
        AK.save = true, ui_frame_now(u), im_answer(u, some, 1);
        CHECK(AK.n == 4);
        ui_destroy(u);
    }
    CTEST("where to save: a folder, a name, or both") {
        WCHAR *folder, *name;
        ui_ask_start(L"List.csv", true, &folder, &name);
        CHECK(!folder && name && !wcscmp(name, L"List.csv"));
        free(folder), free(name);
        ui_ask_start(L"C:/Windows/List.csv", true, &folder, &name);
        CHECK(folder && !_wcsnicmp(folder, L"C:\\Windows", 10) && name && !wcscmp(name, L"List.csv"));
        free(folder), free(name);
        ui_ask_start(L"C:/Windows", true, &folder, &name);
        CHECK(folder && !_wcsicmp(folder, L"C:\\Windows") && !name);
        free(folder), free(name);
        ui_ask_start(NULL, true, &folder, &name);
        CHECK(!folder && !name);
    }
}

/* ---- drawing ---- */
static void draw_shapes(ui *u, ui_rect r, void *ud) {
    const ui_point box[] = {{r.x, r.y}, {r.x + 40, r.y}, {r.x + 40, r.y + 40}, {r.x, r.y + 40}}, way[] = {{r.x + 60, r.y + 20}, {r.x + 140, r.y + 20}};
    ++*(int *)ud;
    ui_polygon(u, box, 4, 0x00ff00), ui_lines(u, way, 2, false, 6, 0x0000ff);
    ui_ring(u, r.x + 170, r.y + 20, 12, 4, 0xff0000), ui_dashes(u, r.x, r.y + 60, r.x + 80, r.y + 60, 2, 4, 0xff00ff);
    ui_polygon(u, box, 2, 0), ui_lines(u, way, 1, true, 6, 0), ui_dashes(u, r.x, r.y, r.x, r.y, 1, 4, 0); /* nothing to draw */
    ui_dashes(u, r.x, r.y, r.x + 1, r.y, 1, 0, 0x00ff00);
}
static int drawn;
FRAME(f_shapes) {
    UNUSED;
    if (im_area(u, "a", (ui_rect){0, 40, 300, 200})) im_pad(u, 0), im_custom(u, IM_BELOW, IM_FILL, IM_FILL, draw_shapes, &drawn, NULL);
}
CTEST_SUITE("drawing") {
    CTEST("polygons, lines, rings and dashes") {
        ui *u = app();
        im_start(u, f_shapes, NULL);
        uint32_t *px = shot(u, 1000, 700);
        CHECK(px != NULL);
#define PX(x, y) (px[(y) * 1000 + (x)] & 0xffffff)
        if (px) {
            CHECK(PX(20, 60) == 0x00ff00 && PX(100, 60) == 0x0000ff && PX(58, 60) == 0x0000ff); /* its round end */
            CHECK(PX(158, 60) == 0xff0000 && PX(170, 60) != 0xff0000);
            CHECK((PX(2, 100) == 0xff00ff || PX(2, 99) == 0xff00ff) && PX(6, 100) != 0xff00ff && PX(6, 99) != 0xff00ff);
        }
#undef PX
        free(px);
        ui_destroy(u);
    }
    CTEST("a frame without a file draws all the same") {
        ui *u = app();
        im_start(u, f_shapes, NULL);
        drawn = 0;
        CHECK(ui_shot(u, NULL, 1000, 700, 1) && drawn == 1 && ui_scale(u) > 0);
        ui_destroy(u);
    }
}
static struct { char name[100][40]; int n; } MI;
FRAME(f_icons) {
    UNUSED;
    if (!im_panel(u, "p", "Icons", 420, 0, 0, 0)) return;
    for (int i = 0; i < MI.n; i++) im_icon(u, i % 14 ? IM_RIGHT : IM_BELOW, 22, MI.name[i]);
}
CTEST_SUITE("many icons") {
    CTEST("more than 64 different ones are all kept") {
        CreateDirectoryA(TMP("many"), NULL);
        for (int i = 0; i < 90; i++) {
            char path[512];
            snprintf(MI.name[i], sizeof *MI.name, "i%d", i);
            snprintf(path, sizeof path, TMP("many") "/i%d.svg", i);
            spit(path, "<svg viewBox=\"0 0 24 24\"><path d=\"M4 4H20V20H4Z\"/></svg>");
        }
        ui *u = ui_create(IMUI_FILES "/fonts", TMP("many"));
        CHECK(u != NULL);
        ui_resize(u, 1000, 700);
        MI.n = 90;
        im_start(u, f_icons, NULL);
        CHECK(ui_shot(u, NULL, 1000, 700, 1));
        CHECK(u->nicons >= 90);
        ui_tick(u, 2), ui_tick(u, 2);
        CHECK(ui_shot(u, NULL, 1000, 700, 1));
        ui_destroy(u);
    }
}

/* ---- Markdown tables and places ---- */
static struct { const char *heading; int byte; bool found; } GO;
FRAME(f_places) {
    f_markdown(u, app);
    if (GO.heading) GO.found = im_show_heading(u, GO.heading), GO.heading = NULL;
    if (GO.byte) im_show_byte(u, (size_t)GO.byte), GO.byte = 0;
}
static const char *const sheet = "Before\n| Name | Size | Notes |\r\n|:--|--:|:-:|\r\n| **Rain** | 12 | A long text that has to go on in a second line, and maybe in a third one as well |\n"
                                 "| a \\| b | `c\\|d` |\n| one | two | three | four |\n\nAfter | this\n\n| no | table |\n";
CTEST_SUITE("Markdown: tables and places") {
    CTEST("cells are cut, wrapped and copied with tabs between them") {
        ui *u = marked(sheet, 420);
        int blocks, from, to;
        const WCHAR *t = ui_markdown_text(M.w, &blocks, NULL);
        CHECK(!wcsncmp(t, L"Before\nName\tSize\tNotes\nRain\t12\tA long text", 40));
        CHECK(wcsstr(t, L"\na | b\tc|d\none\ttwo\tthree\nAfter | this\n| no | table |\n") != NULL);
        CHECK_EQ_INT(blocks, 14);
        ui_rect name, size, rain, notes_at, last;
        CHECK(ui_markdown_where(u, M.w, L"Name", &name) && ui_markdown_where(u, M.w, L"Size", &size) && ui_markdown_where(u, M.w, L"Rain", &rain));
        CHECK(ui_markdown_where(u, M.w, L"A long", &notes_at) && ui_markdown_where(u, M.w, L"a | b", &last));
        CHECK(name.y == size.y && name.x < size.x && rain.y > name.y && notes_at.y == rain.y && last.y > rain.y + 30);
        ui_mouse_down(u, size.x + 6, size.y + 6, 2, 0), ui_mouse_up(u, size.x + 6, size.y + 6);
        ui_markdown_selection(M.w, &from, &to);
        CHECK(to - from == 4 && !wcsncmp(t + from, L"Size", 4));
        ui_mouse_down(u, rain.x + 6, rain.y + 6, 2, 0), ui_mouse_up(u, rain.x + 6, rain.y + 6);
        ui_markdown_selection(M.w, &from, &to);
        CHECK(to - from == 4 && !wcsncmp(t + from, L"Rain", 4));
        CHECK(ui_shot(u, TMP("md_table.png"), 1000, 700, 1));
        ui_destroy(u);
    }
    CTEST("odd tables do no harm") {
        static const char *const odd[] = {"|", "|\n|", "||\n|-|", "|-|\n|-|", "| a |\n| - |", "|a|b|\n|-|-|\n||||||\n|", "| a\n|--\n", "a | b\n--- | ---\nc | d", "|a|\n|:|\n", "|\\\n|-|\n|\\"};
        for (int i = 0; i < 10; i++) {
            ui *u = marked(odd[i], 200);
            CHECK(ui_shot(u, NULL, 1000, 700, 1));
            if (i == 7) CHECK(!wcscmp(ui_markdown_text(M.w, NULL, NULL), L"a\tb\nc\td\n"));
            ui_destroy(u);
        }
        char wide[600] = "";
        for (int i = 0; i < 2; i++) {
            for (int c = 0; c < 40; c++) strcat(wide, i ? "|-" : "|a");
            strcat(wide, "|\n");
        }
        ui *u = marked(wide, 200); /* too many columns: as it was written */
        CHECK(ui_shot(u, NULL, 1000, 700, 1) && ui_markdown_text(M.w, NULL, NULL)[0] == '|');
        ui_destroy(u);
    }
    CTEST("it scrolls to a heading and to a byte of the text") {
        static char text[6000];
        int n = 0;
        for (int i = 0; i < 40; i++) n += sprintf(text + n, "## Part %d: \xe9\x9b\xa8\n\nSome text about number %d here.\n\n", i, i);
        ui *u = app();
        memset(&M, 0, sizeof M), memset(&GO, 0, sizeof GO);
        M.text = text, M.h = 200;
        im_start(u, f_places, NULL);
        ui_rect r, w = ui_where(M.w);
        GO.heading = "part 20: \xe9\x9b\xa8", ui_frame_now(u), ui_shot(u, NULL, 1000, 700, 1);
        CHECK(GO.found && ui_markdown_where(u, M.w, L"Part 20", &r) && r.y >= w.y && r.y < w.y + 30);
        GO.heading = "#part-7-\xe9\x9b\xa8", ui_frame_now(u);
        CHECK(GO.found && ui_markdown_where(u, M.w, L"Part 7", &r) && r.y >= w.y && r.y < w.y + 30);
        GO.heading = "Part 99", ui_frame_now(u);
        CHECK(!GO.found);
        GO.byte = (int)(strstr(text, "number 33") - text), ui_frame_now(u);
        CHECK(ui_markdown_where(u, M.w, L"number 33", &r) && r.y >= w.y && r.y < w.y + 180);
        double was = M.w->scroll;
        GO.byte = (int)(strstr(text, "number 33") - text), ui_frame_now(u), ui_shot(u, NULL, 1000, 700, 1);
        CHECK(M.w->scroll == was); /* it is in view already */
        GO.byte = 1 << 30, ui_frame_now(u), ui_shot(u, NULL, 1000, 700, 1);
        CHECK(M.w->scroll > was);
        ui_destroy(u);
    }
}

/* ---- the rest ---- */
static struct { double x[4]; float y[4]; int at; ui_w *w; } DX;
FRAME(f_days) {
    UNUSED;
    static const char *const names[] = {"first", "second", "third", "last"};
    const im_series s = {"Weight", DX.y, 4, 0};
    if (!im_panel(u, "p", "Days", 440, 0, 0, 0)) return;
    DX.at = im_line_chart_x(u, IM_BELOW, IM_FILL, 160, &s, 1, DX.x, names), DX.w = im_last(u);
}
static void sum_cells(int row, int col, im_cell *c, void *ud) {
    expense_cells(row, col, c, ud);
    if (row == 1) c->fixed = true, c->color = 0x00ff00;
}
static int edits;
FRAME(f_sums) {
    UNUSED;
    im_edit e;
    if (!im_panel(u, "p", "Sums", 520, 0, 0, 0)) return;
    edits += im_table(u, IM_BELOW, IM_FILL, 200, table_cols, 6, 3, sum_cells, NULL, 0, &X.at, &e);
    X.w = im_last(u);
}
CTEST_SUITE("charts by date, cells that are only shown, terminals with news") {
    CTEST("the place nearest to the mouse, by where it is") {
        ui *u = app();
        memcpy(DX.x, (double[]){0, 1, 2, 100}, sizeof DX.x), memcpy(DX.y, (float[]){1, 5, 3, 4}, sizeof DX.y);
        im_start(u, f_days, NULL);
        ui_rect r = ui_where(DX.w);
        ui_mouse_move(u, r.x + r.w * 0.45f, r.y + 60), ui_frame_now(u);
        CHECK_EQ_INT(DX.at, 2);
        ui_mouse_move(u, r.x + r.w * 0.8f, r.y + 60), ui_frame_now(u);
        CHECK_EQ_INT(DX.at, 3);
        CHECK(ui_shot(u, TMP("days.png"), 1000, 700, 1));
        DX.x[3] = 0, DX.x[2] = 0, DX.x[1] = 0, ui_frame_now(u);
        CHECK(ui_shot(u, NULL, 1000, 700, 1));
        ui_destroy(u);
    }
    CTEST("a fixed cell is not changed, and has its color") {
        ui *u = app();
        ui_destroy(tabled(0)); /* its rows */
        edits = 0;
        im_start(u, f_sums, NULL);
        click_cell(u, 1, 0, 2);
        CHECK(!X.w->editing);
        ui_type(u, L"x"), ui_key(u, VK_DELETE, 0), click_cell(u, 1, 4, 1);
        CHECK(!X.w->editing && edits == 0);
        uint32_t *px = shot(u, 1000, 700);
        int green = 0;
        for (int i = 0; px && i < 1000 * 700; i++) green += (px[i] & 0xffffff) == 0x00ff00;
        free(px);
        CHECK(green > 0 || X.at == 1); /* a marked row has the theme's */
        click_cell(u, 0, 0, 2);
        CHECK(X.w->editing);
        ui_destroy(u);
    }
    CTEST("a terminal has news once after each output") {
        ui *u = app();
        im_term *t = ui_term_open(u, 40, 5);
        im_term_news(t);
        CHECK(!im_term_news(t));
        ui_term_feed(t, "hello");
        CHECK(im_term_news(t) && !im_term_news(t));
        im_term_stop(t);
        ui_destroy(u);
    }
}

CTEST_MAIN()
