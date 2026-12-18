/* Step 5 of tutorial.md. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "im.h"

typedef struct app {
    int last; /* 0: not rolled yet */
    double sides;
    int rolls[1000], count, row;
    bool tan;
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
    im_label(u, IM_BELOW, 50, UI_text_key, "Sides");
    im_slider(u, IM_RIGHT, -36, &a->sides, 2, 20, "Sides");
    im_label(u, IM_RIGHT, 30, UI_text, "%d", (int)a->sides);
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

static void menus(ui *u, app *a) {
    im_menu(u, "Dice");
    if (im_item(u, "Roll", "dice")) roll(a);
    if (im_item(u, "Clear rolls", "trash")) a->count = a->last = 0;
    im_menu(u, "View");
    im_tick_panel(u, "rolls", "Rolls");
    if (im_tick(u, "Tan theme", a->tan)) {
        a->tan = !a->tan;
        ui_use_theme(u, a->tan ? "tan" : "dark");
    }
}

static void frame(ui *u, void *data) {
    dice_panel(u, data);
    rolls_panel(u, data);
    menus(u, data);
}

int main(void) {
    app a = {.sides = 6};
    srand((unsigned)time(NULL));
    return im_run("Dice", 576, 324, frame, &a);
}
