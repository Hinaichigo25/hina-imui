/* textbox.c - im_textbox: one line of text, with undo, the clipboard and Japanese input. */
#include "widget.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int lo_sel(const ui_w *w) { return w->anchor < w->caret ? w->anchor : w->caret; }
static int hi_sel(const ui_w *w) { return w->anchor < w->caret ? w->caret : w->anchor; }
/* The box's text with unfinished IME text in place at the caret. Caller frees. */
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
float ui_caret_x(ui *u, ui_w *w, int pos) {
    int n;
    WCHAR *t = shown_text(w, &n);
    float x = 0, y;
    IDWriteTextLayout *l = t ? ui_layout(u, t, n, 1e6f) : NULL;
    if (l) {
        DWRITE_HIT_TEST_METRICS m;
        IDWriteTextLayout_HitTestTextPosition(l, (UINT32)pos, FALSE, &x, &y, &m);
        RELEASE(l);
    }
    free(t);
    return x / u->scale;
}
static void draw(ui *u, ui_w *w, const ui_look *l) {
    ui_rect r = l->r;
    bool foc = u->focus == w;
    ui_rect in = {r.x + 6, r.y + 2, r.w - 12, r.h - 4};
    float th = u->fmt_px / u->scale, ty = in.y + (in.h - th) / 2;
    int cn = w->comp ? (int)wcslen(w->comp) : 0, n;
    ui_fill(u, r, C(u, UI_field));
    ui_clip(u, (ui_rect){in.x - 1, in.y, in.w + 2, in.h});
    WCHAR *t = w->len || cn ? shown_text(w, &n) : NULL;
    if (!t) ui_text(u, in, w->text, C(u, UI_text_dim), UI_LEFT);
    else {
        int a = w->anchor < w->caret ? w->anchor : w->caret, b = w->anchor < w->caret ? w->caret : w->anchor;
        float x0 = 0, x1 = 0;
        if (foc && a != b && !cn) {
            x0 = in.x - w->view_x + ui_caret_x(u, w, a), x1 = in.x - w->view_x + ui_caret_x(u, w, b);
            ui_fill(u, (ui_rect){x0, ty - 1, x1 - x0, th + 2}, C(u, UI_select));
        }
        IDWriteTextLayout *line = ui_layout(u, t, n, 1e6f);
        if (line) {
            float ox = ui_px(u, in.x) - ui_px(u, w->view_x), oy = ui_px(u, in.y) + (ui_px(u, in.y + in.h) - ui_px(u, in.y) - u->fmt_px) / 2;
            ui_layout_draw(u, line, ox, oy, C(u, UI_text));
            if (x1 > x0) { /* the selected part again, in its own colour */
                ui_clip(u, (ui_rect){x0, r.y, x1 - x0, r.h});
                ui_layout_draw(u, line, ox, oy, C(u, UI_select_text));
                ui_unclip(u);
            }
            RELEASE(line);
        }
        if (cn) {
            float a0 = ui_caret_x(u, w, w->caret), a1 = ui_caret_x(u, w, w->caret + cn);
            ui_fill(u, (ui_rect){in.x - w->view_x + a0, ty + th, a1 - a0, 1}, C(u, UI_active));
        }
        free(t);
    }
    if (foc && u->caret_on) {
        float x = in.x - w->view_x + (w->len || cn ? ui_caret_x(u, w, w->caret + (cn ? w->comp_caret : 0)) : 0);
        ui_fill(u, (ui_rect){x, in.y + 1, u->th.line, in.h - 2}, C(u, UI_text_key));
    }
    ui_unclip(u);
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
        ui_w_changed(w);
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
static bool key(ui *u, ui_w *w, int vk, int mods) {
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
        if (a != b) splice(w, a, b, NULL, 0, false), follow(u, w), ui_w_changed(w);
        return true;
    }
    case 'A': if (!ct) return false; w->anchor = 0, w->caret = w->len, follow(u, w); return true;
    case 'C': if (!ct) return false; to_clipboard(u, w); return true;
    case 'X':
        if (!ct) return false;
        to_clipboard(u, w);
        if (w->anchor != w->caret) splice(w, lo_sel(w), hi_sel(w), NULL, 0, false), follow(u, w), ui_w_changed(w);
        return true;
    case 'V': if (!ct) return false; from_clipboard(u, w); return true;
    case 'Z': if (!ct) return false; travel(w, sh ? 1 : -1), follow(u, w), ui_w_changed(w); return true;
    case 'Y': if (!ct) return false; travel(w, 1), follow(u, w), ui_w_changed(w); return true;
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
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    (void)y;
    w->caret = text_at(u, w, x), w->typing = false;
    if (!(mods & UI_SHIFT)) w->anchor = w->caret;
    if (clicks == 2) w->anchor = word(w, w->caret < w->len ? w->caret + 1 : w->len, -1), w->caret = word(w, w->anchor, 1), u->capture = NULL;
    while (clicks == 2 && w->caret > w->anchor && w->buf[w->caret - 1] == ' ') w->caret--;
    if (clicks == 3) w->anchor = 0, w->caret = w->len, u->capture = NULL;
    follow(u, w);
}
static void drag(ui *u, ui_w *w, float x, float y) { (void)y; w->caret = text_at(u, w, x), follow(u, w); }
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
static void freed(ui_w *w) {
    drop_undo(w, 0);
    free(w->buf);
    free(w->comp);
}
static const ui_kind textbox = {.draw = draw, .press = press, .drag = drag, .key = key, .focus = focus, .freed = freed,
                                .cursor = UI_IBEAM, .types = true, .quiet = true};

void ui_type(ui *u, const wchar_t *s) {
    if (u->focus && u->focus->kind == &textbox && u->focus->enabled) insert(u, u->focus, s, true);
}
void ui_compose(ui *u, const wchar_t *s, int caret) {
    ui_w *w = u->focus;
    if (!w || w->kind != &textbox) return;
    if (*s && w->anchor != w->caret) splice(w, lo_sel(w), hi_sel(w), NULL, 0, false); /* it replaces the selection */
    free(w->comp);
    w->comp = *s ? _wcsdup(s) : NULL;
    int n = w->comp ? (int)wcslen(s) : 0;
    w->comp_caret = caret < 0 || caret > n ? n : caret;
    follow(u, w);
}
void ui_set_text(ui_w *w, const char *text) {
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    WCHAR *t = n > 0 ? malloc((size_t)n * sizeof *t) : NULL;
    if (!t) return;
    MultiByteToWideChar(CP_UTF8, 0, text, -1, t, n);
    put_text(w, t, n - 1);
    free(t);
    w->caret = w->anchor = w->len, w->view_x = 0, w->typing = false;
    drop_undo(w, 0);
    w->undo_at = 0;
    w->p->u->dirty = true;
}
size_t ui_get_text(const ui_w *w, char *buf, size_t cap) { /* any widget's; what the user typed if it is a text box */
    if (w->kind != &textbox) return (size_t)snprintf(buf, cap, "%s", w->para ? w->para : w->text);
    int n = w->len ? WideCharToMultiByte(CP_UTF8, 0, w->buf, w->len, buf, (int)cap - 1, NULL, NULL) : 0;
    buf[n] = 0;
    return (size_t)n;
}
bool im_textbox(ui *u, im_pos pos, float w, char *buf, size_t cap, const char *hint) {
    bool now;
    ui_w *n = ui_w_get(u, &textbox, pos, w, ui_row(u) + 4, buf, hint, &now);
    ui_set_str(u, n->text, sizeof n->text, hint);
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
