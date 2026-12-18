/* Step 6 of tutorial.md. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "im.h"

typedef struct average { /* what the thread works with */
    int sides;
    double result; /* 0: none yet */
} average;

typedef struct app {
    int last; /* 0: not rolled yet */
    double sides;
    int rolls[1000], count, row;
    bool tan;
    im_job *job;
    average average;
} app;

static void roll(app *a) {
    a->last = 1 + rand() % (int)a->sides;
    if (a->count < 1000) a->rolls[a->count++] = a->last;
    a->row = IM_TOP;
}

static void dice_panel(ui *u, app *a) {
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "dice", "Roll")) roll(a);
    if (a->last) im_label(u, IM_RIGHT, IM_FILL, UI_text, "You rolled %d", a->last);
    else im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "Click to roll");
    im_label(u, IM_BELOW, 50, UI_text_key, "Sides");
    if (im_slider(u, IM_RIGHT, -36, &a->sides, 2, 20, "Sides")) a->last = 0;
    im_label(u, IM_RIGHT, 30, UI_text, "%d", (int)a->sides);
}

static void find_average(im_job *job, void *data) {
    average *v = data;
    const int rounds = 400, rolls = 1000000;
    unsigned seed = 1;
    double sum = 0;
    for (int i = 0; i < rounds; i++) {
        if (im_job_stopping(job)) return;
        for (int k = 0; k < rolls; k++) {
            seed = seed * 1664525u + 1013904223u;
            sum += 1 + (seed >> 16) % (unsigned)v->sides;
        }
        im_job_report(job, (double)(i + 1) / rounds);
    }
    v->result = sum / rounds / rolls;
}
static void average_panel(ui *u, app *a) {
    im_job_done(u, &a->job); /* before im_panel, so it also runs while the panel is collapsed */
    if (!im_panel(u, "average", "Average", 252, 0, UI_TITLE_BUTTONS, 0x61ce3c)) return;
    if (a->job) {
        if (im_icon_button(u, IM_BELOW, "stop", "Stop")) im_job_stop(a->job);
        im_progress(u, IM_RIGHT, IM_FILL, im_job_progress(a->job));
        return;
    }
    if (im_icon_button(u, IM_BELOW, "play", "Roll 400 million times")) {
        a->average = (average){.sides = (int)a->sides};
        im_job_start(u, &a->job, find_average, &a->average);
    }
    if (a->average.result > 0) im_label(u, IM_RIGHT, IM_FILL, UI_text, "%d sides: %.3f", a->average.sides, a->average.result);
    else im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "What is the average?");
}

static void roll_cell(int row, int column, char *text, size_t size, void *data) {
    app *a = data;
    int i = a->count - 1 - row; /* the newest first */
    snprintf(text, size, "%d", column == 0 ? i + 1 : a->rolls[i]);
}
static void rolls_panel(ui *u, app *a) {
    static const ui_column columns[] = {{"Roll", 0, false}, {"Result", 70, true}};
    if (!im_panel(u, "rolls", "Rolls", 252, 240, UI_TITLE_BUTTONS, 0x4c83ff)) return;
    im_list(u, IM_BELOW, IM_FILL, IM_FILL, columns, 2, a->count, roll_cell, a, &a->row);
}

static void use_theme(ui *u, app *a, bool tan) {
    char file[1024];
    a->tan = tan;
    ui_use_theme_file(u, ui_beside_exe(tan ? "ui/themes/tan.ini" : "ui/themes/dark.ini", file, sizeof file));
}
static void menus(ui *u, app *a) {
    im_menu(u, "Dice");
    if (im_item(u, "Roll", "dice")) roll(a);
    if (im_item(u, "Clear rolls", "trash")) a->count = a->last = 0;
    im_menu(u, "View");
    if (im_tick(u, "Dark theme", !a->tan)) use_theme(u, a, false);
    if (im_tick(u, "Tan theme", a->tan)) use_theme(u, a, true);
    im_menu_line(u);
    if (im_tick(u, "Average", im_is_open(u, "average"))) im_open(u, "average", !im_is_open(u, "average"));
    if (im_tick(u, "Rolls", im_is_open(u, "rolls"))) im_open(u, "rolls", !im_is_open(u, "rolls"));
}

static void frame(ui *u, double seconds, void *data) {
    app *a = data;
    (void)seconds;
    dice_panel(u, a);
    average_panel(u, a);
    rolls_panel(u, a);
    menus(u, a);
}

int main(void) {
    char fonts[1024], icons[1024], file[1024];
    app a = {.sides = 6};
    srand((unsigned)time(NULL));
    ui *u = ui_create(ui_beside_exe("ui/fonts", fonts, sizeof fonts), ui_beside_exe("ui/icons", icons, sizeof icons));
    if (!u) return 1; /* the ui folder is missing */
    ui_set_title(u, "Dice");
    use_theme(u, &a, false);
    im_start(u, frame, &a);
    ui_use_layout_file(u, ui_beside_exe("ui/layout.ini", file, sizeof file));
    int result = ui_run(u);
    ui_destroy(u);
    return result;
}
