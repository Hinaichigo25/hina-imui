/* tabs.c - im_tabs. */
#include "widget.h"

static void rects(const ui_w *w, ui_rect *o) {
    ui_rect r = ui_w_rect(w);
    for (int i = 0; i < w->nitems; i++) {
        o[i] = (ui_rect){r.x, r.y, ui_text_width(w->p->u, w->items[i]) + (w->tips ? 42 : 20), r.h};
        r.x += o[i].w + 2;
    }
}
static int item_at(const ui_w *w, float x, float y) {
    ui_rect q[32];
    rects(w, q);
    for (int i = 0; i < w->nitems; i++)
        if (ui_in(q[i], x, y)) return i;
    return -1;
}
static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect q[32];
    float line = u->th.line;
    rects(w, q);
    for (int i = 0; i < w->nitems; i++) {
        bool on = i == (int)w->val, over = l->hot && ui_in(q[i], u->mx, u->my);
        ui_rect b = q[i];
        if (!on) b.y += 2, b.h -= 2;
        ui_fill(u, b, u->behind = C(u, on ? UI_title : over ? UI_hover : UI_window));
        ui_frame(u, b, C(u, on ? UI_edge : UI_outline));
        /* the open tab runs into the page below */
        ui_fill(u, (ui_rect){b.x + (on ? line : 0), b.y + b.h - line, b.w - (on ? 2 * line : 0), line}, C(u, on ? UI_title : UI_edge));
        if (w->tips) ui_icon(u, w->tips[i], (ui_rect){b.x + 8, b.y + (b.h - 18) / 2, 18, 18});
        b.x += w->tips ? 32 : 10;
        ui_text(u, b, w->items[i], C(u, on || over ? UI_text : UI_text_dim), UI_LEFT);
    }
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)u, (void)clicks, (void)mods;
    int i = item_at(w, x, y);
    if (i >= 0) ui_w_set(w, i + w->lo);
}
static int part(ui *u, ui_w *w, float x, float y) { (void)u; return item_at(w, x, y) + 1; }
static const ui_kind tabs = {.draw = draw, .press = press, .key = ui_step_key, .part = part};

bool im_tabs(ui *u, im_pos pos, float w, const char *const *icons, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = ui_w_get(u, &tabs, pos, w, ui_row(u) + 6, value, NULL, &now);
    ui_set_items(u, n, names, icons, count);
    return ui_sync_int(u, n, value, 0, count - 1, now);
}
