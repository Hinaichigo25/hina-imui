/* tags.c - im_tags: boxes with a word, one of them picked or none. */
#include "widget.h"

static void rects(const ui_w *w, ui_rect *o) {
    ui_rect r = ui_w_rect(w);
    float h = w->p->u->th.row_height, x = r.x, y = r.y;
    for (int i = 0; i < w->nitems; i++) {
        float tw = ui_text_width(w->p->u, w->items[i]) + 16;
        if (x > r.x && x + tw > r.x + r.w) x = r.x, y += h + 6;
        o[i] = (ui_rect){x, y, tw, h};
        x += tw + 6;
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
    rects(w, q);
    for (int i = 0; i < w->nitems; i++) {
        bool h = l->hot && ui_in(q[i], u->mx, u->my), on = i == (int)w->val;
        ui_fill(u, q[i], C(u, on ? UI_good : UI_tag));
        ui_frame(u, q[i], C(u, h ? UI_text_key : UI_good));
        ui_text(u, q[i], w->items[i], C(u, on ? UI_tag : UI_tag_text), UI_CENTER);
    }
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)u, (void)clicks, (void)mods;
    int i = item_at(w, x, y);
    if (i >= 0) w->val = i == (int)w->val ? -1 : i, ui_w_changed(w);
}
static int part(ui *u, ui_w *w, float x, float y) { (void)u; return item_at(w, x, y) + 1; }
static const ui_kind tags = {.draw = draw, .press = press, .part = part};

bool im_tags(ui *u, im_pos pos, float w, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = ui_w_get(u, &tags, pos, w, 60, value, NULL, &now);
    ui_set_items(u, n, names, NULL, count > 32 ? 32 : count);
    return ui_sync_int(u, n, value, -1, n->nitems - 1, now);
}
