/*
 * Takes the pictures in tutorial.md. Each step is compiled with ui_run replaced by this function, so the program shown on
 * that page runs here as it is, with a few clicks and no window.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "im.h"
#include "ui_int.h" /* only for finding what to click */

int tutorial_picture(ui *u);

static void click(ui *u, ui_rect r) {
    float x = r.x + r.w / 2, y = r.y + r.h / 2;
    ui_mouse_move(u, x, y), ui_mouse_down(u, x, y, 1, 0), ui_mouse_up(u, x, y);
}
static bool press(ui *u, const char *icon) {
    ui_shot(u, "tutorial_unused.png", 576, 324, 1); /* everything in its place */
    for (int i = 0; i < u->npanels; i++)
        for (ui_w *w = u->panels[i]->first; w; w = w->next)
            if (w->type == W_ICON && !w->hidden && !strcmp(w->icon, icon)) return click(u, ui_where(w)), true;
    return fprintf(stderr, "no button with the icon \"%s\"\n", icon), false;
}
static double job_seen(ui *u) { return u->im.jobs ? im_job_progress(u->im.jobs) : 1; }

int tutorial_picture(ui *u) {
    const char *out = getenv("IMUI_DOCS_OUT");
    char file[1024];
    snprintf(file, sizeof file, "%s/tutorial/step%d.png", out ? out : ".", STEP);
    srand(5); /* the same rolls in every picture */
    for (int i = 0; i < (STEP == 1 ? 0 : STEP < 4 ? 1 : 8); i++)
        if (!press(u, "dice")) return 1;
    if (STEP == 5) click(u, u->menus[1]->bar);
    if (STEP == 6) {
        if (!press(u, "play")) return 1;
        while (job_seen(u) < 0.5) Sleep(1), ui_tick(u, 0.05);
    }
    ui_mouse_move(u, 1, 300);
    if (!ui_shot(u, file, 1152, 648, 2)) return fprintf(stderr, "Could not draw %s\n", file), 1;
    for (int i = 0; u->im.jobs; i++) {
        if (i == 60000) return fprintf(stderr, "the job never ended\n"), 1;
        Sleep(1), ui_tick(u, 0.05);
    }
    remove("tutorial_unused.png");
    return 0;
}
