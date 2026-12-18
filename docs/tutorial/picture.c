/*
 * Takes the pictures in tutorial.md and slow_work.md. Each program is compiled with im_run replaced by this function, so the
 * one shown on the page runs here as it is, with a few clicks and no window.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "im.h"
#include "ui_int.h" /* only for finding what to click */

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
#define JOB 6 /* slow_work.c */
static double job_seen(ui *u) { return u->im.jobs ? im_job_progress(u->im.jobs) : 1; }

int im_run(const char *title, float w, float h, im_fn frame, void *app) {
    ui *u = im_ready(title, w, h, frame, app);
    const char *out = getenv("IMUI_DOCS_OUT");
    char name[32], file[1024];
    if (!u) return fprintf(stderr, "no fonts\n"), 1;
    if (STEP == JOB) snprintf(name, sizeof name, "slow_work");
    else snprintf(name, sizeof name, "step%d", STEP);
    snprintf(file, sizeof file, "%s/tutorial/%s.png", out ? out : ".", name);
    srand(5); /* the same rolls in every picture */
    for (int i = 0; i < (STEP == 1 || STEP == JOB ? 0 : STEP < 4 ? 1 : 8); i++)
        if (!press(u, "dice")) return 1;
    if (STEP == 5) click(u, u->menus[1]->bar);
    if (STEP == JOB) {
        if (!press(u, "dice")) return 1;
        while (job_seen(u) < 0.5) Sleep(1), ui_tick(u, 0.05);
    }
    ui_mouse_move(u, 1, 300);
    if (!ui_shot(u, file, 1152, 648, 2)) return fprintf(stderr, "Could not draw %s\n", file), 1;
    for (int i = 0; u->im.jobs; i++) {
        if (i == 60000) return fprintf(stderr, "the job never ended\n"), 1;
        Sleep(1), ui_tick(u, 0.05);
    }
    remove("tutorial_unused.png");
    ui_destroy(u);
    return 0;
}
