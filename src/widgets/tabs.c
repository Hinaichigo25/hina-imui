/* tabs.c - im_tabs. */
#include "widget.h"
#include <math.h>

#define TABS 32
static bool dotted(const ui_w *w, int i) { return w->dots && w->dots[i]; }
static void rects(const ui_w *w, ui_rect *o) { /* one more than there are tabs: the + after them */
    ui_rect r = ui_w_rect(w);
    for (int i = 0; i < w->nitems; i++) {
        float more = (w->tab_flags & IM_TAB_CLOSE ? 16.0f : 0.0f) + (dotted(w, i) ? 12.0f : 0.0f);
        o[i] = (ui_rect){r.x, r.y, ui_text_width(w->p->u, w->items[i]) + (w->tips ? 42 : 20) + more, r.h};
        r.x += o[i].w + 2;
    }
    o[w->nitems] = w->tab_flags & IM_TAB_ADD ? (ui_rect){r.x, r.y + 2, r.h - 2, r.h - 2} : (ui_rect){0};
}
static ui_rect cross(ui_rect tab) { return (ui_rect){tab.x + tab.w - 19, tab.y + floorf((tab.h - 13) / 2), 13, 13}; }
static int item_at(const ui_w *w, float x, float y) { /* the + counts as one more */
    ui_rect q[TABS + 1];
    rects(w, q);
    for (int i = 0; i <= w->nitems; i++)
        if (ui_in(q[i], x, y)) return i;
    return -1;
}
static bool on_cross(const ui_w *w, int i, float x, float y) {
    ui_rect q[TABS + 1];
    rects(w, q);
    return w->tab_flags & IM_TAB_CLOSE && i >= 0 && i < w->nitems && ui_in(cross(q[i]), x, y);
}
static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect q[TABS + 1], plus;
    float line = u->th.line;
    rects(w, q);
    plus = q[w->nitems];
    if (plus.w > 0) {
        float m = floorf(plus.x + plus.w / 2), n = floorf(plus.y + plus.h / 2);
        bool over = l->hot && ui_in(plus, u->mx, u->my);
        ui_fill(u, plus, C(u, over ? UI_hover : UI_window));
        ui_frame(u, plus, C(u, UI_outline));
        ui_fill(u, (ui_rect){m - 5, n, 11, 1}, C(u, over ? UI_text : UI_text_dim));
        ui_fill(u, (ui_rect){m, n - 5, 1, 11}, C(u, over ? UI_text : UI_text_dim));
    }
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
        if (dotted(w, i)) ui_circle(u, b.x + ui_text_width(u, w->items[i]) + 7, b.y + b.h / 2, 3, C(u, UI_text_key), C(u, UI_text_key));
        if (w->tab_flags & IM_TAB_CLOSE) {
            ui_rect c = cross(q[i]);
            bool at = l->hot && ui_in(c, u->mx, u->my);
            float m = c.x + c.w / 2, n = c.y + c.h / 2;
            ui_rgb ink = C(u, at ? UI_text : UI_text_dim);
            if (at) ui_fill(u, c, C(u, UI_hover)), ui_frame(u, c, C(u, UI_edge));
            ui_rule(u, m - 3, n - 3, m + 3, n + 3, 1.4f, ink), ui_rule(u, m - 3, n + 3, m + 3, n - 3, 1.4f, ink);
        }
    }
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)clicks, (void)mods;
    int i = item_at(w, x, y);
    if (i == w->nitems || on_cross(w, i, x, y)) w->hit = i, u->dirty = true, ui_event(u, EV_PART, w);
    else if (i >= 0) ui_w_set(w, i + w->lo);
}
static int part(ui *u, ui_w *w, float x, float y) {
    (void)u;
    int i = item_at(w, x, y);
    return 2 * (i + 1) + on_cross(w, i, x, y);
}
static const ui_kind tabs = {.draw = draw, .press = press, .key = ui_step_key, .part = part};

bool im_tabs(ui *u, im_pos pos, float w, const char *const *icons, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = ui_w_get(u, &tabs, pos, w, ui_row(u) + 6, value, NULL, &now);
    if (count > TABS) count = TABS;
    ui_set_items(u, n, names, icons, count);
    n->tab_flags = 0, n->dots = NULL;
    return ui_sync_int(u, n, value, 0, count - 1, now);
}
int im_tab_buttons(ui *u, int flags, const bool *dots) {
    ui_w *n = u->im.last;
    n->tab_flags = flags, n->dots = dots;
    return u->im.kind == EV_PART && u->im.what == n ? n->hit : -1;
}
