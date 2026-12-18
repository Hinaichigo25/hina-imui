/* Step 3 of tutorial.md. */
#include <stdlib.h>
#include <time.h>

#include "im.h"

typedef struct app {
    int last; /* 0: not rolled yet */
    double sides;
} app;

static void roll(app *a) {
    a->last = 1 + rand() % (int)a->sides;
}

static void frame(ui *u, void *data) {
    app *a = data;
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "dice", "Roll")) roll(a);
    if (a->last) im_label(u, IM_RIGHT, IM_FILL, UI_text, "You rolled %d", a->last);
    im_label(u, IM_BELOW, 50, UI_text_key, "Sides");
    im_slider(u, IM_RIGHT, -36, &a->sides, 2, 20, "Sides");
    im_label(u, IM_RIGHT, 30, UI_text, "%d", (int)a->sides);
}

int main(void) {
    app a = {.sides = 6};
    srand((unsigned)time(NULL));
    return im_run("Dice", 576, 324, frame, &a);
}
