/* im.c - the frame style of im.h, on top of the lasting widgets in ui.c. Each call finds its widget, or makes it. */
#include "ui_int.h" /* first: it says which Windows version, and some compilers' headers pick an older one */
#include "im.h"
#include <math.h>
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
    if (u->pan == w) u->pan = NULL;
    if (u->drop == w) u->drop = NULL;
}
static void panel_end(ui *u);
static void center_dialogs(ui *u) {
    ui_rect b = ui_body(u);
    float g = u->th.grid, title = u->th.title_height;
    for (int i = 0; i < u->npanels; i++) {
        ui_panel *p = u->panels[i];
        if (!(p->flags & UI_DIALOG) || !p->visible) continue;
        ui_rect r = p->base;
        if (p->center) { /* a little above the middle looks right. It gets there when its size is known */
            r.x = b.x + floorf(fmaxf(0, b.w - r.w) / 2 / g) * g, r.y = b.y + floorf(fmaxf(0, b.h - r.h) * 0.4f / g) * g;
            p->center = u->im.more;
        } else if (p->moved) /* the window may be smaller now */
            r.x = fmaxf(b.x + 40 - r.w, fminf(r.x, b.x + b.w - 40)), r.y = fmaxf(b.y, fminf(r.y, b.y + b.h - title));
        if (r.x != p->base.x || r.y != p->base.y) p->base = r, u->dirty = true;
    }
}
static double passed(ui *u) {
    double s = u->im.time;
    u->im.time = 0;
    return s;
}
static void pass(ui *u, double seconds) {
    struct im *m = &u->im;
    m->busy = true, m->serial++, m->seconds = seconds;
    m->keys = m->drops = m->follow = false;
    m->panel = NULL, m->last = NULL, m->menu = NULL, m->stick = 0, m->off = false, m->gap = 0, m->words = NULL;
    m->at = m->opened = false, m->due = 0, m->in = 0;
    u->animate = false;
    m->fn(u, m->app);
    panel_end(u);
    for (int i = 0; i < u->npanels; i++) { /* what was not called is not shown */
        ui_panel *p = u->panels[i];
        if (p->seen != m->serial && p->visible) ui_panel_show(p, false), p->gone = true, p->asked = false;
        for (ui_w *w = p->ran == m->serial ? p->first : NULL; w; w = w->next)
            if (w->seen != m->serial && !w->hidden) forget(u, w);
            else if (w->row_h > 0 && !w->own_h) w->row_h = 0, ui_set_value(w, w->val); /* im_rows is not called any more */
    }
    ui_place_loose(u);
    center_dialogs(u);
    m->busy = false;
}
static void settle(ui *u) {
    int n = 0;
    do u->im.more = false, pass(u, 0);
    while (u->im.more && ++n < 8);
    ui_frame_done(u);
}
/* The user changed something: one pass in which that call returns true, one so that everything shows the result. */
void ui_event(ui *u, int kind, const void *what) {
    if (!u->im.fn || u->im.busy) return;
    u->im.kind = kind, u->im.what = what;
    pass(u, passed(u)); /* with the time until now, so that whatever starts to wait in it waits its full time */
    u->im.kind = EV_NONE, u->im.what = NULL;
    settle(u);
}
void ui_frame_now(ui *u) {
    if (u->im.busy) return;
    atomic_store(&u->im.wake, false); /* first: what a thread wrote before waking us is seen below, later news wakes again */
    u->im.wake_t = 0;
    if (!u->im.fn) return;
    if (u->im.time > 0) pass(u, passed(u));
    settle(u);
}
bool ui_shortcut(ui *u, int vk, int mods) {
    struct im *m = &u->im;
    if (!m->fn || m->busy || !m->keys || (u->focus && u->focus->comp)) return false;
    m->kind = EV_KEY, m->key = vk, m->key_mods = mods, m->key_taken = false;
    pass(u, passed(u));
    m->kind = EV_NONE;
    if (!m->key_taken) return false;
    u->dirty = true;
    settle(u);
    return true;
}
void ui_mouse_event(ui_w *w, int what, float x, float y) {
    ui *u = w->p->u;
    u->im.mouse = what, u->im.mouse_x = x, u->im.mouse_y = y, u->dirty = true;
    ui_event(u, EV_MOUSE, w);
}
void ui_drop(ui *u, const char *const *paths, int n) {
    u->open = NULL, u->drop = NULL, u->dirty = true;
    u->im.paths = paths, u->im.npaths = n;
    ui_event(u, EV_DROP, NULL);
    u->im.paths = NULL, u->im.npaths = 0;
}
void ui_later_run(ui *u) {
    struct im *m = &u->im;
    int n = m->nlater;
    if (!n || m->busy) return;
    for (int i = 0; i < n; i++) m->later[i].fn(m->later[i].data);
    memmove(m->later, m->later + n, (size_t)(m->nlater - n) * sizeof *m->later); /* what they asked for themselves */
    m->nlater -= n, u->dirty = true;
}
void im_start(ui *u, im_fn fn, void *app) {
    u->im.fn = fn, u->im.app = app;
    pass(u, 0);
    settle(u);
}
double im_seconds(ui *u) { return u->im.seconds; }
ui *im_ready(const char *title, float w, float h, im_fn frame, void *app) {
    char fonts[PATH_CAP], icons[PATH_CAP], layout[PATH_CAP];
    ui *u = ui_create(ui_beside_exe("ui/fonts", fonts, sizeof fonts), ui_beside_exe("ui/icons", icons, sizeof icons));
    if (!u) return NULL;
    ui_set_title(u, title);
    ui_use_theme(u, "dark");
    ui_set_size(u, w, h, fminf(w, u->min_w), fminf(h, u->min_h));
    u->base_w = w, u->base_h = h; /* where the layout file has no size */
    im_start(u, frame, app);
    float now_w = u->normal_w, now_h = u->normal_h;
    ui_use_layout_file(u, ui_beside_exe("ui/layout.ini", layout, sizeof layout));
    if (now_w != w || now_h != h) ui_set_size(u, now_w, now_h, u->min_w, u->min_h); /* the first frame asked for another */
    return u;
}
int im_run(const char *title, float w, float h, im_fn frame, void *app) {
    ui *u = im_ready(title, w, h, frame, app);
    if (!u) {
        char dir[PATH_CAP], say[PATH_CAP + 128];
        WCHAR text[PATH_CAP + 128] = {0};
        snprintf(say, sizeof say, "The fonts could not be loaded. They belong in this folder:\n%s", ui_beside_exe("ui/fonts", dir, sizeof dir));
        ui_wide(say, text, PATH_CAP + 128);
        MessageBoxW(NULL, text, L"hina-imui", MB_ICONERROR);
        return 1;
    }
    int result = ui_run(u);
    ui_destroy(u);
    return result;
}
void im_again(ui *u) { u->animate = true; }
void im_again_in(ui *u, double s) {
    if (s <= 0) u->animate = true;
    else if (u->im.due <= 0 || s < u->im.due) u->im.due = s;
}

/* ---- keys, files and the mouse ---- */
static bool text_uses(int vk, int mods) {
    bool ctrl = mods & UI_CTRL && !(mods & UI_ALT);
    if ((vk >= VK_LEFT && vk <= VK_DOWN) || vk == VK_HOME || vk == VK_END || vk == VK_BACK || vk == VK_DELETE || vk == VK_TAB) return true;
    if (ctrl) return vk == 'A' || vk == 'C' || vk == 'V' || vk == 'X' || vk == 'Y' || vk == 'Z';
    if (mods & UI_ALT && !(mods & UI_CTRL)) return false; /* both together is AltGr, which types */
    return !(vk == VK_ESCAPE || vk == VK_RETURN || vk == VK_PRIOR || vk == VK_NEXT || (vk >= VK_F1 && vk <= VK_F24));
}
static bool widget_uses(int vk, int mods) {
    return !(mods & (UI_CTRL | UI_ALT)) && (vk == VK_SPACE || vk == VK_RETURN || (vk >= VK_PRIOR && vk <= VK_DOWN));
}
static bool shut_out(const ui *u) { /* a dialog is open, and this call is not inside it */
    const ui_panel *d = ui_modal(u);
    return d && d != u->im.panel;
}
bool im_key(ui *u, int key, int mods) {
    struct im *m = &u->im;
    const int all = UI_SHIFT | UI_CTRL | UI_ALT;
    int held = m->key_mods & all, want = mods & all;
    m->keys = true;
    if (m->kind != EV_KEY || m->key_taken || shut_out(u) || m->key != key || (mods & UI_ANY ? (held & want) != want || (held ^ want) & UI_ALT : held != want)) return false;
    if (u->focus && u->focus->enabled && (u->focus->type == W_TEXT ? text_uses(key, held) : u->by_tab && widget_uses(key, held))) return false;
    m->key_taken = true;
    return mods & UI_REPEAT || !(m->key_mods & UI_REPEAT); /* a held key is still not for the widgets */
}
bool im_focused(ui *u, const char *panel) { return u->focus && !strcmp(u->focus->p->id, panel); }
bool im_menu_open(ui *u) { return u->open || u->drop; }
const char *im_dropped(ui *u) {
    u->im.drops = true;
    return u->im.npaths > 0 && !shut_out(u) ? u->im.npaths--, *u->im.paths++ : NULL;
}
bool im_mouse_at(ui *u, float *x, float *y) { return *x = u->mx, *y = u->my, u->mx > -1000; }
void im_follow_mouse(ui *u) { u->im.follow = true; }
void im_later(ui *u, void (*fn)(void *data), void *data) {
    if (u->im.nlater == LATER_MAX) return;
    u->im.later[u->im.nlater].fn = fn, u->im.later[u->im.nlater++].data = data;
}

bool im_closing(ui *u) {
    u->im.closes = true;
    return u->im.kind == EV_CLOSE;
}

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
#define PAD 12.0f /* around a panel's widgets */
#define GAP 6.0f  /* between them */
static void line_end(ui *u) { /* a line's height is only known at its end: if it is new, another pass centers everything */
    struct im_flow *f = &u->im.flow;
    if (f->exact || f->line < 0 || f->line >= LINES_MAX || u->im.panel->lines[f->line] == f->h) return;
    u->im.panel->lines[f->line] = f->h, u->im.more = true;
}
static void fit(ui *u, float *design, float *now, float want) {
    if (*design == want) return;
    if (*now == *design || (u->im.panel->flags & UI_DIALOG && *now < want)) *now = want; /* unless the user or the layout file gave it another size */
    *design = want, u->im.more = true, u->dirty = true;
}
static void panel_end(ui *u) {
    ui_panel *p = u->im.panel;
    if (!p) return;
    line_end(u);
    if (u->im.fit_w) fit(u, &p->dw, &p->base.w, fmaxf(u->im.flow.widest + PAD, ceilf(ui_text_width(u, p->title)) + 72));
    if (u->im.fit_h) fit(u, &p->dh, &p->base.h, ui_title_h(p) + u->im.flow.bottom + PAD);
    u->im.panel = NULL;
}
/* Turns IM_BELOW, IM_RIGHT and IM_FILL into numbers. */
static void place(ui *u, float *x, float *y, float *w, float *h, int *stick) {
    struct im *m = &u->im;
    struct im_flow *f = &m->flow;
    const ui_panel *p = m->panel;
    bool flow = *x == IM_FIT, same_line = flow && *y == 1 && f->any;
    if (!same_line) {
        line_end(u);
        f->below_grow |= f->grow_y, f->grow_x = f->grow_y = false;
        f->exact = !flow, f->h = 0;
        f->top = !flow ? *y : f->any ? f->bottom + GAP + m->gap : PAD + m->gap;
        if (flow) *x = PAD, f->line++;
    } else *x = f->right + GAP + m->gap;
    bool fill_x = *w <= 0, fill_y = *h <= 0;
    if (fill_x) *w = fmaxf(8, p->dw - PAD + *w - *x);
    if (fill_y) *h = fmaxf(8, p->dh - ui_title_h(p) - PAD + *h - f->top);
    if (!*stick) {
        *stick = fill_x ? UI_GROW_X : f->grow_x ? UI_STICK_RIGHT : 0;
        *stick |= fill_y ? UI_GROW_Y : f->below_grow ? UI_STICK_BOTTOM : 0;
    }
    f->h = fmaxf(f->h, *h);
    if (flow) {
        float line = f->exact || f->line >= LINES_MAX ? f->h : fmaxf(p->lines[f->line], *h);
        *y = f->top + floorf((line - *h) / 2);
    }
    f->any = true, f->grow_x |= fill_x, f->grow_y |= fill_y;
    f->right = *x + *w, f->bottom = fmaxf(f->bottom, f->top + f->h);
    f->widest = fmaxf(f->widest, fill_x ? *x + 60 : f->right);
}

bool im_panel(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent) {
    panel_end(u);
    ui_panel *p = find(u, id);
    bool at = u->im.at;
    u->im.last = NULL, u->im.at = u->im.opened = false;
    if (!p) {
        if (!(p = ui_panel_add(u, id, title, w, h, flags, accent))) return false;
        ui_layout_load(u, p);
        u->dirty = true;
    }
    if (p->gone) p->gone = false, p->visible = 1, u->dirty = true;
    if (ui_copy(p->title, sizeof p->title, title)) u->dirty = true;
    p->seen = u->im.serial;
    if ((p->fixed = at)) {
        ui_rect r = u->im.where, b = p->base;
        p->loose = false, p->stick = 0;
        if (b.x != r.x || b.y != r.y || b.w != r.w || b.h != r.h) p->base = r, u->dirty = true;
    }
    if (!p->visible || p->collapsed) return false;
    p->ran = u->im.serial;
    u->im.panel = p, u->im.fit_w = w <= 0, u->im.fit_h = h <= 0;
    u->im.flow = (struct im_flow){.line = -1};
    return true;
}
void im_place(ui *u, ui_rect where) { u->im.at = true, u->im.where = where; }
bool im_dialog(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent, bool *open) {
    panel_end(u);
    ui_panel *p = find(u, id);
    u->im.last = NULL, u->im.at = u->im.opened = false;
    bool first = !p || !p->asked;
    if (*open && !first && !p->visible) *open = false; /* its close button, or im_open */
    if (!*open) {
        if (p && p->visible) ui_panel_show(p, false);
        if (p) p->asked = false;
        return false;
    }
    if (!p) {
        if (!(flags & UI_NO_TITLE)) flags |= UI_TITLE_BUTTONS;
        if (!(p = ui_panel_add(u, id, title, w, h, flags | UI_DIALOG, accent))) return false;
        p->visible = 0, p->loose = false;
    }
    if (first) {
        p->asked = p->center = true, p->moved = p->gone = false;
        if (p->flags & UI_MODAL) {
            ui_release(u);
            p->back = u->focus, p->back_tab = u->by_tab;
            u->focus = NULL;
        }
        ui_panel_show(p, true);
    }
    if (!im_panel(u, id, title, w, h, flags, accent)) return false;
    u->im.opened = first;
    if (!(p->flags & UI_MODAL || u->active == p) || !im_key(u, VK_ESCAPE, UI_ANY)) return true;
    *open = p->asked = false;
    ui_panel_show(p, false);
    return false;
}
bool im_area(ui *u, const char *id, ui_rect where) {
    im_place(u, where);
    if (!im_panel(u, id, "", where.w, where.h, UI_NO_TITLE, 0)) return false;
    ui_panel *p = u->im.panel;
    p->dw = where.w, p->dh = where.h; /* nothing grows later: the widgets get their real sizes in each frame */
    u->im.fit_w = u->im.fit_h = false;
    return true;
}
bool im_opened(ui *u) { return u->im.opened; }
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
void im_gap(ui *u, float extra) { u->im.gap = extra; }
void im_button_text(ui *u, const char *text) { u->im.words = text; }
ui_w *im_last(ui *u) { return u->im.last; }

#define SET(field, v) do { if ((field) != (v)) (field) = (v), u->dirty = true; } while (0)
static void set_str(ui *u, char *to, size_t cap, const char *s) {
    if (ui_copy(to, cap, s ? s : "")) u->dirty = true;
}
/* What a placed widget is recognized by: its variable, or its text when there is none or it is on the stack, where the same
 * variable may be at another address in the next pass. */
static uintptr_t key_of(const void *var, const char *text) {
    ULONG_PTR lo, hi;
    GetCurrentThreadStackLimits(&lo, &hi);
    if (var && ((uintptr_t)var < lo || (uintptr_t)var >= hi)) return (uintptr_t)var;
    uintptr_t k = 5381;
    for (const char *s = text; s && *s; s++) k = k * 33 ^ (unsigned char)*s;
    return text && *text ? k | 1 : 0;
}
static ui_w *find_w(ui_panel *p, int type, float x, float y, bool flow, uintptr_t key) {
    if (flow && key)
        for (ui_w *n = p->first; n; n = n->next)
            if (n->flow && n->type == type && n->key == key && n->seen != p->u->im.serial) return n;
    for (ui_w *n = p->first; n; n = n->next)
        if (n->type == type && n->flow == flow && n->r.x == x && n->r.y == y && (!flow || (n->seen != p->u->im.serial && !n->hidden))) return n;
    for (ui_w *n = type == W_LABEL || type == W_PARA || type == W_PROGRESS ? p->first : NULL; n; n = n->next)
        if (n->type == type && n->hidden) return n->flow = flow, n; /* these have nothing to lose, so any old one will do */
    return NULL;
}
/* The widget of this kind at x, y in the open panel, or the next one if it is placed. *now: the user just changed it. */
static ui_w *get(ui *u, int type, im_pos pos, float w, float h, const void *var, const char *text, bool *now) {
    struct im *m = &u->im;
    ui_panel *p = m->panel;
    if (!p) { /* a call outside im_panel: say so, rather than crash or stay silent */
        fprintf(stderr, "im.h: a widget (\"%s\") is not inside an im_panel\n", text ? text : "");
        abort();
    }
    float x = pos.x, y = pos.y;
    bool flow = x == IM_FIT;
    uintptr_t key = flow ? key_of(var, text) : 0;
    place(u, &x, &y, &w, &h, &m->stick);
    ui_w *n = find_w(p, type, x, y, flow, key);
    if (!n) {
        n = ui_add(p, m->last, type, (ui_rect){x, y, w, h});
        n->fresh = true, n->sort_col = -1, n->flow = flow, n->key = key;
        u->dirty = true;
    } else n->fresh = false;
    bool sure = n->key == key; /* another widget that now stands in its place must not get its click */
    n->seen = m->serial, n->key = key;
    SET(n->hidden, false);
    SET(n->enabled, !m->off);
    SET(n->stick, m->stick);
    SET(n->r.x, x);
    SET(n->r.y, y);
    SET(n->r.w, w);
    SET(n->r.h, h);
    if (n->menu) n->menu->n = 0; /* im_popup fills it again */
    n->tipped = false;
    m->off = false, m->stick = 0, m->gap = 0, m->words = NULL, m->last = n, n->cursor = UI_ARROW;
    *now = sure && m->kind == EV_CHANGE && m->what == n;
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

void im_label(ui *u, im_pos pos, float w, ui_color color, const char *fmt, ...) {
    bool now;
    char s[sizeof ((ui_w *)0)->text + 8]; /* more than fits, so that the cut is seen and made between characters */
    va_list a;
    va_start(a, fmt);
    vsnprintf(s, sizeof s, fmt, a);
    va_end(a);
    if (w == IM_FIT) w = ceilf(ui_text_width(u, s)) + 2;
    ui_w *n = get(u, W_LABEL, pos, w, rows(u), NULL, NULL, &now); /* without a key: a label has nothing to lose */
    set_str(u, n->text, sizeof n->text, s);
    SET(n->color, color);
}
static void set_long(ui *u, char **to, const char *s) {
    if (*to && !strcmp(*to, s)) return;
    free(*to);
    if (!(*to = _strdup(s))) abort();
    u->dirty = true;
}
void im_text(ui *u, im_pos pos, float w, ui_color color, const char *text) {
    const struct im *m = &u->im;
    const ui_panel *p = m->panel;
    bool now, fill = w <= 0 && w != IM_FIT;
    float real = w;
    if (w == IM_FIT) real = w = ceilf(ui_text_width(u, text)) + 2;
    if (p && fill) real = fmaxf(8, p->dw - PAD + w - (pos.x != IM_FIT ? pos.x : pos.y == 1 && m->flow.any ? m->flow.right + GAP + m->gap : PAD));
    if (p && (m->stick ? m->stick & UI_GROW_X : fill)) real = fmaxf(8, real + ui_panel_rect(p).w - p->dw); /* as wide as it is now: that decides the height */
    ui_w *n = get(u, W_PARA, pos, w, ui_text_height(u, text, real), NULL, NULL, &now);
    set_long(u, &n->para, text);
    SET(n->color, color);
}
static void draw_icon(ui *u, ui_rect r, void *name) { ui_icon(u, name, r); }
void im_icon(ui *u, im_pos pos, float size, const char *icon) {
    im_custom(u, pos, size, size, draw_icon, (void *)icon, NULL);
}
static ui_w *button(ui *u, int type, im_pos pos, const char *icon, const char *tip, const void *var, bool *now) {
    const char *words = u->im.words && *u->im.words ? u->im.words : NULL;
    float size = u->th.button;
    ui_w *n = get(u, type, pos, size + (words ? ceilf(ui_text_width(u, words)) + 8 : 0), size, var, icon, now);
    set_str(u, n->icon, sizeof n->icon, icon);
    set_str(u, n->text, sizeof n->text, tip);
    if (words) set_long(u, &n->para, words);
    else if (n->para) free(n->para), n->para = NULL, u->dirty = true;
    return n;
}
bool im_icon_button(ui *u, im_pos pos, const char *icon, const char *tip) {
    bool now;
    button(u, W_ICON, pos, icon, tip, NULL, &now);
    return now;
}
bool im_toggle(ui *u, im_pos pos, const char *icon, const char *tip, bool *on) {
    bool now;
    ui_w *n = button(u, W_TOGGLE, pos, icon, tip, on, &now);
    return sync_bool(u, n, on, now);
}
bool im_checkbox(ui *u, im_pos pos, float w, const char *text, bool *on) {
    bool now;
    if (w == IM_FIT) w = ceilf(ui_text_width(u, text)) + 24;
    ui_w *n = get(u, W_CHECK, pos, w, rows(u), on, text, &now);
    set_str(u, n->text, sizeof n->text, text);
    return sync_bool(u, n, on, now);
}
bool im_choice(ui *u, im_pos pos, const char *const *icons, const char *const *tips, int count, int *value) {
    bool now;
    ui_w *n = get(u, W_CHOICE, pos, u->th.button * (float)count, u->th.button, value, NULL, &now);
    items(u, n, icons, tips, count);
    return sync_int(u, n, value, 0, count - 1, now);
}
bool im_tabs(ui *u, im_pos pos, float w, const char *const *icons, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = get(u, W_TABS, pos, w, rows(u) + 6, value, NULL, &now);
    items(u, n, names, icons, count);
    return sync_int(u, n, value, 0, count - 1, now);
}
bool im_dropdown(ui *u, im_pos pos, float w, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = get(u, W_DROP, pos, w, rows(u) + 4, value, NULL, &now);
    items(u, n, names, NULL, count);
    return sync_int(u, n, value, 0, count - 1, now);
}
bool im_tags(ui *u, im_pos pos, float w, const char *const *names, int count, int *value) {
    bool now;
    ui_w *n = get(u, W_TAGS, pos, w, 60, value, NULL, &now);
    items(u, n, names, NULL, count > 32 ? 32 : count);
    return sync_int(u, n, value, -1, n->nitems - 1, now);
}
bool im_rating(ui *u, im_pos pos, int *value) {
    bool now;
    ui_w *n = get(u, W_RATING, pos, 7 * 30, 28, value, "rating", &now);
    return sync_int(u, n, value, -3, 3, now);
}
bool im_number(ui *u, im_pos pos, float w, double *value, double lo, double hi, double step) {
    bool now;
    ui_w *n = get(u, W_NUMBER, pos, w, rows(u) + 4, value, NULL, &now);
    n->step = step;
    sync(u, n, value, lo, hi, now);
    return now;
}
bool im_color_slider(ui *u, im_pos pos, float w, double *value, double lo, double hi, const char *tip,
                     const ui_rgb *colors, int count) {
    bool now;
    ui_w *n = get(u, W_SLIDER, pos, w, rows(u), value, tip, &now);
    n->colors = colors, n->ncolors = count;
    set_str(u, n->text, sizeof n->text, tip);
    sync(u, n, value, lo, hi, now);
    return now;
}
bool im_slider(ui *u, im_pos pos, float w, double *value, double lo, double hi, const char *tip) {
    return im_color_slider(u, pos, w, value, lo, hi, tip, NULL, 0);
}
bool im_range(ui *u, im_pos pos, float w, double *low, double *high, double lo, double hi, const char *tip) {
    bool now;
    ui_w *n = get(u, W_RANGE, pos, w, rows(u), low, tip, &now);
    set_str(u, n->text, sizeof n->text, tip);
    sync(u, n, low, lo, hi, now);
    if (now) *high = n->val2;
    else SET(n->val2, limit(*high, n->val, hi));
    return now;
}
bool im_knob(ui *u, im_pos pos, float size, double *value, double lo, double hi, const char *tip) {
    bool now;
    ui_w *n = get(u, W_KNOB, pos, size, size, value, tip, &now);
    if (n->fresh) n->step = *value; /* a double-click goes back to this */
    set_str(u, n->text, sizeof n->text, tip);
    sync(u, n, value, lo, hi, now);
    return now;
}
void im_progress(ui *u, im_pos pos, float w, double fraction) {
    bool now;
    ui_w *n = get(u, W_PROGRESS, pos, w, 16, NULL, NULL, &now);
    sync(u, n, &fraction, 0, 1, false);
}
void im_meter(ui *u, im_pos pos, float w, float h, double level) {
    bool now;
    ui_w *n = get(u, W_METER, pos, w, h, NULL, NULL, &now);
    sync(u, n, &level, 0, 1, false);
}
bool im_textbox(ui *u, im_pos pos, float w, char *buf, size_t cap, const char *hint) {
    bool now;
    ui_w *n = get(u, W_TEXT, pos, w, rows(u) + 4, buf, hint, &now);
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
bool im_custom(ui *u, im_pos pos, float w, float h, ui_draw_fn draw, void *ud, double *at) {
    bool now;
    ui_w *n = get(u, W_CUSTOM, pos, w, h, at ? (void *)at : ud, NULL, &now);
    n->draw = draw, n->clickable = at != NULL, n->canvas = false;
    SET(n->ud, ud);
    if (now && at) *at = n->val;
    return now;
}
bool im_canvas(ui *u, im_pos pos, float w, float h, ui_draw_fn draw, void *ud, im_mouse *out) {
    const struct im *m = &u->im;
    bool now;
    ui_w *n = get(u, W_CUSTOM, pos, w, h, ud, "canvas", &now);
    n->draw = draw, n->clickable = n->canvas = true;
    SET(n->ud, ud);
    now = m->kind == EV_MOUSE && m->what == n;
    ui_rect r = ui_w_rect(n);
    *out = (im_mouse){.x = u->mx - r.x, .y = u->my - r.y, .over = u->hot == n, .held = u->capture == n, .panning = u->pan == n && u->pan_moved, .mods = u->mods};
    if (!now) return false;
    switch (m->mouse) {
    case MOUSE_DOWN: out->pressed = true; break;
    case MOUSE_UP: out->released = true; break;
    case MOUSE_DRAG: out->drag_x = m->mouse_x, out->drag_y = m->mouse_y; break;
    case MOUSE_DOUBLE: out->double_click = true; break;
    case MOUSE_MIDDLE: out->middle = true; break;
    case MOUSE_RIGHT: out->right = true; break;
    case MOUSE_PAN: out->pan_x = m->mouse_x, out->pan_y = m->mouse_y; break;
    case MOUSE_WHEEL: out->wheel = m->mouse_y; break;
    }
    return true;
}
int im_row(ui *u) {
    const struct im *m = &u->im;
    return (m->kind == EV_CHANGE || m->kind == EV_ROW) && m->what == m->last ? m->did : UI_ROW_NONE;
}
int im_column(ui *u) { return im_row(u) != UI_ROW_NONE ? u->im.did_col : -1; }
void im_focus(ui *u, int bytes) { ui_focus(u->im.last, bytes); }
void im_focus_none(ui *u) { ui_focus_none(u); }
void im_cursor(ui *u, int cursor) { u->im.last->cursor = cursor; }
bool im_list(ui *u, im_pos pos, float w, float h, const ui_column *cols, int ncols, int count, ui_cell_fn cell, void *ud, int *at) {
    bool now;
    ui_w *n = get(u, W_LIST, pos, w, h, at, NULL, &now);
    n->cols = cols, n->ncols = ncols, n->cell = cell, n->ud = ud, n->swatch = NULL, n->sortable = false;
    n->draw_cell = NULL, n->multi = NULL, n->own_h = false, n->was = n->scroll, n->was_to = n->scroll_to, n->pivot_was = n->pivot;
    if (count < n->rows) n->rows = count, ui_list_limit(n), u->dirty = true;
    SET(n->rows, count);
    n->hi = count > 0 ? count - 1 : 0;
    if (now) *at = (int)(n->val = limit(n->val, 0, n->hi)); /* the rows may have changed since the click, above this call */
    else if (*at == IM_TOP) ui_list_rows(n, count), *at = n->pivot = 0;
    else if (n->val != limit(*at, 0, n->hi)) ui_set_value(n, *at), n->pivot = (int)n->val;
    return now;
}
bool im_tree(ui *u, im_pos pos, float w, float h, const ui_node *nodes, int count, int *node) {
    static const ui_column one = {NULL, 0, false};
    bool now;
    ui_w *n = get(u, W_LIST, pos, w, h, node, NULL, &now);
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
void im_rows(ui *u, float height, ui_draw_cell_fn draw) {
    ui_w *n = u->im.last;
    n->own_h = true, n->draw_cell = draw;
    if (n->row_h == height) return;
    n->row_h = height;
    ui_set_value(n, n->val); /* in view with the new height too */
}
bool im_multi(ui *u, bool *selected) {
    const struct im *m = &u->im;
    ui_w *n = m->last;
    int did = im_row(u), at = (int)limit(n->val, 0, n->hi), from = at, to = at;
    n->multi = selected;
    if (did == UI_ROW_NONE || did == UI_ROW_ENTER || !n->rows || (did == UI_ROW_RIGHT && selected[at])) return false;
    bool range = m->did_mods & UI_SHIFT && !m->did_all, keep = m->did_mods & UI_CTRL && did != UI_ROW_KEY, any = false;
    if (keep && !range) return selected[at] = !selected[at], n->pivot = at, true;
    if (range) {
        int p = (int)limit(n->pivot, 0, n->hi);
        from = p < at ? p : at, to = p < at ? at : p;
    } else if (m->did_all) from = 0, to = n->rows - 1;
    else n->pivot = at;
    for (int i = 0; i < n->rows; i++) {
        bool on = (i >= from && i <= to) || (keep && selected[i]);
        any |= on != selected[i], selected[i] = on;
    }
    return any;
}
void im_show_row(ui *u, int row) {
    ui_w *n = u->im.last;
    double was = n->scroll_to;
    if (n->rows) ui_list_show(n, (int)limit(row, 0, n->rows - 1), (double)ui_row_h(n));
    if (n->scroll_to != was) u->dirty = true;
}
int im_first_row(ui *u) { return (int)(u->im.last->scroll_to / (double)ui_row_h(u->im.last)); }
void im_rows_added(ui *u, int count) {
    ui_w *n = u->im.last;
    double by = count * (double)ui_row_h(n), max = ui_list_max(n);
    n->scroll = limit(n->was + by, 0, max), n->scroll_to = limit(n->was_to + by, 0, max);
    if (count) n->pivot = (int)limit(n->pivot_was + count, 0, n->hi); /* a Shift+click still starts at the same row */
    n->was = n->scroll, n->was_to = n->scroll_to, n->pivot_was = n->pivot, u->dirty = true;
}
bool im_hover_cell(ui *u, int *row, int *col) {
    const ui_w *n = u->im.last;
    return u->hot == n && !u->capture && !im_menu_open(u) && ui_list_at(n, u->mx, u->my, row, col);
}
void im_tip(ui *u, const char *text) {
    ui_w *n = u->im.last;
    if (!text) return;
    n->tipped = true;
    if (n->tip && !strcmp(n->tip, text)) return;
    free(n->tip);
    if (!(n->tip = _strdup(text))) abort();
}
void im_popup(ui *u) {
    ui_w *n = u->im.last;
    if (!n->menu) n->menu = ui_menu_popup(u);
    u->im.menu = n->menu, u->im.in = 0;
}

/* ---- menus: filled again in every frame ---- */
void im_menu(ui *u, const char *title) {
    ui_menu *m = NULL;
    for (int i = 0; i < u->nmenus; i++)
        if (!strcmp(u->menus[i]->title, title)) m = u->menus[i];
    if (!m) m = ui_menu_add(u, title), u->dirty = true;
    u->im.in = 0;
    if ((u->im.menu = m)) m->n = 0;
}
static menu_item *item(ui *u, int kind, const char *text, const char *icon) {
    ui_menu *m = u->im.menu;
    bool off = u->im.off;
    u->im.off = false;
    if (!m || m->n == MENU_MAX || u->im.in < 0) return NULL;
    menu_item *i = &m->it[m->n++];
    SET(i->kind, kind);
    set_str(u, i->text, sizeof i->text, text);
    set_str(u, i->icon, sizeof i->icon, icon);
    i->box = false, i->in = u->im.in;
    SET(i->off, off);
    return i;
}
static bool picked(const ui *u, const menu_item *i) { return i && u->im.kind == EV_ITEM && u->im.what == i; }
bool im_item(ui *u, const char *text, const char *icon) { return picked(u, item(u, MI_ITEM, text, icon)); }
bool im_tick(ui *u, const char *text, bool on) {
    menu_item *i = item(u, MI_ITEM, text, NULL);
    if (i) i->box = true, i->on = on; /* a menu is only drawn after the frame that changed it */
    return picked(u, i);
}
void im_tick_panel(ui *u, const char *id, const char *text) {
    bool open = im_is_open(u, id);
    if (im_tick(u, text, open)) im_open(u, id, !open);
}
void im_submenu(ui *u, const char *text, const char *icon) {
    u->im.in = 0;
    u->im.in = item(u, MI_SUB, text, icon) ? u->im.menu->n : -1; /* -1: no room, so neither for what would be in it */
}
void im_submenu_end(ui *u) { u->im.in = 0; }
void im_menu_line(ui *u) { item(u, MI_LINE, NULL, NULL); }
void im_menu_slider(ui *u, const char *text, float *value, float lo, float hi) {
    menu_item *i = item(u, MI_SLIDER, text, NULL);
    if (i) i->num = value, i->lo = lo, i->hi = hi;
}
