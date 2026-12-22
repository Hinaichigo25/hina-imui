/* table.c - im_table: a list whose cells can be changed where they are. It is list.c's list, with textbox.c's typing in one cell,
 * the drop-down list for a choice and date.c's month for a date. */
#include "list.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COLS 32
typedef struct table {
    ui_column list[COLS];      /* the columns as list.c wants them */
    const im_col *cols;
    im_cells_fn cells;
    void *ud;
    int rows, flags;           /* rows: the app's, without the one to add to */
    int col;                   /* the cell the keys work on is in the selected row and this column */
    int row;                   /* the row of the cell that is being changed */
    int month, date;           /* the month that is open, and the date the keys have moved to */
    im_edit done;              /* EV_EDIT: what the app gets */
    bool left;                 /* the keyboard went elsewhere while a cell was being typed in */
} table;
static table *of(const ui_w *w) { return w->more; }
static const im_col *column(const ui_w *w, int col) { return &of(w)->cols[col]; }
static bool types(int type) { return type == IM_COL_TEXT || type == IM_COL_NUMBER || type == IM_COL_MONEY; }

/* ---- values as text ---- */
static void value(const ui_w *w, int row, int col, im_cell *c) {
    const table *t = of(w);
    memset(c, 0, sizeof *c);
    if (row < t->rows) t->cells(row, col, c, t->ud);
    c->text[sizeof c->text - 1] = 0;
}
static void grouped(char *out, size_t cap, double v, const char *unit) { /* 1234567.5 is 1,234,567.50 */
    char d[64], g[96];
    int n = snprintf(d, sizeof d, "%.2f", fabs(v)), whole = n - 3, k = 0;
    for (int i = 0; i < n && k < (int)sizeof g - 2; i++) {
        if (i && i < whole && (whole - i) % 3 == 0) g[k++] = ',';
        g[k++] = d[i];
    }
    g[k] = 0;
    snprintf(out, cap, "%s%s%s", v <= -0.005 ? "-" : "", unit ? unit : "", g);
}
static void shown(const ui_w *w, int col, const im_cell *c, char *out, size_t cap) {
    const im_col *k = column(w, col);
    int choice = (int)c->number;
    switch (k->type) {
    case IM_COL_NUMBER: snprintf(out, cap, "%.10g", c->number); break;
    case IM_COL_MONEY: grouped(out, cap, c->number, k->unit); break;
    case IM_COL_DATE: snprintf(out, cap, c->year ? "%04d-%02d-%02d" : "", c->year, c->month, c->day); break;
    case IM_COL_CHOICE: snprintf(out, cap, "%s", choice >= 0 && choice < k->nchoices ? k->choices[choice] : ""); break;
    default: snprintf(out, cap, "%s", c->text);
    }
}
static bool number_of(const char *s, const char *unit, double *v) { /* "$1,234.50", " 12 ", "-3" */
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

/* ---- where ---- */
static ui_rect cell_rect(const ui_w *w, int row, int col) {
    ui_rect b = ui_list_body(w), c = ui_list_col(w, col);
    float rh = ui_row_h(w);
    return (ui_rect){c.x, b.y + (float)(row * (double)rh - w->scroll), c.w, rh};
}
static bool busy(const ui_w *w) { /* a cell is open: being typed in, or with its list or month showing */
    const ui *u = w->p->u;
    return w->editing || u->drop == w || u->over == w;
}
static ui_rect field(const ui_w *w) { return busy(w) ? cell_rect(w, of(w)->row, of(w)->col) : ui_w_rect(w); }

/* ---- look ---- */
static void cell(ui *u, ui_w *w, ui_rect c, int row, int col, int state) {
    const table *t = of(w);
    const im_col *k = column(w, col);
    bool here = row == (int)w->val && col == t->col && u->focus == w, add = row >= t->rows;
    ui_rgb ink = C(u, state & UI_SELECTED ? UI_select_text : k->fixed ? UI_text_dim : UI_text);
    im_cell v;
    char s[256];
    if (w->editing && row == t->row && col == t->col) {
        ui_text_draw(u, w, NULL);
        return;
    }
    value(w, row, col, &v);
    if (add) {
        if (col == 0) ui_text(u, (ui_rect){c.x + 6, c.y, c.w - 12, c.h}, "+", C(u, UI_text_dim), UI_LEFT);
    } else if (k->type == IM_COL_CHECK) {
        ui_tick_box(u, (ui_rect){floorf(c.x + (c.w - 14) / 2), floorf(c.y + (c.h - 14) / 2), 14, 14}, v.number != 0);
    } else {
        bool right = k->type == IM_COL_NUMBER || k->type == IM_COL_MONEY, arrow = k->type == IM_COL_CHOICE && here && !k->fixed;
        shown(w, col, &v, s, sizeof s);
        ui_text(u, (ui_rect){c.x + 6, c.y, c.w - 12 - (arrow ? 10 : 0), c.h}, s, ink, right ? UI_RIGHT : UI_LEFT);
        if (arrow) ui_arrow(u, (ui_rect){c.x + c.w - 14, c.y, 10, c.h}, A_DOWN, ink);
    }
    if (here) ui_frame(u, c, C(u, UI_text_key));
}
static void draw(ui *u, ui_w *w, const ui_look *l) {
    const table *t = of(w);
    ui_list_draw(u, w, l);
    if (w->foot <= 0) return;
    ui_rect b = ui_list_body(w), f = {b.x, b.y + b.h, b.w, w->foot};
    bool named = false;
    ui_fill(u, f, C(u, UI_title));
    ui_fill(u, (ui_rect){f.x, f.y, f.w, u->th.line}, C(u, UI_edge));
    for (int i = 0; i < w->ncols; i++) {
        const im_col *k = column(w, i);
        ui_rect c = ui_list_col(w, i);
        char s[96];
        if (!k->total || (k->type != IM_COL_NUMBER && k->type != IM_COL_MONEY)) {
            if (!named) ui_text(u, (ui_rect){c.x + 6, f.y, c.w - 12, f.h}, "Total", C(u, UI_text), UI_LEFT), named = true;
            continue;
        }
        double sum = 0;
        im_cell v;
        for (int r = 0; r < t->rows; r++) value(w, r, i, &v), sum += v.number;
        v.number = sum;
        shown(w, i, &v, s, sizeof s);
        ui_text(u, (ui_rect){c.x + 6, f.y, c.w - 12, f.h}, s, C(u, UI_text_key), UI_RIGHT);
    }
}
static void over(ui *u, ui_w *w) { ui_month_draw(u, field(w), of(w)->month, of(w)->date); }

/* ---- changing a cell ---- */
static void tell(ui *u, ui_w *w, int row, int col, const im_cell *c) {
    table *t = of(w);
    t->done = (im_edit){.row = row, .col = col, .added = row >= t->rows, .cell = *c};
    u->dirty = true;
    ui_event(u, EV_EDIT, w);
}
static bool typed_value(ui_w *w, im_cell *c) { /* what is in the cell being typed in. False: nothing new, or not a number */
    const table *t = of(w);
    const im_col *k = column(w, t->col);
    im_cell was;
    char s[256];
    value(w, t->row, t->col, &was);
    *c = was;
    ui_get_text(w, s, sizeof s);
    if (k->type == IM_COL_TEXT) return snprintf(c->text, sizeof c->text, "%s", s), strcmp(s, was.text) || (t->row >= t->rows && s[0]);
    return number_of(s, k->unit, &c->number) && (c->number != was.number || t->row >= t->rows);
}
static void finish(ui *u, ui_w *w, bool keep) { /* typing ends */
    im_cell c;
    if (!w->editing) return;
    bool any = keep && typed_value(w, &c);
    ui_text_end(w);
    if (any) tell(u, w, of(w)->row, of(w)->col, &c);
}
static void open(ui *u, ui_w *w, const char *with) { /* the selected cell: type in it, tick it, or show what to pick from */
    table *t = of(w);
    const im_col *k = column(w, t->col);
    im_cell c;
    char s[256];
    if (k->fixed || !w->rows) return;
    t->row = (int)w->val;
    value(w, t->row, t->col, &c);
    ui_list_show(w, t->row, 0), w->scroll = w->scroll_to;
    if (k->type == IM_COL_CHECK) {
        c.number = c.number == 0;
        tell(u, w, t->row, t->col, &c);
    } else if (k->type == IM_COL_CHOICE) {
        w->items = k->choices, w->nitems = k->nchoices;
        if (k->nchoices > 0) u->drop = w, u->pop_hot = (int)clampd(c.number, 0, k->nchoices - 1), u->pop_first[0] = 0, u->capture = NULL;
    } else if (k->type == IM_COL_DATE) {
        SYSTEMTIME now;
        GetLocalTime(&now);
        t->date = c.year ? ui_date_valid(c.year * 10000 + c.month * 100 + c.day) : now.wYear * 10000 + now.wMonth * 100 + now.wDay;
        t->month = t->date / 10000 * 12 + t->date / 100 % 100 - 1;
        u->over = w, u->capture = NULL;
    } else {
        if (k->type == IM_COL_NUMBER) snprintf(s, sizeof s, "%.10g", c.number);
        else if (k->type == IM_COL_MONEY) snprintf(s, sizeof s, "%.2f", c.number);
        else snprintf(s, sizeof s, "%s", c.text);
        ui_text_begin(w, with ? with : t->row >= t->rows ? "" : s);
        u->capture = NULL;
    }
    u->dirty = true;
}
static void pick(ui *u, ui_w *w, int i) { /* from the drop-down list */
    table *t = of(w);
    im_cell c;
    value(w, t->row, t->col, &c);
    if ((int)c.number == i && t->row < t->rows) return;
    c.number = i;
    tell(u, w, t->row, t->col, &c);
}
static void dated(ui *u, ui_w *w, int date) {
    table *t = of(w);
    im_cell c;
    value(w, t->row, t->col, &c);
    u->over = NULL;
    if (c.year * 10000 + c.month * 100 + c.day == date) return;
    c.year = date / 10000, c.month = date / 100 % 100, c.day = date % 100;
    tell(u, w, t->row, t->col, &c);
}
static bool over_press(ui *u, ui_w *w, float x, float y) {
    int d = ui_month_press(u, field(w), &of(w)->month, x, y);
    if (d > 0) dated(u, w, d);
    return d >= 0;
}
static void go(ui_w *w, int rows, int cols) { /* to a cell that many away */
    table *t = of(w);
    int c = t->col;
    for (int i = c + cols; cols && i >= 0 && i < w->ncols; i += cols)
        if (w->cols[i].width >= 0) { c = i; break; }
    t->col = c, w->p->u->dirty = true;
    if (rows) ui_list_pick(w, (int)w->val + rows, UI_ROW_KEY, c, 0);
}

/* ---- mouse and keyboard ---- */
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    table *t = of(w);
    int row, col;
    if (w->editing && ui_in(field(w), x, y)) {
        ui_text_press(u, w, x, y, clicks, mods);
        return;
    }
    finish(u, w, true);
    bool in = ui_list_button_at(w, x, y, &row) < 0 && ui_list_at(w, x, y, &row, &col), was = in && row == (int)w->val && col == t->col;
    if (in) t->col = col;
    ui_list_press(u, w, x, y, clicks, mods);
    if (!in || (int)w->val != row) return;
    int type = column(w, col)->type;
    if (type == IM_COL_CHECK || clicks == 2 || (was && !types(type)) || row >= t->rows) open(u, w, NULL);
}
static void drag(ui *u, ui_w *w, float x, float y) {
    if (w->editing) ui_text_drag(u, w, x, y);
    else ui_list_drag(u, w, x, y);
}
static void wheel(ui *u, ui_w *w, float notches) {
    table *t = of(w);
    if (u->over == w) t->month = (int)clampd(t->month - (notches > 0 ? 1 : -1), 12, 9999 * 12 + 11), u->dirty = true;
    else ui_list_wheel(u, w, notches);
}
static bool key(ui *u, ui_w *w, int vk, int mods) {
    table *t = of(w);
    if (u->over == w) { /* the month is open */
        int by = vk == VK_LEFT ? -1 : vk == VK_RIGHT ? 1 : vk == VK_UP ? -7 : vk == VK_DOWN ? 7 : 0;
        if (vk == VK_RETURN) return dated(u, w, t->date), true;
        if (by) t->date = ui_date_add(t->date, by), t->month = t->date / 10000 * 12 + t->date / 100 % 100 - 1;
        return true;
    }
    if (w->editing) {
        if (vk == VK_ESCAPE) return finish(u, w, false), true;
        if (vk != VK_RETURN && vk != VK_TAB && vk != VK_UP && vk != VK_DOWN) return ui_text_key(u, w, vk, mods), true;
        finish(u, w, true);
        if (vk == VK_TAB) go(w, 0, mods & UI_SHIFT ? -1 : 1);
        else go(w, vk == VK_UP ? -1 : 1, 0);
        return true;
    }
    if (vk == VK_LEFT || vk == VK_RIGHT) return go(w, 0, vk == VK_LEFT ? -1 : 1), true;
    if (vk == VK_RETURN || vk == VK_F2 || (vk == VK_SPACE && column(w, t->col)->type == IM_COL_CHECK)) return open(u, w, NULL), true;
    if (vk == VK_DELETE && types(column(w, t->col)->type) && !column(w, t->col)->fixed && (int)w->val < t->rows) {
        im_cell c;
        value(w, (int)w->val, t->col, &c);
        if (!c.text[0] && c.number == 0) return true;
        c.text[0] = 0, c.number = 0;
        return tell(u, w, (int)w->val, t->col, &c), true;
    }
    return ui_list_key(u, w, vk, mods);
}
static void typed(ui *u, ui_w *w, const WCHAR *s) { /* a letter on a cell starts over with it */
    if (!w->editing) {
        if (busy(w) || !types(column(w, of(w)->col)->type) || s[0] == ' ') return;
        open(u, w, "");
    }
    if (w->editing) ui_text_typed(u, w, s);
}
static void composed(ui *u, ui_w *w, const WCHAR *s, int caret) {
    if (!w->editing && s && s[0] && !busy(w) && types(column(w, of(w)->col)->type)) open(u, w, "");
    if (w->editing) ui_text_composed(u, w, s, caret);
}
static void freed(ui_w *w) {
    ui_text_freed(w);
    free(w->more);
}
static const ui_kind table_kind = {.draw = draw, .press = press, .drag = drag, .held = ui_list_held, .wheel = wheel, .key = key, .part = ui_list_part,
                                   .right = ui_list_right, .menu_at = ui_list_menu_at, .tick = ui_list_tick, .moves = ui_list_moves, .tip = ui_list_tip,
                                   .typed = typed, .composed = composed, .pick = pick, .field = field, .cell = cell, .over = over,
                                   .over_press = over_press, .freed = freed, .quiet = true};

bool im_table(ui *u, im_pos pos, float w, float h, const im_col *cols, int ncols, int rows, im_cells_fn cells, void *ud, int flags, int *at, im_edit *edit) {
    bool now, total = false;
    ui_w *n = ui_w_get(u, &table_kind, pos, w, h, at, NULL, &now);
    table *t = n->more;
    if (!t && !(t = n->more = calloc(1, sizeof *t))) abort();
    ncols = ncols < COLS ? ncols : COLS;
    for (int i = 0; i < ncols; i++) {
        bool number = cols[i].type == IM_COL_NUMBER || cols[i].type == IM_COL_MONEY;
        t->list[i] = (ui_column){cols[i].title, cols[i].width, number};
        total |= number && cols[i].total;
    }
    int count = rows + (flags & IM_TABLE_ADD ? 1 : 0);
    bool done = u->im.kind == EV_EDIT && u->im.what == n;
    if (n->editing && (u->focus != n || t->row >= count) && !done) { /* the keyboard went elsewhere: what was typed counts */
        im_cell c;
        done = t->row < count && typed_value(n, &c);
        if (done) t->done = (im_edit){.row = t->row, .col = t->col, .added = t->row >= t->rows, .cell = c};
        ui_text_end(n), u->im.more = true;
    }
    t->cols = cols, t->cells = cells, t->ud = ud, t->rows = rows, t->flags = flags;
    t->col = (int)clampd(t->col, 0, ncols - 1);
    n->cols = t->list, n->ncols = ncols, n->cell = NULL, n->ud = ud, n->swatch = NULL, n->sortable = false;
    n->row_icons = n->row_tips = NULL, n->nrow_icons = 0, n->draw_cell = NULL, n->multi = NULL, n->own_h = false;
    n->foot = total ? u->th.row_height : 0;
    if (count < n->rows) n->rows = count, ui_list_limit(n), u->dirty = true;
    SET(n->rows, count);
    n->hi = count > 0 ? count - 1 : 0;
    if (now) *at = (int)(n->val = clampd(n->val, 0, n->hi));
    else if (n->val != clampd(*at, 0, n->hi)) ui_set_value(n, *at);
    if (done) *edit = t->done;
    return done;
}
