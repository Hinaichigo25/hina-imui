/* ui_term.c - a terminal's screen. Bytes from a program go in; out comes a grid of letters with colors, a cursor, and the
 * lines that scrolled away. It knows the escape sequences that shells, compilers and full-screen programs send through
 * Windows' ConPTY (the xterm ones). No drawing and no Windows in here: widgets/terminal.c shows it and runs the program. */
#include "ui_term.h"
#include <stdlib.h>
#include <string.h>

#define OLD_MAX 5000
enum { GROUND, ESC, CSI, OSC, OSC_ESC, SKIP_ONE, STRING, STRING_ESC };

/* ---- the grid ---- */
static term_cell blank(const term *t) { return (term_cell){' ', t->fg, t->bg, 0}; }
static term_cell *row(const term *t, int y) { return t->grid + (size_t)y * (size_t)t->cols; }
static void wipe(term *t, int y, int from, int to) { /* columns from..to-1 of a row */
    term_cell b = blank(t), *r = row(t, y);
    for (int x = from < 0 ? 0 : from; x < to && x < t->cols; x++) r[x] = b;
}
static void keep_old(term *t, const term_cell *r) { /* a line leaves at the top: without the empty cells at its end */
    int n = t->cols;
    while (n > 0 && r[n - 1].ch == ' ' && r[n - 1].bg == TERM_DEFAULT && !(r[n - 1].attr & TERM_INVERSE)) n--;
    if (t->old_len == OLD_MAX) free(t->old[t->old_first]), t->old_first = (t->old_first + 1) % OLD_MAX, t->old_len--;
    if (t->old_len == t->old_cap) { /* the ring is still growing, so it starts at 0 */
        int cap = t->old_cap ? t->old_cap * 2 : 256;
        cap = cap > OLD_MAX ? OLD_MAX : cap;
        term_cell **o = realloc(t->old, (size_t)cap * sizeof *o);
        int *on = realloc(t->old_n, (size_t)cap * sizeof *on);
        if (o) t->old = o;
        if (on) t->old_n = on;
        if (!o || !on) return;
        t->old_cap = cap;
    }
    int at = (t->old_first + t->old_len) % t->old_cap;
    t->old[at] = n ? malloc((size_t)n * sizeof(term_cell)) : NULL;
    if (n && !t->old[at]) n = 0;
    if (n) memcpy(t->old[at], r, (size_t)n * sizeof(term_cell));
    t->old_n[at] = n, t->old_len++;
}
static void scroll_up(term *t, int top, int n) { /* the rows from top to the region's end go up */
    int bottom = t->bottom;
    if (top > bottom) return;
    n = n > bottom - top + 1 ? bottom - top + 1 : n;
    for (int i = 0; i < n && t->grid == t->main && top == 0; i++) keep_old(t, row(t, i));
    memmove(row(t, top), row(t, top + n), (size_t)(bottom - top + 1 - n) * (size_t)t->cols * sizeof(term_cell));
    for (int y = bottom - n + 1; y <= bottom; y++) wipe(t, y, 0, t->cols);
}
static void scroll_down(term *t, int top, int n) {
    int bottom = t->bottom;
    if (top > bottom) return;
    n = n > bottom - top + 1 ? bottom - top + 1 : n;
    memmove(row(t, top + n), row(t, top), (size_t)(bottom - top + 1 - n) * (size_t)t->cols * sizeof(term_cell));
    for (int y = top; y < top + n; y++) wipe(t, y, 0, t->cols);
}
static void line_feed(term *t) {
    if (t->cy == t->bottom) scroll_up(t, t->top, 1);
    else if (t->cy < t->rows - 1) t->cy++;
}
static void go(term *t, int x, int y) {
    t->cx = x < 0 ? 0 : x >= t->cols ? t->cols - 1 : x, t->cy = y < 0 ? 0 : y >= t->rows ? t->rows - 1 : y;
    t->wrap_next = false;
}
int term_width(uint32_t c) {
    if (c < 0x300) return 1;
    if ((c >= 0x300 && c <= 0x36f) || (c >= 0x200b && c <= 0x200f) || (c >= 0xfe00 && c <= 0xfe0f) || c == 0xfeff) return 0;
    if ((c >= 0x1100 && c <= 0x115f) || (c >= 0x2e80 && c <= 0xa4cf) || (c >= 0xac00 && c <= 0xd7a3) || (c >= 0xf900 && c <= 0xfaff) ||
        (c >= 0xfe30 && c <= 0xfe4f) || (c >= 0xff00 && c <= 0xff60) || (c >= 0xffe0 && c <= 0xffe6) || (c >= 0x1f300 && c <= 0x1faff) ||
        (c >= 0x20000 && c <= 0x3fffd))
        return 2;
    return 1;
}
static void put(term *t, uint32_t c) {
    int w = term_width(c);
    if (!w) return;
    if (t->wrap_next && t->autowrap) t->cx = 0, line_feed(t);
    t->wrap_next = false;
    if (t->cx + w > t->cols) {
        if (w > t->cols) return;
        if (t->autowrap) t->cx = 0, line_feed(t);
        else t->cx = t->cols - w;
    }
    term_cell *r = row(t, t->cy);
    r[t->cx] = (term_cell){c, t->fg, t->bg, t->attr};
    if (w == 2) r[t->cx + 1] = (term_cell){' ', t->fg, t->bg, (uint8_t)(t->attr | TERM_REST)};
    t->cx += w;
    if (t->cx >= t->cols) t->cx = t->cols - 1, t->wrap_next = true;
}

/* ---- escape sequences ---- */
static int arg(const term *t, int i, int otherwise) { return i < t->nargs && t->args[i] > 0 ? t->args[i] : otherwise; }
static uint32_t color_256(int i) {
    static const uint32_t base[16] = {0x0c0c0c, 0xc50f1f, 0x13a10e, 0xc19c00, 0x0037da, 0x881798, 0x3a96dd, 0xcccccc,
                                      0x767676, 0xe74856, 0x16c60c, 0xf9f1a5, 0x3b78ff, 0xb4009e, 0x61d6d6, 0xf2f2f2};
    if (i < 0 || i > 255) return TERM_DEFAULT;
    if (i < 16) return base[i];
    if (i >= 232) return (uint32_t)(8 + (i - 232) * 10) * 0x010101u;
    i -= 16;
    int r = i / 36, g = i / 6 % 6, b = i % 6;
    return (uint32_t)(r ? 55 + r * 40 : 0) << 16 | (uint32_t)(g ? 55 + g * 40 : 0) << 8 | (uint32_t)(b ? 55 + b * 40 : 0);
}
static void look(term *t) { /* SGR: colors, bold, underline */
    for (int i = 0; i < (t->nargs ? t->nargs : 1); i++) {
        int a = t->nargs ? t->args[i] : 0;
        if (a == 0) t->fg = t->bg = TERM_DEFAULT, t->attr = 0;
        else if (a == 1) t->attr |= TERM_BOLD;
        else if (a == 4) t->attr |= TERM_UNDER;
        else if (a == 7) t->attr |= TERM_INVERSE;
        else if (a == 22) t->attr &= (uint8_t)~TERM_BOLD;
        else if (a == 24) t->attr &= (uint8_t)~TERM_UNDER;
        else if (a == 27) t->attr &= (uint8_t)~TERM_INVERSE;
        else if (a >= 30 && a <= 37) t->fg = color_256(a - 30);
        else if (a >= 40 && a <= 47) t->bg = color_256(a - 40);
        else if (a >= 90 && a <= 97) t->fg = color_256(a - 90 + 8);
        else if (a >= 100 && a <= 107) t->bg = color_256(a - 100 + 8);
        else if (a == 39) t->fg = TERM_DEFAULT;
        else if (a == 49) t->bg = TERM_DEFAULT;
        else if (a == 38 || a == 48) {
            uint32_t c = TERM_DEFAULT;
            if (i + 2 < t->nargs && t->args[i + 1] == 5) c = color_256(t->args[i + 2]), i += 2;
            else if (i + 4 < t->nargs && t->args[i + 1] == 2)
                c = (uint32_t)(t->args[i + 2] & 255) << 16 | (uint32_t)(t->args[i + 3] & 255) << 8 | (uint32_t)(t->args[i + 4] & 255), i += 4;
            else break;
            if (a == 38) t->fg = c;
            else t->bg = c;
        }
    }
}
static void other_screen(term *t, bool alt) {
    if ((t->grid == t->alt) == alt) return;
    t->grid = alt ? t->alt : t->main;
    if (alt)
        for (int y = 0; y < t->rows; y++) wipe(t, y, 0, t->cols);
    t->top = 0, t->bottom = t->rows - 1, t->wrap_next = false;
}
static void save(term *t) { t->saved_x = t->cx, t->saved_y = t->cy, t->saved_fg = t->fg, t->saved_bg = t->bg, t->saved_attr = t->attr; }
static void restore(term *t) { go(t, t->saved_x, t->saved_y), t->fg = t->saved_fg, t->bg = t->saved_bg, t->attr = t->saved_attr; }
static void mode(term *t, bool on) {
    for (int i = 0; i < t->nargs; i++) {
        int a = t->args[i];
        if (t->lead != '?') continue;
        if (a == 1) t->app_cursor = on;
        else if (a == 7) t->autowrap = on;
        else if (a == 25) t->cursor_on = on;
        else if (a == 2004) t->paste_marks = on;
        else if (a == 47 || a == 1047) other_screen(t, on);
        else if (a == 1049) {
            if (on) save(t);
            other_screen(t, on);
            if (!on) restore(t);
        }
    }
}
static void say(term *t, const char *s) {
    if (t->reply) t->reply(t->ud, s, strlen(s));
}
static void csi(term *t, char final) {
    int n = arg(t, 0, 1), x = t->cx, y = t->cy;
    term_cell *r = row(t, y), b = blank(t);
    if (t->inter || (t->lead && final != 'h' && final != 'l' && final != 'J' && final != 'K')) return; /* cursor shapes and questions we have no answer to */
    switch (final) {
    case 'A': go(t, x, y - n < t->top && y >= t->top ? t->top : y - n); break;
    case 'B': case 'e': go(t, x, y + n > t->bottom && y <= t->bottom ? t->bottom : y + n); break;
    case 'C': case 'a': go(t, x + n, y); break;
    case 'D': go(t, x - n, y); break;
    case 'E': go(t, 0, y + n); break;
    case 'F': go(t, 0, y - n); break;
    case 'G': case '`': go(t, n - 1, y); break;
    case 'd': go(t, x, n - 1); break;
    case 'H': case 'f': go(t, arg(t, 1, 1) - 1, n - 1); break;
    case 'J': {
        int what = arg(t, 0, 0);
        if (what == 0) {
            wipe(t, y, x, t->cols);
            for (int i = y + 1; i < t->rows; i++) wipe(t, i, 0, t->cols);
        } else if (what == 1) {
            for (int i = 0; i < y; i++) wipe(t, i, 0, t->cols);
            wipe(t, y, 0, x + 1);
        } else if (what == 2 || what == 3) {
            for (int i = 0; i < t->rows; i++) wipe(t, i, 0, t->cols);
            if (what == 3) { /* and the lines that scrolled away */
                for (int i = 0; i < t->old_len; i++) free(t->old[(t->old_first + i) % t->old_cap]);
                t->old_len = t->old_first = 0;
            }
        }
        break;
    }
    case 'K': {
        int what = arg(t, 0, 0);
        wipe(t, y, what == 0 ? x : 0, what == 1 ? x + 1 : t->cols);
        break;
    }
    case 'L': if (y >= t->top && y <= t->bottom) scroll_down(t, y, n), t->cx = 0; break;
    case 'M': if (y >= t->top && y <= t->bottom) scroll_up(t, y, n), t->cx = 0; break;
    case 'S': scroll_up(t, t->top, n); break;
    case 'T': scroll_down(t, t->top, n); break;
    case '@':
        n = n > t->cols - x ? t->cols - x : n;
        memmove(r + x + n, r + x, (size_t)(t->cols - x - n) * sizeof *r);
        for (int i = x; i < x + n; i++) r[i] = b;
        break;
    case 'P':
        n = n > t->cols - x ? t->cols - x : n;
        memmove(r + x, r + x + n, (size_t)(t->cols - x - n) * sizeof *r);
        for (int i = t->cols - n; i < t->cols; i++) r[i] = b;
        break;
    case 'X': wipe(t, y, x, x + n); break;
    case 'm': look(t); break;
    case 'h': mode(t, true); break;
    case 'l': mode(t, false); break;
    case 'r': {
        int top = n - 1, bottom = arg(t, 1, t->rows) - 1;
        if (top < bottom && bottom < t->rows) t->top = top, t->bottom = bottom, go(t, 0, 0);
        break;
    }
    case 's': save(t); break;
    case 'u': restore(t); break;
    case 'n':
        if (arg(t, 0, 0) == 5) say(t, "\x1b[0n");
        else if (arg(t, 0, 0) == 6) {
            char s[32] = "\x1b[", *p = s + 2;
            int v[2] = {y + 1, x + 1};
            for (int i = 0; i < 2; i++) { /* without stdio: row;column */
                char d[12];
                int k = 0;
                for (int q = v[i]; q; q /= 10) d[k++] = (char)('0' + q % 10);
                while (k) *p++ = d[--k];
                *p++ = i ? 'R' : ';';
            }
            *p = 0;
            say(t, s);
        }
        break;
    case 'c': say(t, "\x1b[?1;2c"); break; /* what kind of terminal: a plain one */
    }
}
static void reset(term *t) {
    t->grid = t->main, t->fg = t->bg = TERM_DEFAULT, t->attr = 0;
    t->top = 0, t->bottom = t->rows - 1, t->cursor_on = t->autowrap = true, t->app_cursor = t->paste_marks = false;
    for (int y = 0; y < t->rows; y++) wipe(t, y, 0, t->cols);
    go(t, 0, 0), save(t);
}
static void byte(term *t, unsigned char c) {
    switch (t->state) {
    case ESC:
        t->state = GROUND;
        if (c == '[') t->state = CSI, t->nargs = 0, t->arg_seen = false, t->lead = t->inter = 0, memset(t->args, 0, sizeof t->args);
        else if (c == ']') t->state = OSC, t->ntext = 0;
        else if (c == 'P' || c == '_' || c == '^' || c == 'X') t->state = STRING;
        else if (c == '(' || c == ')' || c == '*' || c == '+' || c == '#' || c == '%' || c == ' ') t->state = SKIP_ONE;
        else if (c == '7') save(t);
        else if (c == '8') restore(t);
        else if (c == 'D') line_feed(t);
        else if (c == 'E') t->cx = 0, line_feed(t);
        else if (c == 'M') {
            if (t->cy == t->top) scroll_down(t, t->top, 1);
            else if (t->cy > 0) t->cy--;
        } else if (c == 'c') reset(t);
        return;
    case CSI:
        if (c >= '0' && c <= '9') {
            if (!t->arg_seen && t->nargs < 16) t->nargs++, t->arg_seen = true;
            if (t->nargs && t->args[t->nargs - 1] < 100000) t->args[t->nargs - 1] = t->args[t->nargs - 1] * 10 + (c - '0');
        } else if (c == ';' || c == ':') {
            if (!t->arg_seen && t->nargs < 16) t->nargs++; /* left out: 0 */
            t->arg_seen = false;
        } else if (c >= 0x3c && c <= 0x3f) t->lead = (char)c;
        else if (c >= 0x20 && c <= 0x2f) t->inter = (char)c;
        else if (c >= 0x40 && c <= 0x7e) t->state = GROUND, csi(t, (char)c);
        else if (c == 0x1b) t->state = ESC;
        else if (c == '\r') t->cx = 0, t->wrap_next = false; /* controls work in the middle of one */
        else if (c == '\n') line_feed(t);
        else if (c == '\b' && t->cx) t->cx--;
        return;
    case OSC: case OSC_ESC:
        if (c == 7 || (t->state == OSC_ESC && c == '\\')) {
            t->text[t->ntext] = 0, t->state = GROUND;
            if ((t->text[0] == '0' || t->text[0] == '2') && t->text[1] == ';') strncpy(t->title, t->text + 2, sizeof t->title - 1);
        } else if (c == 0x1b) t->state = OSC_ESC;
        else if (t->ntext < (int)sizeof t->text - 1) t->state = OSC, t->text[t->ntext++] = (char)c;
        return;
    case STRING: case STRING_ESC: /* nothing of it is ours: up to its end */
        t->state = c == 0x1b ? STRING_ESC : t->state == STRING_ESC && c == '\\' ? GROUND : c == 7 ? GROUND : STRING;
        return;
    case SKIP_ONE: t->state = GROUND; return;
    }
    if (t->rune_left) { /* inside a UTF-8 letter */
        if ((c & 0xc0) == 0x80) {
            t->rune = t->rune << 6 | (c & 0x3f);
            if (!--t->rune_left) put(t, t->rune >= 0x80 && t->rune <= 0x10ffff ? t->rune : 0xfffd);
            return;
        }
        t->rune_left = 0, put(t, 0xfffd); /* cut short: this byte starts anew */
    }
    if (c == 0x1b) t->state = ESC;
    else if (c == '\r') t->cx = 0, t->wrap_next = false;
    else if (c == '\n' || c == 0x0b || c == 0x0c) line_feed(t);
    else if (c == '\b') {
        if (t->cx) t->cx--;
        t->wrap_next = false;
    } else if (c == '\t') {
        int to = (t->cx / 8 + 1) * 8;
        t->cx = to >= t->cols ? t->cols - 1 : to;
    } else if (c < 0x20 || c == 0x7f) return; /* the bell and the rest */
    else if (c < 0x80) put(t, c);
    else if ((c & 0xe0) == 0xc0) t->rune = c & 0x1f, t->rune_left = 1;
    else if ((c & 0xf0) == 0xe0) t->rune = c & 0x0f, t->rune_left = 2;
    else if ((c & 0xf8) == 0xf0) t->rune = c & 0x07, t->rune_left = 3;
    else put(t, 0xfffd);
}
void term_feed(term *t, const char *bytes, size_t n) {
    for (size_t i = 0; i < n; i++) byte(t, (unsigned char)bytes[i]);
}

/* ---- making and sizing ---- */
static term_cell *new_grid(int cols, int rows) {
    term_cell *g = malloc((size_t)cols * (size_t)rows * sizeof *g);
    for (int i = 0; g && i < cols * rows; i++) g[i] = (term_cell){' ', TERM_DEFAULT, TERM_DEFAULT, 0};
    return g;
}
term *term_new(int cols, int rows, term_reply_fn reply, void *ud) {
    term *t = calloc(1, sizeof *t);
    if (!t) return NULL;
    t->cols = cols < 2 ? 2 : cols, t->rows = rows < 1 ? 1 : rows, t->reply = reply, t->ud = ud;
    t->main = new_grid(t->cols, t->rows), t->alt = new_grid(t->cols, t->rows);
    if (!t->main || !t->alt) return term_free(t), NULL;
    reset(t);
    return t;
}
void term_free(term *t) {
    if (!t) return;
    for (int i = 0; i < t->old_len; i++) free(t->old[(t->old_first + i) % t->old_cap]);
    free(t->old), free(t->old_n), free(t->main), free(t->alt), free(t);
}
/* Another size: what is on the screen stays at its top left. A program that draws the whole screen is told the new size
 * and draws again; a shell just goes on below. */
void term_resize(term *t, int cols, int rows) {
    cols = cols < 2 ? 2 : cols, rows = rows < 1 ? 1 : rows;
    if (cols == t->cols && rows == t->rows) return;
    bool on_alt = t->grid == t->alt;
    int gone = !on_alt && t->cy >= rows ? t->cy - rows + 1 : 0; /* rows above the cursor that no longer fit */
    term_cell *m = new_grid(cols, rows), *a = new_grid(cols, rows);
    if (!m || !a) { free(m), free(a); return; }
    for (int y = 0; y < gone; y++) keep_old(t, t->main + (size_t)y * (size_t)t->cols);
    int keep_cols = cols < t->cols ? cols : t->cols;
    for (int y = 0; y < rows && y + gone < t->rows; y++) memcpy(m + (size_t)y * (size_t)cols, t->main + (size_t)(y + gone) * (size_t)t->cols, (size_t)keep_cols * sizeof *m);
    for (int y = 0; y < rows && y < t->rows; y++) memcpy(a + (size_t)y * (size_t)cols, t->alt + (size_t)y * (size_t)t->cols, (size_t)keep_cols * sizeof *a);
    free(t->main), free(t->alt);
    t->main = m, t->alt = a, t->grid = on_alt ? a : m, t->cols = cols, t->rows = rows;
    t->top = 0, t->bottom = rows - 1;
    go(t, t->cx, t->cy - gone);
    t->saved_x = t->saved_x >= cols ? cols - 1 : t->saved_x, t->saved_y = t->saved_y >= rows ? rows - 1 : t->saved_y;
}
const term_cell *term_line(const term *t, int line, int *n) {
    int old = t->grid == t->main ? t->old_len : 0;
    if (line < 0 || line >= old + t->rows) return *n = 0, NULL;
    if (line >= old) return *n = t->cols, row(t, line - old);
    int at = (t->old_first + line) % t->old_cap;
    return *n = t->old_n[at], t->old[at];
}
