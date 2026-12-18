/* ui.c - panels, widgets, menus and input. Knows nothing about the OS window, so tests drive it directly. */
#include "ui_int.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

bool ui_copy(char *to, size_t cap, const char *s) {
    size_t n = strnlen(s, cap);
    if (n == cap)
        for (n = cap - 1; n && ((unsigned char)s[n] & 0xc0) == 0x80;) n--;
    if (!strncmp(to, s, n) && !to[n]) return false;
    memcpy(to, s, n);
    to[n] = 0;
    return true;
}

/* ---- app ---- */
ui *ui_create(const char *font_dir, const char *icon_dir) {
    ui *u = calloc(1, sizeof *u);
    if (!u) return NULL;
    ui_theme_default(&u->th);
    u->scale = u->faded = 1;
    u->normal_w = 1000, u->normal_h = 700;
    u->w = u->base_w = 1000, u->h = u->base_h = 700, u->min_w = 400, u->min_h = 300;
    u->mx = u->my = -1000;
    u->pop_hot = u->pop_drag = -1;
    u->dirty = u->caret_on = u->focused = true;
    snprintf(u->icon_dir, sizeof u->icon_dir, "%s", icon_dir);
    ui_watch_file(&u->wicons, icon_dir);
    if (!ui_gfx_init(u, font_dir)) {
        ui_gfx_free(u);
        free(u);
        return NULL;
    }
    return u;
}
static void w_free(ui_w *w) {
    for (int k = 0; k < w->nundo; k++) free(w->undo[k].s);
    free(w->buf);
    free(w->comp);
    free(w->map);
    free(w->open);
    free(w->para);
    free(w->tip);
    free(w);
}
/* A widget that is not shown keeps its state for when it comes back, but only the latest ones do: with names that change all
 * the time there would be more and more. Not while the app's calls or our callers may hold one: only from ui_tick. */
#define KEEP_HIDDEN 128
static void forget_old(ui *u, ui_panel *p) {
    int hidden = 0;
    for (const ui_w *w = p->first; w; w = w->next) hidden += w->hidden;
    for (; hidden > KEEP_HIDDEN; hidden--) {
        ui_w *old = NULL, *before = NULL, *prev = NULL;
        for (ui_w *w = p->first; w; prev = w, w = w->next)
            if (w->hidden && (!old || w->seen < old->seen)) old = w, before = prev;
        *(before ? &before->next : &p->first) = old->next;
        if (p->last == old) p->last = before;
        for (int i = 0; i < u->npanels; i++)
            if (u->panels[i]->back == old) u->panels[i]->back = NULL;
        for (int i = 0; i < u->npopups; i++)
            if (u->popups[i] == old->menu) free(old->menu), u->popups[i] = u->popups[--u->npopups], old->menu = NULL;
        if (u->im.last == old) u->im.last = NULL;
        if (u->tip_w == old) u->tip_w = NULL;
        if (u->open_w == old) u->open_w = NULL;
        w_free(old);
    }
}
void ui_destroy(ui *u) {
    if (!u) return;
    ui_jobs_free(u);
    for (int i = 0; i < u->npanels; i++) {
        for (ui_w *w = u->panels[i]->first, *n; w; w = n) {
            n = w->next;
            w_free(w);
        }
        free(u->panels[i]);
    }
    for (int i = 0; i < u->nmenus; i++) free(u->menus[i]);
    for (int i = 0; i < u->npopups; i++) free(u->popups[i]);
    ui_pictures_free(u);
    ui_gfx_free(u);
    free(u);
}
ui_theme *ui_get_theme(ui *u) { return &u->th; }
void ui_changed(ui *u) { u->dirty = true; }
void ui_set_locked(ui *u, bool locked) { u->locked = locked; }
void ui_set_title(ui *u, const char *title) { if (ui_copy(u->title, sizeof u->title, title)) u->retitle = u->dirty = true; }
void ui_set_taskbar_title(ui *u, const char *title) { if (ui_copy(u->taskbar, sizeof u->taskbar, title ? title : "")) u->retitle = true; }
void ui_set_size(ui *u, float w, float h, float min_w, float min_h) {
    u->min_w = min_w, u->min_h = min_h;
    u->normal_w = fmaxf(w, min_w), u->normal_h = fmaxf(h, min_h);
    u->resize = true;
    if (!u->hwnd) ui_resize(u, u->normal_w, u->normal_h);
}
void ui_get_size(const ui *u, float *w, float *h) { *w = u->normal_w, *h = u->normal_h; }
bool ui_is_maximized(const ui *u) { return u->full_now ? u->before.showCmd == SW_SHOWMAXIMIZED : u->maximized; }
bool ui_is_fullscreen(const ui *u) { return u->full; }
void *ui_window(const ui *u) { return u->hwnd; }
void ui_quit(ui *u) { u->quit = true; if (u->hwnd) PostMessageW(u->hwnd, WM_CLOSE, 0, 0); }
void ui_set_mods(ui *u, int mods) { u->mods = mods; }
void ui_use_theme_file(ui *u, const char *path) {
    ui_watch_file(&u->wtheme, path);
    ui_theme_load(&u->th, path);
    u->dirty = true;
}
void ui_use_theme(ui *u, const char *name) {
    char file[128], path[PATH_CAP];
    snprintf(file, sizeof file, "ui/themes/%s.ini", name);
    ui_use_theme_file(u, ui_beside_exe(file, path, sizeof path));
}
void ui_use_layout_file(ui *u, const char *path) {
    ui_watch_file(&u->wlayout, path);
    ui_layout_load(u, NULL);
    u->w = u->normal_w = u->base_w, u->h = u->normal_h = u->base_h;
    u->dirty = true;
}
void ui_resize(ui *u, float w, float h) {
    u->w = w, u->h = h, u->dirty = true;
    for (int i = 0; i < u->npanels; i++)
        if (u->panels[i]->flags & UI_DIALOG && !u->panels[i]->moved) u->panels[i]->center = true;
}

/* ---- geometry ---- */
bool ui_in(ui_rect r, float x, float y) { return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h; }
static ui_rect anchored(ui_rect r, float dw, float dh, int f) {
    if (f & UI_GROW_X) r.w = fmaxf(8, r.w + dw);
    else if (f & UI_STICK_RIGHT) r.x += dw;
    if (f & UI_GROW_Y) r.h = fmaxf(8, r.h + dh);
    else if (f & UI_STICK_BOTTOM) r.y += dh;
    return r;
}
/* Panels follow the app's size in whole grid steps, so they stay in line with each other at any size. */
static float steps(const ui *u, float d) { return floorf(d / u->th.grid) * u->th.grid; }
static ui_rect full_rect(const ui_panel *p) {
    const ui *u = p->u;
    return anchored(p->base, steps(u, u->w - u->base_w), steps(u, u->h - u->base_h), p->stick);
}
ui_rect ui_panel_rect(const ui_panel *p) {
    ui_rect r = full_rect(p);
    if (p->collapsed) r.h = p->u->th.title_height;
    return r;
}
float ui_title_h(const ui_panel *p) { return p->flags & UI_NO_TITLE ? 0 : p->u->th.title_height; }
ui_rect ui_w_rect(const ui_w *w) {
    const ui_panel *p = w->p;
    ui_rect pr = ui_panel_rect(p), r = w->r;
    if (p->collapsed) pr.h = full_rect(p).h;
    r = anchored(r, pr.w - p->dw, pr.h - p->dh, w->stick);
    r.x += pr.x, r.y += pr.y + ui_title_h(p);
    return r;
}
ui_rect ui_where(const ui_w *w) { return ui_w_rect(w); }
ui_rect ui_title_button(const ui_panel *p, int i) {
    ui_rect r = ui_panel_rect(p);
    float h = p->u->th.title_height, s = h - 6;
    return (ui_rect){r.x + r.w - (float)(2 - i) * (s + 4) - 1, r.y + 3, s, s};
}
static bool own_bar(const ui *u) { return u->title[0] && !u->full; }
float ui_frame_w(const ui *u) { return own_bar(u) && !u->maximized ? u->th.frame : 0; }
float ui_bar_h(const ui *u) { return !u->full && (u->nmenus || u->title[0]) ? ui_frame_w(u) + u->th.row_height + 6 : 0; }
ui_rect ui_body(const ui *u) {
    float f = ui_frame_w(u), b = ui_bar_h(u);
    return (ui_rect){f, b, fmaxf(8, u->w - 2 * f), fmaxf(8, u->h - b - f)};
}
ui_rect ui_window_button(const ui *u, int cmd) {
    float f = ui_frame_w(u), s = u->th.row_height - 4, h = ui_bar_h(u) - f;
    return (ui_rect){u->w - f - 2 - (float)(UI_CLOSE + 1 - cmd) * (s + 6), f + floorf((h - s) / 2), s, s};
}
static int window_button_at(const ui *u, float x, float y) {
    for (int c = UI_MINIMIZE; own_bar(u) && c <= UI_CLOSE; c++)
        if (ui_in(ui_window_button(u, c), x, y)) return c;
    return UI_NO_COMMAND;
}
int ui_command(ui *u) {
    int c = u->command;
    u->command = UI_NO_COMMAND;
    return c;
}
/* Which edges of r are within `out` outside or `in` inside of the point. Near a corner: both. */
static int edges_at(ui_rect r, float x, float y, float out, float in, float corner) {
    if (!ui_in((ui_rect){r.x - out, r.y - out, r.w + 2 * out, r.h + 2 * out}, x, y)) return 0;
    float l = x - r.x, t = y - r.y, rr = r.x + r.w - x, b = r.y + r.h - y;
    int e = (l < in ? UI_EDGE_L : rr <= in ? UI_EDGE_R : 0) | (t < in ? UI_EDGE_T : b <= in ? UI_EDGE_B : 0);
    if (e & (UI_EDGE_L | UI_EDGE_R)) e |= t < corner ? UI_EDGE_T : b <= corner ? UI_EDGE_B : 0;
    else if (e) e |= l < corner ? UI_EDGE_L : rr <= corner ? UI_EDGE_R : 0;
    return e;
}
int ui_frame_hit(ui *u, float x, float y) {
    if (!own_bar(u)) return 0;
    int e = u->maximized ? 0 : edges_at((ui_rect){0, 0, u->w, u->h}, x, y, 0, fmaxf(5, u->th.frame), 14);
    if (e) return e;
    if (y >= ui_bar_h(u) || u->open || u->drop || window_button_at(u, x, y)) return 0;
    for (int i = 0; i < u->nmenus; i++)
        if (ui_in(u->menus[i]->bar, x, y)) return 0;
    return UI_CAPTION;
}
int ui_cursor(const ui *u) {
    if (u->open || u->drop) return UI_ARROW;
    bool we = u->edge & (UI_EDGE_L | UI_EDGE_R), ns = u->edge & (UI_EDGE_T | UI_EDGE_B);
    if (we && ns) return !(u->edge & UI_EDGE_L) == !(u->edge & UI_EDGE_T) ? UI_SIZE_NWSE : UI_SIZE_NESW;
    if (we || ns) return we ? UI_SIZE_WE : UI_SIZE_NS;
    const ui_w *w = u->capture ? u->capture : u->pan ? u->pan : u->hot;
    if (!w || !w->enabled) return UI_ARROW;
    return w->cursor != UI_ARROW ? w->cursor : u->hot && u->hot->type == W_TEXT ? UI_IBEAM : UI_ARROW;
}

void ui_tag_rects(ui_w *w, ui_rect *o) {
    ui_rect r = ui_w_rect(w);
    float h = w->p->u->th.row_height, x = r.x, y = r.y;
    for (int i = 0; i < w->nitems; i++) {
        float tw = ui_text_width(w->p->u, w->items[i]) + 16;
        if (x > r.x && x + tw > r.x + r.w) x = r.x, y += h + 6;
        o[i] = (ui_rect){x, y, tw, h};
        x += tw + 6;
    }
}

void ui_tab_rects(ui_w *w, ui_rect *o) {
    ui_rect r = ui_w_rect(w);
    for (int i = 0; i < w->nitems; i++) {
        o[i] = (ui_rect){r.x, r.y, ui_text_width(w->p->u, w->items[i]) + (w->tips ? 42 : 20), r.h};
        r.x += o[i].w + 2;
    }
}
static int item_at(ui_w *w, float x, float y) { /* tab, tag, rating tile or joined button; -1 for none */
    ui_rect q[32], r = ui_w_rect(w);
    if (w->type == W_CHOICE || w->type == W_RATING) {
        int n = w->type == W_RATING ? 7 : w->nitems, i = (int)((x - r.x) / (r.w / (float)n));
        return ui_in(r, x, y) && i < n ? i : -1;
    }
    if (w->type == W_TABS) ui_tab_rects(w, q);
    else ui_tag_rects(w, q);
    for (int i = 0; i < w->nitems; i++)
        if (ui_in(q[i], x, y)) return i;
    return -1;
}

/* list: rows are never created up front, only asked for while visible */
ui_rect ui_list_body(const ui_w *w) {
    ui_rect r = ui_w_rect(w);
    const ui_theme *t = &w->p->u->th;
    float head = 0;
    for (int i = 0; i < w->ncols; i++)
        if (w->cols[i].title && w->cols[i].width >= 0) head = t->row_height;
    return (ui_rect){r.x + t->line, r.y + (head > 0 ? head : t->line), r.w - t->scrollbar - t->line, r.h - (head > 0 ? head : t->line) - t->line};
}
ui_rect ui_list_col(const ui_w *w, int i) {
    ui_rect r = ui_w_rect(w), b = ui_list_body(w);
    float fixed = 0, x = b.x;
    for (int k = 0; k < w->ncols; k++) fixed += fmaxf(0, w->cols[k].width);
    for (int k = 0;; k++) {
        float cw = w->cols[k].width != 0 ? fmaxf(0, w->cols[k].width) : fmaxf(20, b.w - fixed);
        if (k == i) return (ui_rect){x, r.y, cw, b.y - r.y};
        x += cw;
    }
}
static int col_at(const ui_w *w, float x, float y) {
    for (int i = 0; w->sortable && i < w->ncols; i++)
        if (ui_in(ui_list_col(w, i), x, y)) return i;
    return -1;
}
float ui_row_h(const ui_w *w) { return w->row_h > 0 ? w->row_h : w->p->u->th.row_height; }
static int row_under(const ui_w *w, float y) { return (int)(((double)(y - ui_list_body(w).y) + w->scroll) / (double)ui_row_h(w)); }
bool ui_list_at(const ui_w *w, float x, float y, int *row, int *col) {
    if (!ui_in(ui_list_body(w), x, y) || (*row = row_under(w, y)) >= w->rows) return false;
    for (*col = w->ncols - 1; *col > 0 && (w->cols[*col].width < 0 || x < ui_list_col(w, *col).x);) --*col;
    return true;
}
static double list_max(const ui_w *w) {
    double v = w->rows * (double)ui_row_h(w) - (double)ui_list_body(w).h;
    return v > 0 ? v : 0;
}
void ui_list_limit(ui_w *w) {
    double max = list_max(w);
    if (w->scroll > max) w->scroll = max;
    if (w->scroll_to > max) w->scroll_to = max;
}
float ui_list_max(const ui_w *w) { return (float)list_max(w); }
ui_rect ui_list_thumb(const ui_w *w) {
    ui_rect r = ui_w_rect(w), b = ui_list_body(w);
    float sb = w->p->u->th.scrollbar, track = r.h - 2 * sb;
    double max = list_max(w);
    if (max <= 0 || track < 24) return (ui_rect){0};
    float h = fmaxf(20, (float)((double)track * (double)b.h / (max + (double)b.h)));
    return (ui_rect){r.x + r.w - sb, r.y + sb + (float)((double)(track - h) * clampd(w->scroll / max, 0, 1)), sb, h};
}
void ui_list_show(ui_w *w, int row, double room) {
    double rh = (double)ui_row_h(w), h = (double)ui_list_body(w).h, y = row * rh;
    room = clampd(room, 0, (h - rh) / 2 > 0 ? (h - rh) / 2 : 0);
    if (y < w->scroll_to) w->scroll_to = y - room;
    if (y + rh > w->scroll_to + h) w->scroll_to = y + rh - h + room;
    w->scroll_to = clampd(w->scroll_to, 0, list_max(w));
}

/* ---- menus ---- */
ui_menu *ui_menu_add(ui *u, const char *title) {
    ui_menu *m = u->nmenus < 12 ? calloc(1, sizeof *m) : NULL;
    if (!m) return NULL;
    snprintf(m->title, sizeof m->title, "%s", title);
    u->menus[u->nmenus++] = m;
    return m;
}
ui_menu *ui_menu_popup(ui *u) {
    for (int i = 0; u->npopups == 12 && i < u->npanels; i++) /* take one that is not in use */
        for (ui_w *w = u->panels[i]->first; w; w = w->next)
            if (w->hidden && w->menu) {
                ui_menu *m = w->menu;
                return w->menu = NULL, m;
            }
    ui_menu *m = u->npopups < 12 ? calloc(1, sizeof *m) : NULL;
    if (!m) return NULL;
    m->popup = true;
    return u->popups[u->npopups++] = m;
}

static void place_bar(ui *u) {
    float f = ui_frame_w(u), x = f + (u->title[0] ? 28 : 4), h = ui_bar_h(u) - f;
    for (int i = 0; i < u->nmenus; i++) {
        float w = ui_text_width(u, u->menus[i]->title) + 16;
        u->menus[i]->bar = (ui_rect){x, f, w, h};
        x += w;
    }
}
int ui_pop_count(ui *u) { return u->open ? u->open->n : u->drop ? u->drop->nitems : 0; }
float ui_pop_row_h(const ui *u) { return u->th.row_height + 2; }
int ui_pop_sub(const ui *u) {
    const ui_menu *m = u->open;
    return m && u->sub > 0 && u->sub <= m->n && m->it[u->sub - 1].kind == MI_SUB && !m->it[u->sub - 1].off ? u->sub : 0;
}
bool ui_pop_in(const ui *u, int i, int in) { return u->open ? u->open->it[i].in == in : !in; }
pop_view ui_pop_view(ui *u, int in) {
    int n = ui_pop_count(u);
    float w = in ? 48.0f : 120.0f, rh = ui_pop_row_h(u), room = u->h, below = 0;
    pop_view v = {.rows = 0};
    ui_rect d = u->drop ? ui_w_rect(u->drop) : (ui_rect){0};
    for (int i = 0; i < n; i++) {
        if (!ui_pop_in(u, i, in)) continue;
        v.rows++;
        if (u->drop) continue;
        const menu_item *m = &u->open->it[i];
        float t = ui_text_width(u, m->text) + (strchr(m->text, '\t') ? 24 : 0);
        w = fmaxf(w, m->kind == MI_SLIDER ? 2 * (t + 48) : t + 24 + (m->box ? 22 : 0) + (m->icon[0] ? 26 : 0) + (m->kind == MI_SUB ? 18 : 0));
    }
    if (u->drop) below = u->h - d.y - d.h + 1, room = (float)v.rows * rh + 4 <= below ? below : fmaxf(below, d.y + 1);
    else if (!in && !u->open->popup) room = u->h - ui_bar_h(u) + 1;
    int fits = (int)((room - 4) / rh);
    v.shown = v.rows <= fits ? v.rows : fits < 1 ? 1 : fits;
    v.first = (int)clampd(u->pop_first[in > 0], 0, v.rows - v.shown);
    float h = (float)v.shown * rh + 4;
    if (u->drop) v.r = (ui_rect){d.x, h <= below ? d.y + d.h - 1 : d.y - h + 1, d.w, h};
    else if (in) { /* beside its item, on the side with room */
        pop_view p = ui_pop_view(u, 0);
        float y = p.r.y - (float)p.first * rh, x = p.r.x + p.r.w - 1;
        for (int i = 0; i < in - 1; i++) y += ui_pop_in(u, i, 0) ? rh : 0;
        if (x + w > u->w) x = p.r.x - w + 1 >= 0 ? p.r.x - w + 1 : fmaxf(0, u->w - w); /* no room at all: over it */
        v.r = (ui_rect){x, fmaxf(0, fminf(y, u->h - h)), w, h};
    } else if (u->open->popup) v.r = (ui_rect){fminf(u->pop_x, fmaxf(0, u->w - w)), u->pop_y + h > u->h ? fmaxf(0, u->pop_y - h) : u->pop_y, w, h};
    else v.r = (ui_rect){fminf(u->open->bar.x, fmaxf(0, u->w - w)), ui_bar_h(u) - 1, w, h};
    return v;
}
ui_rect ui_pop_rect(ui *u, int in) { return ui_pop_view(u, in).r; }
static bool usable(const ui *u, int i, int in) {
    return u->drop || (u->open->it[i].in == in && u->open->it[i].kind != MI_LINE && !u->open->it[i].off);
}
static bool in_pop(ui *u, float x, float y, int *in) { /* which part of the open menu is there; a submenu lies on top */
    *in = ui_pop_sub(u);
    if (*in && ui_in(ui_pop_rect(u, *in), x, y)) return true;
    *in = 0;
    return ui_pop_count(u) && ui_in(ui_pop_rect(u, 0), x, y);
}
static int pop_at(ui *u, float x, float y) {
    int in;
    if (!in_pop(u, x, y, &in)) return -1;
    pop_view v = ui_pop_view(u, in);
    int row = (int)floorf((y - v.r.y - 2) / ui_pop_row_h(u));
    if (row < 0 || row >= v.shown) return -1;
    row += v.first;
    for (int i = 0; i < ui_pop_count(u) && row >= 0; i++)
        if (ui_pop_in(u, i, in) && !row--) return usable(u, i, in) ? i : -1;
    return -1;
}
static int pop_step(const ui *u, int i, int d, int in) { /* the next item that can be picked, -1 for none */
    int n = u->open ? u->open->n : u->drop->nitems;
    for (int k = 0; k < n; k++)
        if (usable(u, i = (i + d + n) % n, in)) return i;
    return -1;
}
static void pop_open(ui *u, ui_menu *m) { u->open = m, u->sub = 0, u->pop_hot = -1, u->pop_first[0] = u->pop_first[1] = 0; }
static void pop_sub(ui *u, int in) { if (u->sub != in) u->sub = in, u->pop_first[1] = 0; }
static void pop_reveal(ui *u) { /* scrolls to what the keyboard is on */
    if (u->pop_hot < 0) return;
    int in = u->open ? u->open->it[u->pop_hot].in : 0, row = 0, *first = &u->pop_first[in > 0];
    for (int i = 0; i < u->pop_hot; i++) row += ui_pop_in(u, i, in);
    pop_view v = ui_pop_view(u, in);
    *first = row < v.first ? row : row >= v.first + v.shown ? row - v.shown + 1 : v.first;
}
static void drop_open(ui *u, ui_w *w) {
    u->drop = w, u->pop_hot = (int)w->val, u->pop_first[0] = 0;
    pop_reveal(u);
}
static void pop_close(ui *u) { pop_open(u, NULL), u->drop = NULL, u->pop_drag = -1, u->dirty = true; }
static void pop_slide(ui *u, int i, float x) {
    menu_item *m = &u->open->it[i];
    ui_rect r = ui_pop_rect(u, m->in);
    float qw = r.w - 2, tw = qw * 0.5f, sx = r.x + 1 + tw + 4, sw = qw - tw - 16;
    *m->num = floorf(m->lo + (float)clampd((double)((x - sx - 4) / (sw - 8)), 0, 1) * (m->hi - m->lo) + 0.5f);
}
static void changed(ui_w *w) {
    w->p->u->dirty = true;
    ui_event(w->p->u, EV_CHANGE, w);
}
static void pop_pick(ui *u, int i) {
    if (u->drop) {
        ui_w *w = u->drop;
        bool diff = (int)w->val != i;
        w->val = i;
        pop_close(u);
        if (diff) changed(w);
        return;
    }
    menu_item *m = &u->open->it[i];
    if (m->kind == MI_SUB && !m->off) pop_sub(u, i + 1);
    if (m->kind != MI_ITEM || m->off) return;
    if (!m->box) pop_close(u); /* ticked items leave the menu open so choices can be compared */
    ui_event(u, EV_ITEM, m);
    u->dirty = true;
}

/* ---- panels ---- */
ui_panel *ui_modal(const ui *u) {
    ui_panel *p = u->npanels ? u->panels[u->npanels - 1] : NULL; /* to_front keeps it there */
    return p && p->visible && p->flags & UI_MODAL ? p : NULL;
}
static void to_front(ui *u, ui_panel *p) { /* but a modal one stays in front of the others */
    int i = 0;
    while (i < u->npanels && u->panels[i] != p) i++;
    for (; i + 1 < u->npanels; i++) {
        const ui_panel *next = u->panels[i + 1];
        if (next->visible && next->flags & UI_MODAL && !(p->visible && p->flags & UI_MODAL)) break;
        u->panels[i] = u->panels[i + 1], u->panels[i + 1] = p;
    }
}
ui_panel *ui_panel_add(ui *u, const char *id, const char *title, float w, float h, int flags, ui_rgb accent) {
    ui_panel *p = u->npanels < 48 ? calloc(1, sizeof *p) : NULL;
    if (!p) return NULL;
    p->u = u, p->dw = w, p->dh = h, p->flags = flags, p->accent = accent, p->visible = 1;
    snprintf(p->id, sizeof p->id, "%s", id);
    snprintf(p->title, sizeof p->title, "%s", title);
    p->base = (ui_rect){24, 48, w, h}, p->loose = true;
    u->made[u->npanels] = p;
    u->panels[u->npanels++] = p;
    to_front(u, p);
    return p;
}
/* Puts panels nobody has placed in columns, left to right. Closed ones keep their place, so nothing jumps. */
void ui_place_loose(ui *u) {
    float gap = u->th.gap, bar = ui_bar_h(u), top = bar ? ceilf((bar + 6) / u->th.grid) * u->th.grid : gap, x = gap, y = top, widest = 0;
    for (int i = 0; i < u->npanels; i++) {
        ui_panel *p = u->made[i];
        if (!p->loose) continue;
        if (y > top && y + p->base.h > u->base_h - 12) x += widest + gap, y = top, widest = 0;
        if (p->base.x != x || p->base.y != y) p->base.x = x, p->base.y = y, u->dirty = true;
        y = ceilf((y + p->base.h + gap) / u->th.grid) * u->th.grid, widest = fmaxf(widest, p->base.w);
    }
}
static void raise_panel(ui *u, ui_panel *p) {
    u->active = p;
    to_front(u, p);
    u->dirty = true;
}
static void focus_on(ui *u, ui_w *w, bool keyboard);
void ui_release(ui *u) {
    pop_open(u, NULL), u->drop = NULL, u->pop_drag = -1;
    u->capture = u->hot = u->pan = NULL;
    if (u->focus && u->focus->comp) free(u->focus->comp), u->focus->comp = NULL;
    u->tip[0] = 0, u->tip_on = false;
    ui_drag_end(u);
}
void ui_panel_show(ui_panel *p, bool show) {
    ui *u = p->u;
    bool was = p->visible;
    p->visible = show;
    if (show) p->collapsed = 0, raise_panel(u, p);
    else {
        if (u->active == p) u->active = NULL;
        if (u->focus && u->focus->p == p) u->focus = NULL;
        if (u->hot && u->hot->p == p) u->hot = NULL;
        if (u->pan && u->pan->p == p) u->pan = NULL;
        if (was && p->flags & UI_MODAL) { /* behind those still open, and the keyboard goes back to where it was */
            const ui_w *b = p->back;
            for (int i = u->npanels - 1; i > 0; i--)
                if (u->panels[i] == p && u->panels[i - 1]->visible && u->panels[i - 1]->flags & UI_MODAL) u->panels[i] = u->panels[i - 1], u->panels[i - 1] = p;
            if (b && !b->hidden && b->enabled && b->p->visible && !b->p->collapsed) focus_on(u, p->back, p->back_tab);
            p->back = NULL;
        }
    }
    u->dirty = true;
}

/* ---- widgets: made and filled in by im.c ---- */
ui_w *ui_add(ui_panel *p, ui_w *after, int type, ui_rect r) {
    ui_w *n = calloc(1, sizeof *n);
    if (!n) abort(); /* out of memory while building the window: nothing sensible to show */
    n->p = p, n->type = type, n->r = r, n->enabled = true;
    ui_w **at = after ? &after->next : &p->first;
    n->next = *at, *at = n;
    if (!n->next) p->last = n;
    return n;
}
void ui_list_rows(ui_w *w, int rows) {
    w->rows = rows, w->hi = rows > 0 ? rows - 1 : 0;
    w->val = w->scroll = w->scroll_to = 0;
    w->p->u->dirty = true;
}

/* ---- tree ---- */
bool ui_node_has_kids(const ui_w *w, int i) { return i + 1 < w->nnodes && w->nodes[i + 1].depth > w->nodes[i].depth; }
static void tree_rows(ui_w *w) {
    int hide = 1 << 30;
    w->rows = 0;
    for (int i = 0; i < w->nnodes; i++) {
        if (w->nodes[i].depth > hide) continue;
        hide = w->open[i] ? 1 << 30 : w->nodes[i].depth;
        w->map[w->rows++] = i;
    }
    w->hi = w->rows ? w->rows - 1 : 0;
}
void ui_tree_nodes(ui_w *n, const ui_node *nodes, int count) {
    free(n->map);
    free(n->open);
    n->nodes = nodes, n->nnodes = count;
    n->map = calloc((size_t)count + 1, sizeof *n->map);
    n->open = calloc((size_t)count + 1, sizeof *n->open);
    if (!n->map || !n->open) abort();
    for (int i = 0; i < count; i++) n->open[i] = nodes[i].depth == 0;
    tree_rows(n);
    n->val = n->scroll = n->scroll_to = 0;
    n->p->u->dirty = true;
}
int ui_tree_node(const ui_w *w) { return w->rows ? w->map[(int)w->val] : -1; }
static void tree_flip(ui_w *w, int at) {
    int node = w->map[at], sel = ui_tree_node(w);
    w->open[node] = !w->open[node];
    tree_rows(w);
    for (int i = 0; i < w->rows && w->map[i] <= sel; i++) w->val = i; /* a hidden selection moves up to its folder */
    w->p->u->dirty = true;
    if (ui_tree_node(w) != sel) changed(w);
}
double ui_value(const ui_w *w) { return w->val; }
void ui_set_value(ui_w *w, double v) {
    w->val = clampd(v, w->lo, w->hi);
    if (w->type == W_LIST) ui_list_show(w, (int)w->val, 0), w->scroll = w->scroll_to;
    w->p->u->dirty = true;
}

/* ---- text box ---- */
static int lo_sel(const ui_w *w) { return w->anchor < w->caret ? w->anchor : w->caret; }
static int hi_sel(const ui_w *w) { return w->anchor < w->caret ? w->caret : w->anchor; }
static void drop_undo(ui_w *w, int from) {
    for (int i = from; i < w->nundo; i++) free(w->undo[i].s);
    if (from < w->nundo) w->nundo = from;
}
static void remember(ui_w *w) { /* stores the text as it is now at undo_at */
    if (w->undo_at == UNDO_MAX) {
        free(w->undo[0].s);
        memmove(w->undo, w->undo + 1, (UNDO_MAX - 1) * sizeof *w->undo);
        w->nundo--, w->undo_at--;
    }
    drop_undo(w, w->undo_at);
    WCHAR *s = malloc(((size_t)w->len + 1) * sizeof *s);
    if (!s) return;
    if (w->len) memcpy(s, w->buf, (size_t)w->len * sizeof *s);
    s[w->len] = 0;
    w->undo[w->undo_at] = (edit_state){s, w->caret};
    w->nundo = w->undo_at + 1;
}
static bool put_text(ui_w *w, const WCHAR *s, int n) {
    if (n + 1 > w->cap) {
        WCHAR *b = realloc(w->buf, ((size_t)n + 64) * sizeof *b);
        if (!b) return false;
        w->buf = b, w->cap = n + 64;
    }
    if (n) memmove(w->buf, s, (size_t)n * sizeof *s);
    w->buf[n] = 0;
    w->len = n;
    return true;
}
static void splice(ui_w *w, int a, int b, const WCHAR *s, int n, bool typing) {
    if (a == b && !n) return;
    if (!(typing && w->typing && a == b)) {
        remember(w);
        if (w->undo_at < w->nundo) w->undo_at++;
    } else drop_undo(w, w->undo_at);
    int len = w->len - (b - a) + n;
    if (len + 1 > w->cap) {
        WCHAR *nb = realloc(w->buf, ((size_t)len + 64) * sizeof *nb);
        if (!nb) return;
        w->buf = nb, w->cap = len + 64;
    }
    memmove(w->buf + a + n, w->buf + b, (size_t)(w->len - b) * sizeof *w->buf);
    if (n) memcpy(w->buf + a, s, (size_t)n * sizeof *s);
    w->len = len;
    w->buf[len] = 0;
    w->caret = w->anchor = a + n;
    w->typing = typing;
}
static void travel(ui_w *w, int dir) {
    int to = w->undo_at + dir;
    if (to < 0 || (dir > 0 && to >= w->nundo)) return;
    if (dir < 0 && w->undo_at == w->nundo) { /* first undo: keep the newest text for redo */
        int at = w->undo_at;
        remember(w);
        if (w->undo_at < at) to--; /* the oldest step fell off */
        if (to < 0) return;
    }
    edit_state *e = &w->undo[to];
    if (!put_text(w, e->s, (int)wcslen(e->s))) return;
    w->caret = w->anchor = e->caret < w->len ? e->caret : w->len;
    w->undo_at = to;
    w->typing = false;
}
static int step(const ui_w *w, int i, int dir) { /* never stops inside a surrogate pair */
    i += dir;
    if (i > 0 && i < w->len && IS_LOW_SURROGATE(w->buf[i]) && IS_HIGH_SURROGATE(w->buf[i - 1])) i += dir;
    return i < 0 ? 0 : i > w->len ? w->len : i;
}
static int word(const ui_w *w, int i, int dir) {
    if (dir < 0) {
        while (i > 0 && w->buf[i - 1] == ' ') i--;
        while (i > 0 && w->buf[i - 1] != ' ') i--;
    } else {
        while (i < w->len && w->buf[i] != ' ') i++;
        while (i < w->len && w->buf[i] == ' ') i++;
    }
    return i;
}
static void follow(ui *u, ui_w *w) { /* scrolls the text so the caret stays in view */
    float in = ui_w_rect(w).w - 12, x = ui_caret_x(u, w, w->caret + (w->comp ? w->comp_caret : 0));
    if (x - w->view_x > in - 2) w->view_x = x - in + 2;
    if (x < w->view_x) w->view_x = fmaxf(0, x - 20);
    u->caret_on = true, u->blink_t = 0, u->dirty = true;
}
static void insert(ui *u, ui_w *w, const WCHAR *s, bool typing) {
    size_t n = wcslen(s);
    if (n > 100000) n = 100000;
    WCHAR *t = malloc((n + 1) * sizeof *t);
    if (!t) return;
    int m = 0;
    for (size_t i = 0; i < n; i++) { /* one line: breaks and tabs become spaces, other control characters go */
        if (s[i] == '\r' && s[i + 1] == '\n') continue;
        if (s[i] == '\n' || s[i] == '\r' || s[i] == '\t') t[m++] = ' ';
        else if (s[i] >= 32 && s[i] != 127) t[m++] = s[i];
    }
    if (m) {
        splice(w, lo_sel(w), hi_sel(w), t, m, typing);
        follow(u, w);
        changed(w);
    }
    free(t);
}
static void to_clipboard(ui *u, const ui_w *w) {
    int a = lo_sel(w), n = hi_sel(w) - a;
    if (!n || !OpenClipboard(u->hwnd)) return;
    EmptyClipboard();
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, ((size_t)n + 1) * sizeof(WCHAR));
    WCHAR *d = h ? GlobalLock(h) : NULL;
    if (d) {
        memcpy(d, w->buf + a, (size_t)n * sizeof *d);
        d[n] = 0;
        GlobalUnlock(h);
        if (!SetClipboardData(CF_UNICODETEXT, h)) GlobalFree(h);
    }
    CloseClipboard();
}
static void from_clipboard(ui *u, ui_w *w) {
    if (!OpenClipboard(u->hwnd)) return;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const WCHAR *s = h ? GlobalLock(h) : NULL;
    WCHAR *c = s ? _wcsdup(s) : NULL;
    if (s) GlobalUnlock(h);
    CloseClipboard();
    if (c) insert(u, w, c, false);
    free(c);
}
static bool text_key(ui *u, ui_w *w, int vk, int mods) {
    bool sh = mods & UI_SHIFT, ct = mods & UI_CTRL;
    int c = w->caret;
    if (w->comp) return true; /* the IME owns the keys */
    switch (vk) {
    case VK_LEFT: c = ct ? word(w, c, -1) : !sh && w->anchor != c ? lo_sel(w) : step(w, c, -1); break;
    case VK_RIGHT: c = ct ? word(w, c, 1) : !sh && w->anchor != c ? hi_sel(w) : step(w, c, 1); break;
    case VK_HOME: c = 0; break;
    case VK_END: c = w->len; break;
    case VK_BACK: case VK_DELETE: {
        int a = lo_sel(w), b = hi_sel(w), d = vk == VK_BACK ? -1 : 1;
        if (a == b) {
            int o = ct ? word(w, a, d) : step(w, a, d);
            if (o < a) a = o;
            else b = o;
        }
        if (a != b) splice(w, a, b, NULL, 0, false), follow(u, w), changed(w);
        return true;
    }
    case 'A': if (!ct) return false; w->anchor = 0, w->caret = w->len, follow(u, w); return true;
    case 'C': if (!ct) return false; to_clipboard(u, w); return true;
    case 'X':
        if (!ct) return false;
        to_clipboard(u, w);
        if (w->anchor != w->caret) splice(w, lo_sel(w), hi_sel(w), NULL, 0, false), follow(u, w), changed(w);
        return true;
    case 'V': if (!ct) return false; from_clipboard(u, w); return true;
    case 'Z': if (!ct) return false; travel(w, sh ? 1 : -1), follow(u, w), changed(w); return true;
    case 'Y': if (!ct) return false; travel(w, 1), follow(u, w), changed(w); return true;
    default: return false;
    }
    w->caret = c, w->typing = false;
    if (!sh) w->anchor = c;
    follow(u, w);
    return true;
}
static int text_at(ui *u, ui_w *w, float x) {
    if (!w->len) return 0;
    IDWriteTextLayout *l = ui_layout(u, w->buf, w->len, 1e6f);
    if (!l) return 0;
    BOOL trail, in;
    DWRITE_HIT_TEST_METRICS m;
    IDWriteTextLayout_HitTestPoint(l, (x - ui_w_rect(w).x - 6 + w->view_x) * u->scale, 1, &trail, &in, &m);
    IUnknown_Release((IUnknown *)l);
    return (int)(m.textPosition + (trail ? m.length : 0));
}
void ui_type(ui *u, const wchar_t *s) {
    if (u->focus && u->focus->type == W_TEXT && u->focus->enabled) insert(u, u->focus, s, true);
}
void ui_compose(ui *u, const wchar_t *s, int caret) {
    ui_w *w = u->focus;
    if (!w || w->type != W_TEXT) return;
    if (*s && w->anchor != w->caret) splice(w, lo_sel(w), hi_sel(w), NULL, 0, false); /* it replaces the selection */
    free(w->comp);
    w->comp = *s ? _wcsdup(s) : NULL;
    int n = w->comp ? (int)wcslen(s) : 0;
    w->comp_caret = caret < 0 || caret > n ? n : caret;
    follow(u, w);
}
size_t ui_get_text(const ui_w *w, char *buf, size_t cap) {
    if (w->type != W_TEXT) return (size_t)snprintf(buf, cap, "%s", w->type == W_PARA && w->para ? w->para : w->text);
    int n = w->len ? WideCharToMultiByte(CP_UTF8, 0, w->buf, w->len, buf, (int)cap - 1, NULL, NULL) : 0;
    buf[n] = 0;
    return (size_t)n;
}
void ui_set_text(ui_w *w, const char *text) {
    if (w->type != W_TEXT) snprintf(w->text, sizeof w->text, "%s", text);
    else {
        int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
        WCHAR *t = n > 0 ? malloc((size_t)n * sizeof *t) : NULL;
        if (!t) return;
        MultiByteToWideChar(CP_UTF8, 0, text, -1, t, n);
        put_text(w, t, n - 1);
        free(t);
        w->caret = w->anchor = w->len, w->view_x = 0, w->typing = false;
        drop_undo(w, 0);
        w->undo_at = 0;
    }
    w->p->u->dirty = true;
}

/* ---- input ---- */
static ui_panel *panel_at(ui *u, float x, float y) {
    const ui_panel *d = ui_modal(u);
    for (int i = u->npanels - 1; i >= 0; i--)
        if (u->panels[i]->visible && ui_in(ui_panel_rect(u->panels[i]), x, y)) return d && u->panels[i] != d ? NULL : u->panels[i];
    return NULL;
}
static ui_w *widget_at(ui *u, float x, float y) {
    ui_panel *p = y < ui_bar_h(u) ? NULL : panel_at(u, x, y);
    if (!p || p->collapsed) return NULL;
    ui_w *hit = NULL;
    for (ui_w *w = p->first; w; w = w->next)
        if (((w->type != W_LABEL && w->type != W_PARA) || w->tipped) && !w->hidden && ui_in(ui_w_rect(w), x, y)) hit = w;
    return hit;
}
static void tip_for(ui *u, char *out, size_t cap) {
    const ui_w *w = u->hot;
    out[0] = 0;
    if (!w || u->open || u->drop) return;
    if (w->tipped) {
        ui_copy(out, cap, w->tip);
        return;
    }
    if (w->type == W_ICON || w->type == W_SLIDER || w->type == W_TOGGLE || w->type == W_KNOB || w->type == W_RANGE) ui_copy(out, cap < sizeof w->text ? cap : sizeof w->text, w->text);
    if (w->type == W_CHOICE) {
        ui_rect r = ui_w_rect(w);
        int i = (int)((u->mx - r.x) / (r.w / (float)w->nitems));
        if (i >= 0 && i < w->nitems) ui_copy(out, cap, w->tips[i]);
    }
}
static void tip_now(ui *u) {
    char tip[sizeof u->tip];
    tip_for(u, tip, sizeof tip);
    if (!strcmp(tip, u->tip)) return;
    memcpy(u->tip, tip, sizeof tip);
    u->dirty |= u->tip_on;
    if (u->tip_on && tip[0] && u->hot == u->tip_w && u->hot->type == W_CUSTOM) return; /* it follows the mouse along a drawing */
    u->hover_t = fmin(u->hover_t, 0), u->tip_on = false, u->tip_w = u->hot;
}
static bool gone(const ui_w *w) { return !w || w->hidden || !w->enabled || !w->p->visible || w->p->collapsed; }
void ui_frame_done(ui *u) {
    if ((u->drop && gone(u->drop)) || (u->open && u->open->popup && (gone(u->open_w) || u->open_w->menu != u->open || !u->open->n))) pop_close(u);
    if (u->open && u->pop_hot >= 0 && (u->pop_hot >= u->open->n || !usable(u, u->pop_hot, u->open->it[u->pop_hot].in))) u->pop_hot = -1;
    if (u->open && u->pop_drag >= u->open->n) u->pop_drag = -1;
    place_bar(u);
    tip_now(u);
}
static void slide_range(ui_w *w, float x, int part) {
    ui_rect r = ui_w_rect(w);
    double v = w->lo + clampd((double)((x - r.x - 4) / (r.w - 8)), 0, 1) * (w->hi - w->lo), a = w->val, b = w->val2;
    if (part) w->val2 = v > a ? v : a;
    else w->val = v < b ? v : b;
    if (w->val != a || w->val2 != b) changed(w);
}
static void set_to(ui_w *w, double v) {
    v = clampd(v, w->lo, w->hi);
    if (v != w->val) w->val = v, changed(w);
}
static void across(ui_w *w, float x) {
    ui_rect r = ui_w_rect(w);
    w->val = clampd((double)((x - r.x) / r.w), 0, 1), changed(w);
}
static bool high_half(const ui_w *w, float x) { /* nearer to the range's high handle */
    ui_rect r = ui_w_rect(w);
    return x >= r.x + 4 + (float)(((w->val + w->val2) / 2 - w->lo) / (w->hi - w->lo)) * (r.w - 8);
}
static bool takes_focus(const ui_w *w) {
    return w->enabled && !w->hidden && w->type != W_LABEL && w->type != W_PARA && w->type != W_PROGRESS && w->type != W_CUSTOM && w->type != W_TAGS && w->type != W_METER;
}
static void focus_on(ui *u, ui_w *w, bool keyboard) {
    if (u->focus && u->focus != w && u->focus->comp) free(u->focus->comp), u->focus->comp = NULL;
    u->focus = w, u->focus_ring = u->by_tab = keyboard;
    u->caret_on = true, u->blink_t = 0, u->dirty = true;
    if (w) u->active = w->p;
}
void ui_focus(ui_w *w, int bytes) {
    ui *u = w->p->u;
    if (!takes_focus(w)) return;
    focus_on(u, w, w->type != W_TEXT && w->type != W_LIST); /* a list as if it was clicked: the app keeps its shortcuts */
    if (w->type != W_TEXT) return;
    int n = w->len;
    if (bytes >= 0) { /* in UTF-16 units */
        char *s = malloc((size_t)w->len * 3 + 1);
        int len = s ? (int)ui_get_text(w, s, (size_t)w->len * 3 + 1) : 0;
        n = len && bytes ? MultiByteToWideChar(CP_UTF8, 0, s, bytes < len ? bytes : len, NULL, 0) : 0;
        free(s);
    }
    w->anchor = 0, w->caret = n < w->len ? n : w->len, w->typing = false;
    follow(u, w);
}
void ui_focus_none(ui *u) { if (u->focus) focus_on(u, NULL, false); }
static void slide(ui_w *w, float x) {
    ui_rect r = ui_w_rect(w);
    double v = w->lo + clampd((double)((x - r.x - 4) / (r.w - 8)), 0, 1) * (w->hi - w->lo);
    if (v != w->val) w->val = v, changed(w);
}
static void bump(ui_w *w, double by) {
    double v = clampd(w->val + by, w->lo, w->hi);
    if (v != w->val) w->val = v, changed(w);
}
static void list_pick(ui_w *w, int r, int did, int col, int mods) {
    ui *u = w->p->u;
    if (!w->rows) return;
    r = r < 0 ? 0 : r >= w->rows ? w->rows - 1 : r;
    if (!u->im.did_all) ui_list_show(w, r, 0);
    bool other = r != (int)w->val;
    u->dirty = true;
    if (!other && did == UI_ROW_KEY && !w->multi) return; /* already at the end */
    w->val = r, u->im.did = did, u->im.did_col = col, u->im.did_mods = mods;
    ui_event(u, other ? EV_CHANGE : EV_ROW, w);
    u->im.did = UI_ROW_NONE;
}
static void list_held(ui *u, ui_w *w) { /* arrows and track repeat while held */
    double rh = (double)ui_row_h(w), page = (double)ui_list_body(w).h - rh;
    if (u->part == 2) w->scroll_to -= rh;
    if (u->part == 3) w->scroll_to += rh;
    ui_rect t = ui_list_thumb(w);
    if (u->part == 4 && u->my < t.y) w->scroll_to -= page;
    if (u->part == 4 && u->my > t.y + t.h) w->scroll_to += page;
    w->scroll_to = clampd(w->scroll_to, 0, list_max(w));
    u->dirty = true;
}

/* A number for whatever lights up under the mouse: while it stays the same, nothing needs redrawing. */
static uintptr_t hover_spot(ui *u) {
    float x = u->mx, y = u->my;
    const ui_w *w = u->hot;
    if (u->edge) return (uintptr_t)u->edge_p + (uintptr_t)u->edge * 4096 + 7;
    if (window_button_at(u, x, y)) return (uintptr_t)window_button_at(u, x, y) + 100;
    for (int i = 0; i < u->nmenus; i++)
        if (ui_in(u->menus[i]->bar, x, y)) return (uintptr_t)i + 1;
    if (!w) {
        ui_panel *p = panel_at(u, x, y);
        for (int i = 0; p && p->flags & UI_TITLE_BUTTONS && i < 2; i++)
            if (ui_in(ui_title_button(p, i), x, y)) return (uintptr_t)p + (uintptr_t)i + 1;
        return 0;
    }
    ui_rect r = ui_w_rect(w);
    int part = 0, row, col;
    if (w->type == W_CHOICE || w->type == W_RATING || w->type == W_TABS || w->type == W_TAGS) part = item_at(u->hot, x, y) + 1;
    if (w->type == W_RANGE) part = high_half(w, x);
    if (w->type == W_NUMBER) part = x < r.x + r.w - 18 ? 0 : y < r.y + r.h / 2 ? 1 : 2;
    if (w->type == W_LIST)
        part = ui_list_at(w, x, y, &row, &col) ? 2 + row * w->ncols + col : ui_in(ui_list_thumb(w), x, y);
    if (w->type == W_LIST && col_at(w, x, y) >= 0) part = -1 - col_at(w, x, y);
    return (uintptr_t)w + (uintptr_t)part * 4096 + 3;
}

/* ---- moving and resizing panels ----
 * Edges land on a fine grid. While dragging, lines show everything the panel lines up with. */
static int edge_at(ui *u, float x, float y, ui_panel **which) {
    if (u->locked || y < ui_bar_h(u)) return 0;
    const ui_panel *d = ui_modal(u);
    for (int i = u->npanels - 1; i >= 0; i--) {
        ui_panel *p = u->panels[i];
        if (!p->visible) continue;
        if (d && p != d) return 0;
        ui_rect r = ui_panel_rect(p);
        int e = p->flags & UI_NO_TITLE || p->fixed ? 0 : edges_at(r, x, y, 5, 3, 12);
        if (p->collapsed) e &= UI_EDGE_L | UI_EDGE_R;
        if (e) return *which = p, e;
        if (ui_in(r, x, y)) return 0;
    }
    return 0;
}
static void place(ui_panel *p, ui_rect r) {
    ui_rect c = ui_panel_rect(p);
    if (r.x != c.x || r.y != c.y || r.w != c.w || r.h != c.h) p->loose = p->center = false, p->moved = true;
    p->base.x += r.x - c.x, p->base.y += r.y - c.y, p->base.w += r.w - c.w;
    if (!p->collapsed) p->base.h += r.h - c.h;
}
static void smallest(const ui_panel *p, float *mw, float *mh) { /* keeps every widget reachable */
    *mw = 120, *mh = p->u->th.title_height + 24;
    for (const ui_w *w = p->first; w; w = w->next) {
        ui_rect r = w->r;
        float right = p->dw - r.x - r.w, below = p->dh - ui_title_h(p) - r.y - r.h;
        float x = w->stick & UI_GROW_X ? r.x + fminf(r.w, 80) + right : w->stick & UI_STICK_RIGHT ? r.w + right : r.x + r.w + 8;
        float y = w->stick & UI_GROW_Y ? r.y + fminf(r.h, 60) + below : w->stick & UI_STICK_BOTTOM ? r.h + below : r.y + r.h + 8;
        *mw = fmaxf(*mw, x), *mh = fmaxf(*mh, y + ui_title_h(p));
    }
    *mw = fminf(*mw, p->dw), *mh = fminf(*mh, p->dh);
}
static void drag_start(ui *u, ui_panel *p, float x, float y) {
    u->drag = p, u->drag_from = ui_panel_rect(p);
    u->drag_x = x, u->drag_y = y;
}
void ui_drag_end(ui *u) {
    u->drag = NULL, u->edge = 0;
    u->nguides = 0;
    u->dirty = true;
}
/* One line at `at` from s to e. Lines at the same place join into one. axis 0 is vertical. */
static void guide(ui *u, int axis, float at, float s, float e) {
    for (int i = 0; i < u->nguides; i++) {
        ui_rect *g = &u->guide[i].r;
        if (u->guide[i].axis != axis || fabsf((axis ? g->y : g->x) - at) > 0.5f) continue;
        float a = fminf(s, axis ? g->x : g->y), b = fmaxf(e, axis ? g->x + g->w : g->y + g->h);
        *g = axis ? (ui_rect){a, at, b - a, 1} : (ui_rect){at, a, 1, b - a};
        return;
    }
    if (u->nguides == 24) return;
    u->guide[u->nguides].axis = axis;
    u->guide[u->nguides++].r = axis ? (ui_rect){s, at, e - s, 1} : (ui_rect){at, s, 1, e - s};
}
static bool same(float a, float b) { return fabsf(a - b) < 0.5f; }
/* lo, hi: which of the panel's two edges on this axis are moving. */
static void find_guides(ui *u, int axis, bool lo, bool hi) {
    ui_rect r = ui_panel_rect(u->drag);
    float g = u->th.gap, a0 = axis ? r.y : r.x, a1 = a0 + (axis ? r.h : r.w), b0 = axis ? r.x : r.y, b1 = b0 + (axis ? r.w : r.h);
    for (int i = 0; i < u->npanels; i++) {
        ui_panel *p = u->panels[i];
        if (p == u->drag || !p->visible) continue;
        ui_rect q = ui_panel_rect(p);
        float q0 = axis ? q.y : q.x, q1 = q0 + (axis ? q.h : q.w), c0 = axis ? q.x : q.y, c1 = c0 + (axis ? q.w : q.h);
        float s = fminf(b0, c0), e = fmaxf(b1, c1), mid = floorf((fmaxf(b0, c0) + fminf(b1, c1)) / 2);
        bool beside = b0 < c1 && c0 < b1;
        if (lo && (same(a0, q0) || same(a0, q1))) guide(u, axis, a0, s, e);
        if (hi && (same(a1, q0) || same(a1, q1))) guide(u, axis, a1 - 1, s, e);
        if (beside && lo && same(a0, q1 + g)) guide(u, !axis, mid, q1, a0); /* the usual gap: a short bridge across it */
        if (beside && hi && same(a1, q0 - g)) guide(u, !axis, mid, a1, q0);
    }
}
bool ui_guide(const ui *u, int i, ui_rect *out) {
    if (i < 0 || i >= u->nguides) return false;
    return *out = u->guide[i].r, true;
}
static float on_grid(const ui *u, float v) { return floorf(v / u->th.grid + 0.5f) * u->th.grid; }
static void drag_to(ui *u, float x, float y) {
    float dx = x - u->drag_x, dy = y - u->drag_y, g = u->th.grid, mw, mh, top = ceilf(ui_bar_h(u) / g) * g;
    ui_rect f = u->drag_from, r = f, now = ui_panel_rect(u->drag);
    int e = u->edge;
    if (!(e & (UI_EDGE_T | UI_EDGE_B))) r.h = now.h; /* the frame may have fitted it to its contents since */
    if (!(e & (UI_EDGE_L | UI_EDGE_R))) r.w = now.w;
    float right = f.x + f.w, bottom = f.y + f.h;
    u->nguides = 0;
    if (fabsf(dx) < 1 && fabsf(dy) < 1) { /* a click moves nothing */
        place(u->drag, (ui_rect){f.x, f.y, e & (UI_EDGE_L | UI_EDGE_R) ? f.w : r.w, e & (UI_EDGE_T | UI_EDGE_B) ? f.h : r.h});
        return;
    }
    smallest(u->drag, &mw, &mh);
    mw = ceilf(fminf(mw, f.w) / g) * g, mh = ceilf(fminf(mh, f.h) / g) * g;
    if (!e) {
        r.x = on_grid(u, fmaxf(40 - r.w, fminf(f.x + dx, u->w - 40)));
        r.y = fmaxf(top, on_grid(u, fminf(f.y + dy, u->h - u->th.title_height)));
    }
    if (e & UI_EDGE_L) r.x = fminf(on_grid(u, f.x + dx), right - mw), r.w = right - r.x;
    if (e & UI_EDGE_R) r.w = fmaxf(on_grid(u, right + dx) - f.x, mw);
    if (e & UI_EDGE_T) r.y = fmaxf(top, fminf(on_grid(u, f.y + dy), bottom - mh)), r.h = bottom - r.y;
    if (e & UI_EDGE_B) r.h = fmaxf(on_grid(u, bottom + dy) - f.y, mh);
    place(u->drag, r);
    find_guides(u, 0, !e || e & UI_EDGE_L, !e || e & UI_EDGE_R);
    find_guides(u, 1, !e || e & UI_EDGE_T, !e || e & UI_EDGE_B);
}

void ui_mouse_move(ui *u, float x, float y) {
    bool busy = u->open || u->drop || u->drag || (u->capture && !u->capture->canvas) || u->tip_on, moved = x != u->mx || y != u->my;
    u->mx = x, u->my = y;
    if (u->pop_drag >= 0 && u->open) {
        pop_slide(u, u->pop_drag, x);
    } else if (u->open || u->drop) {
        if (!moved) return; /* Windows says so now and then: the arrow keys keep their place */
        int at = pop_at(u, x, y);
        if (at >= 0 || u->open) u->pop_hot = at; /* a drop-down keeps its highlight, so arrow keys carry on from it */
        if (at >= 0 && u->open && !u->open->it[at].in) pop_sub(u, u->open->it[at].kind == MI_SUB ? at + 1 : 0);
        for (int i = 0; u->open && !u->open->popup && i < u->nmenus; i++)
            if (ui_in(u->menus[i]->bar, x, y) && u->open != u->menus[i]) pop_open(u, u->menus[i]);
    } else if (u->drag) {
        drag_to(u, x, y);
    } else if (u->panning && !u->pan) { /* its canvas has gone: nothing until the button is up */
        u->hot = NULL;
    } else if (u->pan) {
        float dx = x - u->drag_x, dy = y - u->drag_y;
        u->hot = widget_at(u, x, y) == u->pan ? u->pan : NULL;
        if (u->pan_moved || fabsf(dx) >= 4 || fabsf(dy) >= 4) { /* less is a click with an unsteady hand */
            u->pan_moved = true, u->drag_x = x, u->drag_y = y;
            if (dx != 0 || dy != 0) ui_mouse_event(u->pan, MOUSE_PAN, dx, dy);
        }
    } else if (u->capture) {
        ui_w *w = u->capture;
        u->hot = widget_at(u, x, y) == w ? w : NULL;
        if (w->type == W_SLIDER) slide(w, x);
        if (w->type == W_RANGE) slide_range(w, x, u->part);
        if (w->canvas) {
            float dx = x - u->drag_x, dy = y - u->drag_y;
            u->drag_x = x, u->drag_y = y;
            if (dx != 0 || dy != 0) ui_mouse_event(w, MOUSE_DRAG, dx, dy);
        } else if (w->type == W_CUSTOM) across(w, x);
        if (w->type == W_KNOB) set_to(w, u->grab_val + (double)(x - u->drag_x + u->drag_y - y) / 150 * (w->hi - w->lo));
        if (w->type == W_TEXT) w->caret = text_at(u, w, x), follow(u, w);
        if (w->type == W_LIST && u->part == 1) {
            ui_rect r = ui_w_rect(w), t = ui_list_thumb(w);
            double span = (double)(r.h - 2 * u->th.scrollbar - t.h);
            if (span > 0) w->scroll = w->scroll_to = clampd((double)(y - u->grab - r.y - u->th.scrollbar) / span, 0, 1) * list_max(w);
        }
    } else {
        u->edge = edge_at(u, x, y, &u->edge_p);
        u->hot = u->edge || u->press ? NULL : widget_at(u, x, y);
    }
    tip_now(u);
    uintptr_t spot = hover_spot(u);
    if (busy || spot != u->spot) u->spot = spot, u->dirty = true;
    if (moved && u->im.follow) ui_frame_now(u);
}

void ui_mouse_down(ui *u, float x, float y, int clicks, int mods) {
    if (u->panning) return;
    u->mods = mods;
    place_bar(u);
    ui_mouse_move(u, x, y);
    u->dirty = true;
    u->tip_on = false, u->hover_t = -1e9;
    if (u->open || u->drop) {
        int i = pop_at(u, x, y);
        if (i >= 0) {
            if (u->open && u->open->it[i].kind == MI_SLIDER) u->pop_drag = i, pop_slide(u, i, x);
            else pop_pick(u, i);
            return;
        }
        if (in_pop(u, x, y, &i)) return; /* a separator, a gray item or the border */
        bool same = ui_in(u->open ? u->open->bar : ui_w_rect(u->drop), x, y);
        pop_close(u);
        if (same) return; /* a second click on the title only closes */
    }
    for (int i = 0; i < u->nmenus && !ui_modal(u); i++)
        if (ui_in(u->menus[i]->bar, x, y)) {
            pop_open(u, u->menus[i]);
            return;
        }
    if ((u->press = window_button_at(u, x, y)) || y < ui_bar_h(u)) return;
    if (u->edge) {
        raise_panel(u, u->edge_p);
        drag_start(u, u->edge_p, x, y);
        return;
    }
    ui_panel *p = panel_at(u, x, y);
    if (!p && ui_modal(u)) return;
    if (!p) {
        focus_on(u, NULL, false);
        u->active = NULL;
        return;
    }
    if (!(p->flags & UI_NO_TITLE)) raise_panel(u, p);
    ui_rect pr = ui_panel_rect(p);
    if (y < pr.y + ui_title_h(p)) {
        if (p->flags & UI_TITLE_BUTTONS && ui_in(ui_title_button(p, 1), x, y)) ui_panel_show(p, false);
        else if (p->flags & UI_TITLE_BUTTONS && !(p->flags & UI_MODAL) && (ui_in(ui_title_button(p, 0), x, y) || clicks == 2)) p->collapsed = !p->collapsed;
        else if (!u->locked && !p->fixed) drag_start(u, p, x, y);
        return;
    }
    ui_w *w = widget_at(u, x, y);
    if (!w || !w->enabled || w->type == W_LABEL || w->type == W_PARA || w->type == W_PROGRESS || w->type == W_METER || (w->type == W_CUSTOM && !w->clickable)) {
        focus_on(u, NULL, false);
        u->active = p;
        return;
    }
    if (w->canvas) { /* the keyboard stays with the app's shortcuts */
        focus_on(u, NULL, false);
        u->active = p;
        if (clicks != 2) u->capture = u->hot = w, u->drag_x = x, u->drag_y = y;
        ui_mouse_event(w, clicks == 2 ? MOUSE_DOUBLE : MOUSE_DOWN, 0, 0);
        return;
    }
    focus_on(u, w, false);
    u->capture = u->hot = w, u->part = 0, u->repeat_t = -0.35;
    ui_rect r = ui_w_rect(w);
    switch (w->type) {
    case W_CHOICE: case W_TABS: case W_RATING: {
        int i = item_at(w, x, y);
        if (i >= 0) set_to(w, i + w->lo);
        break;
    }
    case W_CUSTOM: across(w, x); break;
    case W_RANGE:
        u->part = high_half(w, x);
        slide_range(w, x, u->part);
        break;
    case W_KNOB:
        if (clicks == 2) set_to(w, w->step);
        u->drag_x = x, u->drag_y = y, u->grab_val = w->val;
        break;
    case W_DROP: drop_open(u, w), u->capture = NULL; break;
    case W_NUMBER:
        u->part = x < r.x + r.w - 18 ? -1 : y < r.y + r.h / 2 ? 0 : 1;
        if (u->part >= 0) bump(w, u->part ? -w->step : w->step);
        break;
    case W_SLIDER: slide(w, x); break;
    case W_TEXT:
        w->caret = text_at(u, w, x), w->typing = false;
        if (!(mods & UI_SHIFT)) w->anchor = w->caret;
        if (clicks == 2) w->anchor = word(w, w->caret < w->len ? w->caret + 1 : w->len, -1), w->caret = word(w, w->anchor, 1), u->capture = NULL;
        while (clicks == 2 && w->caret > w->anchor && w->buf[w->caret - 1] == ' ') w->caret--;
        if (clicks == 3) w->anchor = 0, w->caret = w->len, u->capture = NULL;
        follow(u, w);
        break;
    case W_TAGS: {
        int i = item_at(w, x, y);
        if (i >= 0) w->val = i == (int)w->val ? -1 : i, changed(w);
        break;
    }
    case W_LIST: {
        ui_rect b = ui_list_body(w), t = ui_list_thumb(w);
        float sb = u->th.scrollbar;
        u->part = 0;
        if (ui_in(b, x, y)) {
            int i, c;
            if (!ui_list_at(w, x, y, &i, &c)) break;
            if (w->nodes && ui_node_has_kids(w, w->map[i])) { /* its arrow, or a double click anywhere */
                float ax = b.x + 4 + 16 * (float)w->nodes[w->map[i]].depth;
                if (clicks == 2 || (x >= ax && x < ax + 16)) {
                    tree_flip(w, i);
                    break;
                }
            }
            list_pick(w, i, clicks == 2 ? UI_ROW_DOUBLE : UI_ROW_CLICK, c, mods);
        } else if (col_at(w, x, y) >= 0) {
            int c = col_at(w, x, y);
            w->sort_desc = c == w->sort_col && !w->sort_desc, w->sort_col = c;
            ui_event(u, EV_SORT, w);
        } else if (x >= r.x + r.w - sb) {
            if (ui_in(t, x, y)) u->part = 1, u->grab = y - t.y;
            else u->part = y < r.y + sb ? 2 : y >= r.y + r.h - sb ? 3 : 4;
            list_held(u, w);
        }
        break;
    }
    default: break;
    }
    u->dirty = true;
}

void ui_mouse_up(ui *u, float x, float y) {
    if (u->panning) return;
    ui_mouse_move(u, x, y); /* the release point counts as the end of a drag */
    ui_w *w = u->capture;
    u->pop_drag = -1;
    if (u->press && window_button_at(u, x, y) == u->press) u->command = u->press;
    u->press = 0;
    ui_drag_end(u);
    u->capture = NULL;
    u->hover_t = 0;
    if (w && w->canvas) ui_mouse_event(w, MOUSE_UP, 0, 0), w = NULL;
    if (w && widget_at(u, x, y) == w) {
        if (w->type == W_CHECK || w->type == W_TOGGLE) w->val = !w->val;
        if (w->type == W_CHECK || w->type == W_TOGGLE || w->type == W_ICON) changed(w);
    }
    ui_mouse_move(u, x, y);
    u->dirty = true;
}

static void open_popup(ui *u, ui_w *w, float x, float y) {
    pop_open(u, w->menu), u->open_w = w, u->pop_x = x, u->pop_y = y;
    u->tip_on = false, u->dirty = true;
}
void ui_mouse_right(ui *u, float x, float y) {
    if (u->capture || u->drag) return;
    if (u->open || u->drop) pop_close(u);
    ui_mouse_move(u, x, y);
    ui_w *w = u->hot;
    if (!w || !w->enabled || (!w->menu && !w->canvas)) return;
    if (!(w->p->flags & UI_NO_TITLE)) raise_panel(u, w->p);
    focus_on(u, w->canvas ? NULL : w, false);
    if (w->canvas) ui_mouse_event(w, MOUSE_RIGHT, 0, 0); /* a frame first, so the menu can suit what was clicked */
    if (w->type == W_LIST) {
        int i, c;
        if (!ui_list_at(w, x, y, &i, &c)) return;
        list_pick(w, i, UI_ROW_RIGHT, c, 0);
    }
    if (w->hidden || !w->menu || !w->menu->n || (ui_modal(u) && ui_modal(u) != w->p)) return;
    open_popup(u, w, x, y);
}

void ui_mouse_middle(ui *u, float x, float y) {
    if (u->open || u->drop || u->capture || u->drag) return;
    ui_mouse_move(u, x, y);
    if (u->hot && u->hot->canvas && u->hot->enabled) ui_mouse_event(u->hot, MOUSE_MIDDLE, 0, 0);
}

void ui_pan_start(ui *u, float x, float y, bool middle) {
    if (u->open || u->drop || u->capture || u->drag || u->panning) return;
    ui_mouse_move(u, x, y);
    if (!u->hot || !u->hot->canvas || !u->hot->enabled) return;
    u->pan = u->hot, u->panning = true, u->pan_middle = middle, u->pan_moved = false, u->drag_x = x, u->drag_y = y;
    u->tip_on = false, u->hover_t = -1e9, u->dirty = true;
}
bool ui_pan_end(ui *u, float x, float y, bool middle) {
    if (!u->panning || u->pan_middle != middle) return false;
    ui_mouse_move(u, x, y);
    bool moved = u->pan_moved || !u->pan;
    u->pan = NULL, u->panning = u->pan_moved = false, u->hover_t = 0, u->dirty = true;
    ui_mouse_move(u, x, y);
    return moved;
}

void ui_wheel(ui *u, float notches) {
    ui_w *w = u->hot;
    int in;
    if (in_pop(u, u->mx, u->my, &in)) { /* a menu taller than the window */
        pop_view v = ui_pop_view(u, in);
        int first = (int)clampd(v.first - (notches > 0 ? ceilf(notches * 3) : floorf(notches * 3)), 0, v.rows - v.shown);
        if (first == v.first) return;
        u->pop_first[in > 0] = first, u->pop_hot = pop_at(u, u->mx, u->my), u->dirty = true;
        if (!in) pop_sub(u, 0);
        return;
    }
    if (u->open || u->drop || !w || !w->enabled) return;
    if (w->canvas) ui_mouse_event(w, MOUSE_WHEEL, 0, notches);
    if (w->type == W_LIST) {
        w->scroll_to = clampd(w->scroll_to - (double)(notches * 3 * u->th.row_height), 0, list_max(w));
        u->dirty = true;
    }
    if (w->type == W_NUMBER) bump(w, (double)notches * w->step);
    if (w->type == W_KNOB) bump(w, (double)notches * (w->hi - w->lo) / 50);
}

static void tab(ui *u, int dir) {
    /* every focusable widget in visible panels, in the order the panels were added by position */
    ui_w *all[256];
    int n = 0, at = -1;
    ui_panel *ps[48];
    memcpy(ps, u->panels, sizeof ps);
    for (int i = 1; i < u->npanels; i++) /* left to right, then top to bottom, so raising a panel does not reorder it */
        for (int j = i; j > 0; j--) {
            ui_rect a = ui_panel_rect(ps[j - 1]), b = ui_panel_rect(ps[j]);
            if (a.x < b.x || (a.x == b.x && a.y <= b.y)) break;
            ui_panel *t = ps[j];
            ps[j] = ps[j - 1], ps[j - 1] = t;
        }
    for (int i = 0; i < u->npanels; i++)
        if (ps[i]->visible && !ps[i]->collapsed && (!ui_modal(u) || ps[i] == ui_modal(u)))
            for (ui_w *w = ps[i]->first; w && n < 256; w = w->next)
                if (takes_focus(w)) {
                    if (w == u->focus) at = n;
                    all[n++] = w;
                }
    if (!n) return;
    ui_w *w = all[at < 0 ? (dir > 0 ? 0 : n - 1) : (at + dir + n) % n];
    if (!(w->p->flags & UI_NO_TITLE)) raise_panel(u, w->p);
    focus_on(u, w, true);
}

bool ui_key(ui *u, int vk, int mods) {
    u->tip_on = false;
    u->dirty = true;
    if (u->open || u->drop) {
        if (mods & UI_ALT && !(mods & UI_CTRL) && (vk == VK_F4 || vk == VK_SPACE)) return pop_close(u), false; /* Windows' own */
        int d = vk == VK_DOWN ? 1 : vk == VK_UP ? -1 : 0, h = u->pop_hot;
        int in = u->open && h >= 0 && h < u->open->n ? u->open->it[h].in : 0;
        if (in && (vk == VK_ESCAPE || (vk == VK_LEFT && u->open->it[h].kind != MI_SLIDER))) return u->pop_hot = in - 1, pop_sub(u, 0), true;
        if (vk == VK_ESCAPE || vk == VK_TAB) return pop_close(u), true;
        if (d) {
            u->pop_hot = pop_step(u, h < 0 && d < 0 ? 0 : h, d, in);
            if (!in) pop_sub(u, 0);
            pop_reveal(u);
            return true;
        }
        if (u->open && h >= 0 && u->open->it[h].kind == MI_SUB && (vk == VK_RIGHT || vk == VK_RETURN || vk == VK_SPACE)) {
            pop_sub(u, h + 1), u->pop_hot = pop_step(u, h, 1, h + 1);
            if (u->pop_hot < 0) u->pop_hot = h; /* an empty one */
            return true;
        }
        if (u->open && (vk == VK_LEFT || vk == VK_RIGHT)) {
            if (h >= 0 && u->open->it[h].kind == MI_SLIDER) {
                menu_item *m = &u->open->it[h];
                *m->num = (float)clampd((double)*m->num + (vk == VK_LEFT ? -5 : 5), (double)m->lo, (double)m->hi);
                return true;
            }
            for (int i = 0; i < u->nmenus; i++)
                if (u->menus[i] == u->open) {
                    pop_open(u, u->menus[(i + (vk == VK_LEFT ? -1 : 1) + u->nmenus) % u->nmenus]);
                    break;
                }
            return true;
        }
        if ((vk == VK_RETURN || vk == VK_SPACE) && h >= 0) pop_pick(u, h);
        return true;
    }
    if (ui_shortcut(u, vk, mods)) return true;
    if (mods & UI_ALT && !(mods & UI_CTRL)) return false; /* Windows' own: Alt+F4, Alt+Space */
    if (vk == VK_F10 && !(mods & UI_SHIFT) && u->nmenus && !u->full && !ui_modal(u)) {
        place_bar(u);
        pop_open(u, u->menus[0]);
        if (u->open->n) u->pop_hot = pop_step(u, -1, 1, 0);
        return true;
    }
    ui_w *w = u->focus;
    if (vk == VK_TAB && !(w && w->comp)) return tab(u, mods & UI_SHIFT ? -1 : 1), true;
    if (!w || !w->enabled) return false;
    if (w->type == W_TEXT) return text_key(u, w, vk, mods);
    if (w->menu && w->menu->n && (vk == VK_APPS || (vk == VK_F10 && mods & UI_SHIFT))) {
        ui_rect r = ui_w_rect(w);
        if (w->type == W_LIST) {
            if (!w->rows) return true;
            r = ui_list_body(w), r.y += (float)((w->val + 1) * (double)ui_row_h(w) - w->scroll), r.h = 0;
        }
        open_popup(u, w, r.x + 20, r.y + r.h);
        return true;
    }
    u->focus_ring = true;
    bool go = vk == VK_SPACE || vk == VK_RETURN;
    int d = vk == VK_RIGHT || vk == VK_DOWN ? 1 : vk == VK_LEFT || vk == VK_UP ? -1 : 0;
    switch (w->type) {
    case W_CHECK: case W_TOGGLE: if (go) w->val = !w->val, changed(w); return go;
    case W_ICON: if (go) changed(w); return go;
    case W_CHOICE: case W_TABS: case W_RATING: if (d) bump(w, d); return d != 0;
    case W_RANGE: { /* arrows move the low handle, with Shift the high one */
        double by = d * (w->hi - w->lo) / 100, a = w->val, b = w->val2;
        if (mods & UI_SHIFT) w->val2 = clampd(b + by, a, w->hi);
        else w->val = clampd(a + by, w->lo, b);
        if (w->val != a || w->val2 != b) changed(w);
        return d != 0;
    }
    case W_DROP:
        if (go) drop_open(u, w);
        else if (d) bump(w, d);
        return go || d;
    case W_NUMBER: if (d) bump(w, vk == VK_UP || vk == VK_RIGHT ? w->step : -w->step); return d != 0;
    case W_SLIDER: case W_KNOB:
        if (vk == VK_UP || vk == VK_DOWN) d = -d;
        if (d) bump(w, d * (w->hi - w->lo) / 100);
        return d != 0;
    case W_LIST: {
        if (w->nodes && w->rows && (vk == VK_LEFT || vk == VK_RIGHT || go)) {
            int n = ui_tree_node(w), i = (int)w->val;
            if (ui_node_has_kids(w, n) && (go || w->open[n] == (vk == VK_LEFT))) tree_flip(w, i);
            else if (vk == VK_LEFT && w->nodes[n].depth > 0) { /* already closed: go to the folder it is in */
                while (i > 0 && w->nodes[w->map[i]].depth >= w->nodes[n].depth) i--;
                list_pick(w, i, UI_ROW_KEY, -1, mods);
            } else if (vk == VK_RETURN) list_pick(w, i, UI_ROW_ENTER, -1, mods);
            return true;
        }
        if (vk == VK_RETURN && w->rows) return list_pick(w, (int)w->val, UI_ROW_ENTER, -1, mods), true;
        if (w->multi && w->rows && vk == 'A' && mods & UI_CTRL) {
            u->im.did_all = true;
            list_pick(w, (int)w->val, UI_ROW_KEY, -1, mods);
            return u->im.did_all = false, true;
        }
        int r = (int)w->val, page = (int)(ui_list_body(w).h / ui_row_h(w)) - 1;
        page = page < 1 ? 1 : page;
        if (vk == VK_UP) r--;
        else if (vk == VK_DOWN) r++;
        else if (vk == VK_PRIOR) r -= page;
        else if (vk == VK_NEXT) r += page;
        else if (vk == VK_HOME) r = 0;
        else if (vk == VK_END) r = w->rows - 1;
        else return false;
        list_pick(w, r, UI_ROW_KEY, -1, mods);
        return true;
    }
    default: return false;
    }
}

void ui_set_fullscreen(ui *u, bool on) {
    if (on == u->full) return;
    u->full = on, pop_close(u), u->dirty = true;
    place_bar(u);
}

bool ui_close(ui *u) {
    if (u->quit || !u->im.fn || !u->im.closes) return true;
    if (u->open || u->drop) pop_close(u);
    ui_event(u, EV_CLOSE, NULL);
    return false;
}

bool ui_list_moving(const ui *u) {
    for (int i = 0; i < u->npanels; i++)
        for (const ui_w *w = u->panels[i]->first; w; w = w->next)
            if (w->type == W_LIST && w->scroll != w->scroll_to) return true;
    return false;
}
#define BLINK 0.53
#define TIP_AFTER 0.45
#define LOOK_EVERY 0.25
/* Everything ui_tick does by itself needs a line here, or it waits for the next mouse move. */
double ui_next_tick(const ui *u) {
    const double soon = 0.05;
    double t = 1e6;
    if (u->animate || u->capture || u->im.jobs || ui_list_moving(u)) return soon;
    if (atomic_load((atomic_bool *)&u->im.wake) || atomic_load((atomic_bool *)&u->im.news)) return soon;
    for (int i = 0; i < u->npanels; i++)
        for (const ui_w *w = u->panels[i]->first; w; w = w->next)
            if (w->type == W_METER && w->val2 != w->val) return soon;
    if (u->im.fn && u->im.due > 0) t = fmin(t, u->im.due - u->im.time);
    if (u->focus && u->focus->type == W_TEXT) t = fmin(t, BLINK - u->blink_t);
    if (u->tip[0] && !u->tip_on) t = fmin(t, TIP_AFTER - u->hover_t);
    if (u->look_t > 0) t = fmin(t, LOOK_EVERY - u->watch_t);
    return t < 1e6 ? fmax(t, 0) : -1;
}
void ui_tick(ui *u, double s) {
    for (int i = 0; i < u->npanels && !u->im.busy; i++) forget_old(u, u->panels[i]);
    place_bar(u);
    if (u->im.fn && (u->animate || u->im.due > 0)) {
        u->im.time += s, u->dirty |= u->animate; /* the next repaint runs the frame */
        double most = u->animate ? 0.1 : u->im.due - 1e-6;
        if (u->im.time > most) u->dirty = true, ui_frame_now(u); /* minimized: nothing repaints, but time goes on */
    }
    if (atomic_exchange(&u->im.news, false)) u->dirty = true;
    if (atomic_load(&u->im.wake)) {
        u->im.wake_t += s, u->dirty = true;
        if (u->im.wake_t > 0.1) ui_frame_now(u); /* minimized, again */
    }
    u->blink_t += s, u->hover_t += s, u->watch_t += s, u->look_t -= s;
    if (u->focus && u->focus->type == W_TEXT && u->blink_t > BLINK) u->blink_t = 0, u->caret_on = !u->caret_on, u->dirty = true;
    if (u->tip[0] && !u->tip_on && u->hover_t > TIP_AFTER) u->tip_on = true, u->dirty = true;
    if (u->capture) {
        u->repeat_t += s;
        while (u->capture && u->repeat_t > 0) { /* the app may take the widget away as it changes */
            u->repeat_t -= 0.05;
            if (u->capture->type == W_LIST && u->part >= 2) list_held(u, u->capture);
            else if (u->capture->type == W_NUMBER && u->part >= 0) bump(u->capture, u->part ? -u->capture->step : u->capture->step);
        }
    }
    for (int i = 0; i < u->npanels; i++)
        for (ui_w *w = u->panels[i]->first; w; w = w->next) {
            if (w->type == W_METER && w->val2 != w->val) {
                w->val2 = w->val > w->val2 ? w->val : fmax(w->val, w->val2 - s * 0.5);
                u->dirty = true;
            }
            if (w->type != W_LIST) continue;
            double max = list_max(w);
            if (w->scroll_to > max) w->scroll_to = max, u->dirty = true;
            double d = w->scroll_to - w->scroll;
            if (d == 0) continue;
            w->scroll = fabs(d) < 0.5 ? w->scroll_to : w->scroll + d * (1 - exp(-s * 22));
            u->dirty = true;
        }
    if (u->watch_t > LOOK_EVERY) {
        u->watch_t = 0;
        if (ui_file_changed(&u->wtheme)) ui_theme_load(&u->th, u->wtheme.path), u->dirty = true;
        if (ui_file_changed(&u->wlayout)) ui_layout_load(u, NULL), u->dirty = true;
        /* a folder's own time misses edits inside a file, so check every icon in use */
        static FILETIME seen[64];
        bool stale = ui_file_changed(&u->wicons);
        for (int i = 0; i < u->nicons; i++) {
            char p[PATH_CAP + 64];
            FILETIME t;
            snprintf(p, sizeof p, "%s/%s.svg", u->icon_dir, u->icons[i]->name);
            if (!ui_file_time(p, &t)) continue;
            if (seen[i].dwLowDateTime && CompareFileTime(&seen[i], &t)) stale = true;
            seen[i] = t;
        }
        if (stale) {
            memset(seen, 0, sizeof seen);
            ui_icons_free(u);
            u->dirty = true;
        }
    }
}
