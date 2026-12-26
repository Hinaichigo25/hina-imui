/* textbox.c - typing, with undo, the clipboard and Japanese input: im_textbox has one line, im_editor many, and im_search
 * suggests as you type. A table types into its cells with the same code (ui_text_ in widget.h). */
#include "widget.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int lo_sel(const ui_w *w) { return w->anchor < w->caret ? w->anchor : w->caret; }
static int hi_sel(const ui_w *w) { return w->anchor < w->caret ? w->caret : w->anchor; }
static bool gap(WCHAR c) { return c == ' ' || c == '\n'; }
static void stale(ui_w *w) { RELEASE(w->lay); }
static void changed(ui_w *w);

/* ---- where the text is ---- */
static ui_rect inner(const ui_w *w) {
    ui_rect r = ui_field(w);
    return w->lines ? (ui_rect){r.x + 6, r.y + 3, r.w - 20, r.h - 6} : (ui_rect){r.x + 6, r.y + 2, r.w - 12, r.h - 4};
}
static float line_h(const ui *u) { return ui_px(u, u->th.row_height) / u->scale; }
/* The text with unfinished IME text in place at the caret. Caller frees. */
static WCHAR *shown_text(const ui_w *w, int *n) {
    int cn = w->comp ? (int)wcslen(w->comp) : 0;
    *n = w->len + cn;
    WCHAR *t = malloc(((size_t)*n + 1) * sizeof *t);
    if (!t) return NULL;
    if (w->caret) memcpy(t, w->buf, (size_t)w->caret * sizeof *t);
    if (cn) memcpy(t + w->caret, w->comp, (size_t)cn * sizeof *t);
    if (w->len > w->caret) memcpy(t + w->caret + cn, w->buf + w->caret, (size_t)(w->len - w->caret) * sizeof *t);
    t[*n] = 0;
    return t;
}
/* That text ready to draw and to measure. Kept until the text, the width or the font changes: laying out a long text takes time. */
static IDWriteTextLayout *layout(ui *u, ui_w *w) {
    float width = w->lines ? fmaxf(8, ui_px(u, inner(w).w)) : 1e6f, px = floorf(u->th.font_size * u->scale + 0.5f);
    if (w->lay && w->lay_w == width && w->lay_px == px) return w->lay;
    stale(w);
    int n;
    WCHAR *t = shown_text(w, &n);
    if (!t) return NULL;
    IDWriteTextLayout *l = ui_layout(u, t, n, width);
    free(t);
    if (l && w->lines) { /* lines as far apart as im_text has them */
        float h = ui_px(u, u->th.row_height);
        IDWriteTextFormat_SetWordWrapping((IDWriteTextFormat *)l, DWRITE_WORD_WRAPPING_WRAP);
        IDWriteTextFormat_SetLineSpacing((IDWriteTextFormat *)l, DWRITE_LINE_SPACING_METHOD_UNIFORM, h, floorf((h - px) / 2) + floorf(px * 0.85f));
    }
    w->lay = l, w->lay_w = width, w->lay_px = px;
    return l;
}
static void origin(ui *u, const ui_w *w, float *x, float *y) { /* of the text, in device pixels */
    ui_rect in = inner(w);
    *x = ui_px(u, in.x) - (w->lines ? 0 : ui_px(u, w->view_x));
    *y = w->lines ? ui_px(u, in.y) - ui_px(u, (float)w->scroll) : ui_px(u, in.y) + (ui_px(u, in.y + in.h) - ui_px(u, in.y) - u->fmt_px) / 2;
}
static void caret_at(ui *u, ui_w *w, int pos, float *x, float *y) { /* logical px from the text's top left */
    IDWriteTextLayout *l = layout(u, w);
    DWRITE_HIT_TEST_METRICS m;
    *x = *y = 0;
    if (l) IDWriteTextLayout_HitTestTextPosition(l, (UINT32)pos, FALSE, x, y, &m);
    *x /= u->scale, *y /= u->scale;
}
static float text_h(ui *u, ui_w *w) {
    IDWriteTextLayout *l = layout(u, w);
    DWRITE_TEXT_METRICS m = {0};
    if (l) IDWriteTextLayout_GetMetrics(l, &m);
    return fmaxf(m.height / u->scale, line_h(u));
}
static int shown_caret(const ui_w *w) { return w->caret + (w->comp ? w->comp_caret : 0); }
ui_rect ui_caret_rect(ui *u, ui_w *w) {
    ui_rect in = inner(w);
    float x, y, ox, oy;
    caret_at(u, w, shown_caret(w), &x, &y);
    origin(u, w, &ox, &oy);
    if (!w->lines) return (ui_rect){ox / u->scale + x, in.y + 1, u->th.line, in.h - 2};
    return (ui_rect){ox / u->scale + x, oy / u->scale + y + 2, u->th.line, line_h(u) - 4};
}
static int pos_at(ui *u, ui_w *w, float x, float y) { /* the place in the text nearest to this, from the text's top left */
    IDWriteTextLayout *l = w->len ? layout(u, w) : NULL;
    if (!l) return 0;
    BOOL trail, in;
    DWRITE_HIT_TEST_METRICS m;
    IDWriteTextLayout_HitTestPoint(l, x * u->scale, w->lines ? y * u->scale : 1, &trail, &in, &m);
    int at = (int)m.textPosition;
    if (trail && !(at < w->len && w->buf[at] == '\n')) at += (int)m.length; /* behind a line's end is still that line */
    return at > w->len ? w->len : at;
}
static int text_at(ui *u, ui_w *w, float x, float y) { /* the same for a place in the window */
    float ox, oy;
    origin(u, w, &ox, &oy);
    return pos_at(u, w, x - ox / u->scale, y - oy / u->scale);
}
static double view_h(const ui_w *w) { return (double)inner(w).h; }

/* ---- look ---- */
/* Calls draw for each piece of the range that is in view: device pixels, in the window. */
static void pieces(ui *u, ui_w *w, int from, int to, void (*draw)(ui *u, D2D1_RECT_F q, void *ud), void *ud) {
    IDWriteTextLayout *l = layout(u, w);
    DWRITE_HIT_TEST_METRICS some[64], *m = some;
    UINT32 n = 0;
    float ox, oy;
    ui_rect in = inner(w);
    if (!l || to <= from) return;
    origin(u, w, &ox, &oy);
    if (IDWriteTextLayout_HitTestTextRange(l, (UINT32)from, (UINT32)(to - from), ox, oy, m, 64, &n) != S_OK) {
        if (!n || !(m = malloc(n * sizeof *m))) return;
        if (FAILED(IDWriteTextLayout_HitTestTextRange(l, (UINT32)from, (UINT32)(to - from), ox, oy, m, n, &n))) n = 0;
    }
    float top = ui_px(u, in.y), bottom = ui_px(u, in.y + in.h);
    for (UINT32 i = 0; i < n; i++) {
        D2D1_RECT_F q = {m[i].left, m[i].top, m[i].left + fmaxf(m[i].width, ui_px(u, 4)), m[i].top + m[i].height}; /* an empty line shows too */
        if (q.bottom > top && q.top < bottom) draw(u, q, ud);
    }
    if (m != some) free(m);
}
static ui_rect logical(const ui *u, D2D1_RECT_F q) { return (ui_rect){q.left / u->scale, q.top / u->scale, (q.right - q.left) / u->scale, (q.bottom - q.top) / u->scale}; }
static void lit(ui *u, D2D1_RECT_F q, void *ud) {
    ui_rect r = logical(u, q);
    if (!*(bool *)ud) r.y -= 1, r.h += 2;
    ui_fill(u, r, C(u, UI_select));
}
static void under(ui *u, D2D1_RECT_F q, void *ud) {
    (void)ud;
    ui_rect r = logical(u, q);
    ui_fill(u, (ui_rect){r.x, r.y + r.h, r.w, 1}, C(u, UI_active));
}
typedef struct again { IDWriteTextLayout *l; float x, y; D2D1_RECT_F all; } again;
static void bounds(ui *u, D2D1_RECT_F q, void *ud) {
    (void)u;
    again *a = ud;
    if (a->all.right <= a->all.left) a->all = q;
    a->all.left = fminf(a->all.left, q.left), a->all.right = fmaxf(a->all.right, q.right);
    a->all.top = fminf(a->all.top, q.top), a->all.bottom = fmaxf(a->all.bottom, q.bottom);
}
static void recolor(ui *u, D2D1_RECT_F q, void *ud) { /* the selected text again, in its own color */
    again *a = ud;
    ui_clip(u, logical(u, q));
    ui_layout_draw(u, a->l, a->x, a->y, C(u, UI_select_text));
    ui_unclip(u);
}
void ui_text_draw(ui *u, ui_w *w, const ui_look *l) {
    (void)l;
    ui_rect r = ui_field(w), in = inner(w);
    bool foc = u->focus == w;
    int cn = w->comp ? (int)wcslen(w->comp) : 0, a = lo_sel(w), b = hi_sel(w);
    ui_fill(u, r, C(u, UI_field));
    ui_clip(u, (ui_rect){in.x - 1, in.y, in.w + 2, in.h});
    IDWriteTextLayout *line = w->len || cn ? layout(u, w) : NULL;
    if (!line) ui_text(u, w->lines ? (ui_rect){in.x, in.y, in.w, u->th.row_height} : in, w->text, C(u, UI_text_dim), UI_LEFT);
    else {
        bool sel = foc && a != b && !cn;
        again g = {.l = line};
        origin(u, w, &g.x, &g.y);
        if (sel) pieces(u, w, a, b, lit, &w->lines);
        ui_layout_draw(u, line, g.x, g.y, C(u, UI_text));
        if (sel && !w->lines) pieces(u, w, a, b, recolor, &g);
        if (sel && w->lines) { /* all of its lines at once: beside the text there is nothing to color wrongly, except in the first and last */
            int first_end = a, last_start = b;
            while (first_end < b && w->buf[first_end] != '\n') first_end++;
            while (last_start > a && w->buf[last_start - 1] != '\n') last_start--;
            if (last_start <= first_end) pieces(u, w, a, b, recolor, &g);
            else {
                pieces(u, w, a, first_end, recolor, &g);
                pieces(u, w, last_start, b, recolor, &g);
                pieces(u, w, first_end, last_start, bounds, &g);
                g.all.left = ui_px(u, in.x), g.all.right = ui_px(u, in.x + in.w);
                if (g.all.bottom > g.all.top && last_start > first_end + 1) recolor(u, g.all, &g);
            }
        }
        if (cn) pieces(u, w, w->caret, w->caret + cn, under, NULL);
    }
    if (foc && u->caret_on) ui_fill(u, ui_caret_rect(u, w), C(u, UI_text_key));
    ui_unclip(u);
    if (w->lines) ui_bar_draw(u, w, r, (double)text_h(u, w), view_h(w));
    ui_frame(u, r, C(u, foc ? UI_active : UI_edge));
}

/* ---- editing ---- */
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
    stale(w);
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
    stale(w);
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
        while (i > 0 && gap(w->buf[i - 1])) i--;
        while (i > 0 && !gap(w->buf[i - 1])) i--;
    } else {
        while (i < w->len && !gap(w->buf[i])) i++;
        while (i < w->len && gap(w->buf[i])) i++;
    }
    return i;
}
static void follow(ui *u, ui_w *w) { /* scrolls the text so the caret stays in view */
    ui_rect in = inner(w);
    float x, y;
    caret_at(u, w, shown_caret(w), &x, &y);
    if (w->lines) {
        double lh = (double)line_h(u), h = view_h(w);
        y = (float)(floor((double)y / lh) * lh); /* the top of its line: the caret itself starts a little lower */
        if ((double)y < w->scroll) w->scroll = (double)y;
        if ((double)y + lh > w->scroll + h) w->scroll = (double)y + lh - h;
        w->scroll = floor(clampd(w->scroll, 0, ui_bar_max((double)text_h(u, w), h)));
    } else {
        if (x - w->view_x > in.w - 2) w->view_x = x - in.w + 2;
        if (x < w->view_x) w->view_x = fmaxf(0, x - 20);
    }
    u->caret_on = true, u->blink_t = 0, u->dirty = true;
}
static void insert(ui *u, ui_w *w, const WCHAR *s, bool typing) {
    size_t n = wcslen(s);
    if (n > 1000000) n = 1000000;
    WCHAR *t = malloc((n + 1) * sizeof *t);
    if (!t) return;
    int m = 0;
    for (size_t i = 0; i < n; i++) { /* tabs become spaces and other control characters go; so do line breaks where there is one line */
        if (s[i] == '\r' && s[i + 1] == '\n') continue;
        if (s[i] == '\n' || s[i] == '\r') t[m++] = w->lines ? '\n' : ' ';
        else if (s[i] == '\t') t[m++] = ' ';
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
    if (n) ui_to_clipboard(u, w->buf + a, (size_t)n);
}
static void from_clipboard(ui *u, ui_w *w) {
    WCHAR *c = ui_from_clipboard(u);
    if (c) insert(u, w, c, false);
    free(c);
}
static int line_move(ui *u, ui_w *w, int vk) { /* up, down, a page, or to an end of the line the caret is in */
    float x, y, lh = line_h(u), page = fmaxf(1, floorf((float)view_h(w) / lh) - 1) * lh;
    caret_at(u, w, w->caret, &x, &y);
    if (vk == VK_HOME) return pos_at(u, w, 0, y + lh / 2);
    if (vk == VK_END) {
        int c = pos_at(u, w, 1e5f, y + lh / 2);
        float cx, cy;
        caret_at(u, w, c, &cx, &cy);
        return cy > y + lh / 2 ? step(w, c, -1) : c; /* where the text went on in the next line, stay before the space */
    }
    y += vk == VK_UP ? -lh : vk == VK_DOWN ? lh : vk == VK_PRIOR ? -page : page;
    return y < 0 ? 0 : y >= text_h(u, w) ? w->len : pos_at(u, w, x, y + lh / 2);
}
bool ui_text_key(ui *u, ui_w *w, int vk, int mods) {
    bool sh = mods & UI_SHIFT, ct = mods & UI_CTRL;
    int c = w->caret;
    if (w->comp) return true; /* the IME owns the keys */
    switch (vk) {
    case VK_LEFT: c = ct ? word(w, c, -1) : !sh && w->anchor != c ? lo_sel(w) : step(w, c, -1); break;
    case VK_RIGHT: c = ct ? word(w, c, 1) : !sh && w->anchor != c ? hi_sel(w) : step(w, c, 1); break;
    case VK_HOME: c = w->lines && !ct ? line_move(u, w, vk) : 0; break;
    case VK_END: c = w->lines && !ct ? line_move(u, w, vk) : w->len; break;
    case VK_UP: case VK_DOWN: case VK_PRIOR: case VK_NEXT:
        if (!w->lines) return false;
        c = line_move(u, w, vk);
        break;
    case VK_RETURN:
        if (!w->lines || ct) return false;
        return insert(u, w, L"\n", false), true;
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
void ui_text_press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    if (w->lines && ui_bar_press(u, w, ui_field(w), (double)text_h(u, w), view_h(w), x, y)) return;
    w->caret = text_at(u, w, x, y), w->typing = false;
    if (!(mods & UI_SHIFT)) w->anchor = w->caret;
    if (clicks == 2) w->anchor = word(w, w->caret < w->len ? w->caret + 1 : w->len, -1), w->caret = word(w, w->anchor, 1), u->capture = NULL;
    while (clicks == 2 && w->caret > w->anchor && gap(w->buf[w->caret - 1])) w->caret--;
    if (clicks == 3) w->anchor = 0, w->caret = w->len, u->capture = NULL;
    follow(u, w);
}
void ui_text_drag(ui *u, ui_w *w, float x, float y) {
    if (u->part == UI_BAR) ui_bar_drag(u, w, ui_field(w), (double)text_h(u, w), view_h(w), y);
    else w->caret = text_at(u, w, x, y), follow(u, w);
}
static void wheel(ui *u, ui_w *w, float notches) { ui_bar_wheel(u, w, (double)text_h(u, w), view_h(w), notches); }
static void focus(ui *u, ui_w *w, int bytes) { /* im_focus: the first so many bytes get selected, below 0 all */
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
void ui_text_freed(ui_w *w) {
    drop_undo(w, 0);
    stale(w);
    free(w->buf);
    free(w->comp);
    free(w->mirror);
}
void ui_text_typed(ui *u, ui_w *w, const WCHAR *s) { insert(u, w, s, true); }
void ui_text_composed(ui *u, ui_w *w, const WCHAR *s, int caret) {
    if (*s && w->anchor != w->caret) splice(w, lo_sel(w), hi_sel(w), NULL, 0, false); /* it replaces the selection */
    free(w->comp);
    w->comp = *s ? _wcsdup(s) : NULL;
    int n = w->comp ? (int)wcslen(s) : 0;
    w->comp_caret = caret < 0 || caret > n ? n : caret;
    stale(w);
    follow(u, w);
}
#define TYPING .draw = ui_text_draw, .press = ui_text_press, .drag = ui_text_drag, .focus = focus, \
    .typed = ui_text_typed, .composed = ui_text_composed, .cursor = UI_IBEAM, .types = true, .quiet = true
static const ui_kind textbox = {TYPING, .key = ui_text_key, .freed = ui_text_freed};
static const ui_kind editor = {TYPING, .key = ui_text_key, .wheel = wheel, .freed = ui_text_freed};

void ui_type(ui *u, const wchar_t *s) {
    ui_w *w = u->focus;
    if (!w || !w->enabled) return;
    if (w->keys) { /* a canvas that takes the keyboard */
        char t[64];
        int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, t, sizeof t, NULL, NULL);
        if (n > 1) ui_keys_event(w, 0, u->mods, t);
    } else if (w->kind->typed) w->kind->typed(u, w, s);
}
void ui_compose(ui *u, const wchar_t *s, int caret) {
    ui_w *w = u->focus;
    if (ui_types(w) && w->kind->composed) w->kind->composed(u, w, s, caret);
}
void ui_set_text(ui_w *w, const char *text) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0), m = 0;
    WCHAR *t = n > 0 ? malloc((size_t)n * sizeof *t) : NULL;
    if (!t) return;
    MultiByteToWideChar(CP_UTF8, 0, text, -1, t, n);
    for (int i = 0; i < n - 1; i++) /* lines end with \n only */
        if (t[i] != '\r') t[m++] = t[i];
    put_text(w, t, m);
    free(t);
    w->caret = w->anchor = w->len, w->view_x = 0, w->scroll = 0, w->typing = false;
    drop_undo(w, 0);
    w->undo_at = 0;
    w->p->u->dirty = true;
}
void ui_text_begin(ui_w *w, const char *text) {
    ui_set_text(w, text);
    w->anchor = 0, w->editing = true;
    w->p->u->caret_on = true, w->p->u->blink_t = 0;
}
void ui_text_end(ui_w *w) {
    free(w->comp);
    w->comp = NULL, w->editing = false;
    stale(w);
    w->p->u->dirty = true;
}
static bool typed_into(const ui_w *w) { return w->kind->typed == ui_text_typed || w->editing; }
/* How much of the len bytes of s goes in a buffer of cap bytes: room for the end mark, and no character cut in half. */
static size_t fits(const char *s, size_t len, size_t cap) {
    if (len < cap) return len;
    for (len = cap ? cap - 1 : 0; len && ((unsigned char)s[len] & 0xc0) == 0x80;) len--;
    return len;
}
/* Any widget's text; what the user typed if it is a text box. A text too long for buf is cut between characters. */
size_t ui_get_text(const ui_w *w, char *buf, size_t cap) {
    if (!cap) return 0;
    const char *s = w->para ? w->para : w->text;
    char *typed = NULL;
    size_t n = 0;
    if (!typed_into(w)) n = strlen(s);
    else if (w->len) {
        n = (size_t)WideCharToMultiByte(CP_UTF8, 0, w->buf, w->len, NULL, 0, NULL, NULL);
        s = typed = n < cap ? buf : malloc(n);
        if (!typed) n = 0;
        else WideCharToMultiByte(CP_UTF8, 0, w->buf, w->len, typed, (int)n, NULL, NULL);
    }
    n = fits(s, n, cap);
    if (s != buf) memcpy(buf, s, n);
    buf[n] = 0;
    if (typed != buf) free(typed);
    return n;
}
/* Both directions, as ui_sync does for numbers. `now`: the user changed the text, so it goes to buf, cut to what fits there. */
static void sync(ui *u, ui_w *n, char *buf, size_t cap, const char *hint, bool now) {
    ui_set_str(u, n->text, sizeof n->text, hint);
    size_t need = (size_t)n->len * 3 + 1; /* a UTF-16 unit takes at most three bytes */
    if (!cap || (!now && n->mirror && !strcmp(n->mirror, buf))) return; /* a long text: nothing was changed from outside */
    char *t = malloc(need);
    if (!t) return;
    size_t len = ui_get_text(n, t, need);
    if (now) {
        len = fits(t, len, cap);
        memcpy(buf, t, len);
        buf[len] = 0, t[len] = 0;
    }
    bool differ = now ? ui_get_text(n, t, need) != len : strcmp(buf, t) != 0;
    free(t);
    if (differ) ui_set_text(n, buf);
    if (n->lines) ui_set_long(u, &n->mirror, buf);
}
bool im_textbox(ui *u, im_pos pos, float w, char *buf, size_t cap, const char *hint) {
    bool now;
    ui_w *n = ui_w_get(u, &textbox, pos, w, ui_row(u) + 4, buf, hint, &now);
    n->free_arrows = false;
    sync(u, n, buf, cap, hint, now);
    return now;
}
bool im_editor(ui *u, im_pos pos, float w, float h, char *buf, size_t cap, const char *hint) {
    bool now;
    ui_w *n = ui_w_get(u, &editor, pos, w, h, buf, hint, &now);
    n->lines = true;
    sync(u, n, buf, cap, hint, now);
    return now;
}

/* ---- im_search: a text box that lists what fits the text, in the drop-down list that ui.c and ui_draw.c have ---- */
#define FOUND_MAX 200
typedef struct found { const char *shown[FOUND_MAX]; int index[FOUND_MAX], n, nall; const char *const *all; } found;
static bool has(const char *s, const char *part) { /* whatever the case of English letters */
    size_t n = strlen(part);
    for (; *s; s++)
        if (!_strnicmp(s, part, n)) return true;
    return false;
}
static void suggest(ui *u, ui_w *w) {
    found *f = w->more;
    char q[256];
    ui_get_text(w, q, sizeof q);
    f->n = 0;
    for (int i = 0; q[0] && i < f->nall && f->n < FOUND_MAX; i++)
        if (has(f->all[i], q)) f->shown[f->n] = f->all[i], f->index[f->n++] = i;
    w->items = f->shown, w->nitems = f->n;
    if (f->n && u->focus == w) u->drop = w, u->pop_hot = -1, u->pop_first[0] = 0;
    else if (u->drop == w) u->drop = NULL;
    u->dirty = true;
}
static void told(ui_w *w, int hit) {
    w->hit = hit, w->p->u->dirty = true;
    ui_event(w->p->u, EV_PART, w);
}
static void pick(ui *u, ui_w *w, int i) {
    (void)u;
    const found *f = w->more;
    if (i < 0 || i >= f->n) return;
    ui_set_text(w, f->shown[i]);
    told(w, f->index[i]);
}
static bool search_key(ui *u, ui_w *w, int vk, int mods) {
    if (vk == VK_RETURN) {
        if (u->drop == w) u->drop = NULL;
        return told(w, -1), true;
    }
    if (vk == VK_DOWN && u->drop != w) return suggest(u, w), true;
    return ui_text_key(u, w, vk, mods);
}
static void search_freed(ui_w *w) {
    ui_text_freed(w);
    free(w->more);
}
static const ui_kind search = {TYPING, .key = search_key, .pick = pick, .freed = search_freed};
static void changed(ui_w *w) {
    ui *u = w->p->u;
    if (w->editing) u->dirty = true; /* a table says so when the cell is done */
    else ui_w_changed(w);
    if (w->kind == &search && !w->hidden) suggest(u, w);
}
bool im_search(ui *u, im_pos pos, float w, char *buf, size_t cap, const char *hint, const char *const *items, int n, int *picked) {
    bool now;
    ui_w *x = ui_w_get(u, &search, pos, w, ui_row(u) + 4, buf, hint, &now);
    found *f = x->more;
    if (!f && !(f = x->more = calloc(1, sizeof *f))) abort();
    bool other = f->all != items || f->nall != n, did = u->im.kind == EV_PART && u->im.what == x;
    f->all = items, f->nall = n, x->val = -1;
    if (other && u->drop == x) suggest(u, x);
    sync(u, x, buf, cap, hint, now || did);
    if (did) *picked = x->hit;
    return did;
}
