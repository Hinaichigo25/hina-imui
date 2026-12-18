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

static void frame(ui *u, double seconds, void *data) {
    app *a = data;
    (void)seconds;
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "dice", "Roll")) roll(a);
    if (a->last) im_label(u, IM_RIGHT, IM_FILL, UI_text, "You rolled %d", a->last);
    else im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "Click to roll");
    im_label(u, IM_BELOW, 50, UI_text_key, "Sides");
    if (im_slider(u, IM_RIGHT, -36, &a->sides, 2, 20, "Sides")) a->last = 0;
    im_label(u, IM_RIGHT, 30, UI_text, "%d", (int)a->sides);
}

int main(void) {
    char fonts[1024], icons[1024], file[1024];
    app a = {.sides = 6};
    srand((unsigned)time(NULL));
    ui *u = ui_create(ui_beside_exe("ui/fonts", fonts, sizeof fonts), ui_beside_exe("ui/icons", icons, sizeof icons));
    if (!u) return 1; /* the ui folder is missing */
    ui_set_title(u, "Dice");
    ui_use_theme_file(u, ui_beside_exe("ui/themes/dark.ini", file, sizeof file));
    im_start(u, frame, &a);
    ui_use_layout_file(u, ui_beside_exe("ui/layout.ini", file, sizeof file));
    int result = ui_run(u);
    ui_destroy(u);
    return result;
}
