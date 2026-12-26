/* im.c - the frame style of im.h, on top of the lasting widgets in ui.c. Each call finds its widget, or makes it. */
#include "ui_int.h" /* first: it says which Windows version, and some compilers' headers pick an older one */
#include "widgets/widget.h"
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
    if (u->over == w) u->over = NULL;
}
static void panel_end(ui *u);
/* im_button_text goes before its button. After it, the text would silently end up on the next one, or on none. */
static void words_lost(ui *u) {
    struct im *m = &u->im;
    if (!m->words) return;
    m->words = NULL;
    if (!m->words_are[0]) return; /* "": no text, on purpose */
    m->lost++;
#ifndef NDEBUG
    static unsigned told[8]; /* once for each text, not in every frame */
    static int n;
    unsigned h = 5381;
    char say[256];
    for (const char *s = m->words_are; *s; s++) h = h * 33 ^ (unsigned char)*s;
    for (int i = 0; i < n; i++)
        if (told[i] == h) return;
    if (n == 8) return;
    told[n++] = h;
    snprintf(say, sizeof say, "im.h: no button took im_button_text(\"%s\"): call it right before im_icon_button or im_toggle\n", m->words_are);
    fputs(say, stderr), fflush(stderr);
    OutputDebugStringA(say);
#endif
}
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
    m->keys = m->drops = m->follow = false, m->nfirst = 0;
    m->panel = NULL, m->last = NULL, m->menu = NULL, m->stick = 0, m->off = false, m->gap = 0, m->words = NULL;
    m->at = m->move = m->opened = false, m->due = 0, m->in = 0;
    u->animate = false;
    m->fn(u, m->app);
    ui_confirm_frame(u);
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
    ui_terms_read(u);
    if (!u->im.fn) return;
    if (u->im.time > 0) pass(u, passed(u));
    settle(u);
}
bool ui_shortcut(ui *u, int vk, int mods) {
    struct im *m = &u->im;
    if (!m->fn || m->busy || !m->keys || (u->focus && u->focus->comp) || (u->focus && u->focus->editing)) return false;
    m->kind = EV_KEY, m->key = vk, m->key_mods = mods, m->key_taken = false;
    pass(u, passed(u));
    m->kind = EV_NONE;
    if (!m->key_taken) return false;
    u->dirty = true;
    settle(u);
    return true;
}
void ui_keys_event(ui_w *w, int vk, int mods, const char *text) {
    ui *u = w->p->u;
    u->im.key = vk, u->im.key_mods = mods, u->im.typed = text;
    ui_event(u, EV_KEYS, w);
    u->im.typed = NULL;
}
void ui_tell(ui *u, const char *what, const char *text) {
    u->im.told = text, u->im.told_taken = false;
    ui_event(u, EV_TOLD, what);
    u->im.told = NULL;
}
bool ui_told(ui *u, const char *what, const char **text) {
    struct im *m = &u->im;
    if (m->kind != EV_TOLD || m->told_taken || strcmp(what, m->what)) return false;
    if (text) *text = m->told;
    return m->told_taken = true;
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
static bool text_uses(const ui_w *w, int vk, int mods) {
    bool ctrl = mods & UI_CTRL && !(mods & UI_ALT);
    if (w->free_arrows && (vk == VK_UP || vk == VK_DOWN)) return false;
    if (w->lines && (vk == VK_RETURN || vk == VK_PRIOR || vk == VK_NEXT)) return true;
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
#define HELD (UI_SHIFT | UI_CTRL | UI_ALT)
static bool fits(int mods, int held) { /* what im_key was asked for, what is held down */
    int want = mods & HELD;
    return mods & UI_ANY ? (held & want) == want && !((held ^ want) & UI_ALT) : (held & HELD) == want;
}
static bool takes_all(const ui *u) { return u->focus && u->focus->keys && u->focus->enabled; } /* a terminal has the keyboard */
bool ui_first(const ui *u, int vk, int mods) {
    for (int i = 0; i < u->im.nfirst; i++)
        if (u->im.first[i].key == vk && fits(u->im.first[i].mods, mods)) return true;
    return false;
}
bool im_key(ui *u, int key, int mods) {
    struct im *m = &u->im;
    int held = m->key_mods & HELD;
    m->keys = true;
    if (mods & UI_FIRST && m->nfirst < (int)(sizeof m->first / sizeof *m->first)) m->first[m->nfirst].key = key, m->first[m->nfirst++].mods = mods;
    if (m->kind != EV_KEY || m->key_taken || shut_out(u) || m->key != key || !fits(mods, held)) return false;
    if (takes_all(u)) {
        if (!(mods & UI_FIRST)) return false;
    } else if (u->focus && u->focus->enabled && (ui_types(u->focus) ? text_uses(u->focus, key, held) : u->by_tab && widget_uses(key, held))) return false;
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
static bool jobs_left; /* not in the ui: im_run has none to ask when it returns */
void im_jobs_wait(ui *u, double seconds) { u->im.job_limit = true, u->im.job_wait = seconds > 0 ? seconds : 0; }
bool im_jobs_left(void) { return jobs_left; }
bool ui_jobs_end(ui *u) { /* the jobs themselves stay: the app still points to them */
    ULONGLONG since = GetTickCount64(), most = jobs_left ? 0 : (ULONGLONG)(fmin(u->im.job_wait, 1e6) * 1000);
    bool all = true;
    for (im_job *j = u->im.jobs; j; j = j->next) im_job_stop(j); /* all first, so they wind down together */
    for (im_job *j = u->im.jobs; j; j = j->next) {
        ULONGLONG past = GetTickCount64() - since;
        all &= WaitForSingleObject(j->thread, !u->im.job_limit ? INFINITE : past < most ? (DWORD)(most - past) : 0) == WAIT_OBJECT_0;
    }
    jobs_left = !all;
    return all;
}
bool ui_jobs_free(ui *u) {
    if (!ui_jobs_end(u)) return false;
    for (im_job *j = u->im.jobs, *n; j; j = n) n = j->next, job_free(j);
    u->im.jobs = NULL;
    return true;
}

/* ---- panels ---- */
static ui_panel *find(ui *u, const char *id) {
    for (int i = 0; i < u->npanels; i++)
        if (!strcmp(u->panels[i]->id, id)) return u->panels[i];
    return NULL;
}
#define PAD 12.0f /* around a panel's widgets, without im_pad */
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
    float pad = u->im.pad;
    words_lost(u);
    if (!p) return;
    line_end(u);
    if (u->im.fit_w) fit(u, &p->dw, &p->base.w, fmaxf(u->im.flow.widest + pad, ceilf(ui_text_width(u, p->title)) + 72));
    if (u->im.fit_h) fit(u, &p->dh, &p->base.h, ui_title_h(p) + u->im.flow.bottom + pad);
    float content = p->scrolls == u->im.serial ? u->im.flow.bottom + pad : 0;
    if (content != p->content) p->content = content, u->dirty = true;
    if (content > 0 && p->show) { /* im_show, now that the height of everything is known */
        float h = ui_panel_body(p).h, y = p->scroll;
        if (p->show_to > y + h) y = p->show_to - h;
        if (p->show_from < y) y = p->show_from;
        ui_panel_scroll_to(p, y);
    }
    ui_panel_scroll_to(p, content > 0 ? p->scroll : 0);
    p->show = false, u->im.panel = NULL;
}
void im_scroll(ui *u) { u->im.panel->scrolls = u->im.serial; }
void im_show(ui *u) {
    ui_panel *p = u->im.panel;
    const ui_w *n = u->im.last;
    if (n) p->show = true, p->show_from = n->r.y - PAD, p->show_to = n->r.y + n->r.h + PAD;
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
        f->top = !flow ? *y : f->any ? f->bottom + GAP + m->gap : m->pad + m->gap;
        if (flow) *x = m->pad, f->line++;
    } else *x = f->right + GAP + m->gap;
    bool fill_x = *w <= 0, fill_y = *h <= 0;
    if (fill_x) *w = fmaxf(8, p->dw - m->pad + *w - *x);
    if (fill_y) *h = fmaxf(8, p->dh - ui_title_h(p) - m->pad + *h - f->top);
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
float ui_real_width(ui *u, im_pos pos, float w) {
    const struct im *m = &u->im;
    const ui_panel *p = m->panel;
    bool fill = w <= 0;
    if (!p) return w;
    if (fill) w = fmaxf(8, p->dw - m->pad + w - (pos.x != IM_FIT ? pos.x : pos.y == 1 && m->flow.any ? m->flow.right + GAP + m->gap : m->pad));
    return (m->stick ? m->stick & UI_GROW_X : fill) ? fmaxf(8, w + ui_panel_rect(p).w - p->dw) : w;
}

bool im_panel(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent) {
    panel_end(u);
    ui_panel *p = find(u, id);
    bool at = u->im.at, move = u->im.move;
    u->im.last = NULL, u->im.at = u->im.move = u->im.opened = false;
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
    } else if (move) ui_panel_put(p, u->im.where);
    if (!p->visible || p->collapsed) return false;
    p->ran = u->im.serial;
    u->im.panel = p, u->im.pad = PAD, u->im.fit_w = w <= 0, u->im.fit_h = h <= 0;
    u->im.flow = (struct im_flow){.line = -1};
    return true;
}
void im_place(ui *u, ui_rect where) { u->im.at = true, u->im.move = false, u->im.where = where; }
void im_move(ui *u, ui_rect where) { u->im.move = true, u->im.at = false, u->im.where = where; }
void im_pad(ui *u, float room) { u->im.pad = room; }
ui_rect im_room(ui *u) {
    const ui_panel *p = u->im.panel;
    float pad = u->im.pad;
    if (!p) return (ui_rect){0};
    ui_rect b = ui_panel_body(p);
    return (ui_rect){pad, pad, fmaxf(8, b.w - 2 * pad), fmaxf(8, b.h - 2 * pad)};
}
static void resize_dialog(float *design, float *now, float want) { /* for this opening; a size the user gave it stays */
    if (want <= 0) return;
    if (*now == *design) *now = want;
    *design = want;
}
bool im_dialog(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent, bool *open) {
    panel_end(u);
    ui_panel *p = find(u, id);
    u->im.last = NULL, u->im.at = u->im.move = u->im.opened = false;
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
        resize_dialog(&p->dw, &p->base.w, w), resize_dialog(&p->dh, &p->base.h, h);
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

/* ---- widgets: each kind has its own file in widgets/ ---- */
void im_stick(ui *u, int flags) { u->im.stick = flags; }
void im_disabled(ui *u, bool disabled) { u->im.off = disabled; }
void im_gap(ui *u, float extra) { u->im.gap = extra; }
void im_button_text(ui *u, const char *text) {
    words_lost(u);
    u->im.words = text;
    ui_copy(u->im.words_are, sizeof u->im.words_are, text ? text : "");
}
ui_w *im_last(ui *u) { return u->im.last; }
ui_w *im_find(ui *u, const char *panel, const void *var, const char *text) {
    const ui_panel *p = find(u, panel);
    for (ui_w *n = p && p->visible && !p->collapsed ? p->first : NULL; n; n = n->next) {
        if (n->hidden || (var && n->var != var)) continue;
        if (!text || !strcmp(n->text, text) || !strcmp(n->icon, text) || (n->para && !strcmp(n->para, text)) || (n->tipped && !strcmp(n->tip, text))) return n;
    }
    return NULL;
}
void im_run_later(ui *u) { ui_later_run(u); }

bool im_fit(char *to, size_t cap, const char *text) { return cap && ui_copy(to, cap, text ? text : ""); }
void ui_set_str(ui *u, char *to, size_t cap, const char *s) {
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
static ui_w *find_w(ui_panel *p, const ui_kind *kind, float x, float y, bool flow, uintptr_t key) {
    if (flow && key)
        for (ui_w *n = p->first; n; n = n->next)
            if (n->flow && n->kind == kind && n->key == key && n->seen != p->u->im.serial) return n;
    for (ui_w *n = p->first; n; n = n->next)
        if (n->kind == kind && n->flow == flow && n->r.x == x && n->r.y == y && (!flow || (n->seen != p->u->im.serial && !n->hidden))) return n;
    for (ui_w *n = kind->plain ? p->first : NULL; n; n = n->next)
        if (n->kind == kind && n->hidden) return n->flow = flow, n; /* these have nothing to lose, so any old one will do */
    return NULL;
}
ui_w *ui_w_get(ui *u, const ui_kind *kind, im_pos pos, float w, float h, const void *var, const char *text, bool *now) {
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
    ui_w *n = find_w(p, kind, x, y, flow, key);
    if (!n) {
        n = ui_add(p, m->last, kind, (ui_rect){x, y, w, h});
        n->fresh = true, n->sort_col = -1, n->flow = flow, n->key = key;
        u->dirty = true;
    } else n->fresh = false;
    bool sure = n->key == key; /* another widget that now stands in its place must not get its click */
    n->seen = m->serial, n->key = key, n->var = var;
    SET(n->hidden, false);
    SET(n->enabled, !m->off);
    SET(n->stick, m->stick);
    SET(n->r.x, x);
    SET(n->r.y, y);
    SET(n->r.w, w);
    SET(n->r.h, h);
    if (n->menu) n->menu->n = 0; /* im_popup fills it again */
    n->tipped = n->no_focus = n->no_wheel = false;
    words_lost(u);
    m->off = false, m->stick = 0, m->gap = 0, m->last = n, n->cursor = UI_ARROW;
    *now = sure && m->kind == EV_CHANGE && m->what == n;
    return n;
}
void ui_sync(ui *u, ui_w *w, double *v, double lo, double hi, bool now) {
    w->lo = lo, w->hi = hi;
    if (now) *v = w->val;
    else SET(w->val, clampd(*v, lo, hi));
}
bool ui_sync_int(ui *u, ui_w *w, int *v, int lo, int hi, bool now) {
    double d = *v;
    ui_sync(u, w, &d, lo, hi, now);
    if (now) *v = (int)d;
    return now;
}
bool ui_sync_bool(ui *u, ui_w *w, bool *v, bool now) {
    int i = *v;
    ui_sync_int(u, w, &i, 0, 1, now);
    *v = i != 0;
    return now;
}
void ui_set_items(ui *u, ui_w *w, const char *const *a, const char *const *b, int n) {
    if (w->items != a || w->tips != b || w->nitems != n) w->items = a, w->tips = b, w->nitems = n, u->dirty = true;
}

void ui_set_long(ui *u, char **to, const char *s) {
    if (*to && !strcmp(*to, s)) return;
    free(*to);
    if (!(*to = _strdup(s))) abort();
    u->dirty = true;
}
void im_focus(ui *u, int bytes) { ui_focus(u->im.last, bytes); }
void im_focus_none(ui *u) { ui_focus_none(u); }
void im_no_focus(ui *u) { u->im.last->no_focus = true; }
void im_no_wheel(ui *u) { u->im.last->no_wheel = true; }
void im_free_arrows(ui *u) { u->im.last->free_arrows = true; }
void im_cursor(ui *u, int cursor) { u->im.last->cursor = cursor; }

/* ---- after a widget: those for lists are in widgets/list.c ---- */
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
    ui_set_str(u, i->text, sizeof i->text, text);
    ui_set_str(u, i->icon, sizeof i->icon, icon);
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
bool im_menu_themes(ui *u) {
    char path[PATH_CAP];
    int pick = -1;
    ui_themes_find(u);
    for (int i = 0; i < u->nthemes; i++)
        if (im_tick(u, u->themes[i].name, !_stricmp(u->themes[i].file, ui_used_theme(u)))) pick = i;
    if (pick >= 0) ui_use_theme_file(u, ui_theme_path(u, u->themes[pick].file, path, sizeof path));
    return pick >= 0;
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
