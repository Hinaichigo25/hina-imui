/* number.c - im_number: a number with two small buttons. Typing one is textbox.c's, in the part beside them. */
#include "widget.h"
#include <stdio.h>

#define BUTTONS 18.0f
static ui_rect field(const ui_w *w) {
    ui_rect r = ui_w_rect(w);
    if (w->editing) r.w -= BUTTONS - 1; /* their frames share a line */
    return r;
}
static void shown(ui *u, const ui_w *w, float room, char *t, size_t cap) { /* all of it where it fits: 123456.5, else 123456 or 1.23457e+06 */
    snprintf(t, cap, "%.10g", w->val);
    if (ui_text_width(u, t) > room) snprintf(t, cap, "%g", w->val);
}
static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    char t[32];
    ui_fill(u, r, C(u, UI_field));
    shown(u, w, r.w - 30, t, sizeof t);
    if (!w->editing) ui_text(u, (ui_rect){r.x + 6, r.y, r.w - 30, r.h}, t, l->text, UI_RIGHT);
    for (int i = 0; i < 2; i++) {
        ui_rect q = {r.x + r.w - BUTTONS, r.y + (float)i * r.h / 2, BUTTONS, r.h / 2};
        ui_fill(u, q, C(u, u->capture == w && u->part == i ? UI_active : l->hot && ui_in(q, u->mx, u->my) ? UI_hover : UI_window));
        ui_frame(u, q, C(u, UI_edge));
        ui_arrow(u, q, i ? A_DOWN : A_UP, C(u, UI_edge));
    }
    ui_frame(u, r, C(u, UI_edge));
    if (w->editing) ui_text_draw(u, w, l);
}

/* ---- typing ---- */
static bool typed_value(ui_w *w, double *v) {
    char s[64];
    ui_get_text(w, s, sizeof s);
    if (!ui_number_of(s, NULL, v)) return false;
    *v = clampd(*v, w->lo, w->hi);
    return *v != w->val;
}
static void finish(ui_w *w, bool keep) {
    double v;
    if (!w->editing) return;
    bool any = keep && typed_value(w, &v);
    ui_text_end(w);
    if (any) ui_w_set(w, v);
}
static void begin(ui *u, ui_w *w, const char *with) {
    char t[32];
    snprintf(t, sizeof t, "%.10g", w->val);
    ui_text_begin(w, with ? with : t);
    u->capture = NULL, u->dirty = true;
}

/* ---- mouse and keyboard ---- */
static int part(ui *u, ui_w *w, float x, float y) { /* 0: the number, 1: up, 2: down */
    (void)u;
    ui_rect r = ui_w_rect(w);
    int at = x < r.x + r.w - BUTTONS ? 0 : y < r.y + r.h / 2 ? 1 : 2;
    w->cursor = at ? UI_ARROW : UI_IBEAM;
    return at;
}
static void held(ui *u, ui_w *w) { if (!w->editing && u->part >= 0) ui_w_bump(w, u->part ? -w->step : w->step); }
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    int at = part(u, w, x, y);
    if (!at && w->editing) ui_text_press(u, w, x, y, clicks, mods);
    else if (!at) begin(u, w, NULL);
    else finish(w, true), u->part = at - 1, held(u, w);
}
static void drag(ui *u, ui_w *w, float x, float y) { if (w->editing) ui_text_drag(u, w, x, y); }
static bool key(ui *u, ui_w *w, int vk, int mods) {
    int by = vk == VK_UP ? 1 : vk == VK_DOWN ? -1 : w->editing ? 0 : vk == VK_RIGHT ? 1 : vk == VK_LEFT ? -1 : 0;
    if (by) return finish(w, true), ui_w_bump(w, by * w->step), true;
    if (!w->editing) return false;
    if (w->comp) return ui_text_key(u, w, vk, mods);
    if (vk == VK_RETURN || vk == VK_ESCAPE) return finish(w, vk == VK_RETURN), true;
    if (vk == VK_TAB) return finish(w, true), false; /* and on to the next widget */
    return ui_text_key(u, w, vk, mods);
}
static void typed(ui *u, ui_w *w, const WCHAR *s) {
    if (!w->editing) {
        if (!wcschr(L"0123456789.-+", s[0])) return; /* a letter is for the app's shortcuts, as before */
        begin(u, w, "");
    }
    ui_text_typed(u, w, s);
}
static void composed(ui *u, ui_w *w, const WCHAR *s, int caret) { ui_text_composed(u, w, s, caret); }
static void wheel(ui *u, ui_w *w, float notches) { (void)u; finish(w, true), ui_w_bump(w, (double)notches * w->step); }
static const ui_kind number = {.draw = draw, .press = press, .drag = drag, .held = held, .key = key, .wheel = wheel, .part = part,
                               .typed = typed, .composed = composed, .field = field, .freed = ui_text_freed};

bool im_number(ui *u, im_pos pos, float w, double *value, double lo, double hi, double step) {
    bool now;
    ui_w *n = ui_w_get(u, &number, pos, w, ui_row(u) + 4, value, NULL, &now);
    n->step = step;
    if (u->hot == n) part(u, n, u->mx, u->my); /* the pointer */
    if (n->editing && u->focus != n) { /* the keyboard went elsewhere: what was typed counts */
        double v;
        n->lo = lo, n->hi = hi;
        if (typed_value(n, &v)) n->val = v, now = u->im.more = true;
        ui_text_end(n);
    }
    ui_sync(u, n, value, lo, hi, now);
    return now;
}
