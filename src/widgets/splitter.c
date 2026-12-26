/* splitter.c - im_splitter: a bar between two parts of the window, to drag. */
#include "widget.h"
#include <math.h>

#define THICK 6.0f
static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    bool on = l->hot || l->held || u->focus == w;
    float mx = floorf(r.x + r.w / 2), my = floorf(r.y + r.h / 2);
    ui_fill(u, r, C(u, l->held ? UI_active : on ? UI_hover : UI_title));
    for (int i = -1; i <= 1; i++) /* three dots to take hold of */
        ui_fill(u, w->step != 0 ? (ui_rect){mx + (float)i * 6 - 1, my - 1, 2, 2} : (ui_rect){mx - 1, my + (float)i * 6 - 1, 2, 2}, C(u, on ? UI_text : UI_edge));
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)clicks, (void)mods;
    u->grab = (w->step != 0 ? y : x) - (float)(w->val2 + w->val);
}
static void drag(ui *u, ui_w *w, float x, float y) { ui_w_set(w, floor((double)((w->step != 0 ? y : x) - u->grab) - w->val2)); }
static bool key(ui *u, ui_w *w, int vk, int mods) {
    (void)mods;
    int d = ui_arrow_of(vk);
    if (d) ui_w_bump(w, d * 2 * (double)u->th.grid);
    return d != 0;
}
static const ui_kind splitter = {.draw = draw, .press = press, .drag = drag, .key = key, .quiet = true, .leaves = true};

bool im_splitter_done(ui *u) {
    ui_w *n = u->im.last;
    if (!n || n->kind != &splitter || !n->hit || u->capture == n) return false;
    return n->hit = 0, true;
}
bool im_splitter(ui *u, const char *id, ui_rect whole, bool stacked, float *first, ui_rect *a, ui_rect *b) {
    float all = stacked ? whole.h : whole.w, least = fminf(60, fmaxf(0, (all - THICK) / 2));
    bool now = false;
    ui_rect bar = whole;
    *first = fmaxf(least, fminf(*first, fmaxf(least, all - THICK - least)));
    if (stacked) bar.y += *first, bar.h = THICK;
    else bar.x += *first, bar.w = THICK;
    if (im_area(u, id, bar)) {
        ui_panel *p = u->im.panel;
        if (p->split_news) *first = p->split, p->split_news = false; /* from the layout file */
        ui_w *n = ui_w_get(u, &splitter, im_at(0, 0), bar.w, bar.h, first, NULL, &now);
        double v = (double)*first;
        n->step = stacked, n->val2 = (double)(stacked ? whole.y : whole.x), n->cursor = stacked ? UI_SIZE_NS : UI_SIZE_WE;
        ui_sync(u, n, &v, (double)least, (double)fmaxf(least, all - THICK - least), now);
        *first = (float)n->val, p->split = *first;
        if (now) n->hit = 1; /* moved, and im_splitter_done has not said so */
        if (stacked) bar.y = whole.y + *first;
        else bar.x = whole.x + *first;
        if (p->base.x != bar.x || p->base.y != bar.y) p->base = bar, u->dirty = true; /* this frame already */
    }
    *a = *b = whole;
    if (stacked) a->h = *first, b->y += *first + THICK, b->h -= *first + THICK;
    else a->w = *first, b->x += *first + THICK, b->w -= *first + THICK;
    return now;
}
