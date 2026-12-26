/* chips.c - im_chips: short texts in boxes, on as many lines as they need. */
#include "widget.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define GAP 6.0f    /* between them, */
#define ROOM 6.0f   /* and beside the text */
#define CROSS 14.0f
typedef struct chip { im_chip c; ui_rect r; } chip; /* r: from the widget's top left */
typedef struct chips {
    chip *v;        /* the texts are in the same block, behind them */
    int n, on_menu; /* on_menu: the one that was clicked with the right button */
    bool crosses;
    unsigned sum;   /* of all of it, to see when it is another */
} chips;
static chips *of(const ui_w *w) { return w->more; }

static float flow(ui *u, chips *s, float w) { /* puts them in lines. How tall they are together */
    float h = u->th.row_height, x = 0, y = 0;
    for (int i = 0; i < s->n; i++) {
        const im_chip *c = &s->v[i].c;
        float cw = 2 * ROOM + ceilf(ui_text_width(u, c->text)) + (c->key ? ceilf(ui_text_width(u, c->key)) + 2 : 0) + (s->crosses ? CROSS : 0);
        cw = fminf(cw, w);
        if (x > 0 && x + cw > w) x = 0, y += h + GAP;
        s->v[i].r = (ui_rect){x, y, cw, h};
        x += cw + GAP;
    }
    return y + h;
}
static int chip_at(const ui_w *w, float x, float y) {
    const chips *s = of(w);
    ui_rect r = ui_w_rect(w);
    for (int i = 0; i < s->n; i++)
        if (ui_in(s->v[i].r, x - r.x, y - r.y)) return i;
    return -1;
}
static void draw(ui *u, ui_w *w, const ui_look *l) {
    const chips *s = of(w);
    int hot = l->hot ? chip_at(w, u->mx, u->my) : -1;
    for (int i = 0; i < s->n; i++) {
        const im_chip *c = &s->v[i].c;
        ui_rect q = s->v[i].r;
        q.x += l->r.x, q.y += l->r.y;
        ui_rgb own = c->color ? c->color : C(u, UI_tag_text), back = c->on ? c->color ? c->color : C(u, UI_good) : C(u, UI_tag);
        ui_rgb ink = c->on ? C(u, UI_tag) : own, dim = c->on ? ink : C(u, UI_text_dim);
        ui_fill(u, q, back);
        ui_frame(u, q, i == hot ? C(u, UI_text_key) : c->color ? c->color : C(u, UI_good));
        ui_rect t = {q.x + ROOM, q.y, q.w - 2 * ROOM + 1, q.h};
        if (s->crosses) {
            float mx = floorf(q.x + q.w - ROOM - 4), my = floorf(q.y + q.h / 2);
            ui_rgb x = i == hot ? c->on ? ink : C(u, UI_text_key) : dim;
            ui_rule(u, mx - 3, my - 3, mx + 4, my + 4, 1.4f, x), ui_rule(u, mx - 3, my + 4, mx + 4, my - 3, 1.4f, x);
            t.w -= CROSS;
        }
        if (c->key) {
            float kw = ceilf(ui_text_width(u, c->key)) + 2;
            ui_text(u, (ui_rect){t.x, t.y, fminf(kw, t.w), t.h}, c->key, dim, UI_LEFT);
            t.x += kw, t.w -= kw;
        }
        ui_text(u, t, c->text, ink, UI_LEFT);
    }
}
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)clicks, (void)mods; /* the second of two quick clicks counts as well */
    int i = chip_at(w, x, y);
    u->capture = NULL;
    if (i >= 0) w->hit = i, ui_event(u, EV_PART, w);
}
static int part(ui *u, ui_w *w, float x, float y) {
    (void)u;
    int i = chip_at(w, x, y);
    w->cursor = i < 0 ? UI_ARROW : UI_HAND;
    return i + 1;
}
static bool right(ui *u, ui_w *w, float x, float y) { /* a frame first, so that the menu can suit the chip. Between them there is none */
    int i = of(w)->on_menu = chip_at(w, x, y);
    ui_frame_now(u);
    return i >= 0;
}
static void freed(ui_w *w) {
    if (w->more) free(of(w)->v);
    free(w->more);
}
static const ui_kind chips_kind = {.draw = draw, .press = press, .part = part, .right = right, .freed = freed, .leaves = true};

static unsigned mixed(unsigned h, const void *p, size_t n) {
    for (const unsigned char *b = p; n--; b++) h = (h ^ *b) * 16777619u;
    return h;
}
static void keep(ui *u, chips *s, const im_chip *v, int n, bool crosses) { /* a copy of the app's, when they are not those from before */
    unsigned h = mixed(2166136261u, &n, sizeof n) ^ (unsigned)crosses;
    size_t bytes = 0;
    for (int i = 0; i < n; i++) {
        size_t text = strlen(v[i].text) + 1, key = v[i].key ? strlen(v[i].key) + 1 : 0;
        h = mixed(h, v[i].text, text), h = mixed(h, v[i].key, key), h = mixed(h, &v[i].color, sizeof v[i].color), h = (h ^ v[i].on) * 16777619u;
        bytes += text + key;
    }
    if (s->v && s->sum == h) return;
    chip *all = malloc((size_t)n * sizeof *all + bytes);
    if (!all) abort();
    char *to = (char *)(all + n);
    for (int i = 0; i < n; i++) {
        size_t text = strlen(v[i].text) + 1, key = v[i].key ? strlen(v[i].key) + 1 : 0;
        all[i] = (chip){.c = v[i]};
        all[i].c.text = memcpy(to, v[i].text, text), to += text;
        if (key) all[i].c.key = memcpy(to, v[i].key, key), to += key;
    }
    free(s->v);
    s->v = all, s->n = n, s->crosses = crosses, s->sum = h, u->dirty = true;
}
int im_chips(ui *u, im_pos pos, float w, const im_chip *v, int n, bool crosses) {
    bool now;
    if (n <= 0) return -1;
    chips next = {0};
    keep(u, &next, v, n, crosses); /* how tall they are has to be known first */
    float width = ui_real_width(u, pos, w), h = flow(u, &next, width);
    ui_w *x = ui_w_get(u, &chips_kind, pos, w, h, NULL, "chips", &now);
    chips *s = x->more;
    if (!s && !(s = x->more = calloc(1, sizeof *s))) abort();
    bool same = s->v && s->sum == next.sum;
    next.on_menu = s->on_menu < n ? s->on_menu : -1;
    free(s->v);
    *s = next;
    if (!same) u->dirty = true;
    if (u->hot == x) part(u, x, u->mx, u->my);
    return u->im.kind == EV_PART && u->im.what == x && x->hit < n ? x->hit : -1;
}
int im_chip_at(ui *u) {
    const ui_w *x = u->im.last;
    if (!x || x->kind != &chips_kind) return -1;
    const menu_item *it = u->im.kind == EV_ITEM ? u->im.what : NULL;
    if (x->menu && ((it && it >= x->menu->it && it < x->menu->it + MENU_MAX) || (u->open == x->menu && u->open_w == x))) return of(x)->on_menu;
    if (u->hot != x || u->capture || im_menu_open(u)) return -1;
    return chip_at(x, u->mx, u->my);
}
