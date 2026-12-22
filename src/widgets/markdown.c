/* markdown.c - im_markdown: shows Markdown text: headings, lists, bold, code and links to click. The text can be selected
 * and copied. What it does not know (tables, pictures) shows as it was written. */
#include "widget.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { B_TEXT, B_H1, B_H2, B_H3, B_ITEM, B_CODE, B_QUOTE, B_RULE };
typedef struct span { int at, n, link; bool bold, italic, code; } span; /* at: in the block's text. link: which, or -1 */
typedef struct block {
    int kind, depth;           /* depth: how far in a list item is */
    int mark;                  /* list items: 0 a dot, above 0 its number, -1 an empty box, -2 a ticked one */
    int at, n;                 /* its text in markdown.text */
    int span, nspans;
    bool open;                 /* the next line may go on in it */
    IDWriteTextLayout *lay;
    float x, y, h;             /* from the top left of all of it, in logical pixels */
} block;
typedef struct markdown {
    unsigned sum;              /* of the app's text, to see when it is another */
    WCHAR *text;               /* what shows, without the marks: the blocks one after the other, a \n behind each */
    int ntext;
    block *blocks;
    span *spans;
    char **links;
    int nblocks, nspans, nlinks, cap_blocks, cap_spans, cap_links;
    float lay_w, lay_px, total;
    int anchor, caret;         /* the selection, in text */
    int pressed;               /* the link the mouse went down on, or -1 */
    bool on_link;              /* the mouse is over one */
    char link[2048];           /* the one that was clicked */
} markdown;
static markdown *of(const ui_w *w) { return w->more; }

/* ---- reading the text ---- */
static void *grown(void *p, int *cap, int n, size_t each) {
    if (n < *cap) return p;
    *cap = *cap ? *cap * 2 : 16;
    if (!(p = realloc(p, (size_t)*cap * each))) abort();
    return p;
}
static void clear(markdown *m) {
    for (int i = 0; i < m->nblocks; i++) RELEASE(m->blocks[i].lay);
    for (int i = 0; i < m->nlinks; i++) free(m->links[i]);
    m->nblocks = m->nspans = m->nlinks = m->ntext = 0, m->lay_w = 0;
}
static block *add_block(markdown *m, int kind) {
    m->blocks = grown(m->blocks, &m->cap_blocks, m->nblocks, sizeof *m->blocks);
    block *b = &m->blocks[m->nblocks++];
    *b = (block){.kind = kind, .at = m->ntext, .span = m->nspans};
    return b;
}
static int add_link(markdown *m, const WCHAR *s, int n) {
    int bytes = WideCharToMultiByte(CP_UTF8, 0, s, n, NULL, 0, NULL, NULL);
    char *url = malloc((size_t)bytes + 1);
    if (!url) abort();
    WideCharToMultiByte(CP_UTF8, 0, s, n, url, bytes, NULL, NULL);
    url[bytes] = 0;
    m->links = grown(m->links, &m->cap_links, m->nlinks, sizeof *m->links);
    m->links[m->nlinks] = url;
    return m->nlinks++;
}
typedef struct style { bool bold, italic, code; int link; } style;
static void put(markdown *m, block *b, WCHAR c, style st) { /* one character, looking like st */
    m->text[m->ntext++] = c, b->n++;
    if (!st.bold && !st.italic && !st.code && st.link < 0) return;
    span *last = b->nspans ? &m->spans[b->span + b->nspans - 1] : NULL;
    if (last && last->at + last->n == b->n - 1 && last->bold == st.bold && last->italic == st.italic && last->code == st.code && last->link == st.link) {
        last->n++;
        return;
    }
    m->spans = grown(m->spans, &m->cap_spans, m->nspans, sizeof *m->spans);
    m->spans[m->nspans++] = (span){.at = b->n - 1, .n = 1, .link = st.link, .bold = st.bold, .italic = st.italic, .code = st.code};
    b->nspans++;
}
static bool word_char(WCHAR c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c > 127; }
static const WCHAR *find(const WCHAR *s, const WCHAR *e, const WCHAR *what, int n) {
    for (; s + n <= e; s++)
        if (!wcsncmp(s, what, (size_t)n)) return s;
    return NULL;
}
static bool web(const WCHAR *s, const WCHAR *e) { return (e - s > 8 && !wcsncmp(s, L"https://", 8)) || (e - s > 7 && !wcsncmp(s, L"http://", 7)); }
/* The marks inside a line: **bold**, *italic*, `code`, [text](link), <link> and bare links. */
static void inline_text(markdown *m, block *b, const WCHAR *s, const WCHAR *e, style st) {
    for (const WCHAR *start = s; s < e;) {
        WCHAR c = *s, before = s > start ? s[-1] : ' ';
        const WCHAR *end = NULL;
        if (c == '\\' && s + 1 < e && wcschr(L"\\`*_{}[]()<>#+-.!|~", s[1])) put(m, b, s[1], st), s += 2;
        else if (c == '`' && (end = find(s + 1, e, L"`", 1))) {
            style code = st;
            code.code = true;
            for (s++; s < end; s++) put(m, b, *s, code);
            s++;
        } else if ((c == '*' || c == '_') && s + 1 < e && s[1] == c && (c == '*' || !word_char(before) || st.bold)) {
            WCHAR two[2] = {c, c};
            if (st.bold || (s + 2 < e && s[2] != ' ' && find(s + 3, e, two, 2))) st.bold = !st.bold, s += 2;
            else put(m, b, c, st), put(m, b, c, st), s += 2;
        } else if (c == '*' || c == '_') {
            bool closes = st.italic && before != ' ' && (c == '*' || s + 1 == e || !word_char(s[1]));
            bool opens = !st.italic && s + 1 < e && s[1] != ' ' && (c == '*' || !word_char(before)) && find(s + 2, e, &c, 1);
            if (closes || opens) st.italic = !st.italic;
            else put(m, b, c, st);
            s++;
        } else if (c == '[' && st.link < 0 && (end = find(s + 1, e, L"](", 2))) {
            const WCHAR *close = find(end + 2, e, L")", 1), *url_end = close;
            if (!close) { put(m, b, c, st), s++; continue; }
            for (const WCHAR *q = end + 2; q < close; q++)
                if (*q == ' ') { url_end = q; break; } /* a title after the address */
            style link = st;
            link.link = add_link(m, end + 2, (int)(url_end - end - 2));
            inline_text(m, b, s + 1, end, link);
            s = close + 1;
        } else if (st.link < 0 && ((c == '<' && web(s + 1, e) && (end = find(s + 1, e, L">", 1))) || (web(s, e) && !word_char(before)))) {
            const WCHAR *from = c == '<' ? s + 1 : s, *to = c == '<' ? end : s;
            if (c != '<') {
                while (to < e && *to != ' ' && *to != '\t' && *to != '<' && *to != '"') to++;
                while (to > from && wcschr(L".,;:!?)'*_", to[-1])) to--; /* the full stop after it is not part of it */
            }
            style link = st;
            link.link = add_link(m, from, (int)(to - from));
            for (const WCHAR *q = from; q < to; q++) put(m, b, *q, link);
            s = c == '<' ? end + 1 : to;
        } else put(m, b, c == '\t' ? ' ' : c, st), s++;
    }
}
static void end_block(markdown *m, block *b) { /* the \n between blocks, which is not part of either */
    if (b) m->text[m->ntext++] = '\n', b->open = false;
}
static void parse(markdown *m, const char *utf8) {
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    WCHAR *in = malloc(((size_t)n + 1) * sizeof *in);
    clear(m);
    free(m->text);
    m->text = malloc(((size_t)n * 2 + 8) * sizeof *m->text); /* no line gets longer, and each ends with at most one more */
    if (!in || !m->text) abort();
    MultiByteToWideChar(CP_UTF8, 0, utf8, -1, in, n);
    const style plain = {.link = -1};
    block *b = NULL; /* the one that is open */
    bool code = false;
    for (const WCHAR *s = in, *next; n > 1 && *s; s = next) {
        const WCHAR *e = s;
        while (*e && *e != '\n') e++;
        next = *e ? e + 1 : e;
        if (e > s && e[-1] == '\r') e--;
        const WCHAR *t = s;
        while (t < e && (*t == ' ' || *t == '\t')) t++;
        int indent = (int)(t - s);
        bool fence = e - t >= 3 && (!wcsncmp(t, L"```", 3) || !wcsncmp(t, L"~~~", 3));
        if (code) {
            if (fence) code = false, end_block(m, b), b = NULL;
            else {
                if (b->n) put(m, b, '\n', plain);
                for (const WCHAR *q = s; q < e; q++) put(m, b, *q == '\t' ? ' ' : *q, plain);
            }
            continue;
        }
        if (t == e) { /* an empty line ends what was open */
            if (b && b->open) end_block(m, b);
            b = NULL;
            continue;
        }
        int hashes = 0, digits = 0;
        while (t + hashes < e && t[hashes] == '#') hashes++;
        while (t + digits < e && t[digits] >= '0' && t[digits] <= '9') digits++;
        bool heading = hashes >= 1 && hashes <= 6 && t + hashes < e && t[hashes] == ' ', rule = e - t >= 3 && wcschr(L"-*_", *t);
        for (const WCHAR *q = t; rule && q < e; q++) rule = *q == *t || *q == ' ';
        bool bullet = e - t >= 2 && wcschr(L"-*+", *t) && t[1] == ' ';
        bool numbered = digits && digits < 9 && t + digits + 1 < e && (t[digits] == '.' || t[digits] == ')') && t[digits + 1] == ' ';
        if (fence || heading || rule || bullet || numbered || *t == '>') {
            if (b && b->open && !(*t == '>' && b->kind == B_QUOTE)) end_block(m, b), b = NULL;
        }
        if (fence) code = true, b = add_block(m, B_CODE);
        else if (rule) end_block(m, add_block(m, B_RULE)), b = NULL;
        else if (heading) {
            while (e > t && (e[-1] == '#' || e[-1] == ' ')) e--;
            b = add_block(m, hashes == 1 ? B_H1 : hashes == 2 ? B_H2 : B_H3);
            inline_text(m, b, t + hashes + 1 < e ? t + hashes + 1 : e, e, plain);
            end_block(m, b), b = NULL;
        } else if (bullet || numbered) {
            const WCHAR *from = t + (bullet ? 2 : digits + 2);
            b = add_block(m, B_ITEM);
            b->depth = indent / 2 > 8 ? 8 : indent / 2, b->mark = bullet ? 0 : (int)wcstol(t, NULL, 10) + (t[0] == '0' && digits == 1), b->open = true;
            if (bullet && e - from >= 4 && from[0] == '[' && from[2] == ']' && from[3] == ' ' && wcschr(L" xX", from[1])) b->mark = from[1] == ' ' ? -1 : -2, from += 4;
            inline_text(m, b, from, e, plain);
        } else {
            if (*t == '>') t += t + 1 < e && t[1] == ' ' ? 2 : 1;
            if (b && b->open) put(m, b, ' ', plain); /* the same paragraph goes on */
            else b = add_block(m, s[indent] == '>' ? B_QUOTE : B_TEXT), b->open = true;
            bool hard = e - t >= 2 && e[-1] == ' ' && e[-2] == ' '; /* two spaces at the end: a new line here */
            while (e > t && e[-1] == ' ') e--;
            inline_text(m, b, t, e, plain);
            if (hard) put(m, b, '\n', plain);
        }
    }
    if (b && (b->open || code)) end_block(m, b);
    m->text[m->ntext] = 0;
    free(in);
    m->anchor = m->caret = 0, m->pressed = -1;
}

/* ---- where things are ---- */
static ui_rect inner(const ui_w *w) {
    ui_rect r = ui_w_rect(w);
    return (ui_rect){r.x + 10, r.y + 8, r.w - 30, r.h - 16};
}
static float size_of(const block *b) { return b->kind == B_H1 ? 2.0f : 1.0f; } /* a pixel font is only sharp at whole sizes */
static void lay_out(ui *u, ui_w *w) {
    markdown *m = of(w);
    float width = fmaxf(40, inner(w).w), px = floorf(u->th.font_size * u->scale + 0.5f), y = 0, row = u->th.row_height;
    if (m->lay_w == width && m->lay_px == px) return;
    for (int i = 0; i < m->nblocks; i++) {
        block *b = &m->blocks[i];
        const block *prev = i ? b - 1 : NULL;
        float k = size_of(b), h = ui_px(u, row * k), fpx = px * k;
        RELEASE(b->lay);
        b->x = b->kind == B_ITEM ? 18 + 18 * (float)b->depth : b->kind == B_QUOTE ? 14 : b->kind == B_CODE ? 8 : 0;
        if (prev) y += b->kind == B_ITEM && prev->kind == B_ITEM ? 2 : b->kind <= B_H3 && b->kind >= B_H1 ? 14 : 8;
        b->y = y + (b->kind == B_CODE ? 6 : 0);
        b->h = b->kind == B_RULE ? 1 : row * k;
        DWRITE_TEXT_RANGE all = {0, (UINT32)b->n};
        if (b->n && (b->lay = ui_layout(u, m->text + b->at, b->n, ui_px(u, width - b->x - (b->kind == B_CODE ? 8 : 0))))) {
            DWRITE_TEXT_METRICS tm = {0};
            IDWriteTextFormat_SetWordWrapping((IDWriteTextFormat *)b->lay, DWRITE_WORD_WRAPPING_WRAP);
            IDWriteTextFormat_SetLineSpacing((IDWriteTextFormat *)b->lay, DWRITE_LINE_SPACING_METHOD_UNIFORM, h, floorf((h - fpx) / 2) + floorf(fpx * 0.85f));
            if (k != 1) IDWriteTextLayout_SetFontSize(b->lay, fpx, all);
            for (int s = 0; s < b->nspans; s++) {
                const span *sp = &m->spans[b->span + s];
                DWRITE_TEXT_RANGE where = {(UINT32)sp->at, (UINT32)sp->n};
                if (sp->italic) IDWriteTextLayout_SetFontStyle(b->lay, 1 /* DWRITE_FONT_STYLE_OBLIQUE */, where);
                if (sp->link >= 0) IDWriteTextLayout_SetUnderline(b->lay, TRUE, where);
            }
            IDWriteTextLayout_GetMetrics(b->lay, &tm);
            b->h = fmaxf(b->h, tm.height / u->scale);
        }
        y = b->y + b->h + (b->kind == B_CODE ? 6 : b->kind == B_H2 ? 4 : 0);
    }
    m->total = y, m->lay_w = width, m->lay_px = px;
    w->scroll = floor(clampd(w->scroll, 0, ui_bar_max((double)m->total, (double)inner(w).h)));
}
static double view_h(const ui_w *w) { return (double)inner(w).h; }
static void origin(ui *u, const ui_w *w, const block *b, float *x, float *y) { /* of a block's text, in device pixels */
    ui_rect in = inner(w);
    *x = ui_px(u, in.x + b->x), *y = ui_px(u, in.y + b->y - (float)w->scroll);
}
/* The place in the text at this point of the window, and the link there if it is right on one. */
static int text_at(ui *u, ui_w *w, float x, float y, int *link) {
    markdown *m = of(w);
    ui_rect in = inner(w);
    float ty = y - in.y + (float)w->scroll;
    *link = -1;
    lay_out(u, w);
    for (int i = 0; i < m->nblocks; i++) {
        const block *b = &m->blocks[i];
        bool last = i == m->nblocks - 1;
        if (!last && ty >= b[1].y - 1) continue;
        if (!b->lay || ty < b->y) return b->at;
        BOOL trail, inside;
        DWRITE_HIT_TEST_METRICS h;
        IDWriteTextLayout_HitTestPoint(b->lay, (x - in.x - b->x) * u->scale, (ty - b->y) * u->scale, &trail, &inside, &h);
        int at = (int)h.textPosition;
        for (int s = 0; inside && s < b->nspans; s++) {
            const span *sp = &m->spans[b->span + s];
            if (sp->link >= 0 && at >= sp->at && at < sp->at + sp->n) *link = sp->link;
        }
        if (trail && !(at < b->n && m->text[b->at + at] == '\n')) at += (int)h.length;
        return b->at + (at > b->n ? b->n : at);
    }
    return 0;
}

/* ---- look ---- */
/* A part of a block's text again, on `back` and in `ink`. */
static void tint(ui *u, const ui_w *w, const block *b, int from, int to, ui_rgb back, ui_rgb ink) {
    DWRITE_HIT_TEST_METRICS some[32], *h = some;
    UINT32 n = 0;
    float ox, oy;
    from = from < 0 ? 0 : from, to = to > b->n ? b->n : to;
    if (!b->lay || to <= from) return;
    origin(u, w, b, &ox, &oy);
    if (IDWriteTextLayout_HitTestTextRange(b->lay, (UINT32)from, (UINT32)(to - from), ox, oy, h, 32, &n) != S_OK) {
        if (!n || !(h = malloc(n * sizeof *h))) return;
        if (FAILED(IDWriteTextLayout_HitTestTextRange(b->lay, (UINT32)from, (UINT32)(to - from), ox, oy, h, n, &n))) n = 0;
    }
    for (UINT32 i = 0; i < n; i++) {
        ui_rect q = {h[i].left / u->scale, h[i].top / u->scale, h[i].width / u->scale, h[i].height / u->scale};
        if (q.w <= 0) continue;
        ui_clip(u, q);
        ui_fill(u, q, back);
        ui_layout_draw(u, b->lay, ox, oy, ink);
        ui_unclip(u);
    }
    if (h != some) free(h);
}
static void draw(ui *u, ui_w *w, const ui_look *l) {
    markdown *m = of(w);
    ui_rect r = l->r, in = inner(w);
    ui_rgb back = C(u, UI_field);
    int a = m->anchor < m->caret ? m->anchor : m->caret, z = m->anchor < m->caret ? m->caret : m->anchor;
    lay_out(u, w);
    ui_fill(u, r, back);
    ui_clip(u, (ui_rect){r.x + 1, in.y - 4, r.w - 2, in.h + 8});
    for (int i = 0; i < m->nblocks; i++) {
        const block *b = &m->blocks[i];
        float x = in.x + b->x, y = in.y + b->y - (float)w->scroll, row = u->th.row_height;
        if (y > in.y + in.h + 8) break;
        if (y + b->h < in.y - 8) continue;
        ui_rgb ink = C(u, b->kind >= B_H1 && b->kind <= B_H3 ? UI_text_key : b->kind == B_QUOTE ? UI_text_dim : UI_text), behind = back;
        if (b->kind == B_RULE) ui_fill(u, (ui_rect){in.x, floorf(y), in.w, 1}, C(u, UI_edge));
        if (b->kind == B_H2) ui_fill(u, (ui_rect){in.x, floorf(y + b->h + 2), in.w, 1}, C(u, UI_outline));
        if (b->kind == B_QUOTE) ui_fill(u, (ui_rect){in.x + 2, y, 3, b->h}, C(u, UI_edge));
        if (b->kind == B_CODE) {
            ui_rect box = {in.x, y - 6, in.w, b->h + 12};
            ui_fill(u, box, behind = C(u, UI_window));
            ui_frame(u, box, C(u, UI_outline));
        }
        if (b->kind == B_ITEM && b->mark == 0) ui_fill(u, (ui_rect){x - 12, floorf(y + row / 2 - 2), 4, 4}, C(u, UI_text_dim));
        else if (b->kind == B_ITEM && b->mark < 0) ui_tick_box(u, (ui_rect){x - 17, floorf(y + (row - 12) / 2), 12, 12}, b->mark == -2);
        else if (b->kind == B_ITEM) {
            char t[16];
            snprintf(t, sizeof t, "%d.", b->mark);
            ui_text(u, (ui_rect){x - 40, y, 36, row}, t, C(u, UI_text_dim), UI_RIGHT);
        }
        if (!b->lay) continue;
        float ox, oy;
        origin(u, w, b, &ox, &oy);
        ui_layout_draw(u, b->lay, ox, oy, ink);
        for (int s = 0; s < b->nspans; s++) {
            const span *sp = &m->spans[b->span + s];
            ui_rgb c = sp->link >= 0 ? C(u, UI_active) : sp->code ? C(u, UI_text) : sp->bold ? C(u, b->kind >= B_H1 && b->kind <= B_H3 ? UI_text : UI_text_key) : ink;
            if (sp->link >= 0 || sp->code || sp->bold) tint(u, w, b, sp->at, sp->at + sp->n, sp->code ? C(u, UI_title) : behind, c);
        }
        if (z > a && a < b->at + b->n && z > b->at) tint(u, w, b, a - b->at, z - b->at, C(u, UI_select), C(u, UI_select_text));
    }
    ui_unclip(u);
    ui_bar_draw(u, w, r, (double)m->total, view_h(w));
    ui_frame(u, r, C(u, u->focus == w ? UI_active : UI_edge));
}

/* ---- mouse and keyboard ---- */
static bool gap(WCHAR c) { return c == ' ' || c == '\n'; }
static void press(ui *u, ui_w *w, float x, float y, int clicks, int mods) {
    markdown *m = of(w);
    lay_out(u, w);
    if (ui_bar_press(u, w, ui_w_rect(w), (double)m->total, view_h(w), x, y)) return;
    m->caret = text_at(u, w, x, y, &m->pressed);
    if (!(mods & UI_SHIFT)) m->anchor = m->caret;
    if (clicks == 2) { /* the word */
        while (m->anchor > 0 && !gap(m->text[m->anchor - 1])) m->anchor--;
        while (m->caret < m->ntext && !gap(m->text[m->caret])) m->caret++;
        m->pressed = -1;
    } else if (clicks == 3) { /* the paragraph */
        while (m->anchor > 0 && m->text[m->anchor - 1] != '\n') m->anchor--;
        while (m->caret < m->ntext && m->text[m->caret] != '\n') m->caret++;
        m->pressed = -1;
    }
    if (clicks >= 2) u->capture = NULL; /* letting go must not select from here again */
    u->part = 0, u->dirty = true;
}
static void drag(ui *u, ui_w *w, float x, float y) {
    markdown *m = of(w);
    int link;
    if (u->part == UI_BAR) {
        ui_bar_drag(u, w, ui_w_rect(w), (double)m->total, view_h(w), y);
        return;
    }
    m->caret = text_at(u, w, x, y, &link);
    if (m->caret != m->anchor) m->pressed = -1; /* selecting, not clicking */
    u->dirty = true;
}
static void click(ui_w *w) { /* let go where it went down: on a link, that opens it */
    markdown *m = of(w);
    ui *u = w->p->u;
    if (u->part == UI_BAR || m->pressed < 0 || m->pressed >= m->nlinks || m->anchor != m->caret) return;
    ui_copy(m->link, sizeof m->link, m->links[m->pressed]);
    w->hit = m->pressed, m->pressed = -1;
    ui_event(u, EV_PART, w);
}
static void wheel(ui *u, ui_w *w, float notches) { lay_out(u, w), ui_bar_wheel(u, w, (double)of(w)->total, view_h(w), notches); }
static int part(ui *u, ui_w *w, float x, float y) { /* the pointer is a hand on a link */
    markdown *m = of(w);
    int link;
    text_at(u, w, x, y, &link);
    m->on_link = link >= 0 && x < ui_w_rect(w).x + ui_w_rect(w).w - 12;
    w->cursor = m->on_link ? UI_HAND : UI_IBEAM;
    return m->on_link ? 2 + link : 1;
}
static bool key(ui *u, ui_w *w, int vk, int mods) {
    markdown *m = of(w);
    double page = view_h(w) - (double)u->th.row_height, row = (double)u->th.row_height, by;
    lay_out(u, w);
    if (mods & UI_CTRL && vk == 'A') return m->anchor = 0, m->caret = m->ntext, true;
    if (mods & UI_CTRL && (vk == 'C' || vk == VK_INSERT)) {
        int a = m->anchor < m->caret ? m->anchor : m->caret, n = abs(m->caret - m->anchor);
        if (n) ui_to_clipboard(u, m->text + a, (size_t)n);
        return true;
    }
    if (vk == VK_UP) by = -row;
    else if (vk == VK_DOWN) by = row;
    else if (vk == VK_PRIOR) by = -page;
    else if (vk == VK_NEXT || vk == VK_SPACE) by = page;
    else if (vk == VK_HOME) by = -1e9;
    else if (vk == VK_END) by = 1e9;
    else return false;
    w->scroll = floor(clampd(w->scroll + by, 0, ui_bar_max((double)m->total, view_h(w))));
    return true;
}
static void freed(ui_w *w) {
    markdown *m = of(w);
    if (!m) return;
    clear(m);
    free(m->text), free(m->blocks), free(m->spans), free(m->links), free(m);
}
static const ui_kind markdown_kind = {.draw = draw, .press = press, .drag = drag, .click = click, .wheel = wheel, .part = part, .key = key,
                                      .freed = freed, .cursor = UI_IBEAM, .quiet = true};

/* What tests look at: the text that shows, the number of blocks and links, and the selection. */
const WCHAR *ui_markdown_text(const ui_w *w, int *blocks, int *links) {
    if (blocks) *blocks = of(w)->nblocks;
    if (links) *links = of(w)->nlinks;
    return of(w)->text;
}
void ui_markdown_selection(const ui_w *w, int *from, int *to) {
    const markdown *m = of(w);
    *from = m->anchor < m->caret ? m->anchor : m->caret, *to = m->anchor < m->caret ? m->caret : m->anchor;
}
bool ui_markdown_where(ui *u, ui_w *w, const WCHAR *what, ui_rect *r) { /* where this piece of the text is in the window */
    markdown *m = of(w);
    lay_out(u, w);
    const WCHAR *at = m->text ? wcsstr(m->text, what) : NULL;
    for (int i = 0; at && i < m->nblocks; i++) {
        const block *b = &m->blocks[i];
        int pos = (int)(at - m->text) - b->at;
        DWRITE_HIT_TEST_METRICS h;
        UINT32 n = 0;
        float ox, oy;
        if (pos < 0 || pos >= b->n || !b->lay) continue;
        origin(u, w, b, &ox, &oy);
        IDWriteTextLayout_HitTestTextRange(b->lay, (UINT32)pos, (UINT32)wcslen(what), ox, oy, &h, 1, &n);
        if (!n) return false;
        return *r = (ui_rect){h.left / u->scale, h.top / u->scale, h.width / u->scale, h.height / u->scale}, true;
    }
    return false;
}

static unsigned sum_of(const char *s) {
    unsigned h = 2166136261u;
    for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
    return h | 1;
}
bool im_markdown(ui *u, im_pos pos, float w, float h, const char *text) {
    bool now;
    ui_w *n = ui_w_get(u, &markdown_kind, pos, w, h, NULL, NULL, &now);
    markdown *m = n->more;
    if (!m) {
        if (!(m = n->more = calloc(1, sizeof *m))) abort();
        m->pressed = -1;
    }
    unsigned sum = sum_of(text ? text : "");
    if (sum != m->sum) m->sum = sum, parse(m, text ? text : ""), n->scroll = 0, u->dirty = true;
    n->cursor = m->on_link && u->hot == n ? UI_HAND : UI_IBEAM;
    return u->im.kind == EV_PART && u->im.what == n;
}
const char *im_link(ui *u) {
    const ui_w *n = u->im.last;
    return n && n->kind == &markdown_kind ? of(n)->link : "";
}
