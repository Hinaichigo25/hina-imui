/* widget.h - for the files in this folder: one for each kind of widget, with its look, its mouse and keyboard, and its call in im.h.
 *
 * A new kind: copy a small file such as knob.c, put the call in im.h and the file in CMakeLists.txt. Nothing else has to know it.
 * The call finds or makes its ui_w with ui_w_get, then copies between the app's variable and the widget (ui_sync). The rest of the
 * library only uses the ui_kind, see ui_int.h. */
#ifndef HINA_IMUI_WIDGET_H
#define HINA_IMUI_WIDGET_H
#include "../ui_int.h"
#include "../im.h"

static inline double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline ui_rgb C(const ui *u, ui_color c) { return u->th.c[c]; }
static inline ui_rect inset(ui_rect r, float d) { return (ui_rect){r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d}; }
#define SET(field, v) do { if ((field) != (v)) (field) = (v), u->dirty = true; } while (0) /* repaints only if it differs */

/* ---- in the call (im.c) ---- */
/* The widget of this kind at pos in the open panel, or the next one if it is placed. var, text: what to know a placed one by.
 * *now: the user just changed it. */
ui_w *ui_w_get(ui *u, const ui_kind *kind, im_pos pos, float w, float h, const void *var, const char *text, bool *now);
float ui_real_width(ui *u, im_pos pos, float w); /* the width ui_w_get will give it, in the window's present size */
/* Both directions: the user's change goes to the variable, any other difference comes from it. */
void ui_sync(ui *u, ui_w *w, double *v, double lo, double hi, bool now);
bool ui_sync_int(ui *u, ui_w *w, int *v, int lo, int hi, bool now);
bool ui_sync_bool(ui *u, ui_w *w, bool *v, bool now);
void ui_set_str(ui *u, char *to, size_t cap, const char *s);
void ui_set_long(ui *u, char **to, const char *s);
void ui_set_items(ui *u, ui_w *w, const char *const *items, const char *const *tips, int n);
static inline float ui_row(const ui *u) { return u->th.row_height; }

/* ---- when the user does something (common.c) ---- */
void ui_w_changed(ui_w *w);              /* runs the app's frame: this widget's call returns true */
void ui_w_set(ui_w *w, double v);        /* a new value, within its limits */
void ui_w_bump(ui_w *w, double by);
void ui_w_flip(ui_w *w);                 /* on or off */
int ui_nth(const ui_w *w, int n, float x, float y); /* which of n equal parts side by side, -1 for none */
int ui_arrow_of(int vk);                 /* 1 for right and down, -1 for left and up, else 0 */
bool ui_click_key(ui *u, ui_w *w, int vk, int mods); /* Space and Enter click it */
bool ui_step_key(ui *u, ui_w *w, int vk, int mods);  /* arrows go to the next or previous one */
bool ui_slide_key(ui *u, ui_w *w, int vk, int mods); /* arrows move it by a hundredth */
const char *ui_text_tip(const ui *u, const ui_w *w); /* its text is its hover text */

/* ---- looks that several share, menus too (common.c) ---- */
enum { A_UP, A_DOWN, A_RIGHT };
void ui_tick_box(ui *u, ui_rect r, bool on);
void ui_arrow(ui *u, ui_rect r, int dir, ui_rgb c);
void ui_face(ui *u, ui_rect r, bool hot, bool down, bool enabled); /* a button without its icon */
void ui_track(ui *u, ui_rect r, const ui_rgb *colors, int n, float from, float to); /* colors NULL: the rainbow */
void ui_handle(ui *u, ui_rect r, float f, bool hot);
float ui_middle(ui_rect r, float f);     /* of a handle at f, as a part of r's width */
void ui_slider_draw(ui *u, ui_rect r, const ui_rgb *colors, int n, float f, bool hot);
#endif
