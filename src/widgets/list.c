/* list.c - im_list, and everything that can follow it. tree.c builds on it. */
#include "list.h"
#include <math.h>

/* ---- where things are: rows are never created up front, only asked for while visible ---- */
ui_rect ui_list_body(const ui_w *w) {
    ui_rect r = ui_w_rect(w);
    const ui_theme *t = &w->p->u->th;
    float head = 0;
    for (int i = 0; i < w->ncols; i++)
        if (w->cols[i].title && w->cols[i].width >= 0) head = t->row_height;
    return (ui_rect){r.x + t->line, r.y + (head > 0 ? head : t->line), r.w - t->scrollbar - t->line, r.h - (head > 0 ? head : t->line) - t->line - w->foot};
}
/* im_row_buttons: small icons at the right end of the row the mouse is on */
#define BUTTON_GAP 2.0f
static float button_size(float row_height) { return fminf(row_height, 22); }
float im_row_buttons_width(ui *u, float row_height, int n) {
    n = n < 8 ? n : 8;
    return n > 0 ? (float)n * (button_size(row_height > 0 ? row_height : u->th.row_height) + BUTTON_GAP) + BUTTON_GAP : 0;
}
ui_rect im_row_button_where(const ui_w *w, int row, int i) {
    ui_rect b = ui_list_body(w);
    float rh = ui_row_h(w), s = button_size(rh);
    return (ui_rect){b.x + b.w - (float)(w->nrow_icons - i) * (s + BUTTON_GAP) - BUTTON_GAP, b.y + (float)(row * (double)rh - w->scroll) + floorf((rh - s) / 2), s, s};
}
int ui_list_button_at(const ui_w *w, float x, float y, int *row) {
    int col;
    if (!w->nrow_icons || !ui_list_at(w, x, y, row, &col)) return -1;
    for (int i = 0; i < w->nrow_icons; i++)
        if (ui_in(im_row_button_where(w, *row, i), x, y)) return i;
    return -1;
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
void ui_list_rows(ui_w *w, int rows) {
    w->rows = rows, w->hi = rows > 0 ? rows - 1 : 0;
    w->val = w->scroll = w->scroll_to = 0;
    w->p->u->dirty = true;
}
void ui_set_value(ui_w *w, double v) {
    if (w->no_pick) { ui_list_limit(w), w->p->u->dirty = true; return; }
    w->val = clampd(v, w->lo, w->hi);
    ui_list_show(w, (int)w->val, 0), w->scroll = w->scroll_to;
    w->p->u->dirty = true;
}

/* ---- look ---- */
void ui_list_draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    ui_rect b = ui_list_body(w);
    float rh = ui_row_h(w), head = u->th.row_height, sb = u->th.scrollbar, fixed = 0;
    ui_fill(u, r, C(u, UI_field));
    for (int i = 0; i < w->ncols; i++) fixed += fmaxf(0, w->cols[i].width);
    float flex = fmaxf(20, b.w - fixed);
    if (b.y > r.y + 2) {
        ui_fill(u, (ui_rect){r.x, r.y, r.w, b.y - r.y}, C(u, UI_title));
        for (int i = 0; i < w->ncols; i++) {
            if (w->cols[i].width < 0) continue;
            ui_rect c = ui_list_col(w, i);
            if (w->sortable && u->hot == w && !u->capture && ui_in(c, u->mx, u->my)) ui_fill(u, c, C(u, UI_select));
            ui_text(u, (ui_rect){c.x + 6, r.y, c.w - 12, head}, w->cols[i].title, C(u, UI_text), w->cols[i].right ? UI_RIGHT : UI_LEFT);
            if (w->sortable && i == w->sort_col) {
                float tw = ui_text_width(u, w->cols[i].title) + 6;
                ui_arrow(u, (ui_rect){w->cols[i].right ? c.x + c.w - 6 - tw - 8 : c.x + 6 + tw, r.y, 8, head}, w->sort_desc ? A_DOWN : A_UP, C(u, UI_text_key));
            }
        }
    }
    ui_clip(u, b);
    int first = (int)(w->scroll / (double)rh), sel = (int)w->val;
    int over = -1, col;
    if (u->hot != w || u->capture || !ui_list_at(w, u->mx, u->my, &over, &col)) over = -1;
    if (w->no_pick && !w->nrow_icons) over = -1; /* nothing there to click */
    for (int row = first; row < w->rows; row++) {
        ui_rect q = {b.x, b.y + (float)(row * (double)rh - w->scroll), b.w, rh};
        if (q.y >= b.y + b.h) break;
        bool on = w->multi ? w->multi[row] : row == sel;
        u->behind = C(u, on ? UI_select : row == over ? UI_hover : UI_field);
        if (on || row == over) ui_fill(u, q, u->behind);
        if (w->multi && row == sel && !on && u->focus == w) ui_frame(u, q, C(u, UI_outline)); /* where the arrows go on from */
        float x = b.x;
        if (w->kind->row) w->kind->row(u, w, q, row);
        for (int i = 0; i < w->ncols && !w->kind->row; i++) {
            if (w->cols[i].width < 0) continue;
            char t[256] = "";
            float cw = w->cols[i].width > 0 ? w->cols[i].width : flex, pad = 6;
            if (w->draw_cell || w->kind->cell) {
                ui_rect c = {x, q.y, cw, rh};
                int state = (on ? UI_SELECTED : 0) | (row == over ? UI_HOVERED : 0);
                ui_clip(u, c);
                if (w->kind->cell) w->kind->cell(u, w, c, row, i, state);
                else w->draw_cell(u, c, row, i, state, w->ud);
                ui_unclip(u);
                u->alpha = u->faded, x += cw;
                continue;
            }
            ui_rgb sw;
            if (i == 0 && w->swatch && w->swatch(row, &sw, w->ud)) {
                ui_rect s = {x + 6, q.y + (rh - fminf(rh, head)) / 2 + 4, fminf(rh, head) - 8, fminf(rh, head) - 8};
                ui_fill(u, s, sw);
                ui_frame(u, s, C(u, UI_edge));
                pad = s.w + 12;
            }
            if (w->cell) w->cell(row, i, t, sizeof t, w->ud);
            ui_text(u, (ui_rect){x + pad, q.y, cw - pad - 6, rh}, t, C(u, on ? UI_select_text : i ? UI_text_dim : UI_text),
                    w->cols[i].right ? UI_RIGHT : UI_LEFT);
            x += cw;
        }
        for (int i = 0; row == over && i < w->nrow_icons; i++) {
            ui_rect k = im_row_button_where(w, row, i);
            bool at = ui_in(k, u->mx, u->my);
            ui_fill(u, (ui_rect){k.x - 1, q.y, k.w + 2, rh}, u->behind); /* over the text that runs under it */
            if (at) ui_fill(u, k, u->behind = C(u, UI_hover)), ui_frame(u, k, C(u, UI_edge));
            ui_icon(u, w->row_icons[i], inset(k, 2));
            u->behind = C(u, on ? UI_select : UI_hover);
        }
    }
    ui_unclip(u);
    ui_rect bar = {r.x + r.w - sb, r.y, sb, r.h}, th = ui_list_thumb(w);
    ui_fill(u, bar, C(u, UI_window));
    if (th.h > 0) {
        bool held = u->capture == w && u->part == 1, close_by = u->hot == w && ui_in(th, u->mx, u->my);
        ui_fill(u, th, C(u, held ? UI_active : close_by ? UI_hover : UI_title));
        ui_frame(u, th, C(u, UI_edge));
    }
    ui_arrow(u, (ui_rect){bar.x, bar.y, sb, sb}, A_UP, C(u, UI_edge));
    ui_arrow(u, (ui_rect){bar.x, bar.y + bar.h - sb, sb, sb}, A_DOWN, C(u, UI_edge));
    ui_frame(u, bar, C(u, UI_edge));
    ui_frame(u, r, C(u, UI_edge));
}

/* ---- mouse and keyboard ---- */
void ui_list_pick(ui_w *w, int r, int did, int col, int mods) {
    ui *u = w->p->u;
    if (!w->rows || w->no_pick) return;
    r = r < 0 ? 0 : r >= w->rows ? w->rows - 1 : r;
    if (!u->im.did_all) ui_list_show(w, r, 0);
    bool other = r != (int)w->val;
    u->dirty = true;
    if (!other && did == UI_ROW_KEY && !w->multi) return; /* already at the end */
    w->val = r, u->im.did = did, u->im.did_col = col, u->im.did_mods = mods;
    ui_event(u, other ? EV_CHANGE : EV_ROW, w);
    u->im.did = UI_ROW_NONE;
}
void ui_list_held(ui *u, ui_w *w) { /* arrows and track repeat while held */
    double rh = (double)ui_row_h(w), page = (double)ui_list_body(w).h - rh;
    if (u->part == 2) w->scroll_to -= rh;
    if (u->part == 3) w->scroll_to += rh;
    ui_rect t = ui_list_thumb(w);
    if (u->part == 4 && u->my < t.y) w->scroll_to -= page;
    if (u->part == 4 && u->my > t.y + t.h) w->scroll_to += page;
    w->scroll_to = clampd(w->scroll_to, 0, list_max(w));
    u->dirty = true;
}
void ui_list_press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    ui_rect r = ui_w_rect(w), t = ui_list_thumb(w);
    float sb = u->th.scrollbar;
    if (ui_in(ui_list_body(w), x, y)) {
        int i, c, k = ui_list_button_at(w, x, y, &i);
        if (k >= 0) w->hit = k, w->hit_row = i, u->capture = NULL, u->dirty = true, ui_event(u, EV_PART, w);
        else if (ui_list_at(w, x, y, &i, &c)) ui_list_pick(w, i, clicks == 2 ? UI_ROW_DOUBLE : UI_ROW_CLICK, c, mods);
    } else if (col_at(w, x, y) >= 0) {
        int c = col_at(w, x, y);
        w->sort_desc = c == w->sort_col && !w->sort_desc, w->sort_col = c;
        ui_event(u, EV_SORT, w);
    } else if (x >= r.x + r.w - sb) {
        if (ui_in(t, x, y)) u->part = 1, u->grab = y - t.y;
        else u->part = y < r.y + sb ? 2 : y >= r.y + r.h - sb ? 3 : 4;
        ui_list_held(u, w);
    }
}
void ui_list_drag(ui *u, ui_w *w, float x, float y) {
    (void)x;
    if (u->part != 1) return;
    ui_rect r = ui_w_rect(w), t = ui_list_thumb(w);
    double span = (double)(r.h - 2 * u->th.scrollbar - t.h);
    if (span > 0) w->scroll = w->scroll_to = clampd((double)(y - u->grab - r.y - u->th.scrollbar) / span, 0, 1) * list_max(w);
}
void ui_list_wheel(ui *u, ui_w *w, float notches) {
    w->scroll_to = clampd(w->scroll_to - (double)(notches * 3 * u->th.row_height), 0, list_max(w));
    u->dirty = true;
}
bool ui_list_moves(const ui_w *w) { return w->scroll != w->scroll_to; }
void ui_list_tick(ui *u, ui_w *w, double s) {
    double max = list_max(w);
    if (w->scroll_to > max) w->scroll_to = max, u->dirty = true;
    double d = w->scroll_to - w->scroll;
    if (d == 0) return;
    w->scroll = fabs(d) < 0.5 ? w->scroll_to : w->scroll + d * (1 - exp(-s * 22));
    u->dirty = true;
}
int ui_list_part(ui *u, ui_w *w, float x, float y) {
    (void)u;
    int row, col;
    if (col_at(w, x, y) >= 0) return -1 - col_at(w, x, y);
    if ((col = ui_list_button_at(w, x, y, &row)) >= 0) return -1000 - row * 8 - col;
    return ui_list_at(w, x, y, &row, &col) ? 2 + row * w->ncols + col : ui_in(ui_list_thumb(w), x, y);
}
const char *ui_list_tip(const ui *u, const ui_w *w) {
    int row, i = ui_list_button_at(w, u->mx, u->my, &row);
    return i >= 0 && w->row_tips && w->row_tips[i] ? w->row_tips[i] : "";
}
bool ui_list_right(ui *u, ui_w *w, float x, float y) { /* a right click picks the row under it first */
    (void)u;
    int i, c;
    if (!ui_list_at(w, x, y, &i, &c)) return false;
    if (w->no_pick) return true; /* only the menu; im_hover_cell says which row */
    return ui_list_pick(w, i, UI_ROW_RIGHT, c, 0), true;
}
bool ui_list_menu_at(const ui_w *w, ui_rect *r) { /* below the selected row */
    if (!w->rows) return false;
    *r = ui_list_body(w);
    if (w->no_pick) return r->h = 0, true;
    r->y += (float)((w->val + 1) * (double)ui_row_h(w) - w->scroll), r->h = 0;
    return true;
}
static bool scroll_key(ui *u, ui_w *w, int vk) { /* a list without a selected row */
    double rh = (double)ui_row_h(w), page = fmax(rh, (double)ui_list_body(w).h - rh), to = w->scroll_to;
    if (vk == VK_UP) to -= rh;
    else if (vk == VK_DOWN) to += rh;
    else if (vk == VK_PRIOR) to -= page;
    else if (vk == VK_NEXT) to += page;
    else if (vk == VK_HOME) to = 0;
    else if (vk == VK_END) to = list_max(w);
    else return false;
    w->scroll_to = clampd(to, 0, list_max(w)), u->dirty = true;
    return true;
}
bool ui_list_key(ui *u, ui_w *w, int vk, int mods) {
    if (w->no_pick) return scroll_key(u, w, vk);
    if (vk == VK_RETURN && w->rows) return ui_list_pick(w, (int)w->val, UI_ROW_ENTER, -1, mods), true;
    if (w->multi && w->rows && vk == 'A' && mods & UI_CTRL) {
        u->im.did_all = true;
        ui_list_pick(w, (int)w->val, UI_ROW_KEY, -1, mods);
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
    ui_list_pick(w, r, UI_ROW_KEY, -1, mods);
    return true;
}
const ui_kind ui_kind_list = {UI_LIST_PARTS, .key = ui_list_key, .press = ui_list_press};

/* ---- im.h ---- */
int im_row(ui *u) {
    const struct im *m = &u->im;
    return (m->kind == EV_CHANGE || m->kind == EV_ROW) && m->what == m->last ? m->did : UI_ROW_NONE;
}
int im_column(ui *u) { return im_row(u) != UI_ROW_NONE ? u->im.did_col : -1; }
bool im_list(ui *u, im_pos pos, float w, float h, const ui_column *cols, int ncols, int count, ui_cell_fn cell, void *ud, int *at) {
    bool now;
    ui_w *n = ui_w_get(u, &ui_kind_list, pos, w, h, at, NULL, &now);
    n->cols = cols, n->ncols = ncols, n->cell = cell, n->ud = ud, n->swatch = NULL, n->sortable = false;
    n->row_icons = n->row_tips = NULL, n->nrow_icons = 0;
    n->draw_cell = NULL, n->multi = NULL, n->own_h = false, n->was = n->scroll, n->was_to = n->scroll_to, n->pivot_was = n->pivot;
    if (count < n->rows) n->rows = count, ui_list_limit(n), u->dirty = true;
    SET(n->rows, count);
    n->hi = count > 0 ? count - 1 : 0;
    n->no_pick = !at;
    if (!at) {
        SET(n->val, -1);
        return false;
    }
    if (now) *at = (int)(n->val = clampd(n->val, 0, n->hi)); /* the rows may have changed since the click, above this call */
    else if (*at == IM_TOP) ui_list_rows(n, count), *at = n->pivot = 0;
    else if (n->val != clampd(*at, 0, n->hi)) ui_set_value(n, *at), n->pivot = (int)n->val;
    return now;
}

/* after it */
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
    int did = im_row(u), at = (int)clampd(n->val, 0, n->hi), from = at, to = at;
    n->multi = selected;
    if (did == UI_ROW_NONE || did == UI_ROW_ENTER || !n->rows || (did == UI_ROW_RIGHT && selected[at])) return false;
    bool range = m->did_mods & UI_SHIFT && !m->did_all, keep = m->did_mods & UI_CTRL && did != UI_ROW_KEY, any = false;
    if (keep && !range) return selected[at] = !selected[at], n->pivot = at, true;
    if (range) {
        int p = (int)clampd(n->pivot, 0, n->hi);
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
    if (n->rows) ui_list_show(n, (int)clampd(row, 0, n->rows - 1), (double)ui_row_h(n));
    if (n->scroll_to != was) u->dirty = true;
}
int im_first_row(ui *u) { return (int)(u->im.last->scroll_to / (double)ui_row_h(u->im.last)); }
void im_rows_added(ui *u, int count) {
    ui_w *n = u->im.last;
    double by = count * (double)ui_row_h(n), max = ui_list_max(n);
    n->scroll = clampd(n->was + by, 0, max), n->scroll_to = clampd(n->was_to + by, 0, max);
    if (count) n->pivot = (int)clampd(n->pivot_was + count, 0, n->hi); /* a Shift+click still starts at the same row */
    n->was = n->scroll, n->was_to = n->scroll_to, n->pivot_was = n->pivot, u->dirty = true;
}
int im_row_buttons(ui *u, const char *const *icons, const char *const *tips, int n, int *row) {
    ui_w *w = u->im.last;
    w->row_icons = icons, w->row_tips = tips, w->nrow_icons = n < 8 ? n : 8;
    if (u->im.kind != EV_PART || u->im.what != w) return -1;
    return *row = w->hit_row, w->hit;
}
bool im_hover_cell(ui *u, int *row, int *col) {
    const ui_w *n = u->im.last;
    return u->hot == n && !u->capture && !im_menu_open(u) && ui_list_at(n, u->mx, u->my, row, col);
}
