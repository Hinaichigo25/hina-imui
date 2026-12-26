/* ui_int.h - shared by the ui_*.c files only. */
#ifndef HINA_IMUI_INT_H
#define HINA_IMUI_INT_H

#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include "direct_c.h"
#include <stdatomic.h>
#include "ui.h"

typedef struct ui_panel ui_panel;
typedef struct ui_menu ui_menu;
typedef struct ui_kind ui_kind;
#define RELEASE(x) do { if (x) { IUnknown_Release((IUnknown *)(x)); (x) = NULL; } } while (0)

#define UI_DIALOG 256 /* panel flag: made by im_dialog */
enum { MI_ITEM, MI_SLIDER, MI_LINE, MI_SUB };
#define MENU_MAX 64
#define UNDO_MAX 64
#define LINES_MAX 64

typedef struct menu_item {
    int kind;
    char text[128], icon[24];
    bool box, on;              /* has a tick box, and it is ticked */
    bool off;                  /* gray */
    int in;                    /* 0, or which item's submenu it is in, counted from 1 */
    float *num, lo, hi;
} menu_item;

struct ui_menu { char title[32]; menu_item it[MENU_MAX]; int n; ui_rect bar; bool popup; };

typedef struct edit_state { WCHAR *s; int caret; } edit_state;

/* What a widget's draw is told */
typedef struct ui_look {
    ui_rect r;
    bool hot, held;            /* the mouse is on it; and presses it */
    ui_rgb text;               /* lighter when it is disabled */
} ui_look;
/* A kind of widget: what it looks like and does, all in one file in widgets/. Leave out what it does not need. The mouse and
 * the keyboard only reach visible ones that are enabled. */
struct ui_kind {
    void (*draw)(ui *u, ui_w *w, const ui_look *l);
    /* mouse. With neither press nor click, a click goes through to the window */
    void (*press)(ui *u, ui_w *w, float x, float y, int clicks, int mods);
    void (*drag)(ui *u, ui_w *w, float x, float y); /* moved with the button down */
    void (*held)(ui *u, ui_w *w);                   /* again and again while the button is down */
    void (*click)(ui_w *w);                         /* pressed, and let go on it too */
    bool (*right)(ui *u, ui_w *w, float x, float y); /* before its right-click menu opens. false: it does not */
    void (*wheel)(ui *u, ui_w *w, float notches);
    int (*part)(ui *u, ui_w *w, float x, float y);  /* a number for what lights up there: when it changes, the widget is drawn again */
    const char *(*tip)(const ui *u, const ui_w *w); /* hover text */
    /* keyboard. Without key it never gets the focus */
    bool (*key)(ui *u, ui_w *w, int vk, int mods);  /* true: it was for this widget */
    void (*focus)(ui *u, ui_w *w, int bytes);       /* im_focus was called for it */
    bool (*menu_at)(const ui_w *w, ui_rect *r);     /* where the keyboard opens its menu, if not below it. false: nowhere */
    /* the rest */
    void (*row)(ui *u, ui_w *w, ui_rect r, int row); /* lists: draws a whole row */
    void (*tick)(ui *u, ui_w *w, double s);          /* time has passed */
    bool (*moves)(const ui_w *w);                    /* it needs ticks now; otherwise the app may sleep */
    void (*freed)(ui_w *w);                          /* frees what only this kind has */
    int cursor;                                      /* mouse pointer, UI_IBEAM for example */
    bool types;                                      /* the keyboard types into it */
    bool quiet;                                      /* im_focus draws no frame around it */
    bool leaves;                                     /* a click on it leaves the keyboard where it is */
    bool plain;                                      /* keeps nothing between frames, so any old one may become a new one */
    bool through;                                    /* the mouse does not notice it, unless it has an im_tip */
    /* for the few that need them */
    void (*typed)(ui *u, ui_w *w, const WCHAR *s);   /* text from the keyboard, for one with `types` or one that is `editing` */
    void (*composed)(ui *u, ui_w *w, const WCHAR *s, int caret); /* unfinished IME text */
    void (*pick)(ui *u, ui_w *w, int i);             /* row i of its open drop-down list was clicked, instead of becoming its value */
    ui_rect (*field)(const ui_w *w);                 /* where its text is typed and its list drops down, if not all of it */
    void (*cell)(ui *u, ui_w *w, ui_rect c, int row, int col, int state); /* lists: draws a cell */
    void (*over)(ui *u, ui_w *w);                    /* draws what it has open on top of everything (u->over), such as a calendar */
    bool (*over_press)(ui *u, ui_w *w, float x, float y); /* a click while that is open. false: not on it, so it closes */
};

struct ui_w {
    ui_panel *p;
    const ui_kind *kind;
    int stick;
    ui_rect r;
    char text[1024], icon[32];
    char *para, *tip;          /* im_text or im_button_text, im_tip: any length */
    bool tipped;               /* im_tip was called for it in the last frame */
    ui_color color;
    bool enabled;
    const ui_rgb *colors;      /* slider track */
    int ncolors;
    double val, val2, lo, hi, step; /* val2: high end of a range, peak of a meter */
    const char *const *items, *const *tips;
    int nitems;
    bool inert, canvas;        /* custom drawings: the mouse does nothing to it; or it gets all of the mouse */
    int cursor;
    ui_draw_fn draw;
    ui_cell_fn cell;
    ui_swatch_fn swatch;
    void *ud;
    const ui_column *cols;
    int ncols, rows;
    double scroll, scroll_to; /* logical px */
    double was, was_to;       /* the same, before im_list changed them for this frame */
    float row_h;              /* im_rows: 0 for the theme's */
    bool own_h;               /* im_rows was called in the last frame */
    ui_draw_cell_fn draw_cell;
    bool *multi;              /* im_multi: one for each row */
    bool no_pick;             /* im_list without a row: nothing is selected, and val is -1 */
    int pivot, pivot_was;     /* where Shift selects from; the same before im_list moved it for this frame */
    int sort_col;
    bool sortable, sort_desc;
    const ui_node *nodes;      /* a tree is a list whose rows are the nodes in view */
    int nnodes, *map;
    bool *open;
    ui_menu *menu;
    /* text box */
    WCHAR *buf, *comp;
    int len, cap, caret, anchor, comp_caret;
    float view_x;
    edit_state undo[UNDO_MAX];
    int nundo, undo_at;
    bool typing; /* the last edit was typing, so it joins the same undo step */
    bool lines;                /* a text box with many lines */
    bool editing;              /* a table with a cell that is being typed into */
    IDWriteTextLayout *lay;    /* many lines, ready to draw: kept until the text or the width changes */
    float lay_w, lay_px;
    char *mirror;              /* the text as the app last had it, when it can be long */
    bool keys;                 /* a canvas that takes the keyboard */
    int hit, hit_row;          /* EV_PART: which small button inside it was clicked, and in which row */
    const char *const *row_icons, *const *row_tips; /* im_row_buttons */
    int nrow_icons;
    int tab_flags;             /* im_tab_buttons */
    const bool *dots;
    float foot;                /* lists: room kept free below the rows */
    void *more;                /* what only its kind has; its `freed` frees it */
    bool flow;                 /* placed with IM_BELOW or IM_RIGHT */
    uintptr_t key;             /* what such a widget is recognized by, 0 for only its place */
    const void *var;           /* what the app gave it, for im_find: never looked into */
    bool no_focus, no_wheel;   /* im_no_focus, im_no_wheel */
    bool free_arrows;          /* a text box: Up and Down are not for it */
    bool hidden, fresh;        /* not called in the last frame; made in this one */
    unsigned seen;             /* frame it was last called in */
    ui_w *next;
};

struct ui_panel {
    ui *u;
    char id[32], title[256];
    ui_rect base;        /* at the layout's base window size */
    float dw, dh;        /* size its widgets were placed for */
    int flags, stick, visible, collapsed;
    ui_rgb accent;
    ui_w *first, *last;
    unsigned seen, ran;        /* frame it was last called in, and last had its widgets called in */
    bool gone;                 /* closed because it was not called, not by the user */
    bool loose;                /* neither the layout file nor the user put it anywhere */
    bool fixed;                /* im_place says where it is */
    bool asked;                /* a dialog that was open in the last frame, */
    bool center, moved;        /* goes to the middle after this one, was moved by the user */
    ui_w *back;                /* a modal one: where the keyboard was before */
    bool back_tab;
    float lines[LINES_MAX];    /* height of each line of placed widgets, as of the last pass */
    unsigned scrolls;          /* frame in which im_scroll was last called for it */
    float scroll, content;     /* how far it is scrolled, and how tall its widgets are together: 0 while it does not scroll */
    float split;               /* im_splitter: where the bar is, for the layout file; */
    bool split_news;           /* and that file has another place for it */
    bool show;                 /* im_show: scroll until this part is in view */
    float show_from, show_to;
};

/* g: the shape. inner, outer: its outline, split into the part against other shapes and the part around the whole icon */
typedef struct icon_shape { ID2D1PathGeometry *g, *inner, *outer; bool fill, stroke, fill_cur, stroke_cur; ui_rgb fc, sc; float sw; } icon_shape;
typedef struct icon { char name[32]; icon_shape sh[24]; int n; float vb[4], line; FILETIME seen; } icon; /* seen: its file's time */
#define PATH_CAP (MAX_PATH * 4) /* UTF-8 bytes */
typedef struct kept_text kept_text; /* ui_draw.c */
typedef struct watched { char path[PATH_CAP]; FILETIME t; } watched;
bool ui_wide(const char *utf8, WCHAR *out, int cap); /* false when it does not fit */
bool ui_file_time(const char *path, FILETIME *t);

enum { EV_NONE, EV_CHANGE, EV_SORT, EV_ITEM, EV_MOUSE, EV_KEY, EV_DROP, EV_ROW, EV_CLOSE, EV_PICK,
       EV_PART,  /* a small button inside a widget: w->hit, w->hit_row */
       EV_KEYS,  /* a key or text for a canvas that takes the keyboard */
       EV_EDIT,  /* a table's cell got a new value */
       EV_TOLD }; /* something outside the window happened: what is its name, as in ui_tell */
enum { MOUSE_DOWN, MOUSE_UP, MOUSE_DRAG, MOUSE_DOUBLE, MOUSE_MIDDLE, MOUSE_WHEEL, MOUSE_RIGHT, MOUSE_PAN }; /* EV_MOUSE */
#define LATER_MAX 8
typedef struct im_job im_job;
struct im {                    /* im.c */
    void (*fn)(ui *u, void *app);
    void *app;
    double seconds;            /* im_seconds, in this frame */
    double time;               /* time no frame has had yet, while something moves or waits */
    double due;                /* how much of it im_again_in asked for, 0 for nothing */
    int did, did_col, did_mods; /* to a list's row: UI_ROW_, in which column or -1, with which keys held */
    bool did_all;              /* Ctrl+A */
    bool at, move, opened;     /* im_place or im_move was called for the next panel; the open panel is a dialog that just opened */
    ui_rect where;
    unsigned serial;
    bool busy;                 /* inside fn */
    int kind;                  /* what the user just did, */
    const void *what;          /* and to which widget or menu item */
    ui_panel *panel;
    ui_w *last;
    ui_menu *menu;
    int in;                    /* the open submenu, as in menu_item */
    int stick;
    bool off;
    float gap;
    const char *words;         /* im_button_text, for the next button, */
    char words_are[64];        /* and its start, to say that none took it: */
    int lost;                  /* how often that was */
    float pad;                 /* im_pad: around the open panel's widgets */
    bool fit_w, fit_h;         /* the open panel takes its size from its contents */
    struct im_flow {           /* where the next widget of the open panel goes */
        bool any, exact, grow_x, grow_y, below_grow;
        int line;
        float top, h, right, bottom, widest;
    } flow;
    int mouse;                 /* EV_MOUSE: what happened, and how far */
    float mouse_x, mouse_y;
    int key, key_mods;         /* EV_KEY, EV_KEYS */
    const char *typed;         /* EV_KEYS: text instead of a key */
    const char *told;          /* EV_TOLD: text that came with it */
    bool told_taken;
    bool key_taken;            /* by an im_key */
    bool closes;               /* im_closing was called at some time: the app decides */
    bool keys, drops, follow;  /* the last pass called im_key, im_dropped, im_follow_mouse */
    struct { int key, mods; } first[32]; /* those it asked for with UI_FIRST */
    int nfirst;
    const char *const *paths;  /* EV_DROP: those not asked for yet */
    int npaths;
    struct { void (*fn)(void *data); void *data; } later[LATER_MAX];
    int nlater;
    struct im_ask { char id[48], icon[32], yes[64], *text; bool open, final; unsigned answered; } confirm; /* im_confirm. answered: in which frame */
    struct ui_ask *ask;        /* a file or folder dialog to open after this frame */
    bool asking;               /* it is open */
    const char *const *picked; /* EV_PICK: the paths im_picked has not given yet */
    int npicked;
    bool more;                 /* this pass took a job's result: run another so everything shows it */
    im_job *jobs;
    bool job_limit;            /* im_jobs_wait was called: */
    double job_wait;
    double wake_t;             /* how long a wake has waited for a repaint */
    /* the only fields other threads touch */
    _Atomic(HWND) wnd;
    atomic_bool wake, news;    /* a frame is wanted now; progress was reported */
};

struct ui {
    struct im im;
    ui_theme th;
    char icon_dir[PATH_CAP];
    ui_rgb behind;             /* the color under the icon being drawn */
    float w, h, scale;         /* logical size, device pixels per logical pixel */
    float base_w, base_h, min_w, min_h;
    ui_panel *panels[48];      /* back to front */
    ui_panel *made[48];        /* in the order they were made */
    int npanels;
    ui_panel *active;
    ui_menu *menus[12];
    int nmenus;
    bool locked, dirty;
    char title[1024], taskbar[1024];
    bool maximized, focused;
    float normal_w, normal_h;  /* size while neither maximized nor fullscreen */
    bool full;                 /* fullscreen is wanted; the window follows after the frame: */
    bool full_now, retitle, resize, accepts;
    ui_place place;            /* the one asked for, or where the window was when it closed */
    bool placing, start_max;   /* it is still to be put there; to be maximized when it is first shown */
    WINDOWPLACEMENT before;    /* fullscreen: to go back to */
    LONG_PTR style;
    int press, command;        /* window button held down, window button clicked */
    uintptr_t spot; /* what is lit under the mouse, see hover_spot */

    /* input */
    float mx, my;
    ui_w *hot, *focus, *capture;
    bool focus_ring;           /* shown around the focus, once a key was used on it */
    bool by_tab;               /* focus came from the Tab key */
    int mods;
    int part;                  /* which piece of the captured widget is held */
    float grab;
    ui_w *pan;                 /* canvas with the right or middle button down on it */
    bool panning;              /* that button is down, also when the canvas has gone meanwhile */
    bool pan_middle, pan_moved;
    ui_panel *drag;
    ui_rect drag_from;
    float drag_x, drag_y;      /* where it was grabbed */
    double grab_val;           /* a knob's value then */
    ui_panel *edge_p;          /* panel whose edge is under the mouse or being dragged */
    int edge;
    struct { ui_rect r; int axis; } guide[24]; /* lines to everything the dragged panel lines up with */
    int nguides;
    ui_menu *open;             /* open menu-bar menu */
    int sub;                   /* its open submenu, as in menu_item */
    ui_w *open_w;              /* whose right-click menu it is */
    int pop_first[2];          /* rows scrolled away at the top: in the menu or drop-down, in its submenu */
    ui_w *drop;                /* or open drop-down */
    ui_w *over;                /* or a widget with something of its own open, see ui_kind.over */
    ui_panel *bar_p;           /* panel whose scroll bar is being dragged */
    float bar_grab;
    ui_menu *popups[12];
    int npopups;
    float pop_x, pop_y;
    int pop_hot, pop_drag;
    bool animate;              /* im_again was called in the last frame */
    double hover_t, blink_t, watch_t, repeat_t;
    double look_t;             /* something changed next to a watched file: keep looking for this long */
    char tip[2048];
    const ui_w *tip_w;         /* the widget it belongs to */
    bool tip_on, caret_on;
    bool quit;                 /* ui_quit was called: close without asking */

    watched wtheme, wlayout, wicons, wthemes; /* the last: the folder wtheme is in */
    struct theme_file { char file[64], name[40]; FILETIME t; } themes[32]; /* those in that folder, for a menu. file: without .ini */
    int nthemes;
    bool themes_known;

    /* drawing */
    ID2D1Factory *d2d;
    IDWriteFactory5 *dw;
    IDWriteFontCollection1 *fonts;
    IDWriteFontFallback *fallback;
    IDWriteTextFormat *fmt;
    IDWriteInlineObject *dots;
    IDWriteTypography *as_typed;
    ID2D1StrokeStyle *round;   /* ui_lines */
    float fmt_px;
    kept_text *texts;               /* those drawn lately, see text_of */
    size_t text_bytes;
    unsigned text_clock;
    float text_line;           /* the line height the wrapped ones were made for */
    ID2D1RenderTarget *rt;     /* borrowed while drawing */
    ID2D1SolidColorBrush *br;
    float alpha, faded;        /* faded: what full opacity is for this widget */
    ui_picture *pictures;
    struct im_term *terms;     /* the terminals that run, see widgets/terminal.c */
    struct ui_shell *shell;    /* the tray icon and what goes with it, see ui_shell.c. NULL until asked for */
    struct kept_file *files;   /* pictures from files, see ui_pic.c */
    unsigned file_clock;
    icon **icons;
    int nicons, cap_icons;

    HWND hwnd;
    ID2D1HwndRenderTarget *hrt;
};

/* ui_draw.c */
bool ui_gfx_init(ui *u, const char *font_dir);
void ui_gfx_free(ui *u);
void ui_icons_free(ui *u);
void ui_paint(ui *u, ID2D1RenderTarget *rt); /* whole frame, between BeginDraw and EndDraw */
void ui_clip(ui *u, ui_rect r);
void ui_unclip(ui *u);
void ui_background_draw(ui *u);
IDWriteTextLayout *ui_layout(ui *u, const WCHAR *s, int n, float w); /* device px */
void ui_layout_draw(ui *u, IDWriteTextLayout *l, float x, float y, ui_rgb c);
float ui_px(const ui *u, float v);
D2D1_RECT_F ui_dev(const ui *u, ui_rect r);
void ui_brush(ui *u, ui_rgb c);
ui_rgb ui_outline_of(const ui *u, ui_rgb c, ui_rgb against); /* a lighter or darker shade of c, whichever stands out more */
/* ui_pic.c */
void ui_pictures_drop(ui *u, const void *target); /* forgets what they have on this render target */
void ui_pictures_free(ui *u);
/* widgets/terminal.c */
void ui_terms_free(ui *u);
/* ui_shell.c */
void ui_shell_free(ui *u);
void ui_shell_follow(ui *u);
void ui_shell_close(ui *u);
bool ui_shell_hidden(const ui *u);           /* im_window_show(u, false) was called and not done yet */
bool ui_shell_proc(ui *u, HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *out);
HMENU ui_tray_menu(ui *u);
void ui_tray_pick(ui *u, int id);
void ui_window_front(HWND h);
void ui_copy_window(HWND h);
bool ui_only_copy_wait(const char *name, const char *hand_over, int wait_ms);
void ui_only_copy_end(void);
bool ui_autostart_in(const WCHAR *key, const char *name, const char *args, bool on);
bool ui_autostarts_in(const WCHAR *key, const char *name);
bool ui_url_ok(const char *url);
/* widgets/confirm.c */
void ui_confirm_frame(ui *u);                /* the library's own dialog, after the app's calls */
void ui_confirm_free(ui *u);
/* ui_dialog.c */
typedef struct ui_ask ui_ask;
bool ui_to_clipboard(ui *u, const WCHAR *s, size_t n);
WCHAR *ui_from_clipboard(ui *u);            /* its text, or NULL. Caller frees */
void ui_ask_run(ui *u);                      /* opens the dialog the frame asked for, and waits for it */
void ui_ask_free(ui *u);
void ui_ask_start(const WCHAR *start, bool save, WCHAR **folder, WCHAR **name);
int ui_kinds(WCHAR *s, WCHAR **out, int max); /* "Pictures|*.png|All|*.*" cut apart where it is: out gets name, spec, name, spec. How many pairs */
void ui_picked(ui *u, const char *id, const char *const *paths, int n); /* the user chose these */
/* im.c */
ui *im_ready(const char *title, float w, float h, void (*frame)(ui *u, void *app), void *app); /* im_run up to the window */
bool ui_first(const ui *u, int vk, int mods); /* an im_key wants it before a terminal gets it */
bool ui_shortcut(ui *u, int vk, int mods);   /* offers a key to the app's im_key calls. True: taken */
void ui_mouse_event(ui_w *w, int what, float x, float y);
void ui_later_run(ui *u);
bool ui_jobs_end(ui *u);                     /* stops and waits for every job. False: one still runs, see im_jobs_wait */
bool ui_jobs_free(ui *u);
void ui_terms_read(ui *u);                   /* widgets/terminal.c: what the programs wrote goes on their screens */
void ui_frame_now(ui *u);                    /* runs the app's frame function, if it has one */
void ui_event(ui *u, int kind, const void *what); /* the user changed this widget or picked this menu item */
void ui_keys_event(ui_w *w, int vk, int mods, const char *text); /* for a canvas that takes the keyboard */
void ui_tell(ui *u, const char *what, const char *text); /* a frame in which ui_told(u, what) is true once. text: NULL or what came with it */
bool ui_told(ui *u, const char *what, const char **text);
static inline bool ui_types(const ui_w *w) { return w && (w->kind->types || w->editing); }
/* ui.c */
double ui_next_tick(const ui *u);            /* seconds until ui_tick has something to do, below 0 when it has not */
bool ui_list_moving(const ui *u);
bool ui_copy(char *to, size_t cap, const char *s); /* as much as fits, cut between characters. True if that changed `to` */
ui_w *ui_add(ui_panel *p, ui_w *after, const ui_kind *kind, ui_rect r); /* after NULL: first */
ui_panel *ui_panel_add(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent);
float ui_title_h(const ui_panel *p);
void ui_place_loose(ui *u);
void ui_panel_show(ui_panel *p, bool show);
void ui_panel_put(ui_panel *p, ui_rect r);   /* as if the user had dragged it there */
ui_panel *ui_modal(const ui *u);             /* the open dialog that keeps input from everything else, or NULL */
void ui_drop_open(ui *u, ui_w *w);           /* a drop-down's list */
void ui_release(ui *u);                      /* ends whatever the mouse and menus are in the middle of */
void ui_focus(ui_w *w, int bytes);
void ui_focus_none(ui *u);
ui_menu *ui_menu_add(ui *u, const char *title);
ui_menu *ui_menu_popup(ui *u);               /* not in the menu bar */
ui_rect ui_panel_rect(const ui_panel *p);
ui_rect ui_w_rect(const ui_w *w);
ui_rect ui_field(const ui_w *w);             /* the part of it that text is typed into, or a list drops down from */
ui_rect ui_panel_body(const ui_panel *p);    /* without its title */
ui_rect ui_panel_thumb(const ui_panel *p);   /* of its scroll bar; no height when everything fits */
void ui_panel_scroll_to(ui_panel *p, float y);
void ui_reveal(const ui_w *w);               /* scrolls its panel until it is in view */
bool ui_in(ui_rect r, float x, float y);
float ui_bar_h(const ui *u);
float ui_frame_w(const ui *u);
void ui_drag_end(ui *u);
void ui_frame_done(ui *u);                   /* menus, hover text and the title bar follow what the frame changed */
typedef struct pop_view { ui_rect r; int rows, shown, first; } pop_view;
pop_view ui_pop_view(ui *u, int in);         /* a menu taller than the window shows a part of its rows */
ui_rect ui_pop_rect(ui *u, int in);          /* 0: the menu or drop-down, else that submenu */
int ui_pop_sub(const ui *u);                 /* the submenu that is open, 0 for none */
bool ui_pop_in(const ui *u, int i, int in);  /* whether item i is in that one */
float ui_pop_row_h(const ui *u);
int ui_pop_count(ui *u);
ui_rect ui_title_button(const ui_panel *p, int i); /* 0 collapse, 1 close */
void ui_layout_load(ui *u, ui_panel *only); /* only: just this panel, NULL for all and the window size */
void ui_watch_file(watched *w, const char *path);
bool ui_file_changed(watched *w);
void ui_themes_find(ui *u);                  /* fills in u->themes, unless nothing changed */
void ui_themes_look(ui *u);                  /* whether something did */
const char *ui_theme_path(const ui *u, const char *name, char *buf, size_t cap); /* in the folder of the one in use */
char *ui_read_file(const char *path, size_t *len);
/* widgets/textbox.c */
void ui_set_text(ui_w *w, const char *text);
ui_rect ui_caret_rect(ui *u, ui_w *w);     /* where its caret is in the window, IME text included */
/* widgets/list.c, for trees too */
extern const ui_kind ui_kind_list;
void ui_set_value(ui_w *w, double v);        /* selects this row and shows it */
void ui_list_limit(ui_w *w);                 /* after its rows became fewer */
void ui_list_rows(ui_w *w, int rows);        /* new contents: back to the top, first row selected */
ui_rect ui_list_body(const ui_w *w);
float ui_list_max(const ui_w *w);
float ui_row_h(const ui_w *w);
void ui_list_show(ui_w *w, int row, double room); /* scrolls just far enough, with this much around it */
bool ui_list_at(const ui_w *w, float x, float y, int *row, int *col); /* false outside of its rows */
ui_rect ui_list_thumb(const ui_w *w);
ui_rect ui_list_col(const ui_w *w, int i); /* its title cell */
#endif
