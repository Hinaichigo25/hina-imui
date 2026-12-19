/* rating.c - im_rating: -3 to 3, as hearts. */
#include "widget.h"
#include <math.h>

static int item_at(const ui_w *w, float x, float y) { return ui_nth(w, 7, x, y); }
static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    for (int i = 0; i < 7; i++) {
        int v = i - 3, size = v < 0 ? -v : v;
        ui_rect q = {r.x + 30 * (float)i, r.y, 30, r.h};
        bool on = v == (int)w->val;
        float s = 10 + 4 * (float)size;
        ui_face(u, q, l->hot && ui_in(q, u->mx, u->my), false, w->enabled);
        if (on) ui_fill(u, inset(q, u->th.line), u->behind = C(u, UI_select));
        if (v) ui_icon(u, v < 0 ? "broken" : "heart", (ui_rect){q.x + (30 - s) / 2, q.y + (r.h - s) / 2, s, s});
        else ui_fill(u, (ui_rect){q.x + 11, floorf(q.y + r.h / 2) - 1, 8, 2}, C(u, on ? UI_select_text : UI_text_dim));
    }
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)u, (void)clicks, (void)mods;
    int i = item_at(w, x, y);
    if (i >= 0) ui_w_set(w, i + w->lo);
}
static int part(ui *u, ui_w *w, float x, float y) { (void)u; return item_at(w, x, y) + 1; }
static const ui_kind rating = {.draw = draw, .press = press, .key = ui_step_key, .part = part};

bool im_rating(ui *u, im_pos pos, int *value) {
    bool now;
    ui_w *n = ui_w_get(u, &rating, pos, 7 * 30, 28, value, "rating", &now);
    return ui_sync_int(u, n, value, -3, 3, now);
}
