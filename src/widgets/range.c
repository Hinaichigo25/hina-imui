/* range.c - im_range: a slider with two handles. */
#include "widget.h"

static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    float a = (float)((w->val - w->lo) / (w->hi - w->lo)), b = (float)((w->val2 - w->lo) / (w->hi - w->lo));
    bool held = u->capture == w, high = held ? u->part != 0 : u->mx >= r.x + (ui_middle(r, a) + ui_middle(r, b)) / 2 * r.w;
    ui_track(u, (ui_rect){r.x, r.y + 4, r.w, r.h - 8}, NULL, 0, ui_middle(r, a), ui_middle(r, b));
    ui_handle(u, r, a, (held || l->hot) && !high);
    ui_handle(u, r, b, (held || l->hot) && high);
}
static void slide(ui_w *w, float x, int part) {
    ui_rect r = ui_w_rect(w);
    double v = w->lo + clampd((double)((x - r.x - 4) / (r.w - 8)), 0, 1) * (w->hi - w->lo), a = w->val, b = w->val2;
    if (part) w->val2 = v > a ? v : a;
    else w->val = v < b ? v : b;
    if (w->val != a || w->val2 != b) ui_w_changed(w);
}
static bool high_half(const ui_w *w, float x) { /* nearer to the range's high handle */
    ui_rect r = ui_w_rect(w);
    return x >= r.x + 4 + (float)(((w->val + w->val2) / 2 - w->lo) / (w->hi - w->lo)) * (r.w - 8);
}
static int part(ui *u, ui_w *w, float x, float y) { (void)u, (void)y; return high_half(w, x); }
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)y, (void)clicks, (void)mods;
    u->part = high_half(w, x);
    slide(w, x, u->part);
}
static void drag(ui *u, ui_w *w, float x, float y) { (void)y; slide(w, x, u->part); }
static bool key(ui *u, ui_w *w, int vk, int mods) { /* arrows move the low handle, with Shift the high one */
    (void)u;
    int d = ui_arrow_of(vk);
    double by = d * (w->hi - w->lo) / 100, a = w->val, b = w->val2;
    if (mods & UI_SHIFT) w->val2 = clampd(b + by, a, w->hi);
    else w->val = clampd(a + by, w->lo, b);
    if (w->val != a || w->val2 != b) ui_w_changed(w);
    return d != 0;
}
static const ui_kind range = {.draw = draw, .press = press, .drag = drag, .key = key, .part = part, .tip = ui_text_tip};

bool im_range(ui *u, im_pos pos, float w, double *low, double *high, double lo, double hi, const char *tip) {
    bool now;
    ui_w *n = ui_w_get(u, &range, pos, w, ui_row(u), low, tip, &now);
    ui_set_str(u, n->text, sizeof n->text, tip);
    ui_sync(u, n, low, lo, hi, now);
    if (now) *high = n->val2;
    else SET(n->val2, clampd(*high, n->val, hi));
    return now;
}
