/*
 * demo.c - every widget of hina-imui in one window, on two pages, plus an editor for the theme's colors.
 *
 *   imui_demo                          the demo
 *   imui_demo --shot out.png [--scale 1.25] [--size 1416x720] [--theme tan] [--background grid] [--menu 2]
 *           [--font 18] [--page 2]
 *   imui_demo --bench                  time 300 frames of scrolling a 100,000-row list
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "im.h"
#include <io.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Set by CMakeLists.txt: the source folders, so edits to themes, icons and the layout show up while it runs.
 * A downloaded demo has its own ui folder next to the exe and uses that. */
#ifndef IMUI_FILES
#define IMUI_FILES "../ui"
#define IMUI_LAYOUT "layout.ini"
#endif
#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))
#define ROWS 100000

/* Everything the demo knows. Widgets show these and change them; nothing else has to be kept in step. */
typedef struct demo {
    ui *u;
    char note[128];
    /* results */
    int tab, row, nshown, sort_col;
    bool sort_down;
    char find[96];
    double shortest, longest; /* length filter, seconds */
    /* player */
    int current;
    double play, volume, speed, pitch; /* play: 0..1 */
    bool playing, loop, mute;
    /* search for similar sounds */
    im_job *search;
    double searched; /* 0..1 */
    /* theme editor */
    int color;
    ui_rgb edited; /* the color hsl and hex were worked out from */
    double hsl[3];
    char hex[16];
    ui_rgb sat[2], light[3]; /* slider tracks: what each slider would give you */
    bool locked;
    /* controls that only show what they look like */
    bool pressed, opt[4], record;
    int tool, model, tag, folder;
    double max_results, eq[3];
    /* the second page */
    int page;
    bool live; /* a window on the screen, not a picture of one */
    char kind[64];
    int year, month, day, hour, minute;
    struct buy { char what[48]; double cost; int year, month, day, shop; bool paid; } buy[32];
    int nbuy, buy_row;
    char notes[1024];
    float split; /* how wide the notes are, beside what they look like */
    im_term *term;
    bool term_ended;
    ui_picture *sunset;
    char picture[1024]; /* a file that was opened or dropped, shown instead of the sunset */
    float ink[600][2];  /* the sketch: points, and x < 0 where the pen was lifted */
    int nink;
    bool about, tray;
} demo;

static const char *files(const char *name) { /* full path of something in the ui folder; good until the fourth call after it */
    static char own[4][1024];
    static int at;
    char *b = own[at++ % 4];
    if (_access(ui_beside_exe("ui/fonts", b, sizeof own[0]), 0) == 0) return ui_beside_exe(name, b, sizeof own[0]);
    snprintf(b, sizeof own[0], "%s%s", IMUI_FILES, name + 2);
    return strcmp(name, "ui/layout.ini") ? b : IMUI_LAYOUT;
}
static const char *theme_file(const char *theme) {
    char name[96];
    snprintf(name, sizeof name, "ui/themes/%.64s.ini", theme);
    return files(name);
}

static void say(demo *d, const char *s) { snprintf(d->note, sizeof d->note, "%s", s); }

/* ---- the sounds: made up from their number, so 100,000 of them take almost no memory ---- */
static const char *const sounds[] = {"Train bell", "Station chime", "Tram, two rings", "Bicycle bell", "\xe9\xa7\x85\xe3\x81\xae\xe3\x83\x99\xe3\x83\xab",
                                     "Temple bell", "Wind chime", "Desk bell", "Old telephone", "\xe9\xa2\xa8\xe9\x88\xb4", "Shop door", "Night market"};
static int sorted[ROWS], shown[ROWS], history[64], nhistory; /* sound numbers */
static signed char rated[ROWS];
static double score[ROWS];

static unsigned mixed(int id) { return (unsigned)id * 2654435761u >> 8; }
static const char *kind_of(int id) { return sounds[mixed(id) % COUNT(sounds)]; }
static int seconds_of(int id) { return 3 + (int)(mixed(id) / 7 % 236); }
static void name_of(int id, char *b, size_t cap) { snprintf(b, cap, "%s %d", kind_of(id), id + 1); }

static void result_cell(int row, int col, char *b, size_t cap, void *ud) {
    (void)ud;
    int id = shown[row], s = seconds_of(id);
    if (col == 0) name_of(id, b, cap);
    if (col == 1) snprintf(b, cap, "%d:%02d", s / 60, s % 60);
    if (col == 2) snprintf(b, cap, "%.3f", score[id]);
}
static int sort_column;
static bool sort_down;
static int by_column(const void *a, const void *b) {
    int x = *(const int *)a, y = *(const int *)b, c = 0;
    if (sort_column == 0) c = strcmp(kind_of(x), kind_of(y));
    if (sort_column == 1) c = seconds_of(x) - seconds_of(y);
    if (sort_column == 2) c = (score[x] > score[y]) - (score[x] < score[y]);
    if (!c) return x < y ? -1 : 1;
    return sort_down ? -c : c;
}
static int selected(const demo *d) { return d->nshown ? shown[d->row > 0 ? d->row : 0] : -1; }
static void lower(char *s) { for (; *s; s++) if (*s >= 'A' && *s <= 'Z') *s += 32; }
/* Fills the list from the open tab, the search box and the length filter. Slow enough to do only when one changes. */
static void refill(demo *d) {
    char find[96], kind[64];
    bool fits[COUNT(sounds)];
    int n = 0;
    snprintf(find, sizeof find, "%s", d->find);
    lower(find);
    for (int i = 0; i < COUNT(sounds); i++) snprintf(kind, sizeof kind, "%s", sounds[i]), lower(kind), fits[i] = strstr(kind, find) != NULL;
    if (d->tab == 2) /* latest first */
        for (int i = nhistory - 1; i >= 0; i--) shown[n++] = history[i];
    else
        for (int i = 0; i < ROWS; i++) {
            int id = sorted[i], s = seconds_of(id);
            if (d->tab == 1 && rated[id] <= 0) continue;
            if (fits[mixed(id) % COUNT(sounds)] && s >= d->shortest && s <= d->longest) shown[n++] = id;
        }
    d->nshown = n, d->row = IM_TOP;
    snprintf(d->note, sizeof d->note, n == 1 ? "1 sound" : "%d sounds", n);
}
static void sort(demo *d) {
    sort_column = d->sort_col, sort_down = d->sort_down;
    qsort(sorted, ROWS, sizeof *sorted, by_column);
    refill(d);
}
static void rate(demo *d, int v) {
    int id = selected(d);
    if (id < 0) return;
    rated[id] = (signed char)v;
    if (d->tab == 1 && v <= 0) refill(d); /* it just left the favorites */
}
static void play_selected(demo *d) {
    int id = selected(d);
    char name[96];
    if (id < 0) return;
    if (nhistory == COUNT(history)) memmove(history, history + 1, sizeof history - sizeof *history), nhistory--;
    history[nhistory++] = id;
    d->current = id, d->play = 0, d->playing = true;
    name_of(id, name, sizeof name);
    snprintf(d->note, sizeof d->note, "Playing: %s", name);
}

/* ---- "Find similar sounds": compares the selected sound with all others, on its own thread ---- */
#define POINTS 256
static struct { /* the thread's from start to done */
    int like;
    bool whole; /* it got to the end */
    double score[ROWS];
} work;
static void shape_of(int id, float *w) { /* how loud the sound is over time, at length 1 so that longer is not "more similar" */
    unsigned m = mixed(id);
    float rings = 1 + (float)(m % COUNT(sounds)) / 2, fade = 2 + (float)(m / 13 % 997) / 100, wobble = (float)(m / 7 % 991) / 150, sum = 0;
    for (int i = 0; i < POINTS; i++) {
        float t = (float)i / POINTS, in = t * rings - floorf(t * rings);
        w[i] = expf(-in * fade) * (1 + 0.3f * sinf(t * 6.2832f * wobble));
        sum += w[i] * w[i];
    }
    for (int i = 0; i < POINTS; i++) w[i] /= sqrtf(sum);
}
static void find_similar(im_job *job, void *data) {
    (void)data;
    float a[POINTS], b[2 * POINTS];
    shape_of(work.like, a);
    for (int id = 0; id < ROWS; id++) {
        if (im_job_stopping(job)) return;
        shape_of(id, b);
        memcpy(b + POINTS, b, sizeof a);
        float best = 0;
        for (int shift = 0; shift < POINTS; shift++) { /* one may start later than the other */
            float sum = 0;
            for (int i = 0; i < POINTS; i++) sum += a[i] * b[i + shift];
            best = fmaxf(best, sum);
        }
        work.score[id] = (double)fminf(best, 1);
        im_job_report(job, (double)(id + 1) / ROWS);
    }
    work.whole = true;
}
static void search(demo *d) { /* the search button: start, or stop */
    if (d->search) { im_job_stop(d->search); return; }
    work.like = selected(d), work.whole = false;
    if (work.like >= 0 && im_job_start(d->u, &d->search, find_similar, NULL)) say(d, "Comparing 100,000 sounds. Everything else keeps working.");
}
static void searching(demo *d) {
    if (d->search) d->searched = im_job_progress(d->search);
    if (!im_job_done(d->u, &d->search)) return;
    if (!work.whole) { d->searched = 0, say(d, "Search stopped."); return; }
    char name[96];
    memcpy(score, work.score, sizeof score);
    d->searched = 1, d->tab = 0, d->sort_col = 2, d->sort_down = true; /* most similar first */
    sort(d);
    name_of(work.like, name, sizeof name);
    snprintf(d->note, sizeof d->note, "Sorted by how much they sound like: %.80s", name);
}
static const char *search_tip(const demo *d) { return d->search ? "Stop searching" : "Find similar sounds"; }

static void run(demo *d, double seconds) { /* what goes on by itself */
    if (d->playing) {
        d->play += seconds / 8 * d->speed; /* every made-up sound plays in 8 seconds */
        if (d->play >= 1) d->playing = d->loop, d->play = 0;
    }
    if (d->playing) im_again(d->u);
}
static void save_layout(demo *d) { say(d, ui_save_layout(d->u) ? "Layout saved to layout.ini." : "Could not write layout.ini."); }
static void save_theme(demo *d) { say(d, ui_save_theme(d->u) ? "Theme saved to its file." : "Could not write the theme file."); }

/* ---- custom drawing ---- */
static void draw_map(ui *u, ui_rect r, void *ud) {
    (void)ud;
    static const ui_rgb c[] = {0x6f9bff, 0x61ce3c, 0xff1493, 0xfbde2d};
    unsigned s = 7;
    ui_fill(u, r, ui_rgb_of(u, UI_field));
    for (int g = 0; g < 4; g++)
        for (int i = 0; i < 70; i++) {
            s = s * 1103515245u + 12345u;
            float q = (float)(s >> 16 & 1023) / 1023 * 6.2832f;
            s = s * 1103515245u + 12345u;
            float d = (float)(s >> 16 & 1023) / 1023 * (float)(g + 3) / 7;
            ui_fill(u, (ui_rect){floorf(r.x + r.w * (g & 1 ? 0.72f : 0.28f) + cosf(q) * d * r.w * 0.22f),
                                 floorf(r.y + r.h * (g & 2 ? 0.72f : 0.28f) + sinf(q) * d * r.h * 0.22f), 2, 2}, c[g]);
        }
    ui_frame(u, (ui_rect){r.x + r.w * 0.06f, r.y + r.h * 0.52f, r.w * 0.44f, r.h * 0.42f}, ui_rgb_of(u, UI_edge));
    ui_frame(u, r, ui_rgb_of(u, UI_edge));
}
/* How loud the made-up sound is at t (0..1): four rings, each fading out. */
static float loudness(float t) {
    static const float hit[][2] = {{0.02f, 1.0f}, {0.25f, 0.62f}, {0.46f, 0.9f}, {0.74f, 0.4f}};
    float a = 0;
    for (int i = 0; i < COUNT(hit); i++)
        if (t >= hit[i][0]) a = fmaxf(a, hit[i][1] * expf((hit[i][0] - t) * 7));
    return a * (0.8f + 0.2f * fabsf(sinf(t * 410)));
}
static void draw_wave(ui *u, ui_rect r, void *ud) {
    demo *d = ud;
    int n = (int)(r.w / 3);
    float mid = floorf(r.y + r.h / 2);
    for (int i = 0; i < n; i++) {
        float a = loudness((float)i / (float)n), h = floorf(1 + (r.h / 2 - 1) * a);
        ui_rgb c = ui_heat(u, powf(a, 0.8f));
        if (i >= (int)(d->play * n)) c = ui_mix(ui_rgb_of(u, UI_window), c, 0.45f); /* not played yet */
        ui_fill(u, (ui_rect){r.x + (float)i * 3, mid - h, 2, 2 * h}, c);
    }
}

/* ---- the windows ---- */
static void toolbar(ui *u, demo *d) {
    if (!im_panel(u, "toolbar", "", 1368, 48, UI_NO_TITLE, 0)) return;
    if (im_icon_button(u, im_at(8, 8), "open", "Folders")) d->page = 0, im_open(u, "folders", true);
    if (im_icon_button(u, im_at(46, 8), "save", "Save layout")) save_layout(d);
    if (im_icon_button(u, im_at(84, 8), "search", search_tip(d))) search(d);
    if (im_icon_button(u, im_at(122, 8), "play", "Play the selected sound")) play_selected(d);
    if (im_icon_button(u, im_at(160, 8), "stop", "Stop")) d->playing = false, d->play = 0;
    if (im_icon_button(u, im_at(198, 8), "palette", "Theme colors")) d->page = 0, im_open(u, "theme", true);
    static const char *const pages[] = {"volume", "date"}, *const tips[] = {"Page 1: a sound library", "Page 2: tables, charts, text and more"};
    im_choice(u, im_at(252, 8), pages, tips, 2, &d->page);
    im_stick(u, UI_GROW_X);
    im_label(u, im_at(344, 14), 1008, UI_text_dim, "%s", d->note);
}
static void buttons(ui *u, demo *d) {
    if (!im_panel(u, "buttons", "Buttons", 252, 108, UI_TITLE_BUTTONS, 0xff5a5a)) return;
    static const char *const keys[][2] = {{"play", "Play"}, {"stop", "Stop"}, {"record", "Record"}, {"search", "Search"}};
    for (int i = 0; i < COUNT(keys); i++) im_icon_button(u, im_at(10 + 38 * (float)i, 10), keys[i][0], keys[i][1]);
    im_toggle(u, im_at(162, 10), "loop", "Loop: stays pressed in", &d->pressed);
    im_disabled(u, true);
    im_icon_button(u, im_at(200, 10), "trash", "Delete (disabled)");
    static const char *const draw[] = {"brush", "line", "fill"}, *const tips[] = {"Paint", "Line", "Fill"};
    im_choice(u, im_at(10, 50), draw, tips, 3, &d->tool);
    im_icon_button(u, im_at(124, 50), "undo", "Undo");
}
static void options(ui *u, demo *d) {
    if (!im_panel(u, "options", "Options", 252, 156, UI_TITLE_BUTTONS, 0x4c83ff)) return;
    im_checkbox(u, im_at(10, 8), 110, "Loop", &d->opt[0]);
    im_checkbox(u, im_at(126, 8), 116, "Waveform", &d->opt[1]);
    im_checkbox(u, im_at(10, 32), 110, "Autosave", &d->opt[2]);
    im_disabled(u, true);
    im_checkbox(u, im_at(126, 32), 116, "Disabled", &d->opt[3]);
    static const char *const models[] = {"Small model", "Medium model", "Large model"};
    im_label(u, im_at(10, 66), 88, UI_text_key, "Model");
    im_stick(u, UI_GROW_X);
    im_dropdown(u, im_at(100, 64), 142, models, 3, &d->model);
    im_label(u, im_at(10, 98), 88, UI_text_key, "Max results");
    im_number(u, im_at(100, 96), 80, &d->max_results, 1, 500, 1);
}
static void text(ui *u, demo *d) {
    if (!im_panel(u, "text", "Text", 252, 120, UI_TITLE_BUTTONS, 0x96cbfe)) return;
    im_stick(u, UI_GROW_X);
    if (im_textbox(u, im_at(10, 10), 230, d->find, sizeof d->find, "Search sounds")) refill(d);
    im_stick(u, UI_GROW_X);
    im_label(u, im_at(10, 42), 230, UI_text_dim, "%s%s", *d->find ? "Showing names with: " : "Type here, Japanese too", d->find);
    im_label(u, im_at(10, 68), 230, UI_text, "\xe6\x97\xa5\xe6\x9c\xac\xe8\xaa\x9e\xe3\x81\xae\xe3\x83\x86\xe3\x82\xad\xe3\x82\xb9\xe3\x83\x88 and English");
}
static void levels(ui *u, demo *d) {
    if (!im_panel(u, "levels", "Levels", 252, 132, UI_TITLE_BUTTONS, 0xfbde2d)) return;
    const struct { const char *icon, *tip; double *v, lo, hi; } level[] = {
        {"volume", "Volume", &d->volume, 0, 100}, {"speed", "Speed", &d->speed, 0.25, 2}, {"pitch", "Pitch", &d->pitch, -12, 12}};
    for (int i = 0; i < 3; i++) {
        float y = 8 + 34 * (float)i;
        im_icon(u, im_at(10, y), 24, level[i].icon);
        im_stick(u, UI_GROW_X);
        im_slider(u, im_at(42, y + 1), 150, level[i].v, level[i].lo, level[i].hi, level[i].tip);
        im_stick(u, UI_STICK_RIGHT);
        if (i == 0) im_label(u, im_at(200, y + 2), 46, UI_text, "%.0f", d->volume);
        if (i == 1) im_label(u, im_at(200, y + 2), 46, UI_text, "%.2fx", d->speed);
        if (i == 2) im_label(u, im_at(200, y + 2), 46, UI_text, "%+.0f", d->pitch);
    }
}
static void results(ui *u, demo *d) {
    if (!im_panel(u, "results", "Results", 468, 336, UI_TITLE_BUTTONS, 0x61ce3c)) return;
    static const ui_column cols[] = {{"Name", 0, false}, {"Length", 70, true}, {"Score", 70, true}};
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    if (im_list(u, im_at(8, 33), 452, 277, cols, 3, d->nshown, result_cell, d, &d->row)) {
        char name[96];
        name_of(selected(d), name, sizeof name);
        snprintf(d->note, sizeof d->note, "Selected: %s", name);
    }
    if (im_sort(u, &d->sort_col, &d->sort_down)) sort(d);
    im_popup(u);
    if (im_item(u, "Play", "play")) play_selected(d);
    im_menu_line(u);
    if (im_item(u, "Love it", "heart")) rate(d, 3);
    if (im_item(u, "Not for me", "broken")) rate(d, -3);
    if (im_item(u, "Clear rating", "undo")) rate(d, 0);
    static const char *const icons[] = {"search", "heart", "clock"}, *const names[] = {"Results", "Favorites", "History"};
    im_stick(u, UI_GROW_X);
    if (im_tabs(u, im_at(8, 8), 452, icons, names, 3, &d->tab)) refill(d);
}
static void player(ui *u, demo *d) {
    if (!im_panel(u, "player", "Player", 468, 84, UI_TITLE_BUTTONS, 0xff1493)) return;
    if (im_icon_button(u, im_at(10, 16), d->playing ? "pause" : "play", "Play or pause")) d->playing = !d->playing;
    im_toggle(u, im_at(48, 16), "loop", "Loop", &d->loop);
    im_stick(u, UI_GROW_X);
    im_custom(u, im_at(92, 8), 318, 50, draw_wave, d, &d->play);
    int now = (int)(d->play * seconds_of(d->current));
    im_stick(u, UI_STICK_RIGHT);
    im_label(u, im_at(420, 22), 40, UI_text_dim, "%d:%02d", now / 60, now % 60);
}
static void tags(ui *u, demo *d) {
    if (!im_panel(u, "tags", "Tags (static title)", 468, 120, 0, 0x61ce3c)) return;
    static const char *const names[] = {"bell", "metal", "station", "short", "loud", "indoors", "\xe9\x9b\xbb\xe8\xbb\x8a", "two rings", "music", "voice"};
    im_stick(u, UI_GROW_X);
    im_tags(u, im_at(10, 12), 448, names, COUNT(names), &d->tag);
}

static void color_cell(int row, int col, char *b, size_t cap, void *theme) {
    if (col == 0) {
        snprintf(b, cap, "%s", ui_color_names[row]);
        for (char *p = b; *p; p++) if (*p == '_') *p = ' ';
    } else snprintf(b, cap, "#%06x", (unsigned)((ui_theme *)theme)->c[row]);
}
static bool color_swatch(int row, ui_rgb *out, void *theme) { return *out = ((ui_theme *)theme)->c[row], true; }
static ui_rgb rgb(double h, double s, double l) { return ui_hsl_to_rgb((float[]){(float)h, (float)s, (float)l}); }
static void theme_colors(ui *u, demo *d) {
    if (!im_panel(u, "theme", "Theme colors", 324, 336, UI_TITLE_BUTTONS, 0xb48ce0)) return;
    static const ui_column cols[] = {{NULL, 0, false}, {NULL, 80, true}};
    static const ui_rgb hues[] = {0xff0000, 0xffff00, 0x00ff00, 0x00ffff, 0x0000ff, 0xff00ff, 0xff0000};
    ui_theme *t = ui_get_theme(u);
    double *h = d->hsl;
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    bool other = im_list(u, im_at(8, 8), 308, 176, cols, 2, UI_COLOR_COUNT, color_cell, t, &d->color);
    im_swatches(u, color_swatch);
    ui_rgb *c = &t->c[d->color];
    if (other || *c != d->edited || !*d->hex) { /* another color, or its value came from the file or the hex box */
        float f[3];
        ui_rgb_to_hsl(*c, f);
        for (int i = 0; i < 3; i++) h[i] = (double)f[i];
        snprintf(d->hex, sizeof d->hex, "#%06x", (unsigned)(d->edited = *c));
    }
    for (int i = 0; i < 2; i++) d->sat[i] = rgb(h[0], i * 100, h[2]);
    for (int i = 0; i < 3; i++) d->light[i] = rgb(h[0], h[1], i * 50);
    const struct { const char *name; double top; const ui_rgb *track; int n; } part[] = {
        {"Hue", 360, hues, 7}, {"Saturation", 100, d->sat, 2}, {"Lightness", 100, d->light, 3}};
    for (int i = 0; i < 3; i++) {
        char tip[32];
        snprintf(tip, sizeof tip, "%s %.0f", part[i].name, h[i]);
        im_stick(u, UI_STICK_BOTTOM | UI_GROW_X);
        if (im_color_slider(u, im_at(10, 190 + 26 * (float)i), 304, &h[i], 0, part[i].top, tip, part[i].track, part[i].n))
            snprintf(d->hex, sizeof d->hex, "#%06x", (unsigned)(*c = d->edited = rgb(h[0], h[1], h[2])));
    }
    im_stick(u, UI_STICK_BOTTOM);
    if (im_textbox(u, im_at(10, 277), 84, d->hex, sizeof d->hex, "#rrggbb")) ui_parse_hex(d->hex, c); /* does nothing while half typed */
    im_stick(u, UI_STICK_BOTTOM | UI_STICK_RIGHT);
    if (im_icon_button(u, im_at(244, 273), "save", "Save theme")) save_theme(d);
    im_stick(u, UI_STICK_BOTTOM | UI_STICK_RIGHT);
    if (im_icon_button(u, im_at(282, 273), "undo", "Back to the saved theme"))
        ui_use_theme_file(u, theme_file(ui_used_theme(u))), say(d, "Back to the saved theme.");
}
static void map(ui *u, demo *d) {
    if (!im_panel(u, "map", "Map", 324, 228, UI_TITLE_BUTTONS, 0xff6b8b)) return;
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    im_custom(u, im_at(8, 8), 308, 194, draw_map, d, NULL);
}
static const ui_node folders[] = {{"Sounds", 0, "open"}, {"Stations", 1, "open"}, {"Tokyo", 2, "open"}, {"Osaka", 2, "open"}, {"Kyoto", 2, "open"},
                                  {"Bells", 1, "open"}, {"Temple", 2, "open"}, {"Bicycle", 2, "open"}, {"Street", 1, "open"},
                                  {"Downloads", 0, "open"}, {"New", 1, "open"}, {"Sorted", 1, "open"}, {"Recordings", 0, "record"}};
static void folder_tree(ui *u, demo *d) {
    if (!im_panel(u, "folders", "Folders", 252, 216, UI_TITLE_BUTTONS, 0xfbde2d)) return;
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    if (im_tree(u, im_at(8, 8), 236, 182, folders, COUNT(folders), &d->folder))
        snprintf(d->note, sizeof d->note, "Folder: %s", folders[d->folder].name);
}
static void mixer(ui *u, demo *d) {
    if (!im_panel(u, "mixer", "Mixer", 252, 156, UI_TITLE_BUTTONS, 0x4c83ff)) return;
    static const char *const eq[] = {"Bass", "Middle", "Treble"};
    for (int i = 0; i < 3; i++) {
        im_knob(u, im_at(10 + 62 * (float)i, 8), 54, &d->eq[i], -12, 12, eq[i]);
        im_label(u, im_at(14 + 62 * (float)i, 64), 54, UI_text_dim, "%s", eq[i]);
    }
    im_toggle(u, im_at(10, 94), "mute", "Mute", &d->mute);
    im_toggle(u, im_at(48, 94), "record", "Record", &d->record);
    double a = d->playing && !d->mute ? (double)loudness((float)d->play) * d->volume / 100 : 0;
    for (int i = 0; i < 2; i++) {
        im_stick(u, UI_STICK_RIGHT | UI_GROW_Y);
        im_meter(u, im_at(204 + 20 * (float)i, 10), 16, 116, i ? a * (0.85 + 0.15 * sin(d->play * 60)) : a);
    }
}
static void filter(ui *u, demo *d) {
    if (!im_panel(u, "filter", "Filter and rating", 252, 168, UI_TITLE_BUTTONS, 0xff8a00)) return;
    int a = (int)d->shortest, b = (int)d->longest, id = selected(d), stars = id < 0 ? 0 : rated[id];
    im_icon(u, im_at(10, 6), 24, "clock");
    im_label(u, im_at(42, 8), 200, UI_text, "%d:%02d to %d:%02d", a / 60, a % 60, b / 60, b % 60);
    im_stick(u, UI_GROW_X);
    if (im_range(u, im_at(10, 32), 232, &d->shortest, &d->longest, 0, 240, "Only sounds this long")) refill(d);
    im_disabled(u, id < 0);
    if (im_rating(u, im_at(10, 62), &stars)) rate(d, stars);
    if (im_icon_button(u, im_at(10, 102), "search", search_tip(d))) search(d);
    im_stick(u, UI_GROW_X);
    im_progress(u, im_at(50, 110), 146, d->searched);
    im_stick(u, UI_STICK_RIGHT);
    im_label(u, im_at(202, 108), 44, UI_text_dim, "%.0f%%", d->searched * 100);
}
/* ---- the second page ---- */
static void pickers(ui *u, demo *d) {
    if (!im_panel(u, "pick", "Search, date and time", 252, 108, UI_TITLE_BUTTONS, 0xfbde2d)) return;
    int picked;
    if (im_search(u, IM_BELOW, IM_FILL, d->kind, sizeof d->kind, "A kind of sound", sounds, COUNT(sounds), &picked))
        snprintf(d->note, sizeof d->note, picked < 0 ? "No such kind: %s" : "Picked: %s", d->kind);
    if (im_date(u, IM_BELOW, 150, &d->year, &d->month, &d->day)) snprintf(d->note, sizeof d->note, "%d-%02d-%02d", d->year, d->month, d->day);
    im_time(u, IM_RIGHT, &d->hour, &d->minute);
}
static void outside(ui *u, demo *d) {
    if (!im_panel(u, "outside", "Outside the window", 252, 108, UI_TITLE_BUTTONS, 0xff8a00)) return;
    if (im_icon_button(u, IM_BELOW, "open", "Open a picture, with Windows' own dialog"))
        im_pick_file(u, "picture", "Open a picture", NULL, "Pictures|*.png;*.jpg;*.jpeg;*.gif;*.bmp;*.webp|All files|*.*");
    if (im_icon_button(u, IM_RIGHT, "clock", "A notification from Windows")) im_notify(u, "hina-imui", "This is a notification.");
    if (im_icon_button(u, IM_RIGHT, "trash", "Clear the sketch, after asking")) im_confirm(u, "clear", "Clear the sketch?", "trash", "Clear");
    im_button_text(u, "About");
    if (im_icon_button(u, IM_RIGHT, "heart", "A dialog")) d->about = true;
    im_checkbox(u, IM_BELOW, IM_FIT, "Icon beside the clock", &d->tray);
}
static void draw_picture(ui *u, ui_rect r, void *ud) {
    demo *d = ud;
    if (*d->picture) ui_draw_picture_file(u, r, d->picture, NULL);
    else ui_draw_picture(u, r, d->sunset, &(ui_pose){.cx = 60, .cy = 34, .sharp = true});
}
static void picture(ui *u, demo *d) {
    if (!im_panel(u, "picture", "Picture", 252, 156, UI_TITLE_BUTTONS, 0xff1493)) return;
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    im_custom(u, im_at(8, 8), 236, 122, draw_picture, d, NULL);
    im_tip(u, "Drop a picture on the window to see it here.");
}
static void draw_ink(ui *u, ui_rect r, void *ud) {
    const demo *d = ud;
    ui_fill(u, r, ui_rgb_of(u, UI_window));
    if (!d->nink) ui_text(u, r, "Draw here", ui_rgb_of(u, UI_text_dim), UI_CENTER);
    for (int i = 1; i < d->nink; i++)
        if (d->ink[i][0] >= 0 && d->ink[i - 1][0] >= 0)
            ui_rule(u, r.x + d->ink[i - 1][0], r.y + d->ink[i - 1][1], r.x + d->ink[i][0], r.y + d->ink[i][1], 2, ui_heat(u, (float)i / 600));
}
static void sketch(ui *u, demo *d) {
    if (!im_panel(u, "sketch", "Sketch", 252, 144, UI_TITLE_BUTTONS, 0x61ce3c)) return;
    im_mouse m;
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    bool moved = im_canvas(u, im_at(8, 8), 236, 110, draw_ink, d, &m);
    im_cursor(u, UI_CROSS);
    if (moved && (m.pressed || m.held) && d->nink < COUNT(d->ink) - 1) {
        if (m.pressed && d->nink) d->ink[d->nink++][0] = -1; /* a new stroke */
        d->ink[d->nink][0] = m.x, d->ink[d->nink++][1] = m.y;
    }
}
static const char *const shops[] = {"Online", "Music shop", "Second hand"};
static void buy_cells(int row, int col, im_cell *c, void *ud) {
    const struct buy *b = &((const demo *)ud)->buy[row];
    if (col == 0) snprintf(c->text, sizeof c->text, "%s", b->what);
    else if (col == 1) c->number = b->cost;
    else if (col == 2) c->year = b->year, c->month = b->month, c->day = b->day;
    else c->number = col == 3 ? b->shop : b->paid;
}
static void table(ui *u, demo *d) {
    if (!im_panel(u, "table", "Table", 468, 264, UI_TITLE_BUTTONS, 0x4c83ff)) return;
    static const im_col cols[] = {{.title = "What", .type = IM_COL_TEXT},
                                  {.title = "Cost", .width = 84, .type = IM_COL_MONEY, .total = true, .unit = "$"},
                                  {.title = "Bought", .width = 96, .type = IM_COL_DATE},
                                  {.title = "Where", .width = 108, .type = IM_COL_CHOICE, .choices = shops, .nchoices = COUNT(shops)},
                                  {.title = "Paid", .width = 44, .type = IM_COL_CHECK}};
    im_edit e;
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    if (im_table(u, im_at(8, 8), 452, 230, cols, COUNT(cols), d->nbuy, buy_cells, d, d->nbuy < COUNT(d->buy) ? IM_TABLE_ADD : 0, &d->buy_row, &e)) {
        struct buy *b = &d->buy[e.row];
        if (e.added) *b = (struct buy){0}, d->nbuy++;
        if (e.col == 0) snprintf(b->what, sizeof b->what, "%s", e.cell.text);
        else if (e.col == 1) b->cost = e.cell.number;
        else if (e.col == 2) b->year = e.cell.year, b->month = e.cell.month, b->day = e.cell.day;
        else if (e.col == 3) b->shop = (int)e.cell.number;
        else b->paid = e.cell.number != 0;
    }
    im_popup(u);
    im_disabled(u, d->buy_row < 0 || d->buy_row >= d->nbuy);
    if (im_item(u, "Remove this row", "trash")) {
        memmove(&d->buy[d->buy_row], &d->buy[d->buy_row + 1], (size_t)(--d->nbuy - d->buy_row) * sizeof *d->buy);
        if (d->buy_row >= d->nbuy) d->buy_row = d->nbuy - 1;
    }
}
static void charts(ui *u, demo *d) {
    if (!im_panel(u, "charts", "Charts", 468, 300, UI_TITLE_BUTTONS, 0x61ce3c)) return;
    static const float recorded[] = {12, 18, 15, 22, 31, 28, 35, 24, 30, 38, 42, 33}, planned[] = {15, 15, 15, 25, 25, 25, 30, 30, 30, 40, 40, 40};
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    static const im_series series[] = {{"Recorded", recorded, 12, 0}, {"Planned", planned, 12, 0}};
    static float cost[6]; /* the table's first rows: change one there and its bar follows */
    static const char *what[6];
    int n = d->nbuy < 6 ? d->nbuy : 6;
    for (int i = 0; i < n; i++) cost[i] = (float)d->buy[i].cost, what[i] = d->buy[i].what;
    im_stick(u, UI_GROW_X);
    im_line_chart(u, im_at(8, 8), 452, 132, series, 2, months);
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    im_bar_chart(u, im_at(8, 146), 452, 128, cost, what, n, 50);
}
/* Two panels the code places, with a bar between them to drag: Markdown as it is written, and as it reads. */
static void notes(ui *u, demo *d) {
    ui_rect body = ui_body(u), whole = {body.w + 2 * body.x - 624, 108, 600, body.y + body.h + body.x - 432}, left, right;
    im_splitter(u, "notes", whole, false, &d->split, &left, &right);
    im_place(u, left);
    if (im_panel(u, "write", "Markdown", left.w, left.h, 0, 0x96cbfe)) {
        im_editor(u, im_at(8, 8), left.w - 16, left.h - 34, d->notes, sizeof d->notes, "Write here");
    }
    im_place(u, right);
    if (im_panel(u, "read", "As it reads", right.w, right.h, 0, 0x96cbfe)) {
        if (im_markdown(u, im_at(8, 8), right.w - 16, right.h - 34, d->notes)) {
            snprintf(d->note, sizeof d->note, "Link: %s", im_link(u));
            if (d->live) ui_open_url(im_link(u));
        }
    }
}
static void terminal(ui *u, demo *d) {
    if (d->live && !d->term && !d->term_ended) d->term = im_term_start(u, "cmd.exe /k prompt $G$S", files("ui")), d->term_ended = !d->term;
    if (d->term && !im_term_running(d->term, NULL)) im_term_stop(d->term), d->term = NULL, d->term_ended = true;
    if (!im_panel(u, "terminal", "Terminal", 600, 264, UI_TITLE_BUTTONS, 0xff5a5a)) return;
    im_stick(u, UI_GROW_X | UI_GROW_Y);
    if (d->term) im_terminal(u, im_at(8, 8), 584, 230, d->term);
    else if (im_icon_button(u, im_at(8, 8), "play", "Start a shell")) d->term_ended = false;
}
static void about(ui *u, demo *d) {
    if (!im_dialog(u, "about", "About", 324, 0, UI_MODAL, 0xff1493, &d->about)) return;
    im_text(u, IM_BELOW, IM_FILL, UI_text, "hina-imui: an immediate-mode UI in C17 and Direct2D.\nThis is a dialog: nothing behind it reacts until it is closed.");
    if (im_icon_button(u, IM_BELOW, "ok", "Close") || im_key(u, UI_KEY_ENTER, 0)) d->about = false;
}
static void second_page(ui *u, demo *d) {
    pickers(u, d), outside(u, d), picture(u, d), sketch(u, d), table(u, d), charts(u, d), notes(u, d), terminal(u, d);
    const char *path = im_picked(u, "picture");
    if (path) snprintf(d->picture, sizeof d->picture, "%s", path);
    if (im_confirmed(u, "clear")) d->nink = 0, say(d, "Sketch cleared.");
}
static void everywhere(ui *u, demo *d) { /* what is there on both pages */
    for (const char *path; (path = im_dropped(u)) != NULL;) snprintf(d->picture, sizeof d->picture, "%s", path), d->page = 1;
    if (im_notify_clicked(u)) say(d, "You clicked the notification.");
    about(u, d);
    if (!d->tray) return;
    im_tray(u, "hina-imui widget demo");
    if (im_item(u, "Show the demo", NULL) || im_tray_clicked(u)) im_window_show(u, true);
    if (im_item(u, "Remove this icon", NULL)) d->tray = false;
    im_menu_line(u);
    if (im_item(u, "Quit", NULL)) ui_quit(u);
}
static void menus(ui *u, demo *d) {
    ui_theme *t = ui_get_theme(u);
    im_menu(u, "File");
    if (im_item(u, "Save theme", NULL)) save_theme(d);
    if (im_item(u, "Save layout", NULL)) save_layout(d);
    im_menu(u, "View");
    im_submenu(u, "Theme", "palette");
    ui_background keep = t->background;
    if (im_menu_themes(u)) t->background = keep, say(d, "Theme changed."); /* the chosen background stays */
    im_submenu_end(u);
    im_menu_line(u);
    if (im_tick(u, "Lock windows", d->locked)) ui_set_locked(u, d->locked = !d->locked);
    im_menu(u, "Background");
    static const char *const names[] = {"Stars", "Rainbow stars", "Constellations", "Grid", "Horizon", "Plain"};
    for (int i = 0; i < UI_BG_COUNT; i++)
        if (im_tick(u, names[i], (int)t->background == i)) t->background = (ui_background)i;
    im_menu_line(u);
    im_menu_slider(u, "Brightness", &t->brightness, 10, 100);
    im_menu(u, "Window");
    if (im_tick(u, "Page 1: a sound library", d->page == 0)) d->page = 0;
    if (im_tick(u, "Page 2: tables, charts, text and more", d->page == 1)) d->page = 1;
    im_menu_line(u);
    static const char *const win[][2] = {{"buttons", "Buttons"}, {"options", "Options"}, {"text", "Text"}, {"levels", "Levels"}, {"results", "Results"},
                                         {"player", "Player"}, {"tags", "Tags"}, {"theme", "Theme colors"}, {"map", "Map"},
                                         {"folders", "Folders"}, {"mixer", "Mixer"}, {"filter", "Filter and rating"}};
    static const char *const more[][2] = {{"pick", "Search, date and time"}, {"outside", "Outside the window"}, {"picture", "Picture"},
                                          {"sketch", "Sketch"}, {"table", "Table"}, {"charts", "Charts"}, {"terminal", "Terminal"}};
    for (int i = 0; i < (d->page ? COUNT(more) : COUNT(win)); i++) im_tick_panel(u, (d->page ? more : win)[i][0], (d->page ? more : win)[i][1]);
    im_menu(u, "Help");
    if (im_item(u, "About", NULL)) d->about = true;
}
static void frame(ui *u, void *app) {
    demo *d = app;
    run(d, im_seconds(u)), searching(d);
    toolbar(u, d);
    if (d->page == 0) {
        buttons(u, d), options(u, d), text(u, d), levels(u, d), results(u, d), player(u, d), tags(u, d);
        theme_colors(u, d), map(u, d), folder_tree(u, d), mixer(u, d), filter(u, d);
    } else second_page(u, d);
    menus(u, d);
    everywhere(u, d);
}

static uint8_t sunset[120 * 68 * 4]; /* a picture made here, so that the demo needs no file for one */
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

int main(int argc, char **argv) {
    const char *shot = NULL, *bg = NULL, *theme = "dark";
    float scale = 1, font = 0;
    int w = 1416, h = 720, menu = -1;
    bool bench = false;
    demo d = {.nshown = ROWS, .sort_col = -1, .longest = 240, .play = 0.4, .volume = 70, .speed = 1, .loop = true, .pressed = true,
              .opt = {true, false, true, true}, .model = 1, .tag = -1, .max_results = 50, .eq = {4, 0, -3},
              .note = "Right-click a sound, or click a column title to sort. Hover an icon for its name.",
              .year = 2026, .month = 12, .day = 22, .hour = 9, .minute = 30, .split = 276, .nbuy = 5, .buy_row = -1,
              .buy = {{"Microphone", 129, 2026, 3, 14, 1, true}, {"Cable, 5 m", 14.5, 2026, 3, 14, 1, true}, {"Stand", 39, 2026, 5, 2, 2, true},
                      {"Pop filter", 12, 2026, 9, 20, 0, false}, {"Headphones", 89, 2026, 11, 28, 0, false}},
              .notes = "# Field notes\n\nRecorded at the **station** before the *first* train.\n\n"
                       "- [x] Bell, two rings\n- [x] Platform chime\n- [ ] Tram at the crossing\n\n"
                       "> Wind in the first half: keep the end.\n\n`48 kHz`, 24 bit. More at [the project](https://github.com/Hinaichigo25/hina-imui)."};
    for (int i = 0; i < ROWS; i++) sorted[i] = shown[i] = i, score[i] = 1.0 - (double)i / ROWS;
    for (int i = 1; i < argc; i++) {
        const char *v = i + 1 < argc ? argv[i + 1] : "";
        if (!strcmp(argv[i], "--shot")) shot = v, i++;
        else if (!strcmp(argv[i], "--scale")) scale = strtof(v, NULL), i++;
        else if (!strcmp(argv[i], "--size")) sscanf(v, "%dx%d", &w, &h), i++;
        else if (!strcmp(argv[i], "--theme")) theme = v, i++;
        else if (!strcmp(argv[i], "--background")) bg = v, i++;
        else if (!strcmp(argv[i], "--menu")) menu = atoi(v), i++;
        else if (!strcmp(argv[i], "--font")) font = strtof(v, NULL), i++;
        else if (!strcmp(argv[i], "--page")) d.page = atoi(v) == 2, i++;
        else if (!strcmp(argv[i], "--bench")) bench = true;
    }
    d.u = ui_create(files("ui/fonts"), files("ui/icons"));
    if (!d.u) return fprintf(stderr, "Could not start Direct2D or load the fonts in %s\n", files("ui/fonts")), 1;
    ui_set_title(d.u, "hina-imui widget demo");
    paint_sunset();
    d.sunset = ui_picture_new(d.u), ui_picture_set(d.sunset, sunset, 120, 68, false);
    d.live = !bench && !(shot && *shot);
    ui_use_theme_file(d.u, theme_file(theme));
    im_start(d.u, frame, &d);
    ui_use_layout_file(d.u, files("ui/layout.ini"));
    for (int i = 0; bg && i < UI_BG_COUNT; i++)
        if (!strcmp(bg, ui_background_names[i])) ui_get_theme(d.u)->background = (ui_background)i;
    if (font >= 8) ui_get_theme(d.u)->font_size = font;
    int rc = 0;
    if (bench) {
        /* a window program has no console of its own: print to the one it was started from */
        if (_fileno(stdout) < 0 && AttachConsole(ATTACH_PARENT_PROCESS)) freopen("CONOUT$", "w", stdout);
        double avg = 0, worst = 0;
        rc = !ui_bench(d.u, 300, &avg, &worst);
        printf("300 frames: %.2f ms average, %.2f ms worst\n", avg, worst);
    } else if (shot && *shot) {
        if (scale < 0.5f || scale > 4 || w < 1 || h < 1) scale = 1;
        ui_mouse_down(d.u, 1000, 118, 1, 0), ui_mouse_up(d.u, 1000, 118); /* make a window active */
        d.playing = true, d.searched = 0.6; /* something to see in a still picture */
        if (menu == 99) ui_mouse_right(d.u, 400, 300);
        else if (menu >= 0) {
            ui_key(d.u, 0x79 /* F10 */, 0);
            while (menu-- > 0) ui_key(d.u, 0x27 /* right */, 0);
        }
        rc = !ui_shot(d.u, shot, (int)((float)w * scale), (int)((float)h * scale), scale);
    } else rc = ui_run(d.u);
    ui_destroy(d.u);
    return rc;
}
