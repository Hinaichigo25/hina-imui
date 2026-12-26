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
    /* the larger pieces */
    char notes[256], path[260];
    int year, month, day, hour, minute, ncosts;
    struct { char what[32]; double amount; bool paid; } costs[8];
    bool tracks[8];
    float split;
    im_term *term;
} app;

static void play(app *a) { a->plays++; }
static void save(app *a) { a->plays = 0; }
static void count_selected(app *a) {
    a->count = 0;
    for (int i = 0; i < 5; i++) a->count += a->selected[i];
}
static void open_file(app *a, const char *path) { snprintf(a->search, sizeof a->search, "%s", path); }
static void add_tab(app *a) { a->tab = 0; }
static void close_tab(app *a, int tab) { a->tab = tab ? tab - 1 : 0; }
static void typed(app *a, const char *text) { snprintf(a->search, sizeof a->search, "%s", text); }
static void drop_filter(app *a, int which) { a->tag = which; }
static void write_costs(app *a, const char *path) { snprintf(a->path, sizeof a->path, "%s", path); }
static void pressed(app *a, int key, int mods) { a->row = key + mods; }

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
static void chips(ui *u, app *a) {
    static const im_chip found[] = {{.text = "10 to 20 min", .key = "length:"}, {.text = "station", .key = "tag:", .on = true}, {.text = "loud", .color = 0xff5a5a}};
    int clicked = im_chips(u, IM_BELOW, IM_FILL, found, 3, true);
    if (clicked >= 0) drop_filter(a, clicked);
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
                                        "pitch", "clock", "heart", "broken", "brush", "line", "fill", "palette", "undo", "trash", "dice", "add",
                                        "ok", "cancel", "date"};
static void icon_names(ui *u, app *a) {
    (void)a;
    for (int i = 0; i < 26; i++) {
        float x = 12 + 78 * (float)(i % 3), y = 12 + 28 * (float)(i / 3);
        im_icon(u, im_at(x, y), 18, all_icons[i]);
        im_label(u, im_at(x + 22, y - 1), 54, UI_text, "%s", all_icons[i]);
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
    im_knob(u, im_at(12, 12), 54, &a->bass, -12, 12, "Bass");
    im_icon_button(u, im_at(84, 12), "play", "Play");
    im_stick(u, UI_GROW_X);
    im_slider(u, im_at(84, 50), 156, &a->volume, 0, 100, "Volume");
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

    if (im_area(u, "tools", left)) {
        if (im_icon_button(u, IM_BELOW, "play", "Play")) play(a);
    }
    if (im_area(u, "sound", right)) {
        im_label(u, IM_BELOW, IM_FILL, UI_text, "%s", a->name);
        im_progress(u, IM_BELOW, IM_FILL, a->done);
    }
}
static void slideshow(ui *u, app *a) {
    a->left -= im_seconds(u);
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

static void choose_file(ui *u, app *a) {
    if (im_icon_button(u, IM_BELOW, "open", "Open")) im_pick_file(u, "open", "Open a picture", NULL, "Pictures|*.png;*.jpg|All files|*.*");
    im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, a->search[0] ? a->search : "Nothing open");
}
static void chosen(ui *u, app *a) {
    const char *path = im_picked(u, "open");
    if (path) open_file(a, path);
}
static void copy(ui *u, app *a) {
    if (im_key(u, 'C', UI_CTRL)) im_copy_text(u, a->name);
}

/* ---- the larger pieces ---- */
static void tab_buttons(ui *u, app *a) {
    static const char *const names[] = {"Notes", "Chat"};
    static const bool news[] = {false, true};
    im_tabs(u, IM_BELOW, IM_FILL, NULL, names, 2, &a->tab);
    int hit = im_tab_buttons(u, IM_TAB_CLOSE | IM_TAB_ADD, news);
    if (hit == 2) add_tab(a);
    else if (hit >= 0) close_tab(a, hit);
}
static void editor(ui *u, app *a) {
    im_editor(u, IM_BELOW, IM_FILL, 84, a->notes, sizeof a->notes, "Notes");
}
static void search(ui *u, app *a) {
    static const char *const fruit[] = {"Apple", "Apricot", "Banana", "Grape", "Pineapple"};
    int picked;
    if (im_search(u, IM_BELOW, IM_FILL, a->search, sizeof a->search, "Fruit", fruit, 5, &picked)) a->row = picked;
}
static void date(ui *u, app *a) {
    im_date(u, IM_BELOW, 130, &a->year, &a->month, &a->day);
    im_time(u, IM_RIGHT, &a->hour, &a->minute);
}
static void markdown(ui *u, app *a) {
    (void)a;
    static const char *const text = "# Today\n\nMix the **rain** takes, then *listen* once more.\n\n- [x] Record\n- [ ] Cut\n\nSee [the notes](https://example.com).";
    if (im_markdown(u, IM_BELOW, IM_FILL, 196, text)) ui_open_url(im_link(u));
}
static void row_buttons(ui *u, app *a) {
    static const ui_column columns[] = {{"Sound", 0, false}};
    static const char *const icons[] = {"play", "trash"}, *const tips[] = {"Play", "Delete"};
    int row;
    im_list(u, IM_BELOW, IM_FILL, 104, columns, 1, 5, sound_cell, a, &a->row);
    int hit = im_row_buttons(u, icons, tips, 2, &row);
    if (hit == 0) play(a);
    if (hit == 1) a->selected[row] = false;
}
static void cost_cells(int row, int col, im_cell *c, void *data) {
    const app *a = data;
    if (col == 0) im_fit(c->text, sizeof c->text, a->costs[row].what);
    else if (col == 1) c->number = a->costs[row].amount;
    else c->number = a->costs[row].paid;
}
static void table(ui *u, app *a) {
    static const im_col columns[] = {{.title = "What", .type = IM_COL_TEXT},
                                     {.title = "Cost", .width = 84, .type = IM_COL_MONEY, .total = true, .unit = "$"},
                                     {.title = "Paid", .width = 44, .type = IM_COL_CHECK}};
    im_edit e;
    if (im_table(u, IM_BELOW, IM_FILL, 130, columns, 3, a->ncosts, cost_cells, a, IM_TABLE_ADD, &a->row, &e)) {
        if (e.added) a->ncosts++; /* a new row of yours, empty: e.row is its number */
        if (e.col == 0) im_fit(a->costs[e.row].what, sizeof a->costs[e.row].what, e.cell.text);
        else if (e.col == 1) a->costs[e.row].amount = e.cell.number;
        else a->costs[e.row].paid = e.cell.number != 0;
    }
}
static void markdown_table(ui *u, app *a) {
    static const char *const text = "| Take | Length | Notes |\n| --- | ---: | --- |\n| Rain 3 | 4:10 | **Best one**, but a car goes by |\n| Rain 4 | 0:52 | Too short |\n";
    im_markdown(u, IM_BELOW, IM_FILL, 150, text);
    (void)a;
}
static void day_chart(ui *u, app *a) {
    static const float weight[] = {71.5f, 71.2f, 70.1f, 70.4f, 69.6f};
    static const double day[] = {1, 3, 14, 17, 30};
    static const char *const names[] = {"Dec 1", "Dec 3", "Dec 14", "Dec 17", "Dec 30"};
    const im_series series = {"Weight", weight, 5, 0};
    im_line_chart_x(u, IM_BELOW, IM_FILL, 130, &series, 1, day, names);
    (void)a;
}
static void search_keys(ui *u, app *a) {
    im_textbox(u, IM_BELOW, IM_FILL, a->search, sizeof a->search, "Name");
    im_free_arrows(u);
    if (im_key(u, UI_KEY_DOWN, UI_REPEAT)) a->row++;
    if (im_key(u, UI_KEY_UP, UI_REPEAT)) a->row--;
}
static void save_as(ui *u, app *a) {
    if (im_icon_button(u, IM_BELOW, "save", "Save as")) im_pick_save(u, "save", "Save the list", "Costs.csv", "Tables|*.csv|All files|*.*");
    const char *to = im_picked(u, "save");
    if (to) write_costs(a, to);
}
static void add_files(ui *u, app *a) {
    if (im_icon_button(u, IM_BELOW, "open", "Add files")) im_pick_files(u, "add", "Add sounds", NULL, "Sounds|*.wav;*.mp3");
    for (const char *file; (file = im_picked(u, "add"));) open_file(a, file);
}
static void draw_marker(ui *u, ui_rect r, void *data) {
    const ui_point drop[] = {{r.x + 20, r.y + 34}, {r.x + 10, r.y + 14}, {r.x + 20, r.y + 6}, {r.x + 30, r.y + 14}};
    const ui_point way[] = {{r.x + 20, r.y + 40}, {r.x + 70, r.y + 12}, {r.x + 110, r.y + 36}, {r.x + 170, r.y + 18}};
    (void)data;
    ui_polygon(u, drop, 4, ui_rgb_of(u, UI_red));
    ui_lines(u, way, 4, false, 3, ui_rgb_of(u, UI_good));
    ui_ring(u, r.x + 170, r.y + 18, 9, 2, ui_rgb_of(u, UI_text_key));
    ui_dashes(u, r.x, r.y + 46, r.x + r.w, r.y + 46, 1, 4, ui_rgb_of(u, UI_text_dim));
}
static void shapes(ui *u, app *a) {
    im_custom(u, IM_BELOW, IM_FILL, 50, draw_marker, a, NULL);
}
static void line_chart(ui *u, app *a) {
    (void)a;
    static const float worked[] = {120, 132, 128, 150, 161, 158, 170, 149, 166, 172, 180, 151};
    static const float planned[] = {140, 140, 140, 150, 150, 150, 160, 160, 160, 160, 160, 160};
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const im_series series[] = {{"Worked", worked, 12, 0}, {"Planned", planned, 12, 0}};
    im_line_chart(u, IM_BELOW, IM_FILL, 130, series, 2, months);
}
static void bar_chart(ui *u, app *a) {
    static const float hours[] = {6, 8, 7.5f, 4, 9};
    static const char *const days[] = {"Mon", "Tue", "Wed", "Thu", "Fri"};
    int day = im_bar_chart(u, IM_BELOW, IM_FILL, 120, hours, days, 5, 7.5f);
    if (day >= 0) a->row = day;
}
static void confirm(ui *u, app *a) {
    (void)a;
    if (im_icon_button(u, IM_BELOW, "trash", "Delete")) im_confirm(u, "delete", "Delete Rain.wav? It cannot be brought back.", "trash", "Delete");
}
static void confirmed(ui *u, app *a) {
    if (im_confirmed(u, "delete")) a->plays = 0;
}
static void scrolling(ui *u, app *a) {
    static const char *const names[] = {"Bass", "Drums", "Guitar", "Keys", "Strings", "Voice", "Choir", "Rain"};
    if (im_area(u, "tracks", ui_body(u))) {
        im_scroll(u);
        for (int i = 0; i < 8; i++) im_checkbox(u, IM_BELOW, IM_FIT, names[i], &a->tracks[i]);
    }
}
static void splitter(ui *u, app *a) {
    ui_rect left, right;
    im_splitter(u, "split", ui_body(u), false, &a->split, &left, &right);

    if (im_area(u, "files", left)) im_label(u, IM_BELOW, IM_FILL, UI_text, "Files");
    if (im_area(u, "preview", right)) im_label(u, IM_BELOW, IM_FILL, UI_text, "Preview");
}
/* These are only compiled: their pictures would need a program to run, a file, or the desktop. */
static void draw_screen(ui *u, ui_rect r, void *data) { (void)data, ui_fill(u, r, 0x101018); }
static void canvas_keys(ui *u, app *a) {
    im_mouse m;
    im_keys k;
    im_canvas(u, IM_BELOW, IM_FILL, 120, draw_screen, a, &m);
    if (im_canvas_keys(u, &k)) {
        if (k.text) typed(a, k.text);
        else pressed(a, k.key, k.mods);
    }
}
static void picture_file(ui *u, app *a) {
    im_picture(u, IM_BELOW, IM_FILL, 120, a->path);
}
static void terminal(ui *u, app *a) {
    if (im_icon_button(u, IM_BELOW, "play", "Start") && !a->term) a->term = im_term_start(u, NULL, NULL);
    if (a->term) im_terminal(u, IM_BELOW, IM_FILL, 300, a->term);
    if (a->term && !im_term_running(a->term, NULL)) im_term_stop(a->term), a->term = NULL;
}
static void tray(ui *u, app *a) {
    (void)a;
    im_tray(u, "My app");
    if (im_item(u, "Open", NULL) || im_tray_clicked(u)) im_window_show(u, true);
    if (im_tick(u, "Start with Windows", ui_autostarts("My app"))) ui_autostart("My app", "--hidden", !ui_autostarts("My app"));
    im_menu_line(u);
    if (im_item(u, "Quit", NULL)) ui_quit(u);
    if (im_closing(u)) im_window_show(u, false);
}
static void notify(ui *u, app *a) {
    if (im_icon_button(u, IM_BELOW, "save", "Export")) im_notify(u, "Export finished", a->name);
    if (im_notify_clicked(u)) im_window_show(u, true);
}
static int one_copy(int argc, char **argv) {
    if (!ui_only_copy("My app", argc > 1 ? argv[1] : NULL)) return 0;
    return 1;
}
static void second_start(ui *u, app *a) {
    const char *handed;
    if (im_second_start(u, &handed) && handed[0]) open_file(a, handed);
}
static void (*const only_compiled[])(ui *, app *) = {canvas_keys, picture_file, terminal, tray, notify, second_start};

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
static void type_ap(ui *u, ui_w *w) { press(u, w), ui_type(u, L"ap"); }
static void press_left(ui *u, ui_w *w) { /* the widget before this one in its row */
    float x = ui_where(w).x - 60;
    ui_mouse_down(u, x, mid_y(w), 1, 0), ui_mouse_up(u, x, mid_y(w));
}
static void point_row(ui *u, ui_w *w) { ui_mouse_move(u, mid_x(w), ui_where(w).y + 50), ui_tick(u, 0.1); }
static void scroll_some(ui *u, ui_w *w) { (void)w, ui_mouse_move(u, 100, 80), ui_wheel(u, -1); }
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
    {"chips", "Chips", chips, 0x61ce3c, NULL, 0},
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
    {"choose_file", "Choosing a file", choose_file, 0x4c83ff, NULL, 0},
    {"dialog", "Dialog", dialog, 0x4c83ff, NULL, 100},
    {"closing", "Closing", closing, 0x4c83ff, NULL, 110},
    {"placed", "Placed", placed, 0x4c83ff, NULL, 0},
    {"photo", "Picture", photo, 0xff1493, NULL, 0},
    {"canvas", "Canvas", canvas, 0xff1493, NULL, 0},
    {"tab_buttons", "Tabs with buttons", tab_buttons, 0x61ce3c, NULL, 0},
    {"editor", "Editor", editor, 0x96cbfe, press, 0},
    {"search", "Search box", search, 0x96cbfe, type_ap, 76},
    {"date", "Date and time", date, 0x96cbfe, press_left, 176},
    {"markdown", "Markdown", markdown, 0x96cbfe, NULL, 0},
    {"row_buttons", "Buttons in rows", row_buttons, 0xff5a5a, point_row, 0},
    {"table", "Table", table, 0xff5a5a, NULL, 0},
    {"line_chart", "Line chart", line_chart, 0xfbde2d, NULL, 0},
    {"day_chart", "Uneven times", day_chart, 0xfbde2d, NULL, 0},
    {"markdown_table", "Tables", markdown_table, 0x96cbfe, NULL, 0},
    {"shapes", "Shapes", shapes, 0xff1493, NULL, 0},
    {"bar_chart", "Bar chart", bar_chart, 0xfbde2d, point, 0},
    {"confirm", "Asking first", confirm, 0x4c83ff, press, 110},
    {"scrolling", "Scrolling", scrolling, 0x4c83ff, scroll_some, 0},
    {"splitter", "Splitter", splitter, 0x4c83ff, NULL, 0},
};
extern int ui_week_start; /* 0: weeks start on Monday in the pictures, wherever they are drawn */
typedef struct shot { const struct example *e; app a; ui_w *last; } shot;

static void frame(ui *u, void *data) {
    shot *s = data;
    if (s->e->draw == menu || s->e->draw == submenu) { s->e->draw(u, &s->a); return; }
    if (s->e->draw == placed || s->e->draw == scrolling || s->e->draw == splitter) { s->e->draw(u, &s->a); return; }
    slideshow(u, &s->a);
    if (!im_panel(u, s->e->name, s->e->title, 252, 0, 0, s->e->accent)) return;
    shortcuts(u, &s->a), files(u, &s->a), chosen(u, &s->a), copy(u, &s->a), confirmed(u, &s->a);
    s->e->draw(u, &s->a);
    s->last = im_last(u);
}
int main(void) {
    static const char *const themes[] = {"dark", "tan"};
    const char *out = getenv("IMUI_DOCS_OUT");
    char file[1024];
    paint_sunset();
    ui_week_start = 0;
    (void)only_compiled, (void)one_copy, (void)search_keys, (void)save_as, (void)add_files;
    for (int i = 0; i < (int)(sizeof examples / sizeof *examples) * 2; i++) {
        shot s = {.e = &examples[i / 2], .a = {.loop = true, .autosave = true, .model = 1, .stars = 2, .tag = 2, .column = 1, .descending = true, .folder = 1,
                  .volume = 70, .shortest = 30, .longest = 180, .bass = 4, .results = 50, .hue = 200, .done = 0.6, .level = 0.7, .position = 0.4, .zoom = 4, .pan_x = 30}};
        s.a.renaming = s.e->draw == dialog, s.a.left = 5;
        s.a.asking = s.e->draw == closing, s.a.selected[0] = s.a.selected[2] = s.a.selected[3] = s.a.loved[1] = true, count_selected(&s.a);
        strcpy(s.a.name, "Rain.wav");
        strcpy(s.a.new_name, s.a.name);
        strcpy(s.a.notes, "Rain on the roof, take 3.\nToo much wind in the first half.\nKeep the end.");
        s.a.year = 2026, s.a.month = 12, s.a.day = 22, s.a.hour = 9, s.a.minute = 30, s.a.split = 110, s.a.ncosts = 3;
        strcpy(s.a.costs[0].what, "Microphone"), s.a.costs[0].amount = 129, s.a.costs[0].paid = true;
        strcpy(s.a.costs[1].what, "Cable"), s.a.costs[1].amount = 12.5;
        strcpy(s.a.costs[2].what, "Stand"), s.a.costs[2].amount = 34, s.a.costs[2].paid = true;
        s.a.tracks[1] = s.a.tracks[4] = true;
        if (s.e->draw == search) s.a.search[0] = 0;
        if (s.e->draw != disabled) s.a.plays = 3;
        ui *u = ui_create(IMUI_FILES "/fonts", IMUI_FILES "/icons");
        if (!u) return fprintf(stderr, "Could not load the fonts\n"), 1;
        load_photo(u, &s.a, sunset);
        snprintf(file, sizeof file, "%s/themes/%s.ini", IMUI_FILES, themes[i % 2]);
        ui_use_theme_file(u, file);
        ui_theme *t = ui_get_theme(u);
        t->gap = 12, t->background = UI_BG_PLAIN;
        bool bare = s.e->draw == menu || s.e->draw == submenu || s.e->draw == placed || s.e->draw == scrolling || s.e->draw == splitter;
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
