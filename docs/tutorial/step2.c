/* Step 2 of tutorial.md. */
#include <stdlib.h>
#include <time.h>

#include "im.h"

typedef struct app {
    int last; /* 0: not rolled yet */
} app;

static void roll(app *a) {
    a->last = 1 + rand() % 6;
}

static void frame(ui *u, void *data) {
    app *a = data;
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "dice", "Roll")) roll(a);
    if (a->last) im_label(u, IM_RIGHT, IM_FILL, UI_text, "You rolled %d", a->last);
}

int main(void) {
    app a = {0};
    srand((unsigned)time(NULL));
    return im_run("Dice", 576, 324, frame, &a);
}
