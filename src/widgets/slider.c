/* slider.c - im_slider, and im_color_slider, whose track shows the colors it gives. */
#include "widget.h"

static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_slider_draw(u, l->r, w->colors, w->ncolors, (float)((w->val - w->lo) / (w->hi - w->lo)), l->hot || u->capture == w);
}
static void slide(ui_w *w, float x) {
    ui_rect r = ui_w_rect(w);
    double v = w->lo + clampd((double)((x - r.x - 4) / (r.w - 8)), 0, 1) * (w->hi - w->lo);
    if (v != w->val) w->val = v, ui_w_changed(w);
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) { (void)u, (void)y, (void)clicks, (void)mods; slide(w, x); }
static void drag(ui *u, ui_w *w, float x, float y) { (void)u, (void)y; slide(w, x); }
static const ui_kind slider = {.draw = draw, .press = press, .drag = drag, .key = ui_slide_key, .tip = ui_text_tip};

bool im_color_slider(ui *u, im_pos pos, float w, double *value, double lo, double hi, const char *tip,
                     const ui_rgb *colors, int count) {
    bool now;
    ui_w *n = ui_w_get(u, &slider, pos, w, ui_row(u), value, tip, &now);
    n->colors = colors, n->ncolors = count;
    ui_set_str(u, n->text, sizeof n->text, tip);
    ui_sync(u, n, value, lo, hi, now);
    return now;
}
bool im_slider(ui *u, im_pos pos, float w, double *value, double lo, double hi, const char *tip) {
    return im_color_slider(u, pos, w, value, lo, hi, tip, NULL, 0);
}
