/* Step 1 of tutorial.md. */
#include "im.h"

static void frame(ui *u, double seconds, void *data) {
    (void)seconds, (void)data;
    if (!im_panel(u, "dice", "Dice", 252, 0, 0, 0xff5a5a)) return;
    im_label(u, IM_BELOW, IM_FILL, UI_text, "Hello!");
}

int main(void) {
    char fonts[1024], icons[1024], file[1024];
    ui *u = ui_create(ui_beside_exe("ui/fonts", fonts, sizeof fonts), ui_beside_exe("ui/icons", icons, sizeof icons));
    if (!u) return 1; /* the ui folder is missing */
    ui_set_title(u, "Dice");
    ui_use_theme_file(u, ui_beside_exe("ui/themes/dark.ini", file, sizeof file));
    im_start(u, frame, NULL);
    ui_use_layout_file(u, ui_beside_exe("ui/layout.ini", file, sizeof file));
    int result = ui_run(u);
    ui_destroy(u);
    return result;
}
