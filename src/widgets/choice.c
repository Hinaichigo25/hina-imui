/* choice.c - im_choice: a row of joined icon buttons, one of them pressed. */
#include "widget.h"
#include <math.h>

static int item_at(const ui_w *w, float x, float y) { return ui_nth(w, w->nitems, x, y); }
static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    float b = r.w / (float)w->nitems, ic = fminf(u->th.icon, b - 4);
    for (int i = 0; i < w->nitems; i++) {
        ui_rect q = {r.x + (float)i * b, r.y, b, r.h};
        ui_face(u, q, l->hot && ui_in(q, u->mx, u->my), i == (int)w->val, w->enabled);
        ui_icon(u, w->items[i], (ui_rect){q.x + (b - ic) / 2, q.y + (q.h - ic) / 2, ic, ic});
    }
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)u, (void)clicks, (void)mods;
    int i = item_at(w, x, y);
    if (i >= 0) ui_w_set(w, i + w->lo);
}
static int part(ui *u, ui_w *w, float x, float y) { (void)u; return item_at(w, x, y) + 1; }
static const char *tip(const ui *u, const ui_w *w) {
    ui_rect r = ui_w_rect(w);
    int i = (int)((u->mx - r.x) / (r.w / (float)w->nitems));
    return i >= 0 && i < w->nitems ? w->tips[i] : "";
}
static const ui_kind choice = {.draw = draw, .press = press, .key = ui_step_key, .part = part, .tip = tip};

bool im_choice(ui *u, im_pos pos, const char *const *icons, const char *const *tips, int count, int *value) {
    bool now;
    ui_w *n = ui_w_get(u, &choice, pos, u->th.button * (float)count, u->th.button, value, NULL, &now);
    ui_set_items(u, n, icons, tips, count);
    return ui_sync_int(u, n, value, 0, count - 1, now);
}
