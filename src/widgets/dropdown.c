/* dropdown.c - im_dropdown. Its open list is drawn and clicked with the menus, in ui_draw.c and ui.c. */
#include "widget.h"

static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r, a = {r.x + r.w - r.h, r.y, r.h, r.h};
    ui_fill(u, r, C(u, l->hot || u->drop == w ? UI_hover : UI_field));
    ui_text(u, (ui_rect){r.x + 6, r.y, r.w - r.h - 8, r.h}, w->items[(int)w->val], l->text, UI_LEFT);
    ui_fill(u, a, C(u, UI_window));
    ui_frame(u, a, C(u, UI_edge));
    ui_arrow(u, a, A_DOWN, C(u, UI_edge));
    ui_frame(u, r, C(u, UI_edge));
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)x, (void)y, (void)clicks, (void)mods;
    ui_drop_open(u, w), u->capture = NULL;
}
static bool key(ui *u, ui_w *w, int vk, int mods) {
    if (vk != VK_SPACE && vk != VK_RETURN) return ui_step_key(u, w, vk, mods);
    return ui_drop_open(u, w), true;
}
static const ui_kind dropdown = {.draw = draw, .press = press, .key = key};

bool im_dropdown(ui *u, im_pos pos, float w, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = ui_w_get(u, &dropdown, pos, w, ui_row(u) + 4, value, NULL, &now);
    ui_set_items(u, n, names, NULL, count);
    return ui_sync_int(u, n, value, 0, count - 1, now);
}
