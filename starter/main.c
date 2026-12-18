/* The smallest useful hina-imui app: one window with a button, a slider and text that follows them. */
#include "im.h"

typedef struct app { double volume; int plays; } app;

static void frame(ui *u, double seconds, void *data) {
    app *a = data;
    (void)seconds;
    if (!im_panel(u, "sound", "Sound", 252, 120, 0, 0xff5a5a)) return;
    if (im_icon_button(u, 10, 10, "play", "Play")) a->plays++;
    im_label(u, 54, 16, 180, UI_text, "Plays: %d", a->plays);
    im_slider(u, 10, 56, 160, &a->volume, 0, 100, "Volume");
    im_label(u, 182, 54, 60, UI_text_dim, "%.0f", a->volume);
}

int main(void) {
    char fonts[1024], icons[1024], file[1024];
    app a = {.volume = 70};
    ui *u = ui_create(ui_beside_exe("ui/fonts", fonts, sizeof fonts), ui_beside_exe("ui/icons", icons, sizeof icons));
    if (!u) return 1; /* the ui folder is missing */
    ui_set_title(u, "My app");
    ui_use_theme_file(u, ui_beside_exe("ui/themes/dark.ini", file, sizeof file));
    im_start(u, frame, &a);
    ui_use_layout_file(u, ui_beside_exe("ui/layout.ini", file, sizeof file));
    int rc = ui_run(u);
    ui_destroy(u);
    return rc;
}
