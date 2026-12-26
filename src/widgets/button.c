/* button.c - im_icon_button, and im_toggle, which stays pressed. */
#include "widget.h"
#include <math.h>
#include <stdlib.h>

static void draw(ui *u, ui_w *w, const ui_look *l, bool down) {
    ui_rect r = l->r;
    float side = w->para ? fminf(r.w, r.h) : r.w, ic = fminf(u->th.icon, side - 4); /* the icon keeps its place, with text too */
    ui_face(u, r, l->hot, down, w->enabled);
    ui_icon(u, w->icon, (ui_rect){r.x + (side - ic) / 2, r.y + (r.h - ic) / 2, ic, ic});
    if (w->para) ui_text(u, (ui_rect){r.x + side, r.y, r.w - side, r.h}, w->para, down ? C(u, UI_active_text) : l->text, UI_LEFT);
}
static void draw_button(ui *u, ui_w *w, const ui_look *l) { draw(u, w, l, l->held); }
static void draw_toggle(ui *u, ui_w *w, const ui_look *l) { draw(u, w, l, l->held || w->val != 0); }
static const ui_kind button = {.draw = draw_button, .click = ui_w_changed, .key = ui_click_key, .tip = ui_text_tip};
static const ui_kind toggle = {.draw = draw_toggle, .click = ui_w_flip, .key = ui_click_key, .tip = ui_text_tip};

static ui_w *add(ui *u, const ui_kind *kind, im_pos pos, const char *icon, const char *tip, const void *var, bool *now) {
    const char *words = u->im.words && *u->im.words ? u->im.words : NULL;
    float size = u->th.button;
    u->im.words = NULL; /* taken */
    ui_w *n = ui_w_get(u, kind, pos, size + (words ? ceilf(ui_text_width(u, words)) + 8 : 0), size, var, icon, now);
    ui_set_str(u, n->icon, sizeof n->icon, icon);
    ui_set_str(u, n->text, sizeof n->text, tip);
    if (words) ui_set_long(u, &n->para, words);
    else if (n->para) free(n->para), n->para = NULL, u->dirty = true;
    return n;
}
bool im_icon_button(ui *u, im_pos pos, const char *icon, const char *tip) {
    bool now;
    add(u, &button, pos, icon, tip, NULL, &now);
    return now;
}
bool im_toggle(ui *u, im_pos pos, const char *icon, const char *tip, bool *on) {
    bool now;
    ui_w *n = add(u, &toggle, pos, icon, tip, on, &now);
    return ui_sync_bool(u, n, on, now);
}
