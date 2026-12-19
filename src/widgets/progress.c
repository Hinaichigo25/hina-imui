/* progress.c - im_progress: a bar that fills up. */
#include "widget.h"

static void draw(ui *u, ui_w *w, const ui_look *l) { ui_track(u, l->r, NULL, 0, 0, (float)w->val); }
static const ui_kind progress = {.draw = draw, .plain = true};

void im_progress(ui *u, im_pos pos, float w, double fraction) {
    bool now;
    ui_w *n = ui_w_get(u, &progress, pos, w, 16, NULL, NULL, &now);
    ui_sync(u, n, &fraction, 0, 1, false);
}
