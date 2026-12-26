/* chart.c - im_line_chart: lines over time, and im_bar_chart: bars against a target. The mouse shows the values. */
#include "widget.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define SERIES 12
typedef struct chart {
    im_series s[SERIES];       /* lines: one for each, copied so that the app's array can be a local one */
    int n;
    const float *values;       /* bars: one for each of `count`, */
    float target;              /* and the line they are measured against. 0: none */
    const char *const *labels; /* below it: one for each of `count`, or NULL */
    int count;                 /* places from left to right, */
    const double *x;           /* and where each is. NULL: the same distance apart */
    bool bars;
    double lo, hi, step;       /* the numbers at the left */
    unsigned sum;              /* of everything shown, to see when it is not the same any more */
} chart;
static chart *of(const ui_w *w) { return w->more; }

/* ---- the numbers at the left: a few round ones that hold all values ---- */
static void scale(chart *c) {
    double lo = c->bars ? 0 : INFINITY, hi = c->bars ? (double)c->target : -INFINITY;
    for (int k = 0; k < (c->bars ? 1 : c->n); k++) {
        const float *v = c->bars ? c->values : c->s[k].values;
        for (int i = 0; i < (c->bars ? c->count : c->s[k].n); i++)
            if (isfinite(v[i])) lo = fmin(lo, (double)v[i]), hi = fmax(hi, (double)v[i]);
    }
    if (!(lo <= hi)) lo = 0, hi = 1; /* nothing to show */
    if (lo == hi) lo -= lo == 0 ? 0 : fabs(lo) / 2, hi += hi == 0 ? 1 : fabs(hi) / 2;
    double raw = (hi - lo) / 4, mag = pow(10, floor(log10(raw))), by = raw / mag;
    c->step = (by <= 1 ? 1 : by <= 2 ? 2 : by <= 5 ? 5 : 10) * mag;
    c->lo = floor(lo / c->step + 1e-9) * c->step, c->hi = ceil(hi / c->step - 1e-9) * c->step;
}
static void number(char *b, size_t cap, double v) { /* short: 1200 is 1.2k, 3500000 is 3.5M */
    double a = fabs(v);
    if (a >= 1e9) snprintf(b, cap, "%.4gB", v / 1e9);
    else if (a >= 1e6) snprintf(b, cap, "%.4gM", v / 1e6);
    else if (a >= 1e4) snprintf(b, cap, "%.4gk", v / 1e3);
    else snprintf(b, cap, "%.4g", fabs(v) < 1e-12 ? 0 : v);
}
static ui_rgb color_of(ui *u, const chart *c, int k) {
    return c->s[k].color ? c->s[k].color : c->n < 2 ? C(u, UI_text_key) : ui_heat(u, (float)k / (float)(c->n - 1));
}

/* ---- where ---- */
static bool named(const chart *c) {
    for (int k = 0; !c->bars && k < c->n; k++)
        if (c->s[k].name && c->s[k].name[0]) return true;
    return false;
}
static ui_rect plot(ui *u, const ui_w *w) { /* inside the numbers, the names and the labels */
    const chart *c = of(w);
    ui_rect r = ui_w_rect(w);
    char t[32];
    float left = 0, top = named(c) ? 22.0f : 10.0f, bottom = c->labels ? 22.0f : 8.0f;
    for (double v = c->lo; v <= c->hi + c->step / 2; v += c->step) number(t, sizeof t, v), left = fmaxf(left, ui_text_width(u, t));
    return (ui_rect){r.x + left + 14, r.y + top, fmaxf(10, r.w - left - 26), fmaxf(10, r.h - top - bottom)};
}
static float x_of(const chart *c, ui_rect p, int i) {
    if (c->bars) return p.x + p.w * ((float)i + 0.5f) / (float)c->count;
    if (c->count < 2) return p.x + p.w / 2;
    if (!c->x) return p.x + p.w * (float)i / (float)(c->count - 1);
    double from = c->x[0], all = c->x[c->count - 1] - from;
    return all > 0 ? p.x + p.w * (float)clampd((c->x[i] - from) / all, 0, 1) : p.x + p.w / 2;
}
static float y_of(const chart *c, ui_rect p, double v) { return p.y + p.h * (float)(1 - (v - c->lo) / (c->hi - c->lo)); }
static int place_at(ui *u, const ui_w *w, float x, float y) { /* which of its places the mouse is at, or -1 */
    const chart *c = of(w);
    ui_rect p = plot(u, w);
    if (!c->count || x < p.x - 6 || x > p.x + p.w + 6 || y < p.y - 6 || y > p.y + p.h + 6) return -1;
    if (c->x) { /* the nearest */
        int best = 0;
        for (int i = 1; i < c->count; i++)
            if (fabsf(x_of(c, p, i) - x) < fabsf(x_of(c, p, best) - x)) best = i;
        return best;
    }
    float f = (x - p.x) / p.w;
    int i = c->bars ? (int)floorf(f * (float)c->count) : (int)floorf(f * (float)(c->count - 1) + 0.5f);
    return i < 0 ? 0 : i >= c->count ? c->count - 1 : i;
}
int ui_chart_at(ui *u, const ui_w *w, float x, float y) { return place_at(u, w, x, y); }

/* ---- look ---- */
static void box(ui *u, const ui_w *w, ui_rect p, int at) { /* the values there, beside the mouse */
    const chart *c = of(w);
    char line[SERIES + 2][96], t[32];
    ui_rgb ink[SERIES + 2];
    int n = 0;
    float wide = 0, rh = 18;
    if (c->labels && c->labels[at]) ink[n] = C(u, UI_text), snprintf(line[n++], sizeof line[0], "%s", c->labels[at]);
    for (int k = 0; k < (c->bars ? 1 : c->n) && n < SERIES + 2; k++) {
        const float *v = c->bars ? c->values : c->s[k].values;
        if (at >= (c->bars ? c->count : c->s[k].n) || !isfinite(v[at])) continue;
        number(t, sizeof t, (double)v[at]);
        const char *name = c->bars ? NULL : c->s[k].name;
        ink[n] = c->bars ? C(u, UI_text_key) : color_of(u, c, k);
        snprintf(line[n++], sizeof line[0], name && name[0] ? "%s  %s" : "%s%s", name && name[0] ? name : "", t);
    }
    if (c->bars && c->target != 0 && n < SERIES + 2) number(t, sizeof t, (double)c->target), ink[n] = C(u, UI_text_dim), snprintf(line[n++], sizeof line[0], "of %s", t);
    if (!n) return;
    for (int i = 0; i < n; i++) wide = fmaxf(wide, ui_text_width(u, line[i]));
    ui_rect r = ui_w_rect(w), b = {x_of(c, p, at) + 10, u->my - (float)n * rh / 2, wide + 16, (float)n * rh + 6};
    if (b.x + b.w > r.x + r.w - 2) b.x = x_of(c, p, at) - 10 - b.w; /* at the other side of it */
    b.x = floorf(fmaxf(r.x + 2, b.x)), b.y = floorf(fmaxf(r.y + 2, fminf(b.y, r.y + r.h - b.h - 2)));
    ui_fill(u, b, C(u, UI_window));
    ui_frame(u, b, C(u, UI_edge));
    for (int i = 0; i < n; i++) ui_text(u, (ui_rect){b.x + 8, b.y + 3 + (float)i * rh, wide, rh}, line[i], ink[i], UI_LEFT);
}
static float label(ui *u, const chart *c, ui_rect r, ui_rect p, int i, int at, float from, float to) { /* where it ends. Not drawn when it does not fit */
    const char *s = c->labels[i] ? c->labels[i] : "";
    float w = ui_text_width(u, s), x = fmaxf(r.x + 2, fminf(x_of(c, p, i) - w / 2, r.x + r.w - w - 4));
    if (x < from || x + w > to) return from;
    ui_text(u, (ui_rect){x - 2, p.y + p.h + 2, w + 4, 18}, s, C(u, i == at ? UI_text : UI_text_dim), UI_CENTER);
    return x + w + 12;
}
static void draw(ui *u, ui_w *w, const ui_look *l) {
    const chart *c = of(w);
    ui_rect r = l->r, p = plot(u, w);
    char t[32];
    int at = l->hot && !u->capture ? place_at(u, w, u->mx, u->my) : -1;
    ui_fill(u, r, C(u, UI_field));
    for (double v = c->lo; v <= c->hi + c->step / 2; v += c->step) { /* the numbers, and a faint line for each */
        float y = floorf(y_of(c, p, v));
        ui_fill(u, (ui_rect){p.x, y, p.w, 1}, C(u, v == 0 || v == c->lo ? UI_edge : UI_outline));
        number(t, sizeof t, v);
        ui_text(u, (ui_rect){r.x, y - 9, p.x - r.x - 6, 18}, t, C(u, UI_text_dim), UI_RIGHT);
    }
    if (c->labels && c->count && c->x) { /* the first and the last, and between them those that have room */
        int last = c->count - 1;
        float from = label(u, c, r, p, 0, at, -1e6f, 1e6f);
        float to = last ? fminf(x_of(c, p, last), r.x + r.w - 4) - ui_text_width(u, c->labels[last] ? c->labels[last] : "") - 12 : 0;
        for (int i = 1; i < last; i++) from = label(u, c, r, p, i, at, from, to);
        if (last) label(u, c, r, p, last, at, from, 1e6f);
    } else if (c->labels && c->count) { /* as many labels as fit, the first and the last among them */
        float widest = 0;
        for (int i = 0; i < c->count; i++) widest = fmaxf(widest, ui_text_width(u, c->labels[i] ? c->labels[i] : ""));
        int every = (int)ceilf((widest + 12) * (float)c->count / fmaxf(1, p.w));
        every = every < 1 ? 1 : every;
        for (int i = 0; i < c->count; i += every) {
            float x = fmaxf(r.x + widest / 2, fminf(x_of(c, p, i), r.x + r.w - widest / 2 - 2));
            ui_text(u, (ui_rect){x - widest / 2 - 2, p.y + p.h + 2, widest + 4, 18}, c->labels[i] ? c->labels[i] : "", C(u, i == at ? UI_text : UI_text_dim), UI_CENTER);
        }
    }
    ui_clip(u, (ui_rect){p.x - 4, p.y - 4, p.w + 8, p.h + 8});
    if (c->bars) {
        float slot = p.w / (float)(c->count ? c->count : 1), bw = floorf(fmaxf(1, fminf(slot * 0.7f, 48))), zero = y_of(c, p, 0);
        for (int i = 0; i < c->count; i++) {
            if (!isfinite(c->values[i])) continue;
            float x = floorf(x_of(c, p, i) - bw / 2), y = y_of(c, p, (double)c->values[i]);
            bool met = c->target != 0 && c->values[i] >= c->target;
            ui_rect b = {x, floorf(fminf(y, zero)), bw, fmaxf(1, floorf(fabsf(zero - y)))};
            ui_fill(u, b, ui_mix(C(u, met ? UI_text_key : UI_active), C(u, UI_field), i == at || at < 0 ? 0 : 0.35f));
            if (i == at) ui_frame(u, b, C(u, UI_text));
        }
        if (c->target != 0) { /* a dashed line across */
            float y = floorf(y_of(c, p, (double)c->target));
            for (float x = p.x; x < p.x + p.w; x += 8) ui_fill(u, (ui_rect){x, y, fminf(5, p.x + p.w - x), 1}, C(u, UI_text));
        }
    } else {
        if (at >= 0) ui_fill(u, (ui_rect){floorf(x_of(c, p, at)), p.y, 1, p.h}, C(u, UI_edge));
        for (int k = 0; k < c->n; k++) {
            const im_series *s = &c->s[k];
            ui_rgb ink = color_of(u, c, k);
            for (int i = 1; i < s->n && i < c->count; i++)
                if (isfinite(s->values[i - 1]) && isfinite(s->values[i])) /* a value that is missing leaves a gap */
                    ui_rule(u, x_of(c, p, i - 1), y_of(c, p, (double)s->values[i - 1]), x_of(c, p, i), y_of(c, p, (double)s->values[i]), 1.5f, ink);
            if (s->n == 1 && isfinite(s->values[0])) ui_circle(u, x_of(c, p, 0), y_of(c, p, (double)s->values[0]), 3, ink, ink);
            if (at >= 0 && at < s->n && isfinite(s->values[at])) ui_circle(u, x_of(c, p, at), y_of(c, p, (double)s->values[at]), 3.5f, ink, C(u, UI_field));
        }
    }
    ui_unclip(u);
    if (named(c)) { /* the names, from the right */
        float x = r.x + r.w - 8;
        for (int k = c->n - 1; k >= 0; k--) {
            const char *name = c->s[k].name;
            if (!name || !name[0]) continue;
            float tw = ui_text_width(u, name);
            x -= tw;
            ui_text(u, (ui_rect){x, r.y + 2, tw + 2, 18}, name, C(u, UI_text_dim), UI_LEFT);
            x -= 14;
            ui_fill(u, (ui_rect){x, r.y + 7, 8, 8}, color_of(u, c, k));
            x -= 12;
        }
    }
    if (at >= 0) box(u, w, p, at);
    ui_frame(u, r, C(u, UI_edge));
}
static int part(ui *u, ui_w *w, float x, float y) { return 1 + place_at(u, w, x, y) + (int)y * 100000; } /* the box follows the mouse */
static void freed(ui_w *w) { free(w->more); }
static const ui_kind chart_kind = {.draw = draw, .part = part, .freed = freed, .plain = true};

static unsigned mixed(unsigned h, const void *p, size_t n) {
    for (const unsigned char *b = p; n--; b++) h = (h ^ *b) * 16777619u;
    return h;
}
static unsigned sum_of(const chart *c) {
    unsigned h = mixed(2166136261u, &c->count, sizeof c->count);
    h = mixed(h, &c->target, sizeof c->target), h = mixed(h, &c->labels, sizeof c->labels);
    if (c->x) h = mixed(h, c->x, (size_t)c->count * sizeof *c->x);
    if (c->bars) return mixed(h, c->values, (size_t)c->count * sizeof *c->values);
    for (int k = 0; k < c->n; k++) h = mixed(h, c->s[k].values, (size_t)c->s[k].n * sizeof(float)), h = mixed(h, &c->s[k].color, sizeof c->s[k].color);
    return h | 1;
}
static int chart_of(ui *u, im_pos pos, float w, float h, const void *var, const chart *now) {
    bool did;
    ui_w *n = ui_w_get(u, &chart_kind, pos, w, h, var, NULL, &did);
    chart *c = n->more;
    if (!c && !(c = n->more = calloc(1, sizeof *c))) abort();
    unsigned was = c->sum;
    *c = *now;
    scale(c);
    c->sum = sum_of(c);
    if (c->sum != was) u->dirty = true; /* the values are the app's, and may be others in any frame */
    return u->hot == n && !u->capture && !im_menu_open(u) ? place_at(u, n, u->mx, u->my) : -1;
}
int im_line_chart(ui *u, im_pos pos, float w, float h, const im_series *series, int n, const char *const *labels) {
    return im_line_chart_x(u, pos, w, h, series, n, NULL, labels);
}
int im_line_chart_x(ui *u, im_pos pos, float w, float h, const im_series *series, int n, const double *x, const char *const *labels) {
    chart c = {.n = n < SERIES ? n : SERIES, .labels = labels, .x = x};
    for (int k = 0; k < c.n; k++) c.s[k] = series[k], c.count = series[k].n > c.count ? series[k].n : c.count;
    return chart_of(u, pos, w, h, c.n ? series[0].values : NULL, &c);
}
int im_bar_chart(ui *u, im_pos pos, float w, float h, const float *values, const char *const *labels, int n, float target) {
    chart c = {.values = values, .count = n, .labels = labels, .target = target, .bars = true};
    return chart_of(u, pos, w, h, values, &c);
}
