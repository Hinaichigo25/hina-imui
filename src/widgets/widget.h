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
bool ui_number_of(const char *s, const char *unit, double *v); /* "$1,234.50", " 12 ", "-3" */
const char *ui_text_tip(const ui *u, const ui_w *w); /* its text is its hover text */

/* ---- looks that several share, menus too (common.c) ---- */
enum { A_UP, A_DOWN, A_RIGHT, A_LEFT };
void ui_tick_box(ui *u, ui_rect r, bool on);
void ui_arrow(ui *u, ui_rect r, int dir, ui_rgb c);
void ui_face(ui *u, ui_rect r, bool hot, bool down, bool enabled); /* a button without its icon */
void ui_track(ui *u, ui_rect r, const ui_rgb *colors, int n, float from, float to); /* colors NULL: the rainbow */
void ui_handle(ui *u, ui_rect r, float f, bool hot);
float ui_middle(ui_rect r, float f);     /* of a handle at f, as a part of r's width */
void ui_slider_draw(ui *u, ui_rect r, const ui_rgb *colors, int n, float f, bool hot);
/* A slim scroll bar at the right edge of r, as scrolling panels have: for a widget that shows `view` of something `all` tall,
 * scrolled by w->scroll. While it is dragged, u->part is UI_BAR. */
/* date.c: a date is year * 10000 + month * 100 + day; a month is year * 12 + month - 1 */
extern int ui_week_start;
int ui_date_valid(int date);
int ui_date_add(int date, int days);
ui_rect ui_month_rect(const ui *u, ui_rect field);
void ui_month_draw(ui *u, ui_rect field, int month, int date);
int ui_month_press(ui *u, ui_rect field, int *month, float x, float y);
extern int ui_today_is;
#define UI_BAR 99
double ui_bar_max(double all, double view);
void ui_bar_draw(ui *u, const ui_w *w, ui_rect r, double all, double view);
bool ui_bar_press(ui *u, ui_w *w, ui_rect r, double all, double view, float x, float y); /* true: it was on the bar */
void ui_bar_drag(ui *u, ui_w *w, ui_rect r, double all, double view, float y);
void ui_bar_wheel(ui *u, ui_w *w, double all, double view, float notches);
/* ---- typing (textbox.c): tables use it for the cell being changed. It all happens in ui_field(w) ---- */
void ui_text_draw(ui *u, ui_w *w, const ui_look *l);
void ui_text_press(ui *u, ui_w *w, float x, float y, int clicks, int mods);
void ui_text_drag(ui *u, ui_w *w, float x, float y);
bool ui_text_key(ui *u, ui_w *w, int vk, int mods);
void ui_text_typed(ui *u, ui_w *w, const WCHAR *s);
void ui_text_composed(ui *u, ui_w *w, const WCHAR *s, int caret);
void ui_text_freed(ui_w *w);
void ui_text_begin(ui_w *w, const char *text); /* w->editing from here on, with all of it selected */
void ui_text_end(ui_w *w);
#endif
