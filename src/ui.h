/*
 * ui.h - the base of hina-imui: pure C17, Win32 + Direct2D + DirectWrite.
 *
 * This is the base: app, theme, files, custom drawing, input. Panels, widgets and menus are in im.h, which apps include.
 * One OS window (ui_run) holds panels; panels hold widgets, which keep their cursor, scrolling and so on between frames.
 * The look comes from a theme file, panel positions from a layout file, icons from SVG files,
 * and all three reload when they change on disk.
 *
 * Units: every coordinate is a logical pixel at 100% scaling. Drawing snaps to whole device
 * pixels, so straight edges stay sharp at 125% or 150%.
 * Text and file paths are UTF-8. Everything here belongs to the GUI thread; im.h has jobs for work on other threads.
 */
#ifndef HINA_IMUI_UI_H
#define HINA_IMUI_UI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ui ui;
typedef struct ui_w ui_w;
typedef uint32_t ui_rgb; /* 0xRRGGBB */

typedef struct ui_rect { float x, y, w, h; } ui_rect;

/* ---- theme ---- */
#define UI_COLORS(X) \
    X(background) X(window) X(field) X(title) X(outline) X(edge) X(text) X(text_dim) X(text_key) \
    X(active) X(active_text) X(select) X(select_text) X(hover) X(good) X(tag) X(tag_text) \
    X(star) X(star_alt) X(texture) X(guide) X(icon_light) X(icon_dark) \
    X(red) X(orange) X(yellow) X(green) X(cyan) X(blue) X(violet) /* the rainbow, loud to quiet */
#define UI_SIZES(X) \
    X(font_size, 11, 8, 64) X(row_height, 20, 10, 80) X(title_height, 18, 10, 64) X(line, 1, 1, 6) \
    X(icon_shade, 70, 0, 100) X(rainbow_steps, 10, 0, 64) X(grid, 6, 1, 64) X(gap, 24, 0, 64) X(frame, 5, 0, 24) X(button, 32, 16, 96) X(icon, 24, 8, 96) X(scrollbar, 14, 8, 40) X(shadow, 0, 0, 16)

typedef enum ui_color {
#define X(n) UI_##n,
    UI_COLORS(X)
#undef X
    UI_COLOR_COUNT
} ui_color;

typedef enum ui_background { UI_BG_STARS, UI_BG_RAINBOW, UI_BG_CONSTELLATIONS, UI_BG_GRID, UI_BG_HORIZON,
                             UI_BG_PLAIN, UI_BG_COUNT } ui_background;
typedef enum ui_text_mode { UI_TEXT_AUTO, UI_TEXT_SHARP, UI_TEXT_SMOOTH } ui_text_mode;

typedef struct ui_theme {
    ui_rgb c[UI_COLOR_COUNT];
#define X(n, d, lo, hi) float n;
    UI_SIZES(X)
#undef X
    ui_text_mode text_mode;
    ui_background background;
    float brightness; /* 0..100 */
} ui_theme;

extern const char *const ui_color_names[UI_COLOR_COUNT];
extern const char *const ui_background_names[UI_BG_COUNT];
void ui_theme_default(ui_theme *t);
/* Unknown keys and bad values are skipped, so a half-typed file never breaks the running app. */
int ui_theme_parse(ui_theme *t, const char *text); /* returns the number of values applied */
bool ui_theme_load(ui_theme *t, const char *path);
bool ui_theme_save(const ui_theme *t, const char *path); /* rewrites values, keeps comments and order */
bool ui_parse_hex(const char *s, ui_rgb *out);
void ui_rgb_to_hsl(ui_rgb c, float hsl[3]); /* h 0..360, s and l 0..100 */
ui_rgb ui_hsl_to_rgb(const float hsl[3]);

/* ---- app ---- */
/* Full path of a file next to the program, as in ui_beside_exe("ui/fonts", buf, sizeof buf). Returns buf. */
const char *ui_beside_exe(const char *name, char *buf, size_t cap);
ui *ui_create(const char *font_dir, const char *icon_dir); /* NULL: the fonts are not there */
void ui_destroy(ui *u);
ui_theme *ui_get_theme(ui *u);
void ui_use_theme_file(ui *u, const char *path);  /* loads now, then watches it. What is not in the file is as in the dark theme */
void ui_use_theme(ui *u, const char *name);       /* "dark", "tan" or your own: ui/themes/<name>.ini next to the exe */
const char *ui_used_theme(const ui *u);           /* the name of the one in use, as ui_use_theme takes it: to remember it */
void ui_use_layout_file(ui *u, const char *path); /* call after im_start, which makes the panels */
bool ui_save_layout(ui *u);
bool ui_save_theme(ui *u);
void ui_set_locked(ui *u, bool locked);
void ui_changed(ui *u); /* something visible changed: redraw */
float ui_scale(const ui *u); /* the display's: device pixels for each logical one, 1.5 at 150%. To make a picture as sharp as the screen */
void ui_set_title(ui *u, const char *title); /* also gives the app its own title bar, border and window buttons */
int ui_run(ui *u);

/* ---- the window: any time, also inside the frame function ----
 * Its icon is the exe's own: the first one in its resources. */
void ui_set_taskbar_title(ui *u, const char *title); /* if it should differ from the one in the window; NULL: the same */
void ui_set_size(ui *u, float w, float h, float min_w, float min_h); /* at the start: after ui_use_layout_file */
void ui_get_size(const ui *u, float *w, float *h);   /* its size while neither maximized nor fullscreen */
/* Where it is, to remember until the next start. Give it back before ui_run, after ui_set_size: it opens there, maximized if
 * it was. If no monitor is there any more, only the size counts. False: there has been no window, so nothing to save. */
typedef struct ui_place { int x, y; float w, h; bool maximized; } ui_place; /* x, y: of the screen, where it is while not maximized */
bool ui_get_place(const ui *u, ui_place *p);         /* also right after ui_run */
void ui_set_place(ui *u, const ui_place *p);
ui_rect ui_body(const ui *u);                         /* the room for panels: without title bar, menus and border */
bool ui_is_maximized(const ui *u);                   /* in fullscreen: whether it was before */
void ui_set_fullscreen(ui *u, bool on);              /* without title bar and menus. Off: exactly as it was */
bool ui_is_fullscreen(const ui *u);
void ui_quit(ui *u);                                 /* closes the window, so ui_run returns. Does not ask im_closing */
void *ui_window(const ui *u);                        /* its HWND, for what only Windows can do. NULL while there is none.
                                                      * ui_run shows it after the first frame, and undoes a ShowWindow before that */

/* ---- for tests and pictures of the app ---- */
/* Draws one frame into a PNG without a window. path NULL: draws it all the same and keeps nothing, to measure how long
 * that takes, or for a test: im_custom's and im_canvas's draw functions run here, and not in ui_tick. */
bool ui_shot(ui *u, const char *path, int device_w, int device_h, float scale);
/* Opens the window, scrolls the longest list for n frames without vsync; milliseconds per frame. */
bool ui_bench(ui *u, int n, double *avg, double *worst);

/* ---- used by im.h ---- */
enum { UI_STICK_RIGHT = 1, UI_STICK_BOTTOM = 2, UI_GROW_X = 4, UI_GROW_Y = 8 };
enum { UI_TITLE_BUTTONS = 1, UI_NO_TITLE = 2,
       UI_MODAL = 4 }; /* only in im_dialog: nothing else in the window reacts until it is closed */
enum { UI_ROW_NONE, UI_ROW_CLICK, UI_ROW_DOUBLE, UI_ROW_RIGHT, UI_ROW_KEY, UI_ROW_ENTER }; /* what im_row returns */
typedef void (*ui_draw_fn)(ui *u, ui_rect r, void *ud);
typedef void (*ui_cell_fn)(int row, int col, char *buf, size_t cap, void *ud);
enum { UI_SELECTED = 1, UI_HOVERED = 2 }; /* state: write with UI_select_text on a selected row */
typedef void (*ui_draw_cell_fn)(ui *u, ui_rect r, int row, int col, int state, void *ud);
typedef bool (*ui_swatch_fn)(int row, ui_rgb *out, void *ud);
typedef struct ui_column { const char *title; float width; /* 0 takes the rest, negative hides it */ bool right; } ui_column;
typedef struct ui_node { const char *name; int depth; const char *icon; } ui_node; /* children follow their parent */

/* ---- drawing, for custom widgets ---- */
ui_rgb ui_rgb_of(ui *u, ui_color c);
ui_rgb ui_mix(ui_rgb a, ui_rgb b, float t);
ui_rgb ui_heat(ui *u, float level); /* the theme's rainbow: 0 quiet (violet) to 1 loud (red) */
void ui_fill(ui *u, ui_rect r, ui_rgb c);
void ui_frame(ui *u, ui_rect r, ui_rgb c);
void ui_rule(ui *u, float x0, float y0, float x1, float y1, float width, ui_rgb c); /* smooth line */
enum { UI_LEFT, UI_CENTER, UI_RIGHT };
void ui_text(ui *u, ui_rect r, const char *s, ui_rgb c, int align);
float ui_text_width(ui *u, const char *s);
void ui_text_wrapped(ui *u, ui_rect r, const char *s, ui_rgb c); /* in lines as wide as r, from its top. Any length */
float ui_text_height(ui *u, const char *s, float w);             /* of that: one row_height for each line */
void ui_circle(ui *u, float cx, float cy, float radius, ui_rgb fill, ui_rgb line);
void ui_ring(ui *u, float cx, float cy, float radius, float width, ui_rgb c); /* only the line */
void ui_dashes(ui *u, float x0, float y0, float x1, float y1, float width, float dash, ui_rgb c); /* ui_rule in pieces, as far apart as they are long */
typedef struct ui_point { float x, y; } ui_point;
void ui_polygon(ui *u, const ui_point *p, int n, ui_rgb c);      /* filled, any shape */
/* A line through these points, its ends and corners round, however thick. closed: back to the first one, as around ui_polygon. */
void ui_lines(ui *u, const ui_point *p, int n, bool closed, float width, ui_rgb c);
void ui_icon(ui *u, const char *name, ui_rect r);
void ui_opacity(ui *u, float a); /* 0..1, for what this widget draws from here on */

/* ---- pictures, also for custom widgets ---- */
typedef struct ui_picture ui_picture;
ui_picture *ui_picture_new(ui *u);      /* ui_destroy frees those that are left */
void ui_picture_free(ui_picture *p);
/* Rows of blue, green, red, alpha bytes from the top left, colors not multiplied by alpha. Any size. The pixels stay yours
 * and are read while drawing: keep them until you set others or NULL. Before you change or free them, set NULL. This asks
 * for another repaint, so not from a draw function: there it would never end. */
void ui_picture_set(ui_picture *p, const uint8_t *bgra, int w, int h, bool alpha);
typedef struct ui_pose {
    float cx, cy, zoom;                 /* where its center is, and the size of one of its pixels. zoom 0: fits in r */
    int turns;                          /* quarter turns, clockwise */
    bool flip_h, flip_v;                /* as seen on screen, after turning */
    bool sharp;                         /* hard pixel edges instead of smooth scaling */
} ui_pose;
void ui_draw_picture(ui *u, ui_rect r, ui_picture *p, const ui_pose *pose); /* only inside r. pose NULL: fits in r */
/* From a file: PNG, JPEG, GIF, BMP, TIFF, and what Windows has a codec for (HEIC, WebP). Photos come upright. NULL: it could
 * not be read. Reading a large photo takes a moment: in an im_job you may not call this, so there use a decoder of your own. */
ui_picture *ui_picture_load(ui *u, const char *path);
void ui_picture_size(const ui_picture *p, int *w, int *h);
/* Or just draw the file: it is read the first time and kept, the latest 48 pictures. A file that changes is read again. */
void ui_draw_picture_file(ui *u, ui_rect r, const char *path, const ui_pose *pose);
bool ui_picture_file_size(ui *u, const char *path, int *w, int *h); /* false: it cannot be read */

/* ---- input, what the OS window feeds in; tests call these directly ---- */
enum { UI_SHIFT = 1, UI_CTRL = 2, UI_ALT = 4,
       UI_REPEAT = 8, /* the key is being held down. In im_key: that counts too */
       UI_ANY = 16,   /* only in im_key: Shift and Ctrl may be held as well. Alt never: Alt+F4 is not F4 */
       UI_FIRST = 32 }; /* only in im_key: also while a terminal, or a canvas with im_canvas_keys, has the keyboard */
/* Keys have the numbers of Windows' VK_ names, and letters and digits are just 'A' and '1'. */
enum { UI_KEY_BACKSPACE = 8, UI_KEY_TAB = 9, UI_KEY_ENTER = 13, UI_KEY_ESCAPE = 27, UI_KEY_SPACE = 32, UI_KEY_PAGE_UP, UI_KEY_PAGE_DOWN,
       UI_KEY_END, UI_KEY_HOME, UI_KEY_LEFT, UI_KEY_UP, UI_KEY_RIGHT, UI_KEY_DOWN, UI_KEY_DELETE = 46, UI_KEY_F1 = 112 /* + 1: F2 */ };
void ui_resize(ui *u, float w, float h);
void ui_mouse_move(ui *u, float x, float y);
void ui_mouse_down(ui *u, float x, float y, int clicks, int mods);
void ui_mouse_up(ui *u, float x, float y);
void ui_mouse_right(ui *u, float x, float y);
void ui_mouse_middle(ui *u, float x, float y);
void ui_pan_start(ui *u, float x, float y, bool middle); /* the right or middle button goes down */
bool ui_pan_end(ui *u, float x, float y, bool middle);   /* false: it did not move, so call ui_mouse_right for a click */
void ui_wheel(ui *u, float notches);                 /* where the mouse was last moved to */
void ui_set_mods(ui *u, int mods);                   /* Shift, Ctrl and Alt, for mouse moves and the wheel */
void ui_drop(ui *u, const char *const *paths, int n);
bool ui_key(ui *u, int vk, int mods);
void ui_type(ui *u, const wchar_t *s);               /* committed text */
bool ui_close(ui *u);                                /* the window's close button. False: the app was asked, and decides */
void ui_compose(ui *u, const wchar_t *s, int caret); /* unfinished IME text, "" to end */
void ui_tick(ui *u, double seconds);                 /* caret, tooltips, scrolling, file watching. After im_wake it runs a frame
                                                      * once more than 0.1 s have gone by: in a test, tick 0.2 */
ui_rect ui_where(const ui_w *w);                     /* position inside the main window */
double ui_value(const ui_w *w);                      /* what it shows: number, choice, row, 0 or 1 */
size_t ui_get_text(const ui_w *w, char *buf, size_t cap); /* returns the bytes put in buf: a long text is cut */
bool ui_guide(const ui *u, int i, ui_rect *out);     /* the i-th alignment line on screen */

/* ---- the app's own title bar and border, for the OS window ---- */
enum { UI_NO_COMMAND, UI_MINIMIZE, UI_MAXIMIZE, UI_CLOSE };
enum { UI_EDGE_L = 1, UI_EDGE_R = 2, UI_EDGE_T = 4, UI_EDGE_B = 8, UI_CAPTION = 16 };
int ui_command(ui *u);                          /* the window button clicked since the last call */
ui_rect ui_window_button(const ui *u, int cmd);
int ui_frame_hit(ui *u, float x, float y);      /* edges to resize the app by, or UI_CAPTION to move it */
enum { UI_ARROW, UI_IBEAM, UI_SIZE_WE, UI_SIZE_NS, UI_SIZE_NWSE, UI_SIZE_NESW, UI_MOVE, UI_HAND, UI_CROSS };
int ui_cursor(const ui *u);

#ifdef __cplusplus
}
#endif
#endif
