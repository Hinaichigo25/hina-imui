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
/* Before im_panel: moves it there, as if the user had dragged it. It keeps its place in the layout file and how it follows the
 * window's size, and the user can move it on. w or h 0: as it is. Only when you want it, or in every frame to hold it there. */
void im_move(ui *u, ui_rect where);
/* A plain part of the window without title or border color, such as a toolbar or side bar: a panel that is exactly there.
 * Widths inside it are real ones: all of it is where.w wide. ui_body is the room there is. */
bool im_area(ui *u, const char *id, ui_rect where);
void im_pad(ui *u, float room); /* right after im_area or im_panel, inside its if: the room around its widgets, 12 without this. 0: a canvas fills all of it */
/* Right after im_panel, im_area or im_dialog: the room its widgets have, as im_at and IM_FILL count it. So im_room(u).w is how
 * wide something can be, and the scroll bar is not in it. A panel that fits its contents has the room of the last frame. */
ui_rect im_room(ui *u);
/* A panel that is there while *open is true. It opens in the middle, in front. Esc and its close button set *open to false.
 * w and h count each time it opens, unless the user made it another size.
 * UI_MODAL in flags: until then nothing else in the window reacts, not even im_key outside of its widgets. So call your
 * shortcuts before any panel, and the dialog's own ones inside its if. */
bool im_dialog(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent, bool *open);
bool im_opened(ui *u); /* this dialog just opened: the moment for im_focus */
/* After im_panel, im_area or im_dialog, inside its if: when its widgets are taller than it, it scrolls, with the wheel and a
 * slim bar at its right edge. So an im_area with this is a part of the window that scrolls. Tab scrolls to the widget it reaches. */
void im_scroll(ui *u);
void im_show(ui *u);   /* after a widget in a panel that scrolls: scrolls until it is in view. Only when you want it, not in every frame */
/* A bar to drag between two parts of `whole`: side by side, or one above the other if `stacked`. *first is how wide (or tall)
 * the first part is: yours to keep, and to start with. a and b get the two parts, for im_place or im_area. True when the
 * user moved it. A line "id = 240" in the layout file sets it, and ui_save_layout writes it there. Call it outside im_panel's if. */
bool im_splitter(ui *u, const char *id, ui_rect whole, bool stacked, float *first, ui_rect *a, ui_rect *b);
bool im_splitter_done(ui *u); /* right after it: true once when the user let go of a bar they moved. The moment to save it */
/* A short question in front of everything, with one button to say yes and one to cancel (also Enter and Esc):
 *     if (im_icon_button(u, IM_BELOW, "trash", "Delete")) im_confirm(u, "delete", "Delete this sound?", "trash", "Delete");
 *     if (im_confirmed(u, "delete")) delete_sound(a);
 * im_confirmed is true once, in a later frame, when the user said yes. Call it in every frame, outside im_panel's if. */
void im_confirm(ui *u, const char *id, const char *question, const char *icon, const char *yes);
/* The same for what cannot be taken back: Enter does not say yes, only a click does, or Tab to the button first. */
void im_confirm_final(ui *u, const char *id, const char *question, const char *icon, const char *yes);
bool im_confirmed(ui *u, const char *id);

/* ---- before a widget, for that one only ---- */
void im_stick(ui *u, int flags); /* UI_GROW_X and so on */
void im_disabled(ui *u, bool disabled); /* also before a menu item */
void im_gap(ui *u, float extra); /* more room before it, for IM_BELOW and IM_RIGHT */
/* Text beside the icon, inside an im_icon_button or im_toggle. An extra for the rare button whose icon cannot say it all,
 * such as "Regenerate 14 files". Icons come first: look for a better one, or draw one, before adding words.
 * With the library built for debugging, a text that no button took is reported on stderr and in the debugger's output. */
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
/* Short texts in boxes, on as many lines as they need: filters, tags on a file. The one that was clicked, else -1. What a click
 * does is yours: turn `on` around, or take it off the list if they have a cross. Copied, so the array may be a local one. */
typedef struct im_chip {
    const char *text;
    const char *key;       /* before it and dimmer, as "len:". NULL: none */
    ui_rgb color;          /* 0: the theme's */
    bool on;               /* selected */
} im_chip;
int im_chips(ui *u, im_pos pos, float w, const im_chip *chips, int n, bool crosses);
int im_chip_at(ui *u);     /* right after it, for im_tip and im_popup: the one under the mouse, or the one whose menu was opened. -1: none */
bool im_rating(ui *u, im_pos pos, int *value); /* -3 to 3 */
/* Its two buttons, the arrows and the wheel go by step. A click on the number, or a digit, starts typing one: Enter or leaving
 * it takes it, kept between lo and hi, and Esc does not. */
bool im_number(ui *u, im_pos pos, float w, double *value, double lo, double hi, double step);
bool im_slider(ui *u, im_pos pos, float w, double *value, double lo, double hi, const char *tip);
bool im_color_slider(ui *u, im_pos pos, float w, double *value, double lo, double hi, const char *tip,
                     const ui_rgb *colors, int n); /* colors: kept */
bool im_range(ui *u, im_pos pos, float w, double *low, double *high, double lo, double hi, const char *tip);
bool im_knob(ui *u, im_pos pos, float size, double *value, double lo, double hi, const char *tip);
void im_progress(ui *u, im_pos pos, float w, double fraction);
void im_meter(ui *u, im_pos pos, float w, float h, double level);
bool im_textbox(ui *u, im_pos pos, float w, char *buf, size_t cap, const char *hint); /* UTF-8; cap limits the text */
void im_free_arrows(ui *u); /* right after im_textbox: Up and Down go to im_key while you type in it, say for a list under it */
/* Many lines: Enter starts a new one, long ones go on in the next, and it scrolls. Lines end with \n in buf. */
bool im_editor(ui *u, im_pos pos, float w, float h, char *buf, size_t cap, const char *hint);
/* A text box that lists the items with the typed text in them, to pick with the mouse or the arrows and Enter. True when
 * the user picked one: *picked is its number in items, and buf has its text. True too for Enter with none picked: then
 * *picked is -1 and buf is what was typed. items: kept. Any number of them; up to 200 are listed at a time. */
bool im_search(ui *u, im_pos pos, float w, char *buf, size_t cap, const char *hint, const char *const *items, int n, int *picked);
void im_picture(ui *u, im_pos pos, float w, float h, const char *path); /* a picture file, as large as fits. See ui_draw_picture_file */
/* A date, with a small month to pick it from: a click or Enter opens it, and its Today button picks today. The arrows
 * move by a day or a week, Page Up and Page Down by a month. A date that does not exist (February 31) becomes the
 * nearest one that does. */
bool im_date(ui *u, im_pos pos, float w, int *year, int *month, int *day);
bool im_time(ui *u, im_pos pos, int *hour, int *minute); /* 24 hours: type the digits, or the arrows and the wheel */

/* Markdown, to read: headings, lists with dots, numbers and tick boxes, **bold**, *italic*, `code`, code blocks, quotes,
 * tables, rules and links. It scrolls, and its text can be selected with the mouse and copied with Ctrl+C. True when a link was
 * clicked: im_link is its address, and opening it is up to you.
 *     if (im_markdown(u, IM_BELOW, IM_FILL, 300, a->notes)) ui_open_url(im_link(u));
 * text: read again only when it is another, so a long one costs nothing while it stays. */
bool im_markdown(ui *u, im_pos pos, float w, float h, const char *text);
const char *im_link(ui *u);
/* Right after im_markdown: scrolls to a heading with this text, whatever its case, or as a link to it says it ("#the-heading",
 * which is what im_link gives), or to a place in `text`, in bytes from its start: where a search found something. Only when you want it, not in every frame. False: there is no such heading. */
bool im_show_heading(ui *u, const char *heading);
void im_show_byte(ui *u, size_t at);

/* ---- a terminal: runs a program and shows its screen, as a console window would ----
 *     if (im_icon_button(u, IM_BELOW, "play", "Start") && !a->term) a->term = im_term_start(u, NULL, NULL);
 *     if (a->term) im_terminal(u, IM_BELOW, IM_FILL, 300, a->term);
 *     if (a->term && !im_term_running(a->term, NULL)) im_term_stop(a->term), a->term = NULL;
 * A click gives it the keyboard, and then every key goes to the program. Colors, full-screen programs, Japanese and
 * 5000 lines to scroll back through (the wheel, Shift+Page Up) are there. Dragging selects; Ctrl+C copies what is selected
 * (and is the program's Ctrl+C when nothing is), Ctrl+Shift+C always copies, Ctrl+V pastes, a right click does either.
 * im_term_start: NULL when it cannot be started (also on Windows before 10 version 1809). command: with its arguments,
 * as typed at a prompt, or NULL for the user's shell. folder: where it starts, or NULL for where the app is. The program runs on
 * while its terminal is not shown, and what it writes is kept up with; im_term_stop ends it. Shift+Enter and Alt+Enter
 * send Esc and Enter, which programs with a prompt of several lines take as a new line. */
typedef struct im_term im_term;
im_term *im_term_start(ui *u, const char *command, const char *folder);
void im_terminal(ui *u, im_pos pos, float w, float h, im_term *t);
void im_term_send(im_term *t, const char *text);     /* as if typed: "dir\r" */
bool im_term_running(im_term *t, int *exit_code);     /* false once the program ended; exit_code may be NULL */
const char *im_term_title(im_term *t);                /* what the program calls its window, "" for nothing */
bool im_term_news(im_term *t);                        /* true once after the program wrote something, also while it is not shown: for a dot on its tab */
void im_term_stop(im_term *t);                        /* ends the program if it runs, and frees the terminal. ui_destroy does it for those left */

/* ---- a table to change: a list whose cells are typed in, ticked or picked where they are ----
 * You keep the rows. The table asks for a cell's value with `cells`, and when the user changed one, im_table is true and
 * `edit` says which and to what: put it into your rows.
 *     static void cells(int row, int col, im_cell *c, void *ud) {
 *         const expense *e = &((app *)ud)->expenses[row];
 *         if (col == 0) im_fit(c->text, sizeof c->text, e->what);
 *         else c->number = e->amount;
 *     }
 *     static const im_col cols[] = {{.title = "What", .type = IM_COL_TEXT},
 *                                   {.title = "Amount", .width = 100, .type = IM_COL_MONEY, .total = true, .unit = "$"}};
 *     if (im_table(u, IM_BELOW, IM_FILL, 200, cols, 2, a->n, cells, a, IM_TABLE_ADD, &a->row, &e)) {
 *         if (e.added) a->n++;                          (a row of your own, empty)
 *         if (e.col == 0) im_fit(a->expenses[e.row].what, 64, e.cell.text);
 *         else a->expenses[e.row].amount = e.cell.number;
 *     }
 * Keys: the arrows move from cell to cell; Enter, F2, a double click or just typing changes the cell; Enter again keeps
 * it and goes down, Tab goes right, Esc leaves it as it was. Space ticks a box. Delete empties a cell.
 * im_row_buttons, im_popup and im_show_row work after it as after im_list. */
enum { IM_COL_TEXT,    /* cell.text */
       IM_COL_NUMBER,  /* cell.number */
       IM_COL_MONEY,   /* cell.number, shown as 1,234.50 */
       IM_COL_DATE,    /* cell.year, month, day: picked from a month. year 0: no date yet */
       IM_COL_CHOICE,  /* cell.number is which of the column's choices */
       IM_COL_CHECK }; /* cell.number is 1 for ticked, 0 for not */
typedef struct im_col {
    const char *title;
    float width;                /* 0 takes the rest */
    int type;                   /* IM_COL_... */
    const char *const *choices; /* IM_COL_CHOICE: what to pick from, kept, */
    int nchoices;               /* and how many */
    bool total;                 /* numbers and money: their sum in a row below the others. It asks for every row when drawing */
    bool fixed;                 /* only shown, not to change */
    const char *unit;           /* money: before the amount, as "$". NULL: nothing */
} im_col;
typedef struct im_cell {
    char text[256];
    double number;
    int year, month, day;
    bool fixed;                 /* this one is only shown: for a row with a sum, between others that can be changed */
    ui_rgb color;               /* of its text. 0: the theme's */
} im_cell;
typedef void (*im_cells_fn)(int row, int col, im_cell *cell, void *ud); /* fill in what the column's type uses; the rest is 0 */
typedef struct im_edit {
    int row, col;
    bool added;                 /* it was typed into the empty row at the end: row is your number of rows, so add one first */
    im_cell cell;               /* the new value, in the field of the column's type */
} im_edit;
enum { IM_TABLE_ADD = 1 };      /* an empty row at the end, to add rows by typing into it */
/* *at: the selected row, as in im_list. Up to 32 columns. cols and what they point to: kept. */
bool im_table(ui *u, im_pos pos, float w, float h, const im_col *cols, int ncols, int rows, im_cells_fn cells, void *ud, int flags, int *at, im_edit *edit);

/* ---- charts: the numbers at the left are chosen to hold the values; the mouse shows the values where it is ----
 * Lines over time: every series has a value for each place from left to right; NAN leaves a gap. labels: one for each
 * place, or NULL. Returns the place the mouse is at, or -1. Up to 12 series. The values, names and labels: kept. */
typedef struct im_series {
    const char *name;      /* at the top right and beside its value. NULL: none */
    const float *values;
    int n;
    ui_rgb color;          /* 0: one of the theme's */
} im_series;
int im_line_chart(ui *u, im_pos pos, float w, float h, const im_series *series, int n, const char *const *labels);
/* The same with places that are not the same distance apart, as days with a measurement: x has a number for each, never smaller
 * than the one before. The first and the last label always show, those between where there is room. */
int im_line_chart_x(ui *u, im_pos pos, float w, float h, const im_series *series, int n, const double *x, const char *const *labels);
/* Bars from zero, and a dashed line at `target` (0: none): the bars that reach it have the theme's key color. */
int im_bar_chart(ui *u, im_pos pos, float w, float h, const float *values, const char *const *labels, int n, float target);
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
    float w, h;            /* how large the widget is, always: for a picture that has to fit */
} im_mouse;
bool im_canvas(ui *u, im_pos pos, float w, float h, ui_draw_fn draw, void *ud, im_mouse *mouse);
/* Right after im_canvas: a click on it, or im_focus, gives it the keyboard, and then every key comes here, before im_key,
 * Tab and the menus' shortcuts: for a terminal or an editor of your own. Only Alt+F4 and Alt+Space stay with Windows.
 * True when there is a key or text. What types comes as text only, the rest as keys: Enter, Tab, arrows, Ctrl+C, F5. */
typedef struct im_keys {
    int key, mods;         /* a key as in im_key, with UI_SHIFT, UI_CTRL, UI_ALT and UI_REPEAT. 0: it is text */
    const char *text;      /* what was typed, UTF-8, good in this call. NULL: it is a key. Japanese comes when it is finished */
    bool focused;          /* the keyboard is here; also when it returns false */
} im_keys;
bool im_canvas_keys(ui *u, im_keys *keys);

/* cell is asked only for rows in view. Change your rows after the calls for a list, not before them: there the row of a click
 * still counts in the rows the user saw. Set *row to IM_TOP after changing the contents: back to the top, first row selected.
 * row NULL: a list that only shows. No row is marked or can be selected, im_row stays 0, and the arrows scroll. */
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
/* After im_list or im_tree: up to 8 small icons at the right end of the row the mouse is on. The number of the one that was
 * clicked, with its row in *row, else -1. The click does not select the row. icons, tips: kept; tips may be NULL. */
int im_row_buttons(ui *u, const char *const *icons, const char *const *tips, int n, int *row);
float im_row_buttons_width(ui *u, float row_height, int n); /* how much of the row's right end they cover, for cells of your own. row_height as in im_rows */
/* After im_tabs: an X on each tab, a + after the last one, and a dot on those with something new. The number of the tab
 * whose X was clicked, the number of tabs for the +, else -1. dots: NULL, or one bool for each tab, kept. */
enum { IM_TAB_CLOSE = 1, IM_TAB_ADD = 2 };
int im_tab_buttons(ui *u, int flags, const bool *dots);
void im_tip(ui *u, const char *text);               /* hover text for any widget, in several lines if it is long, up to 2047 bytes. Copied */
void im_popup(ui *u);                               /* the im_item calls that follow are its right-click menu */
int im_row(ui *u);                                  /* what was just done to a row of a list: UI_ROW_CLICK, also on the one already selected... */
int im_column(ui *u);                               /* with im_row: in which column, -1 for a key */
void im_focus(ui *u, int bytes);                    /* the keyboard goes to it, once. Selects this much of a text box, -1 for all.
                                                     * A list then leaves Space, Enter and so on to im_key, as after a click */
void im_no_focus(ui *u);                            /* a click on it leaves the keyboard where it is: for what belongs to a text box */
void im_no_wheel(ui *u);                            /* the wheel scrolls the panel around it instead: for a canvas or number in a long panel */
void im_focus_none(ui *u);                          /* the keyboard goes to no widget, only to im_key: after a search, say */
void im_cursor(ui *u, int cursor);                  /* the mouse pointer over it: UI_MOVE, UI_HAND, UI_CROSS... */

/* ---- keyboard shortcuts, files and the mouse, anywhere in the frame function ----
 * True once, when the user presses the key: im_key(u, 'S', UI_CTRL), im_key(u, UI_KEY_RIGHT, UI_REPEAT).
 * The first im_key that asks for a key gets it, before any widget. But an open menu comes first, and so does a text box for
 * the keys it uses (letters, arrows, Ctrl+C...), and a widget reached with Tab for Space, Enter, the arrows and so on.
 * A terminal takes every key, except those asked for with UI_FIRST: im_key(u, '1', UI_CTRL | UI_FIRST). Not for what types. */
bool im_key(ui *u, int key, int mods);
bool im_focused(ui *u, const char *panel); /* the keyboard is in this panel */
bool im_menu_open(ui *u);                  /* a menu or drop-down list is open */
const char *im_dropped(ui *u);             /* path of a file or folder dropped on the window, NULL for none: ask until NULL */
/* Windows' own dialogs. They open after this frame, one at a time, and im_picked gives the result in a later one:
 *     if (im_icon_button(u, IM_BELOW, "open", "Open")) im_pick_file(u, "open", "Open a picture", NULL, "Pictures|*.png;*.jpg|All files|*.*");
 *     const char *path = im_picked(u, "open");
 *     if (path) open_file(a, path);
 * start: the folder to begin in. NULL for title, start or kinds: as Windows likes. */
void im_pick_file(ui *u, const char *id, const char *title, const char *start, const char *kinds);
void im_pick_files(ui *u, const char *id, const char *title, const char *start, const char *kinds); /* several: ask im_picked until NULL */
void im_pick_folder(ui *u, const char *id, const char *title, const char *start);
/* Where to save. start may end in a name to suggest: "Export.csv" or "D:/Lists/Export.csv". A name typed without an ending
 * gets the one of its kind, and Windows asks before a file that exists is replaced. Writing the file is up to you. */
void im_pick_save(ui *u, const char *id, const char *title, const char *start, const char *kinds);
const char *im_picked(ui *u, const char *id); /* the full path, once, good until the frame ends. Call it in every frame, outside im_panel's if */
bool im_copy_text(ui *u, const char *text);   /* to the clipboard. False: another program holds it */
/* Copies text into your buffer of cap bytes. A text that is too long is cut between characters, where snprintf cuts one
 * in half. True if that changed what was in `to`. */
bool im_fit(char *to, size_t cap, const char *text);
bool im_mouse_at(ui *u, float *x, float *y); /* in the window. False while it is outside */
void im_follow_mouse(ui *u);               /* run the frame function whenever the mouse moves. Call it as long as you need that */
/* True once, when the user wants to close the window. From the first call on it only closes when you call ui_quit, which
 * never asks. Call it in every frame, outside of any if. Not asked when Windows shuts down. */
bool im_closing(ui *u);
/* Runs fn once, after this frame: for a system dialog of your own, which would hold up the frame, and the mouse button, until it closes. */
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
 * window closes are told to stop and waited for before ui_run returns, so check im_job_stopping often. For a job that
 * can't, call im_jobs_wait. */
typedef struct im_job im_job; /* keep a pointer, NULL at first: it is set while the job runs */
typedef void (*im_job_fn)(im_job *job, void *data);
bool im_job_start(ui *u, im_job **job, im_job_fn fn, void *data); /* false if it still runs or no thread could be made */
bool im_job_done(ui *u, im_job **job);  /* also true for a job that was stopped early: have fn note whether it got to the end */
double im_job_progress(const im_job *job); /* as last reported; 0 for NULL */
void im_job_stop(im_job *job);          /* asks; it still runs until im_job_done */
bool im_job_stopping(const im_job *job);
void im_job_report(im_job *job, double fraction); /* as often as you like: shown up to 20 times a second */
/* How many seconds the closed window waits for its jobs, all of them together; without this call, as long as it takes. If
 * one still runs after that, im_run or ui_run returns all the same and im_jobs_left is true. Then free nothing a job uses:
 * save what you must and return from main, which ends the jobs wherever they are.
 *     int result = im_run("My app", 800, 600, frame, &a);
 *     if (im_jobs_left()) return result;
 *     free_all(&a); */
void im_jobs_wait(ui *u, double seconds);
bool im_jobs_left(void);
void im_wake(ui *u); /* from any thread, for your own threads: run a frame soon. Many calls make one frame */

/* ---- for tests: where things are, and what a window would do after the frame ----
 * ui.h has the mouse and the keyboard, ui_where and ui_shot. Without a window, im_later and the file dialogs wait. */
ui_w *im_last(ui *u);                                /* the widget just called */
/* One that shows now, by its panel and its variable, or its text, icon or hover text. NULL for the other one. NULL: not there */
ui_w *im_find(ui *u, const char *panel, const void *var, const char *text);
ui_rect im_row_button_where(const ui_w *list, int row, int i); /* icon i of im_row_buttons on this row, also when the mouse is elsewhere */
ui_rect im_panel_where(ui *u, const char *id);
void im_run_later(ui *u);                            /* runs what im_later was given */
const char *im_asking(ui *u);                        /* the id of the file dialog that would open now, NULL for none */
void im_answer(ui *u, const char *const *paths, int n); /* closes it as if the user chose these. n 0: without choosing */

/* ---- outside the window ----
 * An icon beside the clock, for as long as im_tray is called in each frame. The im_item, im_tick, im_menu_line and
 * im_submenu calls that follow are its right-click menu, shown as Windows shows menus. Call it outside im_panel's if.
 *     im_tray(u, "My app");
 *     if (im_item(u, "Open", NULL) || im_tray_clicked(u)) im_window_show(u, true);
 *     if (im_item(u, "Quit", NULL)) ui_quit(u);
 *     if (im_closing(u)) im_window_show(u, false);      (the X hides the window, and the icon stays)
 * The icon is the program's own, the one Explorer shows for it. */
void im_tray(ui *u, const char *tip);
bool im_tray_clicked(ui *u);                 /* true once, for a left click on the icon */
void im_window_show(ui *u, bool show);       /* false: the window and its taskbar button go, the program runs on. true: back, in front.
                                              * false in the first frame, before there is a window: it never shows until a true */
/* A notification from Windows, with the program's icon. It needs no im_tray: the icon is there while it shows. Windows
 * may keep it quiet (Do not disturb), so never rely on the user having seen it. */
void im_notify(ui *u, const char *title, const char *text);
bool im_notify_clicked(ui *u);               /* true once, when the user clicked the latest one */
/* One running copy. Call it first in main, before ui_create. True: this is the only one, go on. False: another is
 * running; it got `hand_over` (a folder or file to open, or NULL), its window came to the front, and this one should
 * return from main. name: the program's own, the same in every copy. A copy that is just closing is waited for, up to 30
 * seconds, and then this is the only one: true.
 *     if (!ui_only_copy("My app", argc > 1 ? argv[1] : NULL)) return 0;
 * In the copy that runs, im_second_start is true once for each such start, with what was handed over ("" for nothing),
 * good until the frame ends. Call it in every frame, outside im_panel's if. */
bool ui_only_copy(const char *name, const char *hand_over);
/* After a false: did the other copy take it? False when it hangs, or was still closing after 30 seconds. Then nobody has
 * `hand_over` and the user sees nothing, so say something: "My app is still closing. Try again in a moment." */
bool ui_only_copy_answered(void);
bool im_second_start(ui *u, const char **handed);
/* Starts this program when the user signs in to Windows, or stops doing so: a line in the user's own list, no
 * administrator needed. args: what to start it with, as "--hidden", or NULL. False: Windows refused. */
bool ui_autostart(const char *name, const char *args, bool on);
bool ui_autostarts(const char *name);        /* it is in that list, for this exe where it is now */
bool ui_open_url(const char *url);           /* in the user's browser or mail program. Only https://, http:// and mailto: */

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
