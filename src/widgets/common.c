/* common.c - what several widgets share. */
#include "widget.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void ui_w_changed(ui_w *w) {
    w->p->u->dirty = true;
    ui_event(w->p->u, EV_CHANGE, w);
}
void ui_w_set(ui_w *w, double v) {
    v = clampd(v, w->lo, w->hi);
    if (v != w->val) w->val = v, ui_w_changed(w);
}
void ui_w_bump(ui_w *w, double by) {
    double v = clampd(w->val + by, w->lo, w->hi);
    if (v != w->val) w->val = v, ui_w_changed(w);
}
void ui_w_flip(ui_w *w) { w->val = !w->val, ui_w_changed(w); }
int ui_nth(const ui_w *w, int n, float x, float y) {
    ui_rect r = ui_w_rect(w);
    int i = (int)((x - r.x) / (r.w / (float)n));
    return ui_in(r, x, y) && i < n ? i : -1;
}
int ui_arrow_of(int vk) { return vk == VK_RIGHT || vk == VK_DOWN ? 1 : vk == VK_LEFT || vk == VK_UP ? -1 : 0; }
bool ui_click_key(ui *u, ui_w *w, int vk, int mods) {
    (void)u, (void)mods;
    if (vk != VK_SPACE && vk != VK_RETURN) return false;
    return w->kind->click(w), true;
}
bool ui_step_key(ui *u, ui_w *w, int vk, int mods) {
    (void)u, (void)mods;
    int d = ui_arrow_of(vk);
    if (d) ui_w_bump(w, d);
    return d != 0;
}
bool ui_slide_key(ui *u, ui_w *w, int vk, int mods) {
    (void)u, (void)mods;
    int d = vk == VK_UP || vk == VK_DOWN ? -ui_arrow_of(vk) : ui_arrow_of(vk); /* up is more */
    if (d) ui_w_bump(w, d * (w->hi - w->lo) / 100);
    return d != 0;
}
bool ui_number_of(const char *s, const char *unit, double *v) {
    char b[64];
    size_t n = 0, skip = unit ? strlen(unit) : 0;
    for (; *s; s++) {
        if (skip && !strncmp(s, unit, skip)) s += skip - 1;
        else if (*s != ' ' && *s != ',' && n < sizeof b - 1) b[n++] = *s;
    }
    b[n] = 0;
    char *end = b;
    *v = strtod(b, &end);
    return n && !*end && isfinite(*v);
}
const char *ui_text_tip(const ui *u, const ui_w *w) { (void)u; return w->text; }

/* ---- a scroll bar for a widget ---- */
double ui_bar_max(double all, double view) { return all > view ? all - view : 0; }
static ui_rect bar_track(ui_rect r) { return (ui_rect){r.x + r.w - 9, r.y + 3, 6, r.h - 6}; }
static ui_rect bar_thumb(ui_rect r, double all, double view, double at) {
    ui_rect t = bar_track(r);
    double max = ui_bar_max(all, view);
    if (max <= 0 || t.h < 24) return (ui_rect){0};
    float h = fmaxf(20, (float)((double)t.h * view / all));
    return (ui_rect){t.x, t.y + (t.h - h) * (float)clampd(at / max, 0, 1), t.w, h};
}
void ui_bar_draw(ui *u, const ui_w *w, ui_rect r, double all, double view) {
    ui_rect th = bar_thumb(r, all, view, w->scroll);
    if (th.h > 0) ui_fill(u, th, C(u, u->capture == w && u->part == UI_BAR ? UI_active : UI_edge));
}
void ui_bar_drag(ui *u, ui_w *w, ui_rect r, double all, double view, float y) {
    ui_rect t = bar_track(r), th = bar_thumb(r, all, view, w->scroll);
    if (th.h > 0 && t.h > th.h) w->scroll = floor(clampd((double)((y - u->grab - t.y) / (t.h - th.h)), 0, 1) * ui_bar_max(all, view));
    u->dirty = true;
}
bool ui_bar_press(ui *u, ui_w *w, ui_rect r, double all, double view, float x, float y) {
    ui_rect th = bar_thumb(r, all, view, w->scroll);
    if (th.h <= 0 || x < th.x - 2) return false;
    u->part = UI_BAR, u->grab = y >= th.y && y < th.y + th.h ? y - th.y : th.h / 2; /* beside it: it jumps there */
    ui_bar_drag(u, w, r, all, view, y);
    return true;
}
void ui_bar_wheel(ui *u, ui_w *w, double all, double view, float notches) {
    w->scroll = floor(clampd(w->scroll - (double)(notches * 3 * u->th.row_height), 0, ui_bar_max(all, view)));
    u->dirty = true;
}

/* ---- looks ---- */
void ui_tick_box(ui *u, ui_rect r, bool on) {
    ui_fill(u, r, C(u, on ? UI_active : UI_field));
    ui_frame(u, r, C(u, UI_edge));
    if (!on) return;
    float k = r.w / 14, lw = 2 * k;
    ui_rule(u, r.x + 3 * k, r.y + 7 * k, r.x + 6 * k, r.y + 10 * k, lw, C(u, UI_active_text));
    ui_rule(u, r.x + 5.5f * k, r.y + 10 * k, r.x + 11 * k, r.y + 4 * k, lw, C(u, UI_active_text));
}
void ui_arrow(ui *u, ui_rect r, int dir, ui_rgb c) { /* stacked bars: sharp at any scale */
    float cx = floorf(r.x + r.w / 2), cy = floorf(r.y + r.h / 2);
    for (int i = 0; i < 4; i++) {
        float w = (float)(dir == A_UP || dir == A_LEFT ? i + 1 : 4 - i) * 2, k = (float)i - 2;
        ui_fill(u, dir == A_RIGHT || dir == A_LEFT ? (ui_rect){cx + k, cy - w / 2, 1, w} : (ui_rect){cx - w / 2, cy + k, w, 1}, c);
    }
}
void ui_face(ui *u, ui_rect r, bool hot, bool down, bool enabled) {
    ui_fill(u, r, u->behind = C(u, down ? UI_active : hot && enabled ? UI_hover : UI_window));
    ui_frame(u, r, C(u, enabled ? UI_edge : UI_outline));
}
/* A framed bar painted with colors, left to right. Only the part between from and to (0..1) shows. */
void ui_track(ui *u, ui_rect r, const ui_rgb *colors, int n, float from, float to) {
    ui_rgb heat[7];
    D2D1_GRADIENT_STOP gs[16];
    ui_rect in = inset(r, u->th.line + 1), fl = in;
    int steps = (int)u->th.rainbow_steps;
    if (!colors && steps > 1) { /* the rainbow in solid blocks */
        ui_fill(u, r, C(u, UI_field));
        for (int i = 0; i < steps; i++) {
            float a = fmaxf(from, (float)i / (float)steps), b = fminf(to, (float)(i + 1) / (float)steps);
            if (b > a) ui_fill(u, (ui_rect){in.x + in.w * a, in.y, in.w * (b - a), in.h}, ui_heat(u, (float)i / (float)(steps - 1)));
        }
        ui_frame(u, r, C(u, UI_edge));
        return;
    }
    if (!colors) {
        for (int i = 0; i < 7; i++) heat[i] = u->th.c[UI_violet - i];
        colors = heat, n = 7;
    }
    if (n > 16) n = 16;
    fl.x += in.w * from, fl.w = in.w * (to - from);
    ui_fill(u, r, C(u, UI_field));
    for (int i = 0; i < n; i++) {
        ui_rgb c = colors[i];
        gs[i].position = (float)i / (float)(n - 1);
        gs[i].color = (D2D1_COLOR_F){(float)(c >> 16) / 255, (float)(c >> 8 & 255) / 255, (float)(c & 255) / 255, u->alpha};
    }
    ID2D1GradientStopCollection *sc = NULL;
    ID2D1LinearGradientBrush *gb = NULL;
    D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES gp = {{in.x * u->scale, 0}, {(in.x + in.w) * u->scale, 0}};
    if (fl.w > 0 && SUCCEEDED(d2_CreateGradientStopCollection(u->rt, gs, (UINT32)n, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &sc)) &&
        SUCCEEDED(d2_CreateLinearGradientBrush(u->rt, &gp, NULL, sc, &gb))) {
        D2D1_RECT_F d = ui_dev(u, fl);
        d2_FillRectangle(u->rt, &d, (ID2D1Brush *)gb);
    }
    RELEASE(gb);
    RELEASE(sc);
    ui_frame(u, r, C(u, UI_edge));
}
/* The handle is 8 wide; slide() in slider.c and range.c, and pop_slide() in ui.c, use the same number. */
void ui_handle(ui *u, ui_rect r, float f, bool hot) {
    ui_rect k = {r.x + floorf(f * (r.w - 8)), r.y + 1, 8, r.h - 2};
    ui_fill(u, k, C(u, hot ? UI_active : UI_text));
    ui_frame(u, k, C(u, UI_field));
}
float ui_middle(ui_rect r, float f) { return fmaxf(0, fminf(1, (floorf(f * (r.w - 8)) + 4) / r.w)); }
/* track and handle in one */
void ui_slider_draw(ui *u, ui_rect r, const ui_rgb *colors, int n, float f, bool hot) {
    ui_track(u, (ui_rect){r.x, r.y + 4, r.w, r.h - 8}, colors, n, 0, colors ? 1 : ui_middle(r, f));
    ui_handle(u, r, f, hot);
}
