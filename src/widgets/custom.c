/* custom.c - drawn by the app itself: im_custom, im_icon, and im_canvas, which gets the whole mouse. */
#include "widget.h"

static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_clip(u, l->r);
    w->draw(u, l->r, w->ud);
    ui_unclip(u);
}
static void across(ui_w *w, float x) {
    ui_rect r = ui_w_rect(w);
    w->val = clampd((double)((x - r.x) / r.w), 0, 1), ui_w_changed(w);
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) { (void)u, (void)y, (void)clicks, (void)mods; across(w, x); }
static void drag(ui *u, ui_w *w, float x, float y) { (void)u, (void)y; across(w, x); }
static const ui_kind custom = {.draw = draw, .press = press, .drag = drag}; /* ui.c sends a canvas's mouse to the app instead */

bool im_custom(ui *u, im_pos pos, float w, float h, ui_draw_fn draw, void *ud, double *at) {
    bool now;
    ui_w *n = ui_w_get(u, &custom, pos, w, h, at ? (void *)at : ud, NULL, &now);
    n->draw = draw, n->inert = !at, n->canvas = false;
    SET(n->ud, ud);
    if (now && at) *at = n->val;
    return now;
}
static void draw_icon(ui *u, ui_rect r, void *name) { ui_icon(u, name, r); }
void im_icon(ui *u, im_pos pos, float size, const char *icon) {
    im_custom(u, pos, size, size, draw_icon, (void *)icon, NULL);
}
bool im_canvas(ui *u, im_pos pos, float w, float h, ui_draw_fn draw, void *ud, im_mouse *out) {
    const struct im *m = &u->im;
    bool now;
    ui_w *n = ui_w_get(u, &custom, pos, w, h, ud, "canvas", &now);
    n->draw = draw, n->inert = false, n->canvas = true, n->keys = false;
    SET(n->ud, ud);
    now = m->kind == EV_MOUSE && m->what == n;
    ui_rect r = ui_w_rect(n);
    *out = (im_mouse){.x = u->mx - r.x, .y = u->my - r.y, .over = u->hot == n, .held = u->capture == n,
                      .panning = u->pan == n && u->pan_moved, .mods = u->mods, .w = r.w, .h = r.h};
    if (!now) return false;
    switch (m->mouse) {
    case MOUSE_DOWN: out->pressed = true; break;
    case MOUSE_UP: out->released = true; break;
    case MOUSE_DRAG: out->drag_x = m->mouse_x, out->drag_y = m->mouse_y; break;
    case MOUSE_DOUBLE: out->double_click = true; break;
    case MOUSE_MIDDLE: out->middle = true; break;
    case MOUSE_RIGHT: out->right = true; break;
    case MOUSE_PAN: out->pan_x = m->mouse_x, out->pan_y = m->mouse_y; break;
    case MOUSE_WHEEL: out->wheel = m->mouse_y; break;
    }
    return true;
}
bool im_canvas_keys(ui *u, im_keys *out) {
    const struct im *m = &u->im;
    ui_w *n = m->last;
    n->keys = true;
    *out = (im_keys){.focused = u->focus == n};
    if (m->kind != EV_KEYS || m->what != n) return false;
    out->key = m->key, out->mods = m->key_mods, out->text = m->typed;
    return true;
}
