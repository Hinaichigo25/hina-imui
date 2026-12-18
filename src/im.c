/* im.c - the frame style of im.h, on top of the lasting widgets in ui.c. Each call finds its widget, or makes it. */
#include "im.h"
#include "ui_int.h"
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- running frames ---- */
static void forget(ui *u, ui_w *w) {
    w->hidden = true, u->dirty = true;
    if (u->focus == w) u->focus = NULL;
    if (u->hot == w) u->hot = NULL;
    if (u->capture == w) u->capture = NULL;
    if (u->drop == w) u->drop = NULL;
}
static void pass(ui *u, double seconds) {
    struct im *m = &u->im;
    m->busy = true, m->serial++;
    m->panel = NULL, m->last = NULL, m->menu = NULL, m->stick = 0, m->off = false;
    u->animate = false;
    m->fn(u, seconds, m->app);
    for (int i = 0; i < u->npanels; i++) { /* what was not called is not shown */
        ui_panel *p = u->panels[i];
        if (p->seen != m->serial && p->visible) ui_panel_show(p, false), p->gone = true;
        for (ui_w *w = p->ran == m->serial ? p->first : NULL; w; w = w->next)
            if (w->seen != m->serial && !w->hidden) forget(u, w);
    }
    m->busy = false;
}
static void settle(ui *u) {
    int n = 0;
    do u->im.more = false, pass(u, 0);
    while (u->im.more && ++n < 8);
}
/* The user changed something: one pass in which that call returns true, one so that everything shows the result. */
void ui_event(ui *u, int kind, const void *what) {
    if (!u->im.fn || u->im.busy) return;
    u->im.kind = kind, u->im.what = what;
    pass(u, 0);
    u->im.kind = EV_NONE, u->im.what = NULL;
    settle(u);
}
void ui_frame_now(ui *u) {
    if (u->im.busy) return;
    atomic_store(&u->im.wake, false); /* first: what a thread wrote before waking us is seen below, later news wakes again */
    u->im.wake_t = 0;
    if (!u->im.fn) return;
    double s = u->im.time;
    u->im.time = 0;
    if (s > 0) pass(u, s);
    settle(u);
}
void im_start(ui *u, im_fn fn, void *app) {
    u->im.fn = fn, u->im.app = app;
    pass(u, 0);
    settle(u);
}
void im_again(ui *u) { u->animate = true; }

/* ---- other threads ---- */
struct im_job {
    ui *u;
    im_job_fn fn;
    void *data;
    HANDLE thread;
    im_job *next;
    atomic_bool stop, finished;
    _Atomic double progress;
};
void im_wake(ui *u) {
    /* One message per frame, however often this is called: more would keep the window from ever getting to its input. */
    if (atomic_exchange(&u->im.wake, true)) return;
    HWND h = atomic_load(&u->im.wnd);
    if (h) PostMessageW(h, WM_NULL, 0, 0); /* ends the sleep in ui_run, which then sees `wake` */
}
static unsigned __stdcall job_thread(void *p) {
    im_job *j = p;
    j->fn(j, j->data);
    atomic_store(&j->finished, true);
    im_wake(j->u);
    return 0;
}
bool im_job_start(ui *u, im_job **job, im_job_fn fn, void *data) {
    im_job *j = *job ? NULL : calloc(1, sizeof *j);
    if (!j) return false;
    j->u = u, j->fn = fn, j->data = data;
    j->thread = (HANDLE)_beginthreadex(NULL, 0, job_thread, j, 0, NULL);
    if (!j->thread) return free(j), false;
    j->next = u->im.jobs, u->im.jobs = j;
    *job = j, u->dirty = true;
    return true;
}
/* Only called for a job taken off the list. */
static void job_free(im_job *j) {
    WaitForSingleObject(j->thread, INFINITE);
    CloseHandle(j->thread);
    free(j);
}
bool im_job_done(ui *u, im_job **job) {
    im_job *j = *job;
    if (!j || !atomic_load(&j->finished)) return false;
    for (im_job **p = &u->im.jobs; *p; p = &(*p)->next)
        if (*p == j) { *p = j->next; break; }
    job_free(j);
    *job = NULL, u->im.more = true, u->dirty = true;
    return true;
}
double im_job_progress(const im_job *j) { return j ? atomic_load(&j->progress) : 0; }
void im_job_stop(im_job *j) { if (j) atomic_store(&j->stop, true); }
bool im_job_stopping(const im_job *j) { return atomic_load(&j->stop); }
void im_job_report(im_job *j, double fraction) {
    atomic_store(&j->progress, fraction);
    atomic_store(&j->u->im.news, true); /* ui_tick looks for it, so a busy thread cannot flood the window */
}
void ui_jobs_end(ui *u) { /* the jobs themselves stay: the app still points to them */
    for (im_job *j = u->im.jobs; j; j = j->next) im_job_stop(j); /* all first, so they wind down together */
    for (im_job *j = u->im.jobs; j; j = j->next) WaitForSingleObject(j->thread, INFINITE);
}
void ui_jobs_free(ui *u) {
    ui_jobs_end(u);
    for (im_job *j = u->im.jobs, *n; j; j = n) n = j->next, job_free(j);
    u->im.jobs = NULL;
}

/* ---- panels ---- */
static ui_panel *find(ui *u, const char *id) {
    for (int i = 0; i < u->npanels; i++)
        if (!strcmp(u->panels[i]->id, id)) return u->panels[i];
    return NULL;
}
bool im_panel(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent) {
    ui_panel *p = find(u, id);
    u->im.panel = NULL, u->im.last = NULL;
    if (!p) {
        if (!(p = ui_panel_add(u, id, title, w, h, flags, accent))) return false;
        ui_layout_load(u, p);
        u->dirty = true;
    }
    if (p->gone) p->gone = false, p->visible = 1, u->dirty = true;
    if (strncmp(p->title, title, sizeof p->title - 1)) snprintf(p->title, sizeof p->title, "%s", title), u->dirty = true;
    p->seen = u->im.serial;
    if (!p->visible || p->collapsed) return false;
    p->ran = u->im.serial;
    u->im.panel = p;
    return true;
}
ui_rect im_panel_where(ui *u, const char *id) {
    const ui_panel *p = find(u, id);
    return p ? ui_panel_rect(p) : (ui_rect){0};
}
bool im_is_open(ui *u, const char *id) {
    const ui_panel *p = find(u, id);
    return p && p->visible;
}
void im_open(ui *u, const char *id, bool open) {
    ui_panel *p = find(u, id);
    if (p) ui_panel_show(p, open);
}

/* ---- widgets ---- */
void im_stick(ui *u, int flags) { u->im.stick = flags; }
void im_disabled(ui *u, bool disabled) { u->im.off = disabled; }
ui_w *im_last(ui *u) { return u->im.last; }

#define SET(field, v) do { if ((field) != (v)) (field) = (v), u->dirty = true; } while (0)
static void set_str(ui *u, char *to, size_t cap, const char *s) {
    if (!s) s = "";
    if (strncmp(to, s, cap - 1)) snprintf(to, cap, "%s", s), u->dirty = true;
}
/* The widget of this kind at x, y in the open panel. *now: the user just changed it. */
static ui_w *get(ui *u, int type, float x, float y, float w, float h, bool *now) {
    struct im *m = &u->im;
    ui_panel *p = m->panel;
    if (!p) { /* a call outside im_panel: say so, rather than crash or stay silent */
        fprintf(stderr, "im.h: a widget at %g, %g is not inside an im_panel\n", (double)x, (double)y);
        abort();
    }
    ui_w *n = p->first;
    while (n && !(n->type == type && n->r.x == x && n->r.y == y)) n = n->next;
    if (!n) {
        n = ui_add(p, m->last, type, (ui_rect){x, y, w, h});
        n->fresh = true, n->sort_col = -1;
        u->dirty = true;
    } else n->fresh = false;
    n->seen = m->serial;
    SET(n->hidden, false);
    SET(n->enabled, !m->off);
    SET(n->stick, m->stick);
    SET(n->r.w, w);
    SET(n->r.h, h);
    if (n->menu) n->menu->n = 0; /* im_popup fills it again */
    m->off = false, m->stick = 0, m->last = n;
    *now = m->kind == EV_CHANGE && m->what == n;
    return n;
}
static double limit(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }
/* Both directions: the user's change goes to the variable, any other difference comes from it. */
static void sync(ui *u, ui_w *w, double *v, double lo, double hi, bool now) {
    w->lo = lo, w->hi = hi;
    if (now) *v = w->val;
    else SET(w->val, limit(*v, lo, hi));
}
static bool sync_int(ui *u, ui_w *w, int *v, int lo, int hi, bool now) {
    double d = *v;
    sync(u, w, &d, lo, hi, now);
    if (now) *v = (int)d;
    return now;
}
static bool sync_bool(ui *u, ui_w *w, bool *v, bool now) {
    int i = *v;
    sync_int(u, w, &i, 0, 1, now);
    *v = i != 0;
    return now;
}
static void items(ui *u, ui_w *w, const char *const *a, const char *const *b, int n) {
    if (w->items != a || w->tips != b || w->nitems != n) w->items = a, w->tips = b, w->nitems = n, u->dirty = true;
}
static float rows(const ui *u) { return u->th.row_height; }

void im_label(ui *u, float x, float y, float w, ui_color color, const char *fmt, ...) {
    bool now;
    char s[sizeof ((ui_w *)0)->text];
    ui_w *n = get(u, W_LABEL, x, y, w, rows(u), &now);
    va_list a;
    va_start(a, fmt);
    vsnprintf(s, sizeof s, fmt, a);
    va_end(a);
    set_str(u, n->text, sizeof n->text, s);
    SET(n->color, color);
}
static void draw_icon(ui *u, ui_rect r, void *name) { ui_icon(u, name, r); }
void im_icon(ui *u, float x, float y, float size, const char *icon) {
    im_custom(u, x, y, size, size, draw_icon, (void *)icon, NULL);
}
bool im_icon_button(ui *u, float x, float y, const char *icon, const char *tip) {
    bool now;
    ui_w *n = get(u, W_ICON, x, y, u->th.button, u->th.button, &now);
    set_str(u, n->icon, sizeof n->icon, icon);
    set_str(u, n->text, sizeof n->text, tip);
    return now;
}
bool im_toggle(ui *u, float x, float y, const char *icon, const char *tip, bool *on) {
    bool now;
    ui_w *n = get(u, W_TOGGLE, x, y, u->th.button, u->th.button, &now);
    set_str(u, n->icon, sizeof n->icon, icon);
    set_str(u, n->text, sizeof n->text, tip);
    return sync_bool(u, n, on, now);
}
bool im_checkbox(ui *u, float x, float y, float w, const char *text, bool *on) {
    bool now;
    ui_w *n = get(u, W_CHECK, x, y, w, rows(u), &now);
    set_str(u, n->text, sizeof n->text, text);
    return sync_bool(u, n, on, now);
}
bool im_choice(ui *u, float x, float y, const char *const *icons, const char *const *tips, int count, int *value) {
    bool now;
    ui_w *n = get(u, W_CHOICE, x, y, u->th.button * (float)count, u->th.button, &now);
    items(u, n, icons, tips, count);
    return sync_int(u, n, value, 0, count - 1, now);
}
bool im_tabs(ui *u, float x, float y, float w, const char *const *icons, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = get(u, W_TABS, x, y, w, rows(u) + 6, &now);
    items(u, n, names, icons, count);
    return sync_int(u, n, value, 0, count - 1, now);
}
bool im_dropdown(ui *u, float x, float y, float w, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = get(u, W_DROP, x, y, w, rows(u) + 4, &now);
    items(u, n, names, NULL, count);
    return sync_int(u, n, value, 0, count - 1, now);
}
bool im_tags(ui *u, float x, float y, float w, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = get(u, W_TAGS, x, y, w, 60, &now);
    items(u, n, names, NULL, count > 32 ? 32 : count);
    return sync_int(u, n, value, -1, n->nitems - 1, now);
}
bool im_rating(ui *u, float x, float y, int *value) {
    bool now;
    ui_w *n = get(u, W_RATING, x, y, 7 * 30, 28, &now);
    return sync_int(u, n, value, -3, 3, now);
}
bool im_number(ui *u, float x, float y, float w, double *value, double lo, double hi, double step) {
    bool now;
    ui_w *n = get(u, W_NUMBER, x, y, w, rows(u) + 4, &now);
    n->step = step;
    sync(u, n, value, lo, hi, now);
    return now;
}
bool im_color_slider(ui *u, float x, float y, float w, double *value, double lo, double hi, const char *tip,
                     const ui_rgb *colors, int count) {
    bool now;
    ui_w *n = get(u, W_SLIDER, x, y, w, rows(u), &now);
    n->colors = colors, n->ncolors = count;
    set_str(u, n->text, sizeof n->text, tip);
    sync(u, n, value, lo, hi, now);
    return now;
}
bool im_slider(ui *u, float x, float y, float w, double *value, double lo, double hi, const char *tip) {
    return im_color_slider(u, x, y, w, value, lo, hi, tip, NULL, 0);
}
bool im_range(ui *u, float x, float y, float w, double *low, double *high, double lo, double hi, const char *tip) {
    bool now;
    ui_w *n = get(u, W_RANGE, x, y, w, rows(u), &now);
    set_str(u, n->text, sizeof n->text, tip);
    sync(u, n, low, lo, hi, now);
    if (now) *high = n->val2;
    else SET(n->val2, limit(*high, n->val, hi));
    return now;
}
bool im_knob(ui *u, float x, float y, float size, double *value, double lo, double hi, const char *tip) {
    bool now;
    ui_w *n = get(u, W_KNOB, x, y, size, size, &now);
    if (n->fresh) n->step = *value; /* a double-click goes back to this */
    set_str(u, n->text, sizeof n->text, tip);
    sync(u, n, value, lo, hi, now);
    return now;
}
void im_progress(ui *u, float x, float y, float w, double fraction) {
    bool now;
    ui_w *n = get(u, W_PROGRESS, x, y, w, 16, &now);
    sync(u, n, &fraction, 0, 1, false);
}
void im_meter(ui *u, float x, float y, float w, float h, double level) {
    bool now;
    ui_w *n = get(u, W_METER, x, y, w, h, &now);
    sync(u, n, &level, 0, 1, false);
}
bool im_textbox(ui *u, float x, float y, float w, char *buf, size_t cap, const char *hint) {
    bool now;
    ui_w *n = get(u, W_TEXT, x, y, w, rows(u) + 4, &now);
    set_str(u, n->text, sizeof n->text, hint);
    size_t need = (size_t)n->len * 3 + 1; /* a UTF-16 unit takes at most three bytes */
    char *t = malloc(need);
    if (!t || !cap) return free(t), false;
    size_t len = ui_get_text(n, t, need);
    if (now) {
        if (len >= cap) /* too long: cut between characters */
            for (len = cap - 1; len && ((unsigned char)t[len] & 0xc0) == 0x80;) len--;
        memcpy(buf, t, len);
        buf[len] = 0, t[len] = 0;
    }
    bool differ = now ? ui_get_text(n, t, need) != len : strcmp(buf, t) != 0;
    free(t);
    if (differ) ui_set_text(n, buf);
    return now;
}
bool im_custom(ui *u, float x, float y, float w, float h, ui_draw_fn draw, void *ud, double *at) {
    bool now;
    ui_w *n = get(u, W_CUSTOM, x, y, w, h, &now);
    n->draw = draw, n->clickable = at != NULL;
    SET(n->ud, ud);
    if (now && at) *at = n->val;
    return now;
}
bool im_list(ui *u, float x, float y, float w, float h, const ui_column *cols, int ncols, int count, ui_cell_fn cell, void *ud, int *at) {
    bool now;
    ui_w *n = get(u, W_LIST, x, y, w, h, &now);
    n->cols = cols, n->ncols = ncols, n->cell = cell, n->ud = ud, n->swatch = NULL, n->sortable = false;
    SET(n->rows, count);
    n->hi = count > 0 ? count - 1 : 0;
    if (now) *at = (int)n->val;
    else if (*at == IM_TOP) ui_list_rows(n, count), *at = 0;
    else if (n->val != limit(*at, 0, n->hi)) ui_set_value(n, *at);
    return now;
}
bool im_tree(ui *u, float x, float y, float w, float h, const ui_node *nodes, int count, int *node) {
    static const ui_column one = {NULL, 0, false};
    bool now;
    ui_w *n = get(u, W_LIST, x, y, w, h, &now);
    n->cols = &one, n->ncols = 1;
    if (n->nodes != nodes || n->nnodes != count) ui_tree_nodes(n, nodes, count);
    if (now) *node = ui_tree_node(n);
    else if (*node != ui_tree_node(n))
        for (int i = 0; i < n->rows; i++) /* one in a closed folder keeps the old row lit */
            if (n->map[i] == *node) ui_set_value(n, i);
    return now;
}

/* ---- after a widget ---- */
bool im_sort(ui *u, int *column, bool *descending) {
    ui_w *n = u->im.last;
    n->sortable = true;
    bool now = u->im.kind == EV_SORT && u->im.what == n;
    if (now) *column = n->sort_col, *descending = n->sort_desc;
    else {
        SET(n->sort_col, *column);
        SET(n->sort_desc, *descending);
    }
    return now;
}
void im_swatches(ui *u, ui_swatch_fn fn) { u->im.last->swatch = fn; }
void im_popup(ui *u) {
    ui_w *n = u->im.last;
    if (!n->menu) n->menu = ui_menu_popup(u);
    u->im.menu = n->menu;
}

/* ---- menus: filled again in every frame ---- */
void im_menu(ui *u, const char *title) {
    ui_menu *m = NULL;
    for (int i = 0; i < u->nmenus; i++)
        if (!strcmp(u->menus[i]->title, title)) m = u->menus[i];
    if (!m) m = ui_menu_add(u, title), u->dirty = true;
    if ((u->im.menu = m)) m->n = 0;
}
static menu_item *item(ui *u, int kind, const char *text, const char *icon) {
    ui_menu *m = u->im.menu;
    if (!m || m->n == MENU_MAX) return NULL;
    menu_item *i = &m->it[m->n++];
    SET(i->kind, kind);
    set_str(u, i->text, sizeof i->text, text);
    set_str(u, i->icon, sizeof i->icon, icon);
    i->box = false;
    return i;
}
static bool picked(const ui *u, const menu_item *i) { return i && u->im.kind == EV_ITEM && u->im.what == i; }
bool im_item(ui *u, const char *text, const char *icon) { return picked(u, item(u, MI_ITEM, text, icon)); }
bool im_tick(ui *u, const char *text, bool on) {
    menu_item *i = item(u, MI_ITEM, text, NULL);
    if (i) i->box = true, i->on = on; /* a menu is only drawn after the frame that changed it */
    return picked(u, i);
}
void im_menu_line(ui *u) { item(u, MI_LINE, NULL, NULL); }
void im_menu_slider(ui *u, const char *text, float *value, float lo, float hi) {
    menu_item *i = item(u, MI_SLIDER, text, NULL);
    if (i) i->num = value, i->lo = lo, i->hi = hi;
}
