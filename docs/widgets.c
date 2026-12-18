/*
 * The examples in widgets.md. This draws their pictures, and the tests check that the code on that page is the code here.
 * build.bat docs draws the pictures again.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <math.h>

#include "im.h"
#include "ui_int.h" /* only for taking the pictures: an app needs just im.h */

typedef struct app {
    int plays, tool, model, stars, tab, tag, row, folder, column, color;
    bool loop, autosave, waveform, descending, renaming, unsaved, asking, selected[5], loved[5];
    int count;
    double volume, shortest, longest, bass, results, hue, done, level, position;
    char search[64], name[64], new_name[64];
    ui_picture *photo;
    float pan_x, pan_y, zoom;
    double left;
} app;

static void play(app *a) { a->plays++; }
static void save(app *a) { a->plays = 0; }
static void count_selected(app *a) {
    a->count = 0;
    for (int i = 0; i < 5; i++) a->count += a->selected[i];
}
static void open_file(app *a, const char *path) { snprintf(a->search, sizeof a->search, "%s", path); }

/* ---- buttons and choices ---- */
static void icon_button(ui *u, app *a) {
    if (im_icon_button(u, IM_BELOW, "play", "Play")) play(a);
    if (im_icon_button(u, IM_RIGHT, "trash", "Delete")) a->plays = 0;
}
static void toggle(ui *u, app *a) {
    im_toggle(u, IM_BELOW, "loop", "Repeat", &a->loop);
    im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, a->loop ? "Repeating" : "Playing once");
}
static void checkbox(ui *u, app *a) {
    im_checkbox(u, IM_BELOW, IM_FIT, "Save automatically", &a->autosave);
    im_checkbox(u, IM_BELOW, IM_FIT, "Show the waveform", &a->waveform);
}
static void choice(ui *u, app *a) {
    static const char *const icons[] = {"brush", "line", "fill"}, *const tips[] = {"Brush", "Line", "Fill"};
    im_choice(u, IM_BELOW, icons, tips, 3, &a->tool);
}
static void dropdown(ui *u, app *a) {
    static const char *const sizes[] = {"Small model", "Medium model", "Large model"};
    im_label(u, IM_BELOW, 50, UI_text_key, "Model");
    im_dropdown(u, IM_RIGHT, IM_FILL, sizes, 3, &a->model);
}
static void tabs(ui *u, app *a) {
    static const char *const icons[] = {"search", "heart"}, *const names[] = {"Results", "Favorites"};
    im_tabs(u, IM_BELOW, IM_FILL, icons, names, 2, &a->tab);
    im_label(u, IM_BELOW, IM_FILL, UI_text, a->tab == 0 ? "12 sounds found" : "Nothing here yet");
}
static void tags(ui *u, app *a) {
    static const char *const names[] = {"bell", "metal", "station", "short", "loud", "voice"};
    im_tags(u, IM_BELOW, IM_FILL, names, 6, &a->tag);
}
static void rating(ui *u, app *a) {
    im_rating(u, IM_BELOW, &a->stars);
}

/* ---- numbers ---- */
static void slider(ui *u, app *a) {
    im_icon(u, IM_BELOW, 24, "volume");
    im_slider(u, IM_RIGHT, -36, &a->volume, 0, 100, "Volume");
    im_label(u, IM_RIGHT, 30, UI_text, "%.0f", a->volume);
}
static void range(ui *u, app *a) {
    im_label(u, IM_BELOW, IM_FILL, UI_text, "%.0f to %.0f seconds", a->shortest, a->longest);
    im_range(u, IM_BELOW, IM_FILL, &a->shortest, &a->longest, 0, 240, "Length");
}
static void number(ui *u, app *a) {
    im_label(u, IM_BELOW, 100, UI_text_key, "Max results");
    im_number(u, IM_RIGHT, 80, &a->results, 1, 500, 1);
}
static void knob(ui *u, app *a) {
    im_knob(u, IM_BELOW, 54, &a->bass, -12, 12, "Bass");
    im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "Bass %+.0f", a->bass);
}
static void color_slider(ui *u, app *a) {
    static const ui_rgb hues[] = {0xff0000, 0xffff00, 0x00ff00, 0x00ffff, 0x0000ff, 0xff00ff, 0xff0000};
    im_color_slider(u, IM_BELOW, IM_FILL, &a->hue, 0, 360, "Hue", hues, 7);
}
static void progress(ui *u, app *a) {
    im_progress(u, IM_BELOW, -46, a->done);
    im_label(u, IM_RIGHT, 40, UI_text_dim, "%.0f%%", a->done * 100);
}
static void meter(ui *u, app *a) {
    im_meter(u, IM_BELOW, IM_FILL, 16, a->level);
    im_meter(u, IM_BELOW, 16, 80, a->level);
}

/* ---- text and icons ---- */
static void label(ui *u, app *a) {
    im_label(u, IM_BELOW, IM_FILL, UI_text, "Played %d times", a->plays);
    im_label(u, IM_BELOW, IM_FILL, UI_text_dim, "A hint, less bright");
    im_label(u, IM_BELOW, IM_FILL, UI_text_key, "The name of a setting");
}
static void text(ui *u, app *a) {
    (void)a;
    im_text(u, IM_BELOW, IM_FILL, UI_text, "This goes on in the next line, as often as it has to. The panel grows with it.");
}
static void textbox(ui *u, app *a) {
    im_textbox(u, IM_BELOW, IM_FILL, a->search, sizeof a->search, "Search sounds");
}
static const char *const all_icons[] = {"open", "save", "search", "play", "pause", "stop", "record", "loop", "volume", "mute", "speed",
                                        "pitch", "clock", "heart", "broken", "brush", "line", "fill", "palette", "undo", "trash"};
static void icon_names(ui *u, app *a) {
    (void)a;
    for (int i = 0; i < 21; i++) {
        float x = 12 + 78 * (float)(i % 3), y = 12 + 28 * (float)(i / 3);
        im_icon(u, x, y, 18, all_icons[i]);
        im_label(u, x + 22, y - 1, 54, UI_text, "%s", all_icons[i]);
    }
}

/* ---- lists ---- */
static const char *const sounds[] = {"Train bell", "Station chime", "Night market", "Shop door", "Wind chime"};

static void sound_cell(int row, int column, char *text, size_t size, void *data) {
    (void)data; /* the pointer given to im_list */
    if (column == 0) snprintf(text, size, "%s", sounds[row]);
    else snprintf(text, size, "0:%02d", 4 + 9 * row);
}
static void list(ui *u, app *a) {
    static const ui_column columns[] = {{"Name", 0, false}, {"Length", 70, true}};
    im_list(u, IM_BELOW, IM_FILL, 128, columns, 2, 5, sound_cell, a, &a->row);
    if (im_row(u) == UI_ROW_DOUBLE) play(a);
}
static void list_sort(ui *u, app *a) {
    static const ui_column columns[] = {{"Name", 0, false}, {"Length", 70, true}};
    im_list(u, IM_BELOW, IM_FILL, 128, columns, 2, 5, sound_cell, a, &a->row);
    if (im_sort(u, &a->column, &a->descending)) { /* sort your data here */ }
}
static void multi(ui *u, app *a) {
    static const ui_column columns[] = {{"Name", 0, false}, {"Length", 70, true}};
    im_list(u, IM_BELOW, IM_FILL, 128, columns, 2, 5, sound_cell, a, &a->row);
    if (im_multi(u, a->selected)) count_selected(a);
    im_label(u, IM_BELOW, IM_FILL, UI_text_dim, "%d selected", a->count);
}
static void draw_sound(ui *u, ui_rect r, int row, int column, int state, void *data) {
    app *a = data;
    bool on = state & UI_SELECTED;
    ui_rgb color = ui_rgb_of(u, on ? UI_select_text : UI_text), dim = ui_rgb_of(u, on ? UI_select_text : UI_text_dim);
    if (column == 0) { /* the heart */
        if (!a->loved[row]) ui_opacity(u, 0.3f);
        ui_icon(u, "heart", (ui_rect){r.x + 6, r.y + 12, 20, 20});
        return;
    }
    ui_text(u, (ui_rect){r.x, r.y + 2, r.w - 8, 20}, sounds[row], color, UI_LEFT);
    ui_text(u, (ui_rect){r.x, r.y + 20, r.w - 8, 20}, "Recorded at the station", dim, UI_LEFT);
}
static void draw_list(ui *u, app *a) {
    static const ui_column columns[] = {{NULL, 32, false}, {NULL, 0, false}};
    im_list(u, IM_BELOW, IM_FILL, 136, columns, 2, 5, NULL, a, &a->row);
    im_rows(u, 44, draw_sound);
    if (im_row(u) && im_column(u) == 0) a->loved[a->row] = !a->loved[a->row];
    int row, column;
    if (im_hover_cell(u, &row, &column)) im_tip(u, column == 0 ? "Love it" : sounds[row]);
}
static const ui_rgb colors[] = {0xff5a5a, 0xfbde2d, 0x61ce3c, 0x4c83ff};

static void color_cell(int row, int column, char *text, size_t size, void *data) {
    (void)column, (void)data;
    snprintf(text, size, "#%06x", (unsigned)colors[row]);
}
static bool color_square(int row, ui_rgb *color, void *data) {
    (void)data;
    *color = colors[row];
    return true; /* false: no square in this row */
}
static void swatches(ui *u, app *a) {
    static const ui_column columns[] = {{NULL, 0, false}};
    im_list(u, IM_BELOW, IM_FILL, 88, columns, 1, 4, color_cell, a, &a->color);
    im_swatches(u, color_square);
}
static void tree(ui *u, app *a) {
    static const ui_node folders[] = {{"Sounds", 0, "open"}, {"Bells", 1, "open"}, {"Street", 1, "open"}, {"Recordings", 0, "record"}};
    im_tree(u, IM_BELOW, IM_FILL, 108, folders, 4, &a->folder);
}

/* ---- menus ---- */
static void popup(ui *u, app *a) {
    static const ui_column columns[] = {{"Name", 0, false}, {"Length", 70, true}};
    im_list(u, IM_BELOW, IM_FILL, 128, columns, 2, 5, sound_cell, a, &a->row);
    im_popup(u);
    if (im_item(u, "Play", "play")) play(a);
    if (im_item(u, "Love it", "heart")) a->stars = 3;
}
static void menu(ui *u, app *a) {
    im_menu(u, "Sound");
    if (im_item(u, "Play", "play")) play(a);
    if (im_tick(u, "Repeat", a->loop)) a->loop = !a->loop;
    im_menu_line(u);
    im_menu_slider(u, "Stars", &ui_get_theme(u)->brightness, 0, 100);
}

static void submenu(ui *u, app *a) {
    im_menu(u, "File");
    if (im_item(u, "Save\tCtrl+S", "save")) save(a);
    im_disabled(u, a->plays == 0);
    if (im_item(u, "Undo\tCtrl+Z", "undo")) a->plays--;
    im_menu_line(u);
    im_submenu(u, "Rate", "heart");
    if (im_item(u, "Good", NULL)) a->stars = 3;
    if (im_item(u, "Bad", NULL)) a->stars = -3;
    im_submenu_end(u);
}

/* ---- where things go ---- */
static void lines(ui *u, app *a) {
    im_label(u, IM_BELOW, 60, UI_text_key, "Volume");
    im_slider(u, IM_RIGHT, IM_FILL, &a->volume, 0, 100, NULL);
    im_gap(u, 12);
    im_label(u, IM_BELOW, 60, UI_text_key, "Find");
    im_textbox(u, IM_RIGHT, -38, a->search, sizeof a->search, "Name");
    im_icon_button(u, IM_RIGHT, "search", "Search");
}
static void exact(ui *u, app *a) {
    im_knob(u, 12, 12, 54, &a->bass, -12, 12, "Bass");
    im_icon_button(u, 84, 12, "play", "Play");
    im_stick(u, UI_GROW_X);
    im_slider(u, 84, 50, 156, &a->volume, 0, 100, "Volume");
}
static void disabled(ui *u, app *a) {
    im_disabled(u, a->plays == 0);
    if (im_icon_button(u, IM_BELOW, "undo", "Undo")) a->plays--;
    im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "Nothing to undo");
}

static void button_text(ui *u, app *a) {
    im_button_text(u, "Play all 14");
    if (im_icon_button(u, IM_BELOW, "play", "Plays every sound in the list")) play(a);
}
static void tip(ui *u, app *a) {
    im_checkbox(u, IM_BELOW, IM_FIT, "Keep the originals", &a->autosave);
    im_tip(u, "Moves the old files into a folder of their own, so you can go back. Needs twice the space.");
}

/* ---- drawing your own ---- */
static void draw_wave(ui *u, ui_rect r, void *data) {
    app *a = data;
    ui_fill(u, r, ui_rgb_of(u, UI_field));
    for (int i = 0; i < (int)r.w / 4; i++) {
        float loud = (float)((i * 37 + i * i * 11) % 100) / 100, h = 4 + loud * (r.h - 8);
        bool played = (double)i * 4 < a->position * (double)r.w;
        ui_fill(u, (ui_rect){r.x + (float)i * 4, r.y + (r.h - h) / 2, 3, h}, played ? ui_heat(u, loud) : ui_rgb_of(u, UI_outline));
    }
}
static void custom(ui *u, app *a) {
    im_custom(u, IM_BELOW, IM_FILL, 50, draw_wave, a, &a->position);
}
static void load_photo(ui *u, app *a, const uint8_t *pixels) {
    a->photo = ui_picture_new(u); /* once */
    ui_picture_set(a->photo, pixels, 120, 68, false);
}
static void draw_photo(ui *u, ui_rect r, void *data) {
    app *a = data;
    ui_draw_picture(u, r, a->photo, NULL); /* as large as fits */
}
static void photo(ui *u, app *a) {
    im_custom(u, IM_BELOW, IM_FILL, 120, draw_photo, a, NULL);
}
static void draw_zoomed(ui *u, ui_rect r, void *data) {
    app *a = data;
    ui_pose pose = {.cx = r.x + r.w / 2 + a->pan_x, .cy = r.y + r.h / 2 + a->pan_y, .zoom = a->zoom, .sharp = true};
    ui_draw_picture(u, r, a->photo, &pose);
}
static void canvas(ui *u, app *a) {
    im_mouse m;
    if (im_canvas(u, IM_BELOW, IM_FILL, 120, draw_zoomed, a, &m)) {
        a->pan_x += m.drag_x, a->pan_y += m.drag_y;
        a->zoom *= powf(1.2f, m.wheel);
        if (m.double_click) a->pan_x = a->pan_y = 0, a->zoom = 2;
    }
    im_cursor(u, m.held ? UI_MOVE : UI_HAND);
}
static void dialog(ui *u, app *a) {
    if (im_icon_button(u, IM_BELOW, "brush", "Rename")) a->renaming = true;
    im_label(u, IM_RIGHT, IM_FILL, UI_text, "%s", a->name);

    if (im_dialog(u, "rename", "Rename", 216, 0, UI_MODAL, 0xfbde2d, &a->renaming)) {
        im_textbox(u, IM_BELOW, IM_FILL, a->new_name, sizeof a->new_name, "New name");
        if (im_opened(u)) im_focus(u, -1);
        bool ok = im_key(u, UI_KEY_ENTER, 0);
        ok |= im_icon_button(u, IM_BELOW, "save", "Rename (Enter)");
        if (ok) snprintf(a->name, sizeof a->name, "%s", a->new_name), a->renaming = false;
    }
}
static void closing(ui *u, app *a) {
    if (im_closing(u)) {
        if (a->unsaved) a->asking = true;
        else ui_quit(u);
    }
    if (im_dialog(u, "quit", "Quit", 240, 0, UI_MODAL, 0xff5a5a, &a->asking)) {
        im_text(u, IM_BELOW, IM_FILL, UI_text, "Some changes are not saved yet. Quit anyway?");
        if (im_icon_button(u, IM_BELOW, "trash", "Quit without saving")) ui_quit(u);
        if (im_icon_button(u, IM_RIGHT, "save", "Save and quit")) save(a), ui_quit(u);
    }
}
static void placed(ui *u, app *a) {
    ui_rect left = ui_body(u), right = left;
    left.w = 96, right.x += left.w, right.w -= left.w;

    im_place(u, left);
    if (im_panel(u, "tools", "", 0, 0, UI_NO_TITLE, 0)) {
        if (im_icon_button(u, IM_BELOW, "play", "Play")) play(a);
    }
    im_place(u, right);
    if (im_panel(u, "sound", "", 0, 0, UI_NO_TITLE, 0)) {
        im_label(u, IM_BELOW, IM_FILL, UI_text, "%s", a->name);
        im_progress(u, IM_BELOW, IM_FILL, a->done);
    }
}
static void slideshow(ui *u, app *a, double seconds) {
    a->left -= seconds;
    if (a->left <= 0) a->row++, a->left = 5;
    im_again_in(u, a->left);
}
static void shortcuts(ui *u, app *a) {
    if (im_key(u, 'S', UI_CTRL)) save(a);
    if (im_key(u, UI_KEY_SPACE, 0)) play(a);
    if (im_key(u, UI_KEY_RIGHT, UI_REPEAT)) a->row++;
}
static void files(ui *u, app *a) {
    for (const char *path; (path = im_dropped(u));) open_file(a, path);
}

/* ---- the pictures ---- */
static uint8_t sunset[120 * 68 * 4];
static void paint_sunset(void) {
    for (int y = 0; y < 68; y++)
        for (int x = 0; x < 120; x++) {
            uint8_t *p = sunset + (y * 120 + x) * 4;
            int dx = x - 60, dy = y - 38;
            bool sun = dx * dx + dy * dy < 400 && (y < 38 || y % 4 > 1), sea = y >= 46;
            ui_rgb c = sun ? ui_mix(0xfbde2d, 0xff1493, (float)(y - 18) / 40) : ui_mix(0x281339, 0xff5a5a, (float)y / 60);
            if (sea && !(sun && (x + y) % 3)) c = ui_mix(0x4c83ff, 0x281339, (float)(y - 46) / 22);
            p[0] = (uint8_t)c, p[1] = (uint8_t)(c >> 8), p[2] = (uint8_t)(c >> 16), p[3] = 255;
        }
}
static float mid_x(const ui_w *w) { return ui_where(w).x + ui_where(w).w / 2; }
static float mid_y(const ui_w *w) { return ui_where(w).y + ui_where(w).h / 2; }
static void point(ui *u, ui_w *w) { ui_mouse_move(u, mid_x(w), mid_y(w)), ui_tick(u, 0.5); }
static void press(ui *u, ui_w *w) { ui_mouse_down(u, mid_x(w), mid_y(w), 1, 0), ui_mouse_up(u, mid_x(w), mid_y(w)); }
static void right_press(ui *u, ui_w *w) { ui_mouse_move(u, mid_x(w) - 60, mid_y(w) - 20), ui_mouse_right(u, mid_x(w) - 60, mid_y(w) - 20); }
static void open_menu(ui *u, ui_w *w) {
    (void)w;
    ui_rect r = u->menus[0]->bar;
    ui_mouse_down(u, r.x + r.w / 2, r.y + r.h / 2, 1, 0), ui_mouse_up(u, r.x + r.w / 2, r.y + r.h / 2);
}
static void open_submenu(ui *u, ui_w *w) {
    open_menu(u, w);
    ui_key(u, UI_KEY_UP, 0), ui_key(u, UI_KEY_RIGHT, 0);
}
static const struct example {
    const char *name, *title;
    void (*draw)(ui *u, app *a);
    ui_rgb accent;
    void (*act)(ui *u, ui_w *last); /* what the mouse does before the picture */
    float more;                     /* room below the panel */
} examples[] = {
    {"icon_button", "Icon button", icon_button, 0x61ce3c, point, 24},
    {"toggle", "Toggle", toggle, 0x61ce3c, NULL, 0},
    {"checkbox", "Checkbox", checkbox, 0x61ce3c, NULL, 0},
    {"choice", "Choice", choice, 0x61ce3c, NULL, 0},
    {"dropdown", "Drop-down", dropdown, 0x61ce3c, press, 64},
    {"tabs", "Tabs", tabs, 0x61ce3c, NULL, 0},
    {"tags", "Tags", tags, 0x61ce3c, NULL, 0},
    {"rating", "Rating", rating, 0x61ce3c, NULL, 0},
    {"slider", "Slider", slider, 0xfbde2d, NULL, 0},
    {"range", "Range", range, 0xfbde2d, NULL, 0},
    {"number", "Number", number, 0xfbde2d, NULL, 0},
    {"knob", "Knob", knob, 0xfbde2d, NULL, 0},
    {"color_slider", "Color slider", color_slider, 0xfbde2d, NULL, 0},
    {"progress", "Progress", progress, 0xfbde2d, NULL, 0},
    {"meter", "Meter", meter, 0xfbde2d, NULL, 0},
    {"label", "Label", label, 0x96cbfe, NULL, 0},
    {"text", "Long text", text, 0x96cbfe, NULL, 0},
    {"textbox", "Text box", textbox, 0x96cbfe, press, 0},
    {"icons", "Icons", icon_names, 0x96cbfe, NULL, 0},
    {"list", "List", list, 0xff5a5a, NULL, 0},
    {"list_sort", "Sorted list", list_sort, 0xff5a5a, NULL, 0},
    {"multi", "Several rows", multi, 0xff5a5a, NULL, 0},
    {"draw_list", "Your own cells", draw_list, 0xff5a5a, NULL, 0},
    {"swatches", "Color squares", swatches, 0xff5a5a, NULL, 0},
    {"tree", "Tree", tree, 0xff5a5a, NULL, 0},
    {"popup", "Right-click menu", popup, 0xb48ce0, right_press, 0},
    {"menu", "Menu bar", menu, 0xb48ce0, open_menu, 0},
    {"submenu", "Submenu", submenu, 0xb48ce0, open_submenu, 0},
    {"lines", "Lines", lines, 0x4c83ff, NULL, 0},
    {"exact", "Exact places", exact, 0x4c83ff, NULL, 0},
    {"disabled", "Disabled", disabled, 0x4c83ff, NULL, 0},
    {"button_text", "Text in a button", button_text, 0x4c83ff, NULL, 0},
    {"tip", "Hover text", tip, 0x4c83ff, point, 64},
    {"custom", "Custom", custom, 0xff1493, NULL, 0},
    {"dialog", "Dialog", dialog, 0x4c83ff, NULL, 100},
    {"closing", "Closing", closing, 0x4c83ff, NULL, 110},
    {"placed", "Placed", placed, 0x4c83ff, NULL, 0},
    {"photo", "Picture", photo, 0xff1493, NULL, 0},
    {"canvas", "Canvas", canvas, 0xff1493, NULL, 0},
};
typedef struct shot { const struct example *e; app a; ui_w *last; } shot;

static void frame(ui *u, double seconds, void *data) {
    shot *s = data;
    if (s->e->draw == menu || s->e->draw == submenu) { s->e->draw(u, &s->a); return; }
    if (s->e->draw == placed) { placed(u, &s->a); return; }
    slideshow(u, &s->a, seconds);
    if (!im_panel(u, s->e->name, s->e->title, 252, 0, 0, s->e->accent)) return;
    shortcuts(u, &s->a), files(u, &s->a);
    s->e->draw(u, &s->a);
    s->last = im_last(u);
}
int main(void) {
    static const char *const themes[] = {"dark", "tan"};
    const char *out = getenv("IMUI_DOCS_OUT");
    char file[1024];
    paint_sunset();
    for (int i = 0; i < (int)(sizeof examples / sizeof *examples) * 2; i++) {
        shot s = {.e = &examples[i / 2], .a = {.loop = true, .autosave = true, .model = 1, .stars = 2, .tag = 2, .column = 1, .descending = true, .folder = 1,
                  .volume = 70, .shortest = 30, .longest = 180, .bass = 4, .results = 50, .hue = 200, .done = 0.6, .level = 0.7, .position = 0.4, .zoom = 4, .pan_x = 30}};
        s.a.renaming = s.e->draw == dialog, s.a.left = 5;
        s.a.asking = s.e->draw == closing, s.a.selected[0] = s.a.selected[2] = s.a.selected[3] = s.a.loved[1] = true, count_selected(&s.a);
        strcpy(s.a.name, "Rain.wav");
        strcpy(s.a.new_name, s.a.name);
        if (s.e->draw != disabled) s.a.plays = 3;
        ui *u = ui_create(IMUI_FILES "/fonts", IMUI_FILES "/icons");
        if (!u) return fprintf(stderr, "Could not load the fonts\n"), 1;
        load_photo(u, &s.a, sunset);
        snprintf(file, sizeof file, "%s/themes/%s.ini", IMUI_FILES, themes[i % 2]);
        ui_use_theme_file(u, file);
        ui_theme *t = ui_get_theme(u);
        t->gap = 12, t->background = UI_BG_PLAIN;
        bool bare = s.e->draw == menu || s.e->draw == submenu || s.e->draw == placed;
        if (bare) ui_set_title(u, "My app"), t->background = UI_BG_STARS;
        u->base_w = 276, u->base_h = 400;
        ui_resize(u, 276, 400);
        im_start(u, frame, &s);
        ui_rect p = im_panel_where(u, s.e->name);
        float h = bare ? 130 : p.y + p.h + 12 + s.e->more;
        u->base_h = h;
        ui_resize(u, 276, h);
        ui_tick(u, 0), ui_frame_now(u);
        if (s.e->act) s.e->act(u, s.last);
        snprintf(file, sizeof file, "%s/widgets/%s-%s.png", out ? out : ".", s.e->name, themes[i % 2]);
        bool ok = ui_shot(u, file, 552, (int)h * 2, 2);
        ui_destroy(u);
        if (!ok) return fprintf(stderr, "Could not draw %s\n", file), 1;
    }
    return 0;
}
