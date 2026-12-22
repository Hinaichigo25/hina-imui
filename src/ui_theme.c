/* ui_theme.c - theme and layout files: small INI files that survive hand editing. */
#include "ui_int.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char *const ui_color_names[UI_COLOR_COUNT] = {
#define X(n) #n,
    UI_COLORS(X)
#undef X
};
const char *const ui_background_names[UI_BG_COUNT] = {"stars", "rainbow stars", "constellations", "grid", "horizon", "plain"};
static const char *const text_modes[] = {"auto", "sharp", "smooth"};

void ui_theme_default(ui_theme *t) {
    static const ui_rgb c[UI_COLOR_COUNT] = {0x07020d, 0x281339, 0x07020d, 0x432060, 0x7839ac, 0xb48ce0, 0xdcd6e8,
                                             0xb3a4c7, 0xfbde2d, 0xff1493, 0x07020d, 0x1c54d4, 0xffffff, 0x432060,
                                             0x61ce3c, 0x0f2412, 0xafd8af, 0xdcd6e8, 0xb48ce0, 0x7839ac, 0x1fe04a, 0xffffff, 0x07020d,
                                             0xff1f3d, 0xff8a00, 0xffe600, 0x1fe04a, 0x00d0ff, 0x2f5bff, 0xb026ff};
    memset(t, 0, sizeof *t);
    memcpy(t->c, c, sizeof c);
#define X(n, d, lo, hi) t->n = d;
    UI_SIZES(X)
#undef X
    t->brightness = 50;
}

bool ui_parse_hex(const char *s, ui_rgb *out) {
    while (isspace((unsigned char)*s)) s++;
    if (*s == '#') s++;
    unsigned v = 0;
    for (int i = 0; i < 6; i++) {
        int c = tolower((unsigned char)s[i]);
        if (!isxdigit(c)) return false;
        v = v * 16 + (unsigned)(c <= '9' ? c - '0' : c - 'a' + 10);
    }
    if (isalnum((unsigned char)s[6])) return false;
    *out = v;
    return true;
}

/* Splits one line into key and value. Comments start with ';'. */
static bool split(const char *line, size_t n, char *key, size_t kc, char *val, size_t vc) {
    const char *end = memchr(line, ';', n);
    if (!end) end = line + n;
    const char *eq = memchr(line, '=', (size_t)(end - line));
    if (!eq) return false;
    const char *a = line, *b = eq;
    while (a < b && isspace((unsigned char)*a)) a++;
    while (b > a && isspace((unsigned char)b[-1])) b--;
    if (a == b || (size_t)(b - a) >= kc) return false;
    memcpy(key, a, (size_t)(b - a));
    key[b - a] = 0;
    a = eq + 1, b = end;
    while (a < b && isspace((unsigned char)*a)) a++;
    while (b > a && isspace((unsigned char)b[-1])) b--;
    if (a == b || (size_t)(b - a) >= vc) return false;
    memcpy(val, a, (size_t)(b - a));
    val[b - a] = 0;
    return true;
}

static bool number(const char *s, float lo, float hi, float *out) {
    char *e;
    float v = strtof(s, &e);
    if (e == s || *e || !isfinite(v)) return false;
    *out = v < lo ? lo : v > hi ? hi : v;
    return true;
}

static bool set_value(ui_theme *t, const char *k, const char *v) {
    for (int i = 0; i < UI_COLOR_COUNT; i++)
        if (!strcmp(k, ui_color_names[i])) return ui_parse_hex(v, &t->c[i]);
#define X(n, d, lo, hi) if (!strcmp(k, #n)) return number(v, lo, hi, &t->n);
    UI_SIZES(X)
#undef X
    if (!strcmp(k, "brightness")) return number(v, 0, 100, &t->brightness);
    if (!strcmp(k, "render"))
        for (int i = 0; i < 3; i++)
            if (!strcmp(v, text_modes[i])) return t->text_mode = (ui_text_mode)i, true;
    if (!strcmp(k, "style"))
        for (int i = 0; i < UI_BG_COUNT; i++)
            if (!strcmp(v, ui_background_names[i])) return t->background = (ui_background)i, true;
    return false;
}

static bool get_value(const ui_theme *t, const char *k, char *out, size_t cap) {
    for (int i = 0; i < UI_COLOR_COUNT; i++)
        if (!strcmp(k, ui_color_names[i])) return snprintf(out, cap, "#%06x", (unsigned)t->c[i]), true;
#define X(n, d, lo, hi) if (!strcmp(k, #n)) return snprintf(out, cap, "%g", (double)t->n), true;
    UI_SIZES(X)
#undef X
    if (!strcmp(k, "brightness")) return snprintf(out, cap, "%g", (double)t->brightness), true;
    if (!strcmp(k, "render")) return snprintf(out, cap, "%s", text_modes[t->text_mode]), true;
    if (!strcmp(k, "style")) return snprintf(out, cap, "%s", ui_background_names[t->background]), true;
    return false;
}

int ui_theme_parse(ui_theme *t, const char *text) {
    int n = 0;
    while (*text) {
        size_t len = strcspn(text, "\r\n");
        char k[32], v[64];
        if (split(text, len, k, sizeof k, v, sizeof v) && set_value(t, k, v)) n++;
        text += len;
        text += strspn(text, "\r\n");
    }
    return n;
}

/* ---- files: every path is UTF-8, so folders with Japanese names work whatever language Windows is set to ---- */
bool ui_wide(const char *utf8, WCHAR *out, int cap) { return MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out, cap) > 0; }
static FILE *open_file(const char *path, const WCHAR *mode) {
    WCHAR w[PATH_CAP];
    return ui_wide(path, w, PATH_CAP) ? _wfopen(w, mode) : NULL;
}
bool ui_file_time(const char *path, FILETIME *t) {
    WCHAR w[PATH_CAP];
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!path[0] || !ui_wide(path, w, PATH_CAP) || !GetFileAttributesExW(w, GetFileExInfoStandard, &a)) return false;
    *t = a.ftLastWriteTime;
    return true;
}
const char *ui_beside_exe(const char *name, char *buf, size_t cap) {
    WCHAR w[PATH_CAP] = {0};
    char dir[PATH_CAP] = "";
    if (GetModuleFileNameW(NULL, w, PATH_CAP - 1)) WideCharToMultiByte(CP_UTF8, 0, w, -1, dir, sizeof dir, NULL, NULL);
    char *end = strrchr(dir, '\\');
    if (end) *end = 0;
    snprintf(buf, cap, "%s/%s", dir[0] ? dir : ".", name);
    return buf;
}

char *ui_read_file(const char *path, size_t *len) {
    FILE *f = open_file(path, L"rb");
    if (!f) return NULL;
    size_t cap = 4096, n = 0, got;
    char *b = malloc(cap + 1);
    while (b && (got = fread(b + n, 1, cap - n, f)) > 0) {
        n += got;
        if (n == cap) {
            char *nb = realloc(b, cap * 2 + 1);
            if (!nb) { free(b); b = NULL; break; }
            b = nb, cap *= 2;
        }
    }
    fclose(f);
    if (!b) return NULL;
    b[n] = 0;
    if (len) *len = n;
    return b;
}

bool ui_theme_load(ui_theme *t, const char *path) {
    char *s = ui_read_file(path, NULL);
    if (!s) return false;
    ui_theme nt = *t;
    bool ok = ui_theme_parse(&nt, s) > 0;
    if (ok) *t = nt;
    free(s);
    return ok;
}

/* Writes beside the file, then swaps it in, so a failed write cannot lose the original. */
static bool replace_file(const char *path, const char *data, size_t n) {
    WCHAR to[PATH_CAP], tmp[PATH_CAP + 8];
    if (!ui_wide(path, to, PATH_CAP)) return false;
    wcscpy(tmp, to), wcscat(tmp, L".tmp");
    FILE *f = _wfopen(tmp, L"wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, n, f) == n;
    ok = fclose(f) == 0 && ok;
    if (ok) ok = MoveFileExW(tmp, to, MOVEFILE_REPLACE_EXISTING) != 0;
    if (!ok) _wremove(tmp);
    return ok;
}

typedef bool (*value_fn)(const void *ctx, const char *key, char *out, size_t cap);

/* Copies a file line by line, changing only the values `get` knows about. */
static bool rewrite(const char *path, value_fn get, const void *ctx) {
    size_t len;
    char *s = ui_read_file(path, &len);
    if (!s) return false;
    size_t lines = 1;
    for (size_t i = 0; i < len; i++) lines += s[i] == '\n';
    char *out = malloc(len + lines * 96 + 1);
    if (!out) return free(s), false;
    size_t o = 0;
    for (const char *p = s; *p;) {
        size_t n = strcspn(p, "\r\n");
        char k[32], v[64], nv[96];
        if (split(p, n, k, sizeof k, v, sizeof v) && get(ctx, k, nv, sizeof nv) && strcmp(v, nv)) {
            const char *a = (const char *)memchr(p, '=', n) + 1;
            while (*a == ' ' || *a == '\t') a++;
            const char *rest = a + strlen(v);
            size_t head = (size_t)(a - p), tail = n - (size_t)(rest - p), nl = strlen(nv), ol = strlen(v);
            memcpy(out + o, p, head), o += head;
            memcpy(out + o, nv, nl), o += nl;
            /* keep the comment column where it was if there is room */
            size_t sp = strspn(rest, " ");
            if (sp < tail) {
                size_t want = ol + sp > nl ? ol + sp - nl : 1;
                memset(out + o, ' ', want), o += want;
                memcpy(out + o, rest + sp, tail - sp), o += tail - sp;
            }
        } else {
            memcpy(out + o, p, n), o += n;
        }
        p += n;
        while (*p == '\r' || *p == '\n') out[o++] = *p++;
    }
    bool ok = replace_file(path, out, o);
    free(out);
    free(s);
    return ok;
}

static bool theme_get(const void *t, const char *k, char *out, size_t cap) { return get_value(t, k, out, cap); }
bool ui_theme_save(const ui_theme *t, const char *path) { return rewrite(path, theme_get, t); }

/* ---- the themes there are: every .ini in the folder of the one in use ---- */
static const char *file_of(const char *path) {
    const char *a = strrchr(path, '/'), *b = strrchr(path, '\\'), *end = a > b ? a : b;
    return end ? end + 1 : path;
}
const char *ui_used_theme(const ui *u) {
    static char name[64];
    ui_copy(name, sizeof name, file_of(u->wtheme.path));
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    return name;
}
const char *ui_theme_path(const ui *u, const char *name, char *buf, size_t cap) {
    snprintf(buf, cap, "%.*s%s.ini", (int)(file_of(u->wtheme.path) - u->wtheme.path), u->wtheme.path, name);
    return buf;
}
static void name_of(const char *path, char *name, size_t cap) { /* stays as it is if the file has none */
    char *s = ui_read_file(path, NULL);
    for (const char *p = s; p && *p;) {
        size_t n = strcspn(p, "\r\n");
        char k[32], v[64];
        if (split(p, n, k, sizeof k, v, sizeof v) && !strcmp(k, "name")) {
            ui_copy(name, cap, v);
            break;
        }
        p += n, p += strspn(p, "\r\n");
    }
    free(s);
}
static int by_name(const void *a, const void *b) {
    const struct theme_file *x = a, *y = b;
    int d = _stricmp(x->name, y->name);
    return d ? d : _stricmp(x->file, y->file);
}
void ui_themes_find(ui *u) {
    char path[PATH_CAP];
    WCHAR w[PATH_CAP];
    WIN32_FIND_DATAW f;
    ui_theme_path(u, "", path, sizeof path);
    *(char *)file_of(path) = 0; /* the folder, with its slash */
    bool same = !strcmp(path, u->wthemes.path);
    if (same && u->themes_known) return;
    if (!same) ui_watch_file(&u->wthemes, path);
    u->themes_known = true, u->nthemes = 0, u->dirty = true;
    ui_theme_path(u, "*", path, sizeof path);
    HANDLE h = ui_wide(path, w, PATH_CAP) ? FindFirstFileW(w, &f) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        struct theme_file *t = &u->themes[u->nthemes];
        size_t n = wcslen(f.cFileName);
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || n < 5 || _wcsicmp(f.cFileName + n - 4, L".ini")) continue;
        f.cFileName[n - 4] = 0;
        if (!WideCharToMultiByte(CP_UTF8, 0, f.cFileName, -1, t->file, sizeof t->file, NULL, NULL)) continue; /* too long a name */
        ui_copy(t->name, sizeof t->name, t->file);
        name_of(ui_theme_path(u, t->file, path, sizeof path), t->name, sizeof t->name);
        t->t = f.ftLastWriteTime;
        u->nthemes++;
    } while (u->nthemes < (int)(sizeof u->themes / sizeof *u->themes) && FindNextFileW(h, &f));
    FindClose(h);
    qsort(u->themes, (size_t)u->nthemes, sizeof *u->themes, by_name);
}
void ui_themes_look(ui *u) {
    if (!u->themes_known) return;
    bool old = ui_file_changed(&u->wthemes);
    for (int i = 0; i < u->nthemes && !old; i++) { /* the folder's own time misses edits inside a file */
        char path[PATH_CAP];
        FILETIME t;
        old = !ui_file_time(ui_theme_path(u, u->themes[i].file, path, sizeof path), &t) || CompareFileTime(&t, &u->themes[i].t);
    }
    if (old) u->themes_known = false, u->dirty = true;
}

/* ---- layout ---- */
static const struct { const char *name; int flag; } sticks[] = {
    {"right", UI_STICK_RIGHT}, {"bottom", UI_STICK_BOTTOM}, {"grow-x", UI_GROW_X}, {"grow-y", UI_GROW_Y}};

static bool layout_get(const void *ctx, const char *k, char *out, size_t cap) {
    const ui *u = ctx;
    for (int i = 0; i < u->npanels; i++) {
        const ui_panel *p = u->panels[i];
        if (!strcmp(p->id, k) && p->split > 0) return snprintf(out, cap, "%g", (double)p->split), true; /* an im_splitter */
        if (strcmp(p->id, k) || p->fixed || p->flags & UI_DIALOG) continue;
        int n = snprintf(out, cap, "%g %g %g %g", (double)p->base.x, (double)p->base.y, (double)p->base.w, (double)p->base.h);
        for (int s = 0; s < 4; s++)
            if (p->stick & sticks[s].flag) n += snprintf(out + n, cap - (size_t)n, " %s", sticks[s].name);
        return true;
    }
    return false;
}
bool ui_save_layout(ui *u) {
    bool ok = u->wlayout.path[0] && rewrite(u->wlayout.path, layout_get, u);
    if (ok) ui_file_changed(&u->wlayout); /* our own write is not news */
    return ok;
}
bool ui_save_theme(ui *u) {
    bool ok = u->wtheme.path[0] && ui_theme_save(&u->th, u->wtheme.path);
    if (ok) ui_file_changed(&u->wtheme);
    return ok;
}

void ui_layout_load(ui *u, ui_panel *only) {
    char *s = ui_read_file(u->wlayout.path, NULL);
    if (!s) return;
    for (const char *p = s; *p;) {
        size_t n = strcspn(p, "\r\n");
        char k[32], v[64];
        if (split(p, n, k, sizeof k, v, sizeof v)) {
            float a, b, c, d;
            if (!strcmp(k, "size") && sscanf(v, "%f %f", &a, &b) == 2 && a >= 100 && b >= 100) {
                if (!only) u->base_w = a, u->base_h = b;
            }
            else if (!strcmp(k, "min") && sscanf(v, "%f %f", &a, &b) == 2) u->min_w = a, u->min_h = b;
            else if (sscanf(v, "%f %f %f %f", &a, &b, &c, &d) == 1 && a > 0) { /* where an im_splitter is */
                for (int i = 0; i < u->npanels; i++)
                    if (!strcmp(u->panels[i]->id, k) && (!only || u->panels[i] == only) && u->panels[i]->split != a)
                        u->panels[i]->split = a, u->panels[i]->split_news = true;
            } else if (sscanf(v, "%f %f %f %f", &a, &b, &c, &d) == 4 && c >= 20 && d >= 10)
                for (int i = 0; i < u->npanels; i++) {
                    ui_panel *q = u->panels[i];
                    if (strcmp(q->id, k) || q->fixed || q->flags & UI_DIALOG || (only && q != only)) continue;
                    q->base = (ui_rect){a, b, c, d}, q->loose = false;
                    q->stick = 0;
                    for (int t = 0; t < 4; t++)
                        if (strstr(v, sticks[t].name)) q->stick |= sticks[t].flag;
                }
        }
        p += n;
        p += strspn(p, "\r\n");
    }
    free(s);
}

void ui_watch_file(watched *w, const char *path) {
    snprintf(w->path, sizeof w->path, "%s", path);
    ui_file_changed(w);
}
bool ui_file_changed(watched *w) {
    FILETIME t;
    if (!ui_file_time(w->path, &t) || !CompareFileTime(&t, &w->t)) return false;
    w->t = t;
    return true;
}

/* ---- colour conversion ---- */
void ui_rgb_to_hsl(ui_rgb c, float o[3]) {
    float r = (float)(c >> 16 & 255) / 255, g = (float)(c >> 8 & 255) / 255, b = (float)(c & 255) / 255;
    float M = fmaxf(r, fmaxf(g, b)), m = fminf(r, fminf(g, b)), d = M - m, l = (M + m) / 2, h = 0;
    if (d > 0) h = M == r ? fmodf((g - b) / d + 6, 6) : M == g ? (b - r) / d + 2 : (r - g) / d + 4;
    o[0] = h * 60, o[1] = d > 0 ? d / (1 - fabsf(2 * l - 1)) * 100 : 0, o[2] = l * 100;
}
ui_rgb ui_hsl_to_rgb(const float i[3]) {
    float h = i[0], s = i[1] / 100, l = i[2] / 100;
    ui_rgb v = 0;
    static const float n[3] = {0, 8, 4};
    for (int k = 0; k < 3; k++) {
        float q = fmodf(n[k] + h / 30, 12);
        float f = l - s * fminf(l, 1 - l) * fmaxf(-1, fminf(fminf(q - 3, 9 - q), 1));
        v = v << 8 | (ui_rgb)lroundf(fminf(1, fmaxf(0, f)) * 255);
    }
    return v;
}
