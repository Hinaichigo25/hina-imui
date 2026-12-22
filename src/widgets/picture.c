/* picture.c - im_picture: a picture file, as large as fits. */
#include "widget.h"

static void draw(ui *u, ui_w *w, const ui_look *l) { ui_draw_picture_file(u, l->r, w->para, NULL); }
static const ui_kind picture = {.draw = draw, .plain = true, .through = true};

void im_picture(ui *u, im_pos pos, float w, float h, const char *path) {
    bool now;
    ui_w *n = ui_w_get(u, &picture, pos, w, h, NULL, NULL, &now);
    ui_set_long(u, &n->para, path);
}
