/* The smallest useful hina-imui app: one window with a button, a slider and text that follows them. */
#include "im.h"

typedef struct app { double volume; int plays; } app;

static void frame(ui *u, void *data) {
    app *a = data;
    if (!im_panel(u, "sound", "Sound", 252, 0, 0, 0xff5a5a)) return;
    if (im_icon_button(u, IM_BELOW, "play", "Play")) a->plays++;
    im_label(u, IM_RIGHT, IM_FILL, UI_text, "Plays: %d", a->plays);
    im_slider(u, IM_BELOW, -46, &a->volume, 0, 100, "Volume");
    im_label(u, IM_RIGHT, 40, UI_text_dim, "%.0f", a->volume);
}

int main(void) {
    app a = {.volume = 70};
    return im_run("My app", 300, 168, frame, &a);
}
