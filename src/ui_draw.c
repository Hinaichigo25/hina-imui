/* ui_draw.c - Direct2D drawing: shapes, text, SVG icons, backgrounds and every widget's look. */
#define INITGUID /* puts the ids of the Windows interfaces in this file */
#include "ui_int.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RELEASE(x) do { if (x) { IUnknown_Release((IUnknown *)(x)); (x) = NULL; } } while (0)

/* ---- setup ---- */
static bool add_font(ui *u, IDWriteFontSetBuilder1 *sb, const char *dir, const char *file) {
    WCHAR path[PATH_CAP];
    char p[PATH_CAP + 64];
    snprintf(p, sizeof p, "%s/%s", dir, file);
    if (!ui_wide(p, path, PATH_CAP)) return false;
    IDWriteFontFile *ff = NULL;
    bool ok = SUCCEEDED(IDWriteFactory5_CreateFontFileReference(u->dw, path, NULL, &ff)) && SUCCEEDED(IDWriteFontSetBuilder1_AddFontFile(sb, ff));
    RELEASE(ff);
    return ok;
}

bool ui_gfx_init(ui *u, const char *font_dir) {
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &IID_ID2D1Factory, NULL, (void **)&u->d2d))) return false;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory5, (IUnknown **)&u->dw))) return false;
    IDWriteFontSetBuilder1 *sb = NULL;
    IDWriteFontSet *set = NULL;
    if (SUCCEEDED(IDWriteFactory5_CreateFontSetBuilder(u->dw, &sb))) {
        bool main = add_font(u, sb, font_dir, "VT323-Regular.ttf"); /* without it an empty set would still "work", in some other font */
        add_font(u, sb, font_dir, "BIZUDPGothic-Regular.ttf");
        if (main && SUCCEEDED(IDWriteFontSetBuilder1_CreateFontSet(sb, &set)))
            IDWriteFactory5_CreateFontCollectionFromFontSet(u->dw, set, &u->fonts);
    }
    RELEASE(set);
    RELEASE(sb);
    if (!u->fonts) return false;
    /* Japanese comes from BIZ UDPGothic, anything neither font has from Windows. */
    IDWriteFontFallbackBuilder *fb = NULL;
    IDWriteFontFallback *sys = NULL;
    if (SUCCEEDED(IDWriteFactory5_CreateFontFallbackBuilder(u->dw, &fb))) {
        static const DWRITE_UNICODE_RANGE ja[] = {{0x2010, 0x27ff}, {0x2e80, 0x9fff}, {0xf900, 0xfaff}, {0xff00, 0xffef}};
        const WCHAR *fam = L"BIZ UDPGothic";
        IDWriteFontFallbackBuilder_AddMapping(fb, ja, 4, &fam, 1, (IDWriteFontCollection *)u->fonts, NULL, NULL,
                                              12.0f / 18); /* 12 px beside VT323's 18: about as tall as its capitals */
        if (SUCCEEDED(IDWriteFactory5_GetSystemFontFallback(u->dw, &sys))) IDWriteFontFallbackBuilder_AddMappings(fb, sys);
        IDWriteFontFallbackBuilder_CreateFontFallback(fb, &u->fallback);
    }
    RELEASE(sys);
    RELEASE(fb);
    return true;
}

static void texts_free(ui *u);
void ui_icons_free(ui *u) {
    for (int i = 0; i < u->nicons; i++) {
        for (int k = 0; k < u->icons[i]->n; k++) {
            icon_shape *s = &u->icons[i]->sh[k];
            RELEASE(s->g);
            RELEASE(s->inner);
            RELEASE(s->outer);
        }
        free(u->icons[i]);
    }
    u->nicons = 0;
}
void ui_gfx_free(ui *u) {
    ui_icons_free(u);
    texts_free(u);
    free(u->texts);
    RELEASE(u->dots);
    RELEASE(u->fmt);
    RELEASE(u->fallback);
    RELEASE(u->fonts);
    RELEASE(u->dw);
    RELEASE(u->d2d);
}

/* ---- shapes ---- */
float ui_px(const ui *u, float v) { return floorf(v * u->scale + 0.5f); }
static float line_px(const ui *u) { return fmaxf(1, floorf(u->th.line * u->scale + 0.5f)); }
ui_rgb ui_rgb_of(ui *u, ui_color c) { return u->th.c[c]; }
ui_rgb ui_mix(ui_rgb a, ui_rgb b, float t) {
    ui_rgb o = 0;
    for (int s = 16; s >= 0; s -= 8) {
        float x = (float)(a >> s & 255), y = (float)(b >> s & 255);
        o |= (ui_rgb)(x + (y - x) * t + 0.5f) << s;
    }
    return o;
}
ui_rgb ui_heat(ui *u, float level) {
    float f = fmaxf(0, fminf(level, 1)) * (UI_violet - UI_red);
    int i = (int)fminf(f, UI_violet - UI_red - 1);
    return ui_mix(u->th.c[UI_violet - i], u->th.c[UI_violet - i - 1], f - (float)i);
}

void ui_brush(ui *u, ui_rgb c) {
    D2D1_COLOR_F f = {(float)(c >> 16 & 255) / 255, (float)(c >> 8 & 255) / 255, (float)(c & 255) / 255, u->alpha};
    d2_SetColor(u->br, &f);
}
static D2D1_RECT_F dev(const ui *u, ui_rect r) {
    D2D1_RECT_F d = {ui_px(u, r.x), ui_px(u, r.y), ui_px(u, r.x + r.w), ui_px(u, r.y + r.h)};
    if (r.w > 0 && d.right <= d.left) d.right = d.left + 1;
    if (r.h > 0 && d.bottom <= d.top) d.bottom = d.top + 1;
    return d;
}
static void fill_dev(ui *u, float x0, float y0, float x1, float y1) {
    D2D1_RECT_F d = {x0, y0, x1, y1};
    if (x1 > x0 && y1 > y0) d2_FillRectangle(u->rt, &d, (ID2D1Brush *)u->br);
}
void ui_fill(ui *u, ui_rect r, ui_rgb c) {
    D2D1_RECT_F d = dev(u, r);
    ui_brush(u, c);
    fill_dev(u, d.left, d.top, d.right, d.bottom);
}
void ui_frame(ui *u, ui_rect r, ui_rgb c) {
    D2D1_RECT_F d = dev(u, r);
    float t = line_px(u);
    ui_brush(u, c);
    fill_dev(u, d.left, d.top, d.right, d.top + t);
    fill_dev(u, d.left, d.bottom - t, d.right, d.bottom);
    fill_dev(u, d.left, d.top + t, d.left + t, d.bottom - t);
    fill_dev(u, d.right - t, d.top + t, d.right, d.bottom - t);
}
void ui_rule(ui *u, float x0, float y0, float x1, float y1, float width, ui_rgb c) {
    D2D1_POINT_2F a = {x0 * u->scale, y0 * u->scale}, b = {x1 * u->scale, y1 * u->scale};
    ui_brush(u, c);
    d2_DrawLine(u->rt, a, b, (ID2D1Brush *)u->br, width * u->scale, NULL);
}
void ui_circle(ui *u, float cx, float cy, float radius, ui_rgb fill, ui_rgb line) {
    float k = u->scale;
    D2D1_ELLIPSE e = {{cx * k, cy * k}, radius * k, radius * k};
    ui_brush(u, fill);
    d2_FillEllipse(u->rt, &e, (ID2D1Brush *)u->br);
    ui_brush(u, line);
    d2_DrawEllipse(u->rt, &e, (ID2D1Brush *)u->br, u->th.line * k, NULL);
}
void ui_clip(ui *u, ui_rect r) {
    D2D1_RECT_F d = dev(u, r);
    d2_PushAxisAlignedClip(u->rt, &d, D2D1_ANTIALIAS_MODE_ALIASED);
}
void ui_unclip(ui *u) { d2_PopAxisAlignedClip(u->rt); }

/* ---- text ---- */
/* Preparing a text for drawing takes longer than all other drawing together, and most texts are the same in the next frame. So
 * they are kept: each in one of a few places that follow from what it says, where the one not used for longest makes room. */
#define TEXTS 1024
#define TEXT_PLACES 4
#define TEXT_BYTES 400000 /* of all of them: starts over when there is more, so long texts that keep changing do not pile up */
enum { T_WIDTH = UI_RIGHT + 1, T_WRAPPED }; /* kinds of text, after the three alignments */
struct kept_text {
    IDWriteTextLayout *l; /* NULL: an empty place */
    char *s;
    size_t n;
    unsigned hash, used;
    int kind;
    float w;              /* device px */
    DWRITE_TEXT_METRICS m;
};
static void text_drop(ui *u, kept_text *t) {
    if (!t->l) return;
    RELEASE(t->l);
    free(t->s);
    u->text_bytes -= t->n;
}
static void texts_free(ui *u) {
    for (int i = 0; u->texts && i < TEXTS; i++) text_drop(u, &u->texts[i]);
}
static void text_format(ui *u) {
    float px = floorf(u->th.font_size * u->scale + 0.5f);
    if (u->fmt && u->fmt_px == px) return;
    texts_free(u);
    RELEASE(u->dots);
    RELEASE(u->fmt);
    u->fmt_px = px;
    if (FAILED(IDWriteFactory5_CreateTextFormat(u->dw, L"VT323", (IDWriteFontCollection *)u->fonts, DWRITE_FONT_WEIGHT_NORMAL,
                                                DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, L"ja-jp", &u->fmt))) return;
    IDWriteTextFormat_SetWordWrapping(u->fmt, DWRITE_WORD_WRAPPING_NO_WRAP);
    IDWriteTextFormat_SetLineSpacing(u->fmt, DWRITE_LINE_SPACING_METHOD_UNIFORM, px, floorf(px * 0.85f)); /* leaves room above for kanji */
    IDWriteFactory5_CreateEllipsisTrimmingSign(u->dw, u->fmt, &u->dots);
    IDWriteTextFormat1 *f1 = NULL;
    if (u->fallback && SUCCEEDED(IUnknown_QueryInterface((IUnknown *)u->fmt, &IID_IDWriteTextFormat1, (void **)&f1))) {
        IDWriteTextFormat1_SetFontFallback(f1, u->fallback);
        RELEASE(f1);
    }
}
IDWriteTextLayout *ui_layout(ui *u, const WCHAR *s, int n, float w) {
    text_format(u);
    IDWriteTextLayout *l = NULL;
    if (u->fmt) IDWriteFactory5_CreateTextLayout(u->dw, s, (UINT32)n, u->fmt, fmaxf(0, w), u->fmt_px, &l);
    return l;
}
static void draw_layout(ui *u, IDWriteTextLayout *l, float x, float y, ui_rgb c) {
    D2D1_POINT_2F p = {floorf(x + 0.5f), floorf(y + 0.5f)};
    ui_brush(u, c);
    d2_DrawTextLayout(u->rt, p, l, (ID2D1Brush *)u->br, D2D1_DRAW_TEXT_OPTIONS_NONE);
}
static IDWriteTextLayout *text_layout(ui *u, int kind, const char *s, float w) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    WCHAR *b = n > 0 ? malloc((size_t)n * sizeof *b) : NULL;
    if (!b) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, b, n);
    IDWriteTextLayout *l = ui_layout(u, b, n - 1, w);
    free(b);
    if (!l || kind == T_WIDTH) return l;
    if (kind == T_WRAPPED) { /* as far apart as labels, with the text in the middle as in those */
        float h = ui_px(u, u->th.row_height);
        IDWriteTextFormat_SetWordWrapping((IDWriteTextFormat *)l, DWRITE_WORD_WRAPPING_WRAP);
        IDWriteTextFormat_SetLineSpacing((IDWriteTextFormat *)l, DWRITE_LINE_SPACING_METHOD_UNIFORM, h, floorf((h - u->fmt_px) / 2) + floorf(u->fmt_px * 0.85f));
        return l;
    }
    DWRITE_TRIMMING tr = {DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
    IDWriteTextLayout_SetTrimming(l, &tr, u->dots);
    if (kind != UI_LEFT) IDWriteTextLayout_SetTextAlignment(l, kind == UI_RIGHT ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_CENTER);
    return l;
}
/* This text, ready to draw: kept from before, or made now. Good until the next call. NULL: nothing to draw. w: device px */
static const kept_text *text_of(ui *u, int kind, const char *s, float w) {
    size_t n = strlen(s);
    if (!n || (w <= 0 && kind != T_WIDTH)) return NULL;
    text_format(u);
    float line = ui_px(u, u->th.row_height);
    if (u->text_line != line) texts_free(u), u->text_line = line; /* wrapped text has it inside */
    if (!u->texts && !(u->texts = calloc(TEXTS, sizeof *u->texts))) return NULL;
    unsigned h = 2166136261u ^ (unsigned)kind;
    for (size_t i = 0; i < n; i++) h = (h ^ (unsigned char)s[i]) * 16777619u;
    kept_text *at = &u->texts[(h ^ h >> 15) % (TEXTS / TEXT_PLACES) * TEXT_PLACES], *old = at;
    for (kept_text *t = at; t < at + TEXT_PLACES; t++) {
        if (t->l && t->hash == h && t->kind == kind && t->w == w && t->n == n && !memcmp(t->s, s, n)) return t->used = ++u->text_clock, t;
        if (!t->l || (old->l && u->text_clock - t->used > u->text_clock - old->used)) old = t;
    }
    if (u->text_bytes + n > TEXT_BYTES) texts_free(u);
    text_drop(u, old);
    IDWriteTextLayout *l = text_layout(u, kind, s, w);
    char *copy = l ? malloc(n) : NULL;
    if (!copy) {
        RELEASE(l);
        return NULL;
    }
    memcpy(copy, s, n);
    *old = (kept_text){.l = l, .s = copy, .n = n, .hash = h, .used = ++u->text_clock, .kind = kind, .w = w};
    if (kind > UI_RIGHT) IDWriteTextLayout_GetMetrics(l, &old->m);
    u->text_bytes += n;
    return old;
}
void ui_text(ui *u, ui_rect r, const char *s, ui_rgb c, int align) {
    float x = ui_px(u, r.x);
    const kept_text *t = text_of(u, align, s, ui_px(u, r.x + r.w) - x);
    if (t) draw_layout(u, t->l, x, ui_px(u, r.y) + (ui_px(u, r.y + r.h) - ui_px(u, r.y) - u->fmt_px) / 2, c);
}
void ui_text_wrapped(ui *u, ui_rect r, const char *s, ui_rgb c) {
    const kept_text *t = text_of(u, T_WRAPPED, s, ui_px(u, r.w));
    if (t) draw_layout(u, t->l, ui_px(u, r.x), ui_px(u, r.y), c);
}
float ui_text_height(ui *u, const char *s, float w) {
    const kept_text *t = text_of(u, T_WRAPPED, s, ui_px(u, w));
    return t ? (float)(t->m.lineCount ? t->m.lineCount : 1) * ui_px(u, u->th.row_height) / u->scale : u->th.row_height;
}
float ui_text_width(ui *u, const char *s) {
    const kept_text *t = text_of(u, T_WIDTH, s, 1e5f);
    return t ? t->m.widthIncludingTrailingWhitespace / u->scale : 0;
}

/* ---- SVG icons: path, rect, circle and line, with fill, stroke and stroke-width ---- */
static bool space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static bool attr(const char *tag, const char *end, const char *name, char *out, size_t cap) {
    size_t nl = strlen(name);
    for (const char *p = tag; p + nl + 2 < end; p++)
        if (space(p[0]) && !strncmp(p + 1, name, nl) && p[nl + 1] == '=' && (p[nl + 2] == '"' || p[nl + 2] == '\'')) {
            const char *a = p + nl + 3, *b = memchr(a, p[nl + 2], (size_t)(end - a));
            if (!b || (size_t)(b - a) >= cap) return false;
            memcpy(out, a, (size_t)(b - a));
            out[b - a] = 0;
            return true;
        }
    return false;
}
static bool prop(const char *tag, const char *end, const char *name, char *out, size_t cap) {
    char st[512]; /* editors such as Inkscape write style="fill:#fff;stroke:none" */
    if (attr(tag, end, "style", st, sizeof st)) {
        size_t nl = strlen(name);
        for (const char *p = st; *p;) {
            while (*p == ' ') p++;
            size_t n = strcspn(p, ";");
            if (n > nl && !strncmp(p, name, nl) && p[nl] == ':') {
                p += nl + 1, n -= nl + 1;
                while (n && *p == ' ') p++, n--;
                if (n >= cap) return false;
                memcpy(out, p, n);
                out[n] = 0;
                return true;
            }
            p += n;
            if (*p) p++;
        }
    }
    return attr(tag, end, name, out, cap);
}
static float attrf(const char *t, const char *e, const char *n, float d) {
    char b[32];
    return prop(t, e, n, b, sizeof b) ? strtof(b, NULL) : d;
}
static bool next_num(const char **p, float *v) {
    while (space(**p) || **p == ',') (*p)++;
    char *e;
    *v = strtof(*p, &e);
    if (e == *p) return false;
    *p = e;
    return true;
}
static int arg_count(char c) {
    switch (c) {
    case 'M': case 'L': return 2;
    case 'H': case 'V': return 1;
    case 'C': return 6;
    case 'S': case 'Q': return 4;
    case 'A': return 7;
    default: return 0;
    }
}
static void path_data(ID2D1GeometrySink *k, const char *p) {
    D2D1_POINT_2F c = {0, 0}, s = {0, 0}, ctl = {0, 0};
    char cmd = 0, prev = 0;
    bool open = false;
    for (;;) {
        while (space(*p) || *p == ',') p++;
        if (!*p) break;
        if (strchr("MmLlHhVvCcSsQqAaZz", *p)) cmd = *p++;
        else if (!cmd || cmd == 'Z' || cmd == 'z') break;
        bool rel = cmd >= 'a', ok = true;
        char C = rel ? (char)(cmd - 32) : cmd;
        float ox = rel ? c.x : 0, oy = rel ? c.y : 0, a[7] = {0};
        for (int i = 0, n = arg_count(C); i < n && ok; i++) {
            if (C == 'A' && (i == 3 || i == 4)) { /* flags may be packed: "011" */
                while (space(*p) || *p == ',') p++;
                ok = *p == '0' || *p == '1';
                if (ok) a[i] = (float)(*p++ - '0');
            } else ok = next_num(&p, &a[i]);
        }
        if (!ok) break;
        if (C == 'Z') {
            if (open) d2_EndFigure(k, D2D1_FIGURE_END_CLOSED);
            open = false, c = s, prev = C;
            continue;
        }
        if (C == 'M') {
            if (open) d2_EndFigure(k, D2D1_FIGURE_END_OPEN);
            c.x = ox + a[0], c.y = oy + a[1], s = c;
            d2_BeginFigure(k, c, D2D1_FIGURE_BEGIN_FILLED);
            open = true, prev = C, cmd = rel ? 'l' : 'L';
            continue;
        }
        if (!open) d2_BeginFigure(k, c, D2D1_FIGURE_BEGIN_FILLED), open = true;
        D2D1_POINT_2F e = c;
        if (C == 'L') e.x = ox + a[0], e.y = oy + a[1];
        if (C == 'H') e.x = ox + a[0];
        if (C == 'V') e.y = oy + a[0];
        if (C == 'L' || C == 'H' || C == 'V') d2_AddLine(k, e);
        if (C == 'C' || C == 'S') {
            D2D1_BEZIER_SEGMENT b;
            int o = C == 'C' ? 2 : 0;
            if (o) b.point1.x = ox + a[0], b.point1.y = oy + a[1];
            else if (prev == 'C' || prev == 'S') b.point1.x = 2 * c.x - ctl.x, b.point1.y = 2 * c.y - ctl.y;
            else b.point1 = c;
            b.point2.x = ox + a[o], b.point2.y = oy + a[o + 1];
            e.x = ox + a[o + 2], e.y = oy + a[o + 3];
            b.point3 = e, ctl = b.point2;
            d2_AddBezier(k, &b);
        }
        if (C == 'Q') {
            D2D1_QUADRATIC_BEZIER_SEGMENT q = {{ox + a[0], oy + a[1]}, {ox + a[2], oy + a[3]}};
            e = q.point2;
            d2_AddQuadraticBezier(k, &q);
        }
        if (C == 'A') {
            e.x = ox + a[5], e.y = oy + a[6];
            D2D1_ARC_SEGMENT g = {e, {a[0], a[1]}, a[2], a[4] != 0 ? D2D1_SWEEP_DIRECTION_CLOCKWISE : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                                  a[3] != 0 ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL};
            d2_AddArc(k, &g);
        }
        c = e, prev = C;
    }
    if (open) d2_EndFigure(k, D2D1_FIGURE_END_OPEN);
}
static void paint_of(const char *v, bool *on, bool *cur, ui_rgb *c) {
    char l[8] = {'#', v[0] ? v[1] : 0, v[0] ? v[1] : 0, 0};
    if (v[0] == '#' && strlen(v) == 4) l[3] = l[4] = v[2], l[5] = l[6] = v[3], v = l;
    if (!strcmp(v, "none")) *on = false;
    else if (!strcmp(v, "currentColor")) *on = *cur = true;
    else if (ui_parse_hex(v, c)) *on = true, *cur = false;
}
static bool tag_is(const char *p, const char *name) {
    size_t n = strlen(name);
    return !strncmp(p + 1, name, n) && (space(p[n + 1]) || p[n + 1] == '/' || p[n + 1] == '>');
}
/* a widened by width, or with b: a and b combined. NULL when it fails, and then that part is not drawn. */
static ID2D1PathGeometry *shape_of(ui *u, ID2D1PathGeometry *a, float width, ID2D1PathGeometry *b, D2D1_COMBINE_MODE how) {
    ID2D1PathGeometry *g = NULL;
    ID2D1GeometrySink *k = NULL;
    if (!a || (!b && width <= 0) || FAILED(d2_CreatePathGeometry(u->d2d, &g))) return NULL;
    bool ok = SUCCEEDED(d2_Open(g, &k));
    if (ok) {
        ID2D1Geometry *from = (ID2D1Geometry *)a;
        ID2D1SimplifiedGeometrySink *to = (ID2D1SimplifiedGeometrySink *)k;
        ok = SUCCEEDED(b ? d2_CombineWithGeometry(from, (ID2D1Geometry *)b, how, NULL, 0.02f, to) : d2_Widen(from, width, NULL, NULL, 0.02f, to));
        ok = SUCCEEDED(d2_Close(k)) && ok;
    }
    RELEASE(k);
    if (!ok) RELEASE(g);
    return g;
}
static bool outlined(const icon_shape *s) { return s->fill && s->stroke && s->stroke_cur; }
/* Splits the outlines, so the part around the icon can suit what is behind it and the rest the shapes themselves. */
static void split_outlines(ui *u, icon *ic, const icon_shape *root) {
    ID2D1PathGeometry *all = NULL;
    for (int i = 0; i < ic->n; i++) {
        icon_shape *s = &ic->sh[i];
        if (!s->fill && !s->stroke_cur && root->stroke && root->stroke_cur) { /* a bare colored line becomes a shape with an outline */
            ID2D1PathGeometry *wide = shape_of(u, s->g, s->sw + root->sw, NULL, 0);
            ID2D1PathGeometry *g = shape_of(u, wide, 0, wide, D2D1_COMBINE_MODE_UNION); /* with itself: no edges inside where it overlaps */
            RELEASE(wide);
            if (g) {
                RELEASE(s->g);
                s->g = g, s->fc = s->sc, s->fill = s->stroke_cur = true, s->sw = root->sw;
            }
        }
        if (!outlined(s)) continue;
        ID2D1PathGeometry *sum = shape_of(u, s->g, 0, all ? all : s->g, D2D1_COMBINE_MODE_UNION);
        if (sum) {
            RELEASE(all);
            all = sum;
        }
    }
    for (int i = 0; i < ic->n; i++) {
        icon_shape *s = &ic->sh[i];
        if (!outlined(s)) continue;
        ID2D1PathGeometry *line = shape_of(u, s->g, s->sw, NULL, 0), *around = shape_of(u, all, s->sw, NULL, 0);
        s->outer = shape_of(u, line, 0, around, D2D1_COMBINE_MODE_INTERSECT);
        s->inner = shape_of(u, line, 0, around, D2D1_COMBINE_MODE_EXCLUDE);
        RELEASE(line);
        RELEASE(around);
    }
    RELEASE(all);
}
static icon *load_icon(ui *u, const char *name) {
    icon *ic = calloc(1, sizeof *ic);
    if (!ic) return NULL;
    snprintf(ic->name, sizeof ic->name, "%s", name);
    ic->vb[2] = ic->vb[3] = 24;
    char path[PATH_CAP + 64];
    snprintf(path, sizeof path, "%s/%s.svg", u->icon_dir, name);
    char *s = ui_read_file(path, NULL);
    icon_shape root = {.fill = true, .sw = 1};
    for (const char *p = s; p && (p = strchr(p, '<')) && ic->n < 24;) {
        const char *e = strchr(p, '>');
        if (!e) break;
        bool svg = tag_is(p, "svg"), pa = tag_is(p, "path"), re = tag_is(p, "rect"), ci = tag_is(p, "circle"), li = tag_is(p, "line");
        if (svg || pa || re || ci || li) {
            icon_shape sh = root;
            char v[64], d[4096] = "";
            if (prop(p, e, "fill", v, sizeof v)) paint_of(v, &sh.fill, &sh.fill_cur, &sh.fc);
            if (prop(p, e, "stroke", v, sizeof v)) paint_of(v, &sh.stroke, &sh.stroke_cur, &sh.sc);
            sh.sw = attrf(p, e, "stroke-width", sh.sw);
            if (svg) {
                root = sh;
                const char *q = v;
                float b[4];
                if (attr(p, e, "viewBox", v, sizeof v) && next_num(&q, b) && next_num(&q, b + 1) && next_num(&q, b + 2) &&
                    next_num(&q, b + 3) && b[2] > 0 && b[3] > 0) memcpy(ic->vb, b, sizeof b);
            }
            if (pa) attr(p, e, "d", d, sizeof d);
            if (re) {
                double w = (double)attrf(p, e, "width", 0);
                snprintf(d, sizeof d, "M%g %gh%gv%gh%gz", (double)attrf(p, e, "x", 0), (double)attrf(p, e, "y", 0), w,
                         (double)attrf(p, e, "height", 0), -w);
            }
            if (li) snprintf(d, sizeof d, "M%g %gL%g %g", (double)attrf(p, e, "x1", 0), (double)attrf(p, e, "y1", 0),
                             (double)attrf(p, e, "x2", 0), (double)attrf(p, e, "y2", 0));
            if (ci) {
                double r = (double)attrf(p, e, "r", 0), x = (double)attrf(p, e, "cx", 0), y = (double)attrf(p, e, "cy", 0);
                snprintf(d, sizeof d, "M%g %gA%g %g 0 1 1 %g %gA%g %g 0 1 1 %g %gz", x - r, y, r, r, x + r, y, r, r, x - r, y);
            }
            ID2D1GeometrySink *k = NULL;
            sh.g = NULL;
            if (*d && SUCCEEDED(d2_CreatePathGeometry(u->d2d, &sh.g)) && SUCCEEDED(d2_Open(sh.g, &k))) {
                d2_SetFillMode(k, D2D1_FILL_MODE_WINDING);
                path_data(k, d);
                if (SUCCEEDED(d2_Close(k))) ic->sh[ic->n++] = sh, sh.g = NULL;
            }
            RELEASE(k);
            RELEASE(sh.g);
        }
        p = e;
    }
    free(s);
    ic->line = root.sw;
    split_outlines(u, ic, &root);
    return ic;
}
static float luminance(ui_rgb c) { /* how bright a color looks, 0 to 1 */
    float k[3];
    for (int i = 0; i < 3; i++) {
        float x = (float)(c >> (16 - 8 * i) & 255) / 255;
        k[i] = x <= 0.04045f ? x / 12.92f : powf((x + 0.055f) / 1.055f, 2.4f);
    }
    return 0.2126f * k[0] + 0.7152f * k[1] + 0.0722f * k[2];
}
static float contrast(ui_rgb a, ui_rgb b) {
    float x = luminance(a) + 0.05f, y = luminance(b) + 0.05f;
    return x > y ? x / y : y / x;
}
/* An outline for color c: a lighter or a darker shade of it, whichever stands out more against the other color. */
ui_rgb ui_outline_of(const ui *u, ui_rgb c, ui_rgb against) {
    float t = u->th.icon_shade / 100;
    ui_rgb light = ui_mix(c, u->th.c[UI_icon_light], t), dark = ui_mix(c, u->th.c[UI_icon_dark], t);
    return contrast(light, against) > contrast(dark, against) ? light : dark;
}
static void fill_shape(ui *u, ID2D1PathGeometry *g, ui_rgb c) {
    if (!g) return;
    ui_brush(u, c);
    d2_FillGeometry(u->rt, (ID2D1Geometry *)g, (ID2D1Brush *)u->br, NULL);
}
void ui_icon(ui *u, const char *name, ui_rect r) {
    icon *ic = NULL;
    for (int i = 0; i < u->nicons && !ic; i++)
        if (!strcmp(u->icons[i]->name, name)) ic = u->icons[i];
    if (!ic) {
        if (u->nicons == 64 || !(ic = load_icon(u, name))) return;
        u->icons[u->nicons++] = ic;
    }
    D2D1_RECT_F d = dev(u, r);
    float sx = (d.right - d.left) / ic->vb[2], sy = (d.bottom - d.top) / ic->vb[3];
    D2D1_MATRIX_3X2_F m = {0}, id = {0};
    id._11 = id._22 = 1;
    m._11 = sx, m._22 = sy, m._31 = d.left - ic->vb[0] * sx, m._32 = d.top - ic->vb[1] * sy;
    /* at whole sizes, half a pixel over puts a thin outline on one row of pixels, not across two */
    if (fabsf(sx - roundf(sx)) < 0.01f && (int)roundf(ic->line * sx) % 2) m._31 += 0.5f, m._32 += 0.5f;
    d2_SetTransform(u->rt, &m);
    ui_rgb text = u->th.c[UI_text], under = u->behind;
    for (int i = 0; i < ic->n; i++) {
        icon_shape *s = &ic->sh[i];
        ui_rgb c = s->fill_cur ? text : s->fc;
        if (s->fill) fill_shape(u, s->g, c), under = c;
        if (outlined(s)) fill_shape(u, s->inner, ui_outline_of(u, c, c));
        else if (s->stroke) { /* a line in currentColor is a detail on the shape before it, such as the clock's hands */
            ui_brush(u, !s->stroke_cur ? s->sc : ui_outline_of(u, under, under));
            d2_DrawGeometry(u->rt, (ID2D1Geometry *)s->g, (ID2D1Brush *)u->br, s->sw, NULL);
        }
    }
    for (int i = 0; i < ic->n; i++) {
        ui_rgb c = ic->sh[i].fill_cur ? text : ic->sh[i].fc;
        fill_shape(u, ic->sh[i].outer, ui_outline_of(u, c, u->behind));
    }
    d2_SetTransform(u->rt, &id);
}

/* ---- backgrounds. Each tile seeds its own random numbers, so resizing never moves a star. ---- */
static uint32_t mix(uint32_t h) {
    h ^= h >> 16, h *= 0x7feb352du, h ^= h >> 15, h *= 0x846ca68bu;
    return h ^ h >> 16;
}
static float rnd(uint32_t *s) { return (float)((*s = mix(*s + 0x9e3779b9u)) >> 8) / 16777216.0f; }
static void sparkle(ui *u, float x, float y, ui_rgb c) {
    ui_fill(u, (ui_rect){x - 3, y, 7, 1}, c);
    ui_fill(u, (ui_rect){x, y - 3, 1, 7}, c);
    ui_fill(u, (ui_rect){x - 1, y - 1, 3, 3}, c);
}
static void stars(ui *u, float top, float bottom, bool rain) {
    float full = u->th.brightness / 100;
    const float T = 96;
    for (int j = 0; (float)j * T < bottom; j++)
        for (int i = 0; (float)i * T < u->w; i++) {
            uint32_t s = mix((uint32_t)(i * 7919 + j * 104729 + 17));
            for (int k = 0; k < 9; k++) {
                float x = floorf(((float)i + rnd(&s)) * T), y = floorf(((float)j + rnd(&s)) * T), a = rnd(&s), kind = rnd(&s), hue = rnd(&s);
                ui_rgb c = rain ? u->th.c[UI_red + (int)(hue * 6.99f)] : u->th.c[hue < 0.7f ? UI_star : UI_star_alt];
                if (y < top || y > bottom - 4) continue;
                float big = kind > 0.8f ? 2.0f : 1.0f;
                u->alpha = full * (big > 1 ? 1 : 0.4f + 0.6f * a);
                if (kind > 0.96f) sparkle(u, x, y, c);
                else ui_fill(u, (ui_rect){x, y, big, big}, c);
            }
        }
    u->alpha = full;
}
static void node(int i, int j, float *x, float *y) {
    uint32_t s = mix((uint32_t)(i * 7919 + j * 104729 + 99));
    *x = floorf(((float)i + 0.12f + 0.76f * rnd(&s)) * 76), *y = floorf(((float)j + 0.12f + 0.76f * rnd(&s)) * 76);
}
void ui_background_draw(ui *u) {
    float top = ui_bar_h(u), W = u->w, H = u->h;
    ui_rgb c = u->th.c[UI_texture];
    u->alpha = u->th.brightness / 100;
    switch (u->th.background) {
    case UI_BG_STARS: stars(u, top, H, false); break;
    case UI_BG_RAINBOW: stars(u, top, H, true); break;
    case UI_BG_CONSTELLATIONS:
        for (int pass = 0; pass < 2; pass++)
            for (int j = 0; (float)j * 76 < H; j++)
                for (int i = 0; (float)i * 76 < W; i++) {
                    float x, y, bx = 0, by = 0, best = 1e9f;
                    node(i, j, &x, &y);
                    if (pass) {
                        if ((i * 3 + j * 5) % 7) ui_fill(u, (ui_rect){x - 1, y - 1, 2, 2}, u->th.c[UI_star]);
                        else sparkle(u, x, y, u->th.c[UI_text_key]);
                        continue;
                    }
                    for (int dj = -1; dj <= 1; dj++)
                        for (int di = -1; di <= 1; di++) {
                            float nx, ny;
                            if (!di && !dj) continue;
                            node(i + di, j + dj, &nx, &ny);
                            float d = (nx - x) * (nx - x) + (ny - y) * (ny - y);
                            if (d < best) best = d, bx = nx, by = ny;
                        }
                    if ((i + j * 2) % 3) ui_rule(u, x, y, bx, by, 1, c);
                }
        break;
    case UI_BG_GRID:
        u->alpha *= 0.6f;
        for (float x = 12; x < W; x += 24) ui_fill(u, (ui_rect){x, top, 1, H - top}, c);
        for (float y = top + 12; y < H; y += 24) ui_fill(u, (ui_rect){0, y, W, 1}, c);
        break;
    case UI_BG_HORIZON: {
        float hz = floorf(H * 0.62f), d = H - hz;
        stars(u, top, hz - 6, false);
        for (int i = 0; i < 12; i++) ui_fill(u, (ui_rect){0, hz + floorf(d * (float)(i * i) / 121), W, 1}, c);
        for (int i = -40; i <= 40; i++) ui_rule(u, W / 2 + (float)i * 20, hz, W / 2 + (float)i * 110, H, 1, c);
        break;
    }
    default: break;
    }
    u->alpha = 1;
}

/* ---- widgets ---- */
static ui_rgb C(ui *u, ui_color c) { return u->th.c[c]; }
static ui_rect inset(ui_rect r, float d) { return (ui_rect){r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d}; }

static void tick_box(ui *u, ui_rect r, bool on) {
    ui_fill(u, r, C(u, on ? UI_active : UI_field));
    ui_frame(u, r, C(u, UI_edge));
    if (!on) return;
    float k = r.w / 14, lw = 2 * k;
    ui_rule(u, r.x + 3 * k, r.y + 7 * k, r.x + 6 * k, r.y + 10 * k, lw, C(u, UI_active_text));
    ui_rule(u, r.x + 5.5f * k, r.y + 10 * k, r.x + 11 * k, r.y + 4 * k, lw, C(u, UI_active_text));
}
enum { A_UP, A_DOWN, A_RIGHT };
static void arrow(ui *u, ui_rect r, int dir, ui_rgb c) { /* stacked bars: sharp at any scale */
    float cx = floorf(r.x + r.w / 2), cy = floorf(r.y + r.h / 2);
    for (int i = 0; i < 4; i++) {
        float w = (float)(dir == A_UP ? i + 1 : 4 - i) * 2, k = (float)i - 2;
        ui_fill(u, dir == A_RIGHT ? (ui_rect){cx + k, cy - w / 2, 1, w} : (ui_rect){cx - w / 2, cy + k, w, 1}, c);
    }
}
static void face(ui *u, ui_rect r, bool hot, bool down, bool enabled) {
    ui_fill(u, r, u->behind = C(u, down ? UI_active : hot && enabled ? UI_hover : UI_window));
    ui_frame(u, r, C(u, enabled ? UI_edge : UI_outline));
}

static void draw_list(ui *u, ui_w *w, ui_rect r) {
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
                arrow(u, (ui_rect){w->cols[i].right ? c.x + c.w - 6 - tw - 8 : c.x + 6 + tw, r.y, 8, head}, w->sort_desc ? A_DOWN : A_UP, C(u, UI_text_key));
            }
        }
    }
    ui_clip(u, b);
    int first = (int)(w->scroll / (double)rh), sel = (int)w->val;
    int over = -1, col;
    if (u->hot != w || u->capture || !ui_list_at(w, u->mx, u->my, &over, &col)) over = -1;
    for (int row = first; row < w->rows; row++) {
        ui_rect q = {b.x, b.y + (float)(row * (double)rh - w->scroll), b.w, rh};
        if (q.y >= b.y + b.h) break;
        bool on = w->multi ? w->multi[row] : row == sel;
        u->behind = C(u, on ? UI_select : row == over ? UI_hover : UI_field);
        if (on || row == over) ui_fill(u, q, u->behind);
        if (w->multi && row == sel && !on && u->focus == w) ui_frame(u, q, C(u, UI_outline)); /* where the arrows go on from */
        float x = b.x;
        if (w->nodes) {
            int n = w->map[row];
            float ax = x + 4 + 16 * (float)w->nodes[n].depth;
            if (ui_node_has_kids(w, n)) arrow(u, (ui_rect){ax, q.y, 14, rh}, w->open[n] ? A_DOWN : A_RIGHT, C(u, row == sel ? UI_select_text : UI_edge));
            if (w->nodes[n].icon) ui_icon(u, w->nodes[n].icon, (ui_rect){ax + 15, q.y + (rh - 18) / 2, 18, 18});
            ax += w->nodes[n].icon ? 38 : 18;
            ui_text(u, (ui_rect){ax, q.y, b.x + b.w - ax - 4, rh}, w->nodes[n].name, C(u, row == sel ? UI_select_text : UI_text), UI_LEFT);
            continue;
        }
        for (int i = 0; i < w->ncols; i++) {
            if (w->cols[i].width < 0) continue;
            char t[256] = "";
            float cw = w->cols[i].width > 0 ? w->cols[i].width : flex, pad = 6;
            if (w->draw_cell) {
                ui_rect c = {x, q.y, cw, rh};
                ui_clip(u, c);
                w->draw_cell(u, c, row, i, (on ? UI_SELECTED : 0) | (row == over ? UI_HOVERED : 0), w->ud);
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
    }
    ui_unclip(u);
    ui_rect bar = {r.x + r.w - sb, r.y, sb, r.h}, th = ui_list_thumb(w);
    ui_fill(u, bar, C(u, UI_window));
    if (th.h > 0) {
        bool held = u->capture == w && u->part == 1, close_by = u->hot == w && ui_in(th, u->mx, u->my);
        ui_fill(u, th, C(u, held ? UI_active : close_by ? UI_hover : UI_title));
        ui_frame(u, th, C(u, UI_edge));
    }
    arrow(u, (ui_rect){bar.x, bar.y, sb, sb}, 0, C(u, UI_edge));
    arrow(u, (ui_rect){bar.x, bar.y + bar.h - sb, sb, sb}, 1, C(u, UI_edge));
    ui_frame(u, bar, C(u, UI_edge));
    ui_frame(u, r, C(u, UI_edge));
}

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
static void draw_textbox(ui *u, ui_w *w, ui_rect r) {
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
        IDWriteTextLayout *l = ui_layout(u, t, n, 1e6f);
        if (l) {
            float ox = ui_px(u, in.x) - ui_px(u, w->view_x), oy = ui_px(u, in.y) + (ui_px(u, in.y + in.h) - ui_px(u, in.y) - u->fmt_px) / 2;
            draw_layout(u, l, ox, oy, C(u, UI_text));
            if (x1 > x0) { /* the selected part again, in its own colour */
                ui_clip(u, (ui_rect){x0, r.y, x1 - x0, r.h});
                draw_layout(u, l, ox, oy, C(u, UI_select_text));
                ui_unclip(u);
            }
            RELEASE(l);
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

/* A framed bar painted with colors, left to right. Only the part between from and to (0..1) shows. */
static void draw_track(ui *u, ui_rect r, const ui_rgb *colors, int n, float from, float to) {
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
        D2D1_RECT_F d = dev(u, fl);
        d2_FillRectangle(u->rt, &d, (ID2D1Brush *)gb);
    }
    RELEASE(gb);
    RELEASE(sc);
    ui_frame(u, r, C(u, UI_edge));
}
/* Track and handle in one. The handle is 8 wide; slide() and pop_slide() in ui.c use the same number. */
static void handle(ui *u, ui_rect r, float f, bool hot) {
    ui_rect k = {r.x + floorf(f * (r.w - 8)), r.y + 1, 8, r.h - 2};
    ui_fill(u, k, C(u, hot ? UI_active : UI_text));
    ui_frame(u, k, C(u, UI_field));
}
static float middle(ui_rect r, float f) { return fmaxf(0, fminf(1, (floorf(f * (r.w - 8)) + 4) / r.w)); }
static void draw_slider(ui *u, ui_rect r, const ui_rgb *colors, int n, float f, bool hot) {
    draw_track(u, (ui_rect){r.x, r.y + 4, r.w, r.h - 8}, colors, n, 0, colors ? 1 : middle(r, f));
    handle(u, r, f, hot);
}
static void draw_range(ui *u, ui_w *w, ui_rect r, bool hot) {
    float a = (float)((w->val - w->lo) / (w->hi - w->lo)), b = (float)((w->val2 - w->lo) / (w->hi - w->lo));
    bool held = u->capture == w, high = held ? u->part != 0 : u->mx >= r.x + (middle(r, a) + middle(r, b)) / 2 * r.w;
    draw_track(u, (ui_rect){r.x, r.y + 4, r.w, r.h - 8}, NULL, 0, middle(r, a), middle(r, b));
    handle(u, r, a, (held || hot) && !high);
    handle(u, r, b, (held || hot) && high);
}
static void draw_knob(ui *u, ui_w *w, ui_rect r, bool hot) {
    float R = r.w / 2, cx = r.x + R, cy = r.y + R, f = (float)((w->val - w->lo) / (w->hi - w->lo));
    float zero = w->lo < 0 && w->hi > 0 ? (float)(-w->lo / (w->hi - w->lo)) : 0; /* lights up from 0, not from the low end */
    for (int i = 0; i <= 24; i++) {
        float t = (float)i / 24, a = (135 + 270 * t) * 0.0174533f;
        bool on = t >= fminf(zero, f) - 0.01f && t <= fmaxf(zero, f) + 0.01f;
        ui_rule(u, cx + cosf(a) * (R - 6), cy + sinf(a) * (R - 6), cx + cosf(a) * (R - 1), cy + sinf(a) * (R - 1), 2, on ? ui_heat(u, t) : C(u, UI_outline));
    }
    float a = (135 + 270 * f) * 0.0174533f, k = R - 9;
    ui_circle(u, cx, cy, k, C(u, hot ? UI_hover : UI_field), C(u, UI_edge));
    ui_rule(u, cx + cosf(a) * k * 0.3f, cy + sinf(a) * k * 0.3f, cx + cosf(a) * (k - 2), cy + sinf(a) * (k - 2), 2.5f, C(u, hot ? UI_active : UI_text));
}
static void draw_rating(ui *u, ui_w *w, ui_rect r, bool hot) {
    for (int i = 0; i < 7; i++) {
        int v = i - 3, size = v < 0 ? -v : v;
        ui_rect q = {r.x + 30 * (float)i, r.y, 30, r.h};
        bool on = v == (int)w->val;
        float s = 10 + 4 * (float)size;
        face(u, q, hot && ui_in(q, u->mx, u->my), false, w->enabled);
        if (on) ui_fill(u, inset(q, u->th.line), u->behind = C(u, UI_select));
        if (v) ui_icon(u, v < 0 ? "broken" : "heart", (ui_rect){q.x + (30 - s) / 2, q.y + (r.h - s) / 2, s, s});
        else ui_fill(u, (ui_rect){q.x + 11, floorf(q.y + r.h / 2) - 1, 8, 2}, C(u, on ? UI_select_text : UI_text_dim));
    }
}
static void draw_meter(ui *u, ui_w *w, ui_rect r) {
    bool up = r.h > r.w;
    ui_rect in = inset(r, u->th.line + 1);
    int n = (int)((up ? in.h : in.w) / 4), lit = (int)(w->val * n + 0.5), peak = (int)(w->val2 * n + 0.5) - 1;
    ui_fill(u, r, C(u, UI_field));
    for (int i = 0; i < n; i++) {
        float k = (float)i * 4;
        ui_rgb c = ui_heat(u, (float)i / (float)(n > 1 ? n - 1 : 1));
        if (i >= lit && i != peak) c = ui_mix(C(u, UI_field), c, 0.16f);
        ui_fill(u, up ? (ui_rect){in.x, in.y + in.h - k - 3, in.w, 3} : (ui_rect){in.x + k, in.y, 3, in.h}, c);
    }
    ui_frame(u, r, C(u, UI_edge));
}
static void draw_tabs(ui *u, ui_w *w, bool hot) {
    ui_rect q[32];
    float l = u->th.line;
    ui_tab_rects(w, q);
    for (int i = 0; i < w->nitems; i++) {
        bool on = i == (int)w->val, over = hot && ui_in(q[i], u->mx, u->my);
        ui_rect b = q[i];
        if (!on) b.y += 2, b.h -= 2;
        ui_fill(u, b, u->behind = C(u, on ? UI_title : over ? UI_hover : UI_window));
        ui_frame(u, b, C(u, on ? UI_edge : UI_outline));
        /* the open tab runs into the page below */
        ui_fill(u, (ui_rect){b.x + (on ? l : 0), b.y + b.h - l, b.w - (on ? 2 * l : 0), l}, C(u, on ? UI_title : UI_edge));
        if (w->tips) ui_icon(u, w->tips[i], (ui_rect){b.x + 8, b.y + (b.h - 18) / 2, 18, 18});
        b.x += w->tips ? 32 : 10;
        ui_text(u, b, w->items[i], C(u, on || over ? UI_text : UI_text_dim), UI_LEFT);
    }
}

static void draw_widget(ui *u, ui_w *w) {
    ui_rect r = ui_w_rect(w);
    bool hot = u->hot == w && w->enabled && (!u->capture || u->capture == w), held = u->capture == w && hot;
    ui_rgb tc = C(u, w->enabled ? UI_text : UI_text_dim);
    u->alpha = u->faded = w->enabled ? 1 : 0.45f;
    u->behind = C(u, UI_window);
    switch (w->type) {
    case W_LABEL: ui_text(u, r, w->text, C(u, w->color), UI_LEFT); break;
    case W_PARA: ui_text_wrapped(u, r, w->para, C(u, w->color)); break;
    case W_ICON: case W_TOGGLE: {
        float side = w->para ? fminf(r.w, r.h) : r.w, ic = fminf(u->th.icon, side - 4); /* the icon keeps its place, with text too */
        bool down = held || (w->type == W_TOGGLE && w->val != 0);
        face(u, r, hot, down, w->enabled);
        ui_icon(u, w->icon, (ui_rect){r.x + (side - ic) / 2, r.y + (r.h - ic) / 2, ic, ic});
        if (w->para) ui_text(u, (ui_rect){r.x + side, r.y, r.w - side, r.h}, w->para, down ? C(u, UI_active_text) : tc, UI_LEFT);
        break;
    }
    case W_CHECK:
        tick_box(u, (ui_rect){r.x, r.y + (r.h - 14) / 2, 14, 14}, w->val != 0);
        ui_text(u, (ui_rect){r.x + 22, r.y, r.w - 22, r.h}, w->text, hot ? C(u, UI_text_key) : tc, UI_LEFT);
        break;
    case W_CHOICE: {
        float b = r.w / (float)w->nitems, ic = fminf(u->th.icon, b - 4);
        for (int i = 0; i < w->nitems; i++) {
            ui_rect q = {r.x + (float)i * b, r.y, b, r.h};
            face(u, q, hot && ui_in(q, u->mx, u->my), i == (int)w->val, w->enabled);
            ui_icon(u, w->items[i], (ui_rect){q.x + (b - ic) / 2, q.y + (q.h - ic) / 2, ic, ic});
        }
        break;
    }
    case W_DROP: {
        ui_rect a = {r.x + r.w - r.h, r.y, r.h, r.h};
        ui_fill(u, r, C(u, hot || u->drop == w ? UI_hover : UI_field));
        ui_text(u, (ui_rect){r.x + 6, r.y, r.w - r.h - 8, r.h}, w->items[(int)w->val], tc, UI_LEFT);
        ui_fill(u, a, C(u, UI_window));
        ui_frame(u, a, C(u, UI_edge));
        arrow(u, a, 1, C(u, UI_edge));
        ui_frame(u, r, C(u, UI_edge));
        break;
    }
    case W_NUMBER: {
        char t[32];
        ui_fill(u, r, C(u, UI_field));
        snprintf(t, sizeof t, "%g", w->val);
        ui_text(u, (ui_rect){r.x + 6, r.y, r.w - 30, r.h}, t, tc, UI_RIGHT);
        for (int i = 0; i < 2; i++) {
            ui_rect q = {r.x + r.w - 18, r.y + (float)i * r.h / 2, 18, r.h / 2};
            ui_fill(u, q, C(u, u->capture == w && u->part == i ? UI_active : hot && ui_in(q, u->mx, u->my) ? UI_hover : UI_window));
            ui_frame(u, q, C(u, UI_edge));
            arrow(u, q, i, C(u, UI_edge));
        }
        ui_frame(u, r, C(u, UI_edge));
        break;
    }
    case W_SLIDER:
        draw_slider(u, r, w->colors, w->ncolors, (float)((w->val - w->lo) / (w->hi - w->lo)), hot || u->capture == w);
        break;
    case W_PROGRESS: draw_track(u, r, NULL, 0, 0, (float)w->val); break;
    case W_RANGE: draw_range(u, w, r, hot); break;
    case W_KNOB: draw_knob(u, w, r, hot || u->capture == w); break;
    case W_RATING: draw_rating(u, w, r, hot); break;
    case W_METER: draw_meter(u, w, r); break;
    case W_TABS: draw_tabs(u, w, hot); break;
    case W_TEXT: draw_textbox(u, w, r); break;
    case W_TAGS: {
        ui_rect q[32];
        ui_tag_rects(w, q);
        for (int i = 0; i < w->nitems; i++) {
            bool h = hot && ui_in(q[i], u->mx, u->my), on = i == (int)w->val;
            ui_fill(u, q[i], C(u, on ? UI_good : UI_tag));
            ui_frame(u, q[i], C(u, h ? UI_text_key : UI_good));
            ui_text(u, q[i], w->items[i], C(u, on ? UI_tag : UI_tag_text), UI_CENTER);
        }
        break;
    }
    case W_CUSTOM:
        ui_clip(u, r);
        w->draw(u, r, w->ud);
        ui_unclip(u);
        break;
    case W_LIST: draw_list(u, w, r); break;
    }
    u->alpha = u->faded = 1;
    if (u->focus == w && u->focus_ring && w->type != W_TEXT) ui_frame(u, inset(r, -2), C(u, UI_text_key));
}

/* The same boxes on panels and on the app's own title bar. */
enum { G_LINE, G_SQUARE, G_CROSS, G_RESTORE };
static void title_box(ui *u, ui_rect q, int glyph, ui_rgb c) {
    float m = q.x + q.w / 2, n = q.y + q.h / 2, a = floorf(q.h / 2) - 3;
    if (!u->capture && !u->drag && !u->edge && ui_in(q, u->mx, u->my)) ui_fill(u, q, C(u, UI_hover)), c = C(u, UI_text);
    if (glyph == G_CROSS) ui_rule(u, m - a, n - a, m + a, n + a, 1.4f, c), ui_rule(u, m - a, n + a, m + a, n - a, 1.4f, c);
    if (glyph == G_LINE) ui_fill(u, (ui_rect){floorf(m - a), floorf(n), 2 * a, 1}, c);
    if (glyph == G_SQUARE) ui_frame(u, (ui_rect){floorf(m - a), floorf(n - a), 2 * a, 2 * a}, c);
    if (glyph == G_RESTORE) {
        ui_frame(u, (ui_rect){floorf(m - a), floorf(n - a) + 3, 2 * a - 3, 2 * a - 3}, c);
        ui_fill(u, (ui_rect){floorf(m - a) + 3, floorf(n - a), 2 * a - 3, 1}, c);
        ui_fill(u, (ui_rect){floorf(m + a) - 1, floorf(n - a), 1, 2 * a - 3}, c);
    }
    ui_frame(u, q, c);
}
static void draw_title(ui *u, ui_panel *p, ui_rect r, bool act) {
    float h = u->th.title_height, s = floorf(h / 2 - 1);
    ui_rect t = {r.x, r.y, r.w, h}, sq = {r.x + 6, r.y + floorf((h - s) / 2), s, s};
    bool b = p->flags & UI_TITLE_BUTTONS;
    ui_rgb tc = C(u, act ? UI_active_text : UI_text);
    ui_fill(u, t, C(u, act ? UI_active : UI_title));
    ui_frame(u, t, C(u, act ? UI_active : UI_outline));
    ui_fill(u, sq, p->accent);
    ui_frame(u, sq, C(u, act ? UI_active_text : UI_field));
    ui_text(u, (ui_rect){sq.x + s + 6, r.y, r.w - s - 18 - (b ? 2 * h : 0), h}, p->title, tc, UI_LEFT);
    if (b && !(p->flags & UI_MODAL)) title_box(u, ui_title_button(p, 0), p->collapsed ? G_SQUARE : G_LINE, tc);
    if (b) title_box(u, ui_title_button(p, 1), G_CROSS, tc);
}
static void draw_panel(ui *u, ui_panel *p) {
    ui_rect r = ui_panel_rect(p);
    bool act = u->active == p && !(p->flags & UI_NO_TITLE);
    if (u->th.shadow > 0) ui_fill(u, (ui_rect){r.x + u->th.shadow, r.y + u->th.shadow, r.w, r.h}, C(u, UI_outline));
    ui_fill(u, r, C(u, UI_window));
    if (!p->collapsed) {
        ui_clip(u, r);
        for (ui_w *w = p->first; w; w = w->next)
            if (!w->hidden) draw_widget(u, w);
        ui_unclip(u);
    }
    if (!(p->flags & UI_NO_TITLE)) draw_title(u, p, r, act);
    ui_frame(u, r, C(u, act ? UI_active : UI_outline));
    if (u->edge && u->edge_p == p && !u->open && !u->drop) { /* the edge you can pull lights up */
        ui_rgb c = C(u, UI_guide);
        float l = u->th.line;
        if (u->edge & UI_EDGE_L) ui_fill(u, (ui_rect){r.x, r.y, l, r.h}, c);
        if (u->edge & UI_EDGE_R) ui_fill(u, (ui_rect){r.x + r.w - l, r.y, l, r.h}, c);
        if (u->edge & UI_EDGE_T) ui_fill(u, (ui_rect){r.x, r.y, r.w, l}, c);
        if (u->edge & UI_EDGE_B) ui_fill(u, (ui_rect){r.x, r.y + r.h - l, r.w, l}, c);
    }
}
/* The app's own title bar: rainbow mark, menus, name, window buttons. */
static void draw_bar(ui *u) {
    float bh = ui_bar_h(u), f = ui_frame_w(u), x = f + 8;
    if (bh <= 0) return;
    ui_fill(u, (ui_rect){0, 0, u->w, bh}, C(u, UI_title));
    ui_fill(u, (ui_rect){0, bh - 1, u->w, 1}, C(u, UI_outline));
    if (u->title[0])
        for (int i = 0; i < 7; i++) ui_fill(u, (ui_rect){x, f + floorf((bh - f - 14) / 2) + 2 * (float)i, 14, 2}, C(u, UI_red + i));
    for (int i = 0; i < u->nmenus; i++) {
        ui_menu *m = u->menus[i];
        bool off = ui_modal(u), on = u->open == m || (!off && !u->capture && !u->drag && ui_in(m->bar, u->mx, u->my));
        ui_rect b = m->bar;
        b.h -= 1, x = b.x + b.w;
        if (on) ui_fill(u, b, C(u, UI_select));
        ui_text(u, b, m->title, C(u, on ? UI_select_text : off ? UI_text_dim : UI_text), UI_CENTER);
    }
    if (!u->title[0]) return;
    float half = fminf(u->w / 2 - x, ui_window_button(u, UI_MINIMIZE).x - u->w / 2) - 8;
    if (half > 20) ui_text(u, (ui_rect){u->w / 2 - half, f, 2 * half, bh - f}, u->title, C(u, u->focused ? UI_text : UI_text_dim), UI_CENTER);
    for (int i = UI_MINIMIZE; i <= UI_CLOSE; i++)
        title_box(u, ui_window_button(u, i), i == UI_MINIMIZE ? G_LINE : i == UI_CLOSE ? G_CROSS : u->maximized ? G_RESTORE : G_SQUARE, C(u, UI_text));
}
/* The app's border: a band in the title color between two thin lines. */
static void draw_border(ui *u) {
    float f = ui_frame_w(u), l = u->th.line;
    if (f <= 0) return;
    ui_rect r = {0, 0, u->w, u->h}, in = inset(r, f);
    ui_rgb c = C(u, UI_title);
    ui_fill(u, (ui_rect){0, 0, f, u->h}, c);
    ui_fill(u, (ui_rect){u->w - f, 0, f, u->h}, c);
    ui_fill(u, (ui_rect){0, u->h - f, u->w, f}, c);
    if (f > 2 * l) {
        float bh = ui_bar_h(u); /* inner line, below the title bar only */
        ui_rgb o = C(u, UI_outline);
        ui_fill(u, (ui_rect){in.x - l, bh, l, in.y + in.h - bh + l}, o);
        ui_fill(u, (ui_rect){in.x + in.w, bh, l, in.y + in.h - bh + l}, o);
        ui_fill(u, (ui_rect){in.x - l, in.y + in.h, in.w + 2 * l, l}, o);
    }
    ui_frame(u, r, C(u, u->focused ? UI_edge : UI_outline));
}

static void draw_popup(ui *u, int in) { /* the menu, or a submenu of it */
    int n = ui_pop_count(u), row = 0;
    if (!n) return;
    pop_view v = ui_pop_view(u, in);
    ui_rect r = v.r;
    float h = ui_pop_row_h(u);
    ui_fill(u, r, C(u, UI_window));
    for (int i = 0; i < n; i++) {
        if (!ui_pop_in(u, i, in) || row++ < v.first || row > v.first + v.shown) continue;
        ui_rect q = {r.x + 1, r.y + 2 + (float)(row - 1 - v.first) * h, r.w - 2, h};
        const menu_item *m = u->open ? &u->open->it[i] : NULL;
        const char *s = m ? m->text : u->drop->items[i];
        bool sub = m && m->kind == MI_SUB, hot = !(m && m->off) && (u->pop_hot == i || (sub && ui_pop_sub(u) == i + 1));
        u->alpha = u->faded = m && m->off ? 0.45f : 1;
        if (m && m->kind == MI_LINE) {
            ui_fill(u, (ui_rect){q.x, floorf(q.y + h / 2), q.w, 1}, C(u, UI_outline));
            continue;
        }
        if (m && m->kind == MI_SLIDER) {
            char t[96];
            float tw = q.w * 0.5f;
            snprintf(t, sizeof t, "%s %.0f", s, (double)*m->num);
            ui_text(u, (ui_rect){q.x + 8, q.y, tw - 8, h}, t, C(u, UI_text), UI_LEFT);
            draw_slider(u, (ui_rect){q.x + tw + 4, q.y + 1, q.w - tw - 16, h - 2}, NULL, 0, (*m->num - m->lo) / (m->hi - m->lo), hot);
            continue;
        }
        u->behind = C(u, hot ? UI_select : UI_window);
        if (hot) ui_fill(u, q, u->behind);
        float x = q.x + 8;
        if (m && m->box) {
            tick_box(u, (ui_rect){x, q.y + (h - 14) / 2, 14, 14}, m->on);
            x += 22;
        }
        if (m && m->icon[0]) ui_icon(u, m->icon, (ui_rect){x, q.y + (h - 18) / 2, 18, 18}), x += 26;
        char left[sizeof m->text];
        const char *key = m ? strchr(s, '\t') : NULL; /* its shortcut goes to the right */
        if (key) {
            snprintf(left, sizeof left, "%.*s", (int)(key - s), s);
            ui_text(u, (ui_rect){x, q.y, q.x + q.w - x - 12, h}, key + 1, C(u, hot ? UI_select_text : UI_text_dim), UI_RIGHT);
            s = left;
        }
        if (sub) arrow(u, (ui_rect){q.x + q.w - 18, q.y, 14, h}, A_RIGHT, C(u, hot ? UI_select_text : UI_edge));
        ui_text(u, (ui_rect){x, q.y, q.x + q.w - x - 4, h}, s,
                C(u, hot ? UI_select_text : u->drop && i == (int)u->drop->val ? UI_text_key : UI_text), UI_LEFT);
    }
    u->alpha = u->faded = 1;
    ui_frame(u, r, C(u, UI_edge));
    for (int i = 0; i < 2; i++) { /* more above, more below */
        if (i ? v.first + v.shown >= v.rows : !v.first) continue;
        ui_rect q = {r.x + floorf(r.w / 2) - 12, i ? r.y + r.h - 10 : r.y, 24, 10};
        ui_fill(u, q, C(u, UI_window));
        ui_frame(u, q, C(u, UI_edge));
        arrow(u, q, i ? A_DOWN : A_UP, C(u, UI_text_key));
    }
}

void ui_paint(ui *u, ID2D1RenderTarget *rt) {
    D2D1_COLOR_F white = {1, 1, 1, 1}, bg;
    if (FAILED(d2_CreateSolidColorBrush(rt, &white, NULL, &u->br))) return;
    u->rt = rt;
    u->alpha = u->faded = 1;
    text_format(u);
    /* VT323's dots are 1/25 of its size: at any other size hard edges would bend its letters */
    bool sharp = u->th.text_mode == UI_TEXT_SHARP || (u->th.text_mode == UI_TEXT_AUTO && fmodf(u->fmt_px, 25) == 0);
    d2_SetTextAntialiasMode(rt, sharp ? D2D1_TEXT_ANTIALIAS_MODE_ALIASED : D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    ui_rgb c = C(u, UI_background);
    bg = (D2D1_COLOR_F){(float)(c >> 16) / 255, (float)(c >> 8 & 255) / 255, (float)(c & 255) / 255, 1};
    d2_Clear(rt, &bg);
    ui_background_draw(u);
    for (int i = 0; i < u->npanels; i++) {
        if (u->panels[i] == ui_modal(u)) { /* what does not react now steps back */
            ui_opacity(u, 0.5f);
            ui_fill(u, (ui_rect){0, 0, u->w, u->h}, c);
            ui_opacity(u, 1);
        }
        if (u->panels[i]->visible) draw_panel(u, u->panels[i]);
    }
    for (int i = 0; u->drag && i < u->nguides; i++) ui_fill(u, u->guide[i].r, C(u, UI_guide));
    draw_bar(u);
    draw_border(u);
    draw_popup(u, 0);
    if (ui_pop_sub(u)) draw_popup(u, ui_pop_sub(u));
    if (u->tip_on && u->tip[0]) {
        float w = fminf(fminf(ceilf(ui_text_width(u, u->tip)) + 1, 360), u->w - 22), line = u->th.row_height, h = ui_text_height(u, u->tip, w);
        bool one = h < line * 1.5f;
        w += 14, h = one ? line : h + 6;
        ui_rect r = {fmaxf(4, fminf(u->mx + 10, u->w - w - 4)), u->my + 20, w, h};
        if (r.y + h > u->h) r.y = fmaxf(0, u->my - h - 6);
        ui_fill(u, r, C(u, UI_field));
        ui_frame(u, r, C(u, UI_text_key));
        if (one) ui_text(u, r, u->tip, C(u, UI_text), UI_CENTER);
        else ui_text_wrapped(u, (ui_rect){r.x + 7, r.y + 3, w - 14, h - 6}, u->tip, C(u, UI_text));
    }
    RELEASE(u->br);
    u->rt = NULL;
}
