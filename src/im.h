/*
 * im.h - write the UI as one function that runs for every frame. No callbacks, nothing to keep in step.
 *
 *     static void frame(ui *u, void *app) {
 *         settings *s = app;
 *         if (im_panel(u, "sound", "Sound", 252, 0, UI_TITLE_BUTTONS, 0xff5a5a)) {
 *             if (im_icon_button(u, IM_BELOW, "play", "Play")) play(s);
 *             im_label(u, IM_RIGHT, IM_FILL, UI_text, "Volume: %.0f", s->volume);
 *             im_slider(u, IM_BELOW, IM_FILL, &s->volume, 0, 100, "Volume");
 *         }
 *     }
 *     int main(void) {
 *         settings s = {.volume = 70};
 *         return im_run("My app", 400, 300, frame, &s);
 *     }
 *
 * Your variables hold the values. A widget shows the variable it points to, writes to it when the user changes it, and
 * returns true in that one call.
 *
 * When frame() runs: at once when the user changes something, then once more so code above the change shows it too; once
 * before each repaint; about 60 times a second while im_again is called; and when the time given to im_again_in is over. It
 * does not run while nothing happens.
 * So do slow work only when something returned true, never in every frame.
 *
 * A widget needs no name. One at an exact position is recognized by its panel, kind and position, so keep that fixed: one
 * that moves every frame would be a new widget each time (draw moving things in im_custom). One placed with IM_BELOW or
 * IM_RIGHT is recognized by the variable or text it shows, so it may move when others come and go.
 * A widget or panel that is not called is not shown. Menus always stay. Text and arrays marked "kept" must stay valid until the next frame; the rest is copied.
 */
#ifndef HINA_IMUI_IM_H
#define HINA_IMUI_IM_H

#include "ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*im_fn)(ui *u, void *app);
/* The whole program: opens a window this large, calls frame until it is closed, and returns what main should return. Fonts,
 * icons and themes come from the "ui" folder next to the exe, and so does ui/layout.ini if it exists: a size in it counts
 * instead of w and h. ui_set_size and the like can be called in the first frame. */
int im_run(const char *title, float w, float h, im_fn frame, void *app);
/* The same in steps, for an app that does things in between or has its files somewhere else:
 *     ui_create, ui_set_title, ui_use_theme_file, im_start, ui_use_layout_file, ui_run, ui_destroy */
void im_start(ui *u, im_fn fn, void *app); /* also runs it once, so the panels exist for ui_use_layout_file */
/* In the frame function: the time that passed while something moved or waited. Added up, it is exact; in most frames it is 0. */
double im_seconds(ui *u);
void im_again(ui *u);                      /* something is moving: run another frame soon */
void im_again_in(ui *u, double seconds);   /* or only after this long, for a slideshow or a note that goes away. The shortest counts */

/* ---- where things go ----
 * Every widget is told where to go in its panel:
 *     IM_BELOW      on a new line, under everything so far
 *     IM_RIGHT      on the same line, to the right of the last widget; a line's widgets are centered on each other
 *     im_at(8, 6)   exactly there
 * Widths and heights you pass can be a number, or:
 *     IM_FILL    up to the panel's edge, also when the panel is resized
 *     -40        the same, but leaving 40 for what comes after it
 *     IM_FIT     as wide as the text (labels and checkboxes)
 * A panel with width or height 0 fits its contents. Panels the layout file does not mention are placed side by side. */
typedef struct im_pos { float x, y; } im_pos;
#ifdef __cplusplus
#define im_at(x, y) (im_pos{(float)(x), (float)(y)})
#else
#define im_at(x, y) ((im_pos){(float)(x), (float)(y)})
#endif
#define IM_BELOW im_at(-1e6f, 0)
#define IM_RIGHT im_at(-1e6f, 1)
#define IM_FILL 0.0f
#define IM_FIT (-1e6f)

/* False while the panel is closed or collapsed: skip its widgets. */
bool im_panel(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent);
bool im_is_open(ui *u, const char *id);
void im_open(ui *u, const char *id, bool open);
/* Before im_panel: puts it exactly there. Call it in every frame; the user cannot move that panel, and it is not in the layout file. */
void im_place(ui *u, ui_rect where);
/* A plain part of the window without title or border color, such as a toolbar or side bar: a panel that is exactly there.
 * Widths inside it are real ones: all of it is where.w wide. ui_body is the room there is. */
bool im_area(ui *u, const char *id, ui_rect where);
/* A panel that is there while *open is true. It opens in the middle, in front. Esc and its close button set *open to false.
 * UI_MODAL in flags: until then nothing else in the window reacts, not even im_key outside of its widgets. So call your
 * shortcuts before any panel, and the dialog's own ones inside its if. */
bool im_dialog(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent, bool *open);
bool im_opened(ui *u); /* this dialog just opened: the moment for im_focus */

/* ---- before a widget, for that one only ---- */
void im_stick(ui *u, int flags); /* UI_GROW_X and so on */
void im_disabled(ui *u, bool disabled); /* also before a menu item */
void im_gap(ui *u, float extra); /* more room before it, for IM_BELOW and IM_RIGHT */
/* Text beside the icon, inside an im_icon_button or im_toggle. An extra for the rare button whose icon cannot say it all,
 * such as "Regenerate 14 files". Icons come first: look for a better one, or draw one, before adding words. */
void im_button_text(ui *u, const char *text);

/* ---- widgets. tip: hover text, or NULL ---- */
#if defined(__GNUC__)
__attribute__((format(gnu_printf, 5, 6)))
#endif
void im_label(ui *u, im_pos pos, float w, ui_color color, const char *fmt, ...);
/* Goes on in the next line where it has to, and after \n; its height follows. Any length, and % is nothing special. */
void im_text(ui *u, im_pos pos, float w, ui_color color, const char *text);
void im_icon(ui *u, im_pos pos, float size, const char *icon); /* icon: kept */
bool im_icon_button(ui *u, im_pos pos, const char *icon, const char *tip);
bool im_toggle(ui *u, im_pos pos, const char *icon, const char *tip, bool *on);
bool im_checkbox(ui *u, im_pos pos, float w, const char *text, bool *on);
bool im_choice(ui *u, im_pos pos, const char *const *icons, const char *const *tips, int n, int *value); /* arrays: kept */
bool im_tabs(ui *u, im_pos pos, float w, const char *const *icons, const char *const *names, int n, int *value); /* kept */
bool im_dropdown(ui *u, im_pos pos, float w, const char *const *items, int n, int *value); /* kept */
bool im_tags(ui *u, im_pos pos, float w, const char *const *items, int n, int *value); /* kept; -1 for none */
bool im_rating(ui *u, im_pos pos, int *value); /* -3 to 3 */
bool im_number(ui *u, im_pos pos, float w, double *value, double lo, double hi, double step);
bool im_slider(ui *u, im_pos pos, float w, double *value, double lo, double hi, const char *tip);
bool im_color_slider(ui *u, im_pos pos, float w, double *value, double lo, double hi, const char *tip,
                     const ui_rgb *colors, int n); /* colors: kept */
bool im_range(ui *u, im_pos pos, float w, double *low, double *high, double lo, double hi, const char *tip);
bool im_knob(ui *u, im_pos pos, float size, double *value, double lo, double hi, const char *tip);
void im_progress(ui *u, im_pos pos, float w, double fraction);
void im_meter(ui *u, im_pos pos, float w, float h, double level);
bool im_textbox(ui *u, im_pos pos, float w, char *buf, size_t cap, const char *hint); /* UTF-8; cap limits the text */
/* draw runs while painting. at: NULL, or where along it (0..1) the user clicked or dragged. */
bool im_custom(ui *u, im_pos pos, float w, float h, ui_draw_fn draw, void *ud, double *at);

/* A drawing that gets the whole mouse: a picture to zoom, a map, a place to paint. True when something happened. */
typedef struct im_mouse {
    float x, y;            /* from the widget's top left corner */
    /* how it is now, also when im_canvas returns false: so look at these outside of an if around it */
    bool over, held;       /* it is above the widget; the left button went down on it and still is */
    bool panning;          /* it moves with the right or middle button down */
    /* what just happened, only in the call that returns true */
    bool pressed, released, double_click, middle;
    bool right;            /* clicked with the right button; comes before its im_popup menu opens */
    float drag_x, drag_y;  /* moved this far while held */
    float pan_x, pan_y;    /* moved this far with the right or middle button down: then that was no right click */
    float wheel;           /* notches, up is positive. Touchpads send small parts of one */
    int mods;              /* UI_SHIFT, UI_CTRL and UI_ALT */
} im_mouse;
bool im_canvas(ui *u, im_pos pos, float w, float h, ui_draw_fn draw, void *ud, im_mouse *mouse);

/* cell is asked only for rows in view. Change your rows after the calls for a list, not before them: there the row of a click
 * still counts in the rows the user saw. Set *row to IM_TOP after changing the contents: back to the top, first row selected. */
#define IM_TOP (-1)
bool im_list(ui *u, im_pos pos, float w, float h, const ui_column *cols, int ncols, /* cols: kept */
             int rows, ui_cell_fn cell, void *ud, int *row);
bool im_tree(ui *u, im_pos pos, float w, float h, const ui_node *nodes, int n, int *node); /* nodes: kept */

/* ---- after a widget, for that one ---- */
bool im_sort(ui *u, int *column, bool *descending); /* list titles become clickable; -1 for unsorted. True: sort now */
void im_swatches(ui *u, ui_swatch_fn fn);           /* color squares in a list */
/* This list's own row height, 0 for the theme's, and its own cells: draw is called for those in view, instead of the
 * im_list's cell, which may be NULL then. Draw with ui.h, anywhere in r; the rest is cut off. draw NULL: text as usual. */
void im_rows(ui *u, float height, ui_draw_cell_fn draw);
/* Several rows can be selected: one bool for each row, kept, yours to read and change. Ctrl and Shift with a click, Shift
 * with the arrows, Ctrl+A. True when the user changed it. *row is the one clicked last. Call it right after im_list. */
bool im_multi(ui *u, bool *selected);
void im_show_row(ui *u, int row);                   /* scrolls there if it is out of view. Only when you want it, not in every frame */
int im_first_row(ui *u);                            /* the first one in view */
/* In the frame where this many rows came above those in view, or went (negative): they stay where they are on the screen.
 * With 0 too: then a changed *row does not scroll. */
void im_rows_added(ui *u, int count);
bool im_hover_cell(ui *u, int *row, int *col);      /* the cell under the mouse, for im_tip */
void im_tip(ui *u, const char *text);               /* hover text for any widget, in several lines if it is long, up to 2047 bytes. Copied */
void im_popup(ui *u);                               /* the im_item calls that follow are its right-click menu */
int im_row(ui *u);                                  /* what was just done to a row of a list: UI_ROW_CLICK, also on the one already selected... */
int im_column(ui *u);                               /* with im_row: in which column, -1 for a key */
void im_focus(ui *u, int bytes);                    /* the keyboard goes to it, once. Selects this much of a text box, -1 for all.
                                                     * A list then leaves Space, Enter and so on to im_key, as after a click */
void im_focus_none(ui *u);                          /* the keyboard goes to no widget, only to im_key: after a search, say */
void im_cursor(ui *u, int cursor);                  /* the mouse pointer over it: UI_MOVE, UI_HAND, UI_CROSS... */

/* ---- keyboard shortcuts, files and the mouse, anywhere in the frame function ----
 * True once, when the user presses the key: im_key(u, 'S', UI_CTRL), im_key(u, UI_KEY_RIGHT, UI_REPEAT).
 * The first im_key that asks for a key gets it, before any widget. But an open menu comes first, and so does a text box for
 * the keys it uses (letters, arrows, Ctrl+C...), and a widget reached with Tab for Space, Enter, the arrows and so on. */
bool im_key(ui *u, int key, int mods);
bool im_focused(ui *u, const char *panel); /* the keyboard is in this panel */
bool im_menu_open(ui *u);                  /* a menu or drop-down list is open */
const char *im_dropped(ui *u);             /* path of a file or folder dropped on the window, NULL for none: ask until NULL */
bool im_mouse_at(ui *u, float *x, float *y); /* in the window. False while it is outside */
void im_follow_mouse(ui *u);               /* run the frame function whenever the mouse moves. Call it as long as you need that */
/* True once, when the user wants to close the window. From the first call on it only closes when you call ui_quit, which
 * never asks. Call it in every frame, outside of any if. Not asked when Windows shuts down. */
bool im_closing(ui *u);
/* Runs fn once, after this frame: for a system dialog, which would hold up the frame, and the mouse button, until it closes. */
void im_later(ui *u, void (*fn)(void *data), void *data);

/* ---- slow work on another thread ----
 *     static void search(im_job *job, void *data) {                  runs on its own thread: no im_ or ui_ calls but
 *         for (int i = 0; i < n && !im_job_stopping(job); i++) {     im_job_stopping, im_job_report and im_wake
 *             ...
 *             im_job_report(job, (double)i / n);
 *         }
 *     }
 *     if (im_icon_button(u, IM_BELOW, "search", "Search")) im_job_start(u, &s->job, search, &s->found);
 *     if (im_job_done(u, &s->job)) show(&s->found);                  once, when the thread has ended
 *     im_progress(u, IM_BELOW, IM_FILL, im_job_progress(s->job));
 *
 * No locks needed as long as you keep one rule: between start and done, `data` belongs to the thread and the UI leaves it
 * alone. Call im_job_done outside im_panel's if, or a closed panel keeps the result waiting. Jobs still running when the
 * window closes are told to stop and waited for before ui_run returns, so check im_job_stopping often. */
typedef struct im_job im_job; /* keep a pointer, NULL at first: it is set while the job runs */
typedef void (*im_job_fn)(im_job *job, void *data);
bool im_job_start(ui *u, im_job **job, im_job_fn fn, void *data); /* false if it still runs or no thread could be made */
bool im_job_done(ui *u, im_job **job);  /* also true for a job that was stopped early: have fn note whether it got to the end */
double im_job_progress(const im_job *job); /* as last reported; 0 for NULL */
void im_job_stop(im_job *job);          /* asks; it still runs until im_job_done */
bool im_job_stopping(const im_job *job);
void im_job_report(im_job *job, double fraction); /* as often as you like: shown up to 20 times a second */
void im_wake(ui *u); /* from any thread, for your own threads: run a frame soon. Many calls make one frame */

/* ---- for tests: the widget just called, and where a panel is ---- */
ui_w *im_last(ui *u);
ui_rect im_panel_where(ui *u, const char *id);

/* ---- menus ---- */
void im_menu(ui *u, const char *title);
bool im_item(ui *u, const char *text, const char *icon); /* icon: NULL for none. True when picked. "Save\tCtrl+S": the key at the right */
bool im_tick(ui *u, const char *text, bool on);
void im_tick_panel(ui *u, const char *id, const char *text); /* ticked while that panel is open; opens and closes it */
void im_menu_line(ui *u);
void im_menu_slider(ui *u, const char *text, float *value, float lo, float hi);
bool im_menu_themes(ui *u); /* a tick for each theme in the folder of the one in use; picking one changes to it. True then */
void im_submenu(ui *u, const char *text, const char *icon); /* the items up to im_submenu_end are in it. Not inside another */
void im_submenu_end(ui *u);

#ifdef __cplusplus
}
#endif
#endif
