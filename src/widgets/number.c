/* number.c - im_number: a number with two small buttons. */
#include "widget.h"
#include <stdio.h>

static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    char t[32];
    ui_fill(u, r, C(u, UI_field));
    snprintf(t, sizeof t, "%g", w->val);
    ui_text(u, (ui_rect){r.x + 6, r.y, r.w - 30, r.h}, t, l->text, UI_RIGHT);
    for (int i = 0; i < 2; i++) {
        ui_rect q = {r.x + r.w - 18, r.y + (float)i * r.h / 2, 18, r.h / 2};
        ui_fill(u, q, C(u, u->capture == w && u->part == i ? UI_active : l->hot && ui_in(q, u->mx, u->my) ? UI_hover : UI_window));
        ui_frame(u, q, C(u, UI_edge));
        ui_arrow(u, q, i ? A_DOWN : A_UP, C(u, UI_edge));
    }
    ui_frame(u, r, C(u, UI_edge));
}
static int part(ui *u, ui_w *w, float x, float y) { /* 0: the number, 1: up, 2: down */
    (void)u;
    ui_rect r = ui_w_rect(w);
    return x < r.x + r.w - 18 ? 0 : y < r.y + r.h / 2 ? 1 : 2;
}
static void held(ui *u, ui_w *w) { if (u->part >= 0) ui_w_bump(w, u->part ? -w->step : w->step); }
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)clicks, (void)mods;
    u->part = part(u, w, x, y) - 1;
    held(u, w);
}
static bool key(ui *u, ui_w *w, int vk, int mods) {
    (void)u, (void)mods;
    if (vk == VK_UP || vk == VK_RIGHT) return ui_w_bump(w, w->step), true;
    if (vk == VK_DOWN || vk == VK_LEFT) return ui_w_bump(w, -w->step), true;
    return false;
}
static void wheel(ui *u, ui_w *w, float notches) { (void)u; ui_w_bump(w, (double)notches * w->step); }
static const ui_kind number = {.draw = draw, .press = press, .held = held, .key = key, .wheel = wheel, .part = part};

bool im_number(ui *u, im_pos pos, float w, double *value, double lo, double hi, double step) {
    bool now;
    ui_w *n = ui_w_get(u, &number, pos, w, ui_row(u) + 4, value, NULL, &now);
    n->step = step;
    ui_sync(u, n, value, lo, hi, now);
    return now;
}
