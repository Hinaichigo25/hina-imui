/* meter.c - im_meter: a level, with a mark that stays at the peak for a moment. */
#include "widget.h"
#include <math.h>

static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    bool up = r.h > r.w;
    ui_rect in = inset(r, u->th.line + 1);
    int n = (int)((up ? in.h : in.w) / 4), lit = (int)(w->val * n + 0.5), peak = (int)(w->val2 * n + 0.5) - 1;
    ui_fill(u, r, C(u, UI_field));
    for (int i = 0; i < n; i++) {
        float k = (float)i * 4;
        ui_rgb c = ui_heat(u, (float)i / (float)(n > 1 ? n - 1 : 1));
        if (i >= lit && i != peak) c = ui_mix(C(u, UI_field), c, 0.16f);
        ui_fill(u, up ? (ui_rect){in.x, in.y + in.h - k - 3, in.w, 3} : (ui_rect){in.x + k, in.y, 3, in.h}, c);
    }
    ui_frame(u, r, C(u, UI_edge));
}
static bool moves(const ui_w *w) { return w->val2 != w->val; }
static void tick(ui *u, ui_w *w, double s) {
    if (!moves(w)) return;
    w->val2 = w->val > w->val2 ? w->val : fmax(w->val, w->val2 - s * 0.5);
    u->dirty = true;
}
static const ui_kind meter = {.draw = draw, .tick = tick, .moves = moves};

void im_meter(ui *u, im_pos pos, float w, float h, double level) {
    bool now;
    ui_w *n = ui_w_get(u, &meter, pos, w, h, NULL, NULL, &now);
    ui_sync(u, n, &level, 0, 1, false);
}
