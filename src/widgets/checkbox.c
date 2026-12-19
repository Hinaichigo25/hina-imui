/* checkbox.c - im_checkbox. */
#include "widget.h"
#include <math.h>

static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    ui_tick_box(u, (ui_rect){r.x, r.y + (r.h - 14) / 2, 14, 14}, w->val != 0);
    ui_text(u, (ui_rect){r.x + 22, r.y, r.w - 22, r.h}, w->text, l->hot ? C(u, UI_text_key) : l->text, UI_LEFT);
}
static const ui_kind checkbox = {.draw = draw, .click = ui_w_flip, .key = ui_click_key};

bool im_checkbox(ui *u, im_pos pos, float w, const char *text, bool *on) {
    bool now;
    if (w == IM_FIT) w = ceilf(ui_text_width(u, text)) + 24;
    ui_w *n = ui_w_get(u, &checkbox, pos, w, ui_row(u), on, text, &now);
    ui_set_str(u, n->text, sizeof n->text, text);
    return ui_sync_bool(u, n, on, now);
}
