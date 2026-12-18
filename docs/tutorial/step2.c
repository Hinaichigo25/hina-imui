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

static void frame(ui *u, double seconds, void *data) {
    app *a = data;
    (void)seconds;
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "dice", "Roll")) roll(a);
    if (a->last) im_label(u, IM_RIGHT, IM_FILL, UI_text, "You rolled %d", a->last);
    else im_label(u, IM_RIGHT, IM_FILL, UI_text_dim, "Click to roll");
}

int main(void) {
    char fonts[1024], icons[1024], file[1024];
    app a = {0};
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
