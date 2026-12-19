/* knob.c - im_knob. */
#include "widget.h"
#include <math.h>

static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    bool hot = l->hot || u->capture == w;
    float R = r.w / 2, cx = r.x + R, cy = r.y + R, f = (float)((w->val - w->lo) / (w->hi - w->lo));
    float zero = w->lo < 0 && w->hi > 0 ? (float)(-w->lo / (w->hi - w->lo)) : 0; /* lights up from 0, not from the low end */
    for (int i = 0; i <= 24; i++) {
        float t = (float)i / 24, a = (135 + 270 * t) * 0.0174533f;
        bool on = t >= fminf(zero, f) - 0.01f && t <= fmaxf(zero, f) + 0.01f;
        ui_rule(u, cx + cosf(a) * (R - 6), cy + sinf(a) * (R - 6), cx + cosf(a) * (R - 1), cy + sinf(a) * (R - 1), 2, on ? ui_heat(u, t) : C(u, UI_outline));
    }
    float a = (135 + 270 * f) * 0.0174533f, k = R - 9;
    ui_circle(u, cx, cy, k, C(u, hot ? UI_hover : UI_field), C(u, UI_edge));
    ui_rule(u, cx + cosf(a) * k * 0.3f, cy + sinf(a) * k * 0.3f, cx + cosf(a) * (k - 2), cy + sinf(a) * (k - 2), 2.5f, C(u, hot ? UI_active : UI_text));
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)mods;
    if (clicks == 2) ui_w_set(w, w->step);
    u->drag_x = x, u->drag_y = y, u->grab_val = w->val;
}
static void drag(ui *u, ui_w *w, float x, float y) { ui_w_set(w, u->grab_val + (double)(x - u->drag_x + u->drag_y - y) / 150 * (w->hi - w->lo)); }
static void wheel(ui *u, ui_w *w, float notches) { (void)u; ui_w_bump(w, (double)notches * (w->hi - w->lo) / 50); }
static const ui_kind knob = {.draw = draw, .press = press, .drag = drag, .key = ui_slide_key, .wheel = wheel, .tip = ui_text_tip};

bool im_knob(ui *u, im_pos pos, float size, double *value, double lo, double hi, const char *tip) {
    bool now;
    ui_w *n = ui_w_get(u, &knob, pos, size, size, value, tip, &now);
    if (n->fresh) n->step = *value; /* a double-click goes back to this */
    ui_set_str(u, n->text, sizeof n->text, tip);
    ui_sync(u, n, value, lo, hi, now);
    return now;
}
