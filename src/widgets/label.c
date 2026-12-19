/* label.c - im_label: one line, im_text: as many as it takes. */
#include "widget.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>

static void draw_label(ui *u, ui_w *w, const ui_look *l) { ui_text(u, l->r, w->text, C(u, w->color), UI_LEFT); }
static void draw_text(ui *u, ui_w *w, const ui_look *l) { ui_text_wrapped(u, l->r, w->para, C(u, w->color)); }
static const ui_kind label = {.draw = draw_label, .plain = true, .through = true};
static const ui_kind text_kind = {.draw = draw_text, .plain = true, .through = true};

void im_label(ui *u, im_pos pos, float w, ui_color color, const char *fmt, ...) {
    bool now;
    char s[sizeof ((ui_w *)0)->text + 8]; /* more than fits, so that the cut is seen and made between characters */
    va_list a;
    va_start(a, fmt);
    vsnprintf(s, sizeof s, fmt, a);
    va_end(a);
    if (w == IM_FIT) w = ceilf(ui_text_width(u, s)) + 2;
    ui_w *n = ui_w_get(u, &label, pos, w, ui_row(u), NULL, NULL, &now); /* without a key: a label has nothing to lose */
    ui_set_str(u, n->text, sizeof n->text, s);
    SET(n->color, color);
}
void im_text(ui *u, im_pos pos, float w, ui_color color, const char *text) {
    bool now;
    if (w == IM_FIT) w = ceilf(ui_text_width(u, text)) + 2;
    float height = ui_text_height(u, text, ui_real_width(u, pos, w));
    ui_w *n = ui_w_get(u, &text_kind, pos, w, height, NULL, NULL, &now);
    ui_set_long(u, &n->para, text);
    SET(n->color, color);
}
