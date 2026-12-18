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
    X(font_size, 18, 8, 64) X(row_height, 20, 10, 80) X(title_height, 18, 10, 64) X(line, 1, 1, 6) \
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
ui *ui_create(const char *font_dir, const char *icon_dir);
void ui_destroy(ui *u);
ui_theme *ui_get_theme(ui *u);
void ui_use_theme_file(ui *u, const char *path);  /* loads now, then watches it */
void ui_use_layout_file(ui *u, const char *path); /* call after im_start, which makes the panels */
bool ui_save_layout(ui *u);
bool ui_save_theme(ui *u);
void ui_set_locked(ui *u, bool locked);
void ui_changed(ui *u); /* something visible changed: redraw */
void ui_set_title(ui *u, const char *title); /* also gives the app its own title bar, border and window buttons */
int ui_run(ui *u);
/* Draws one frame into a PNG without a window. */
bool ui_shot(ui *u, const char *path, int device_w, int device_h, float scale);
/* Opens the window, scrolls the longest list for n frames without vsync; milliseconds per frame. */
bool ui_bench(ui *u, int n, double *avg, double *worst);

/* ---- used by im.h ---- */
enum { UI_STICK_RIGHT = 1, UI_STICK_BOTTOM = 2, UI_GROW_X = 4, UI_GROW_Y = 8 };
enum { UI_TITLE_BUTTONS = 1, UI_NO_TITLE = 2 };
typedef void (*ui_draw_fn)(ui *u, ui_rect r, void *ud);
typedef void (*ui_cell_fn)(int row, int col, char *buf, size_t cap, void *ud);
typedef bool (*ui_swatch_fn)(int row, ui_rgb *out, void *ud);
typedef struct ui_column { const char *title; float width; /* 0 takes the rest */ bool right; } ui_column;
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
void ui_circle(ui *u, float cx, float cy, float radius, ui_rgb fill, ui_rgb line);
void ui_icon(ui *u, const char *name, ui_rect r);

/* ---- input, what the OS window feeds in; tests call these directly ---- */
enum { UI_SHIFT = 1, UI_CTRL = 2 };
void ui_resize(ui *u, float w, float h);
void ui_mouse_move(ui *u, float x, float y);
void ui_mouse_down(ui *u, float x, float y, int clicks, int mods);
void ui_mouse_up(ui *u, float x, float y);
void ui_mouse_right(ui *u, float x, float y);
void ui_wheel(ui *u, float notches);
bool ui_key(ui *u, int vk, int mods);
void ui_type(ui *u, const wchar_t *s);               /* committed text */
void ui_compose(ui *u, const wchar_t *s, int caret); /* unfinished IME text, "" to end */
void ui_tick(ui *u, double seconds);                 /* caret, tooltips, scrolling, file watching */
ui_rect ui_where(const ui_w *w);                     /* position inside the main window */
double ui_value(const ui_w *w);                      /* what it shows: number, choice, row, 0 or 1 */
size_t ui_get_text(const ui_w *w, char *buf, size_t cap);
bool ui_guide(const ui *u, int i, ui_rect *out);     /* the i-th alignment line on screen */

/* ---- the app's own title bar and border, for the OS window ---- */
enum { UI_NO_COMMAND, UI_MINIMIZE, UI_MAXIMIZE, UI_CLOSE };
enum { UI_EDGE_L = 1, UI_EDGE_R = 2, UI_EDGE_T = 4, UI_EDGE_B = 8, UI_CAPTION = 16 };
int ui_command(ui *u);                          /* the window button clicked since the last call */
ui_rect ui_window_button(const ui *u, int cmd);
int ui_frame_hit(ui *u, float x, float y);      /* edges to resize the app by, or UI_CAPTION to move it */
enum { UI_ARROW, UI_IBEAM, UI_SIZE_WE, UI_SIZE_NS, UI_SIZE_NWSE, UI_SIZE_NESW };
int ui_cursor(const ui *u);

#ifdef __cplusplus
}
#endif
#endif
