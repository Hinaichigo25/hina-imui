/* terminal.c - im_terminal: runs a program and shows its screen, as a console window would. ui_term.c is the screen; here
 * is the program (through Windows' ConPTY), the keyboard, the mouse and the drawing. It is made of im_canvas and
 * im_canvas_keys, as an app's own would be. */
#include "widget.h"
#include "../ui_term.h"
#include <math.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct im_term {
    ui *u;
    im_term *next;             /* all of them, for ui_destroy */
    term *screen;
    /* the program */
    void *console;             /* the pseudo console. NULL: there is no program, only the screen (tests) */
    HANDLE to, from, process, reader, waiter;
    CRITICAL_SECTION lock;     /* around `got`, which the reading thread fills */
    char *got, *sent;          /* output not on the screen yet; without a program: what was typed, for tests */
    size_t ngot, cap_got, nsent;
    atomic_bool ended;
    DWORD code;
    /* the view */
    int back;                  /* how many lines up from the newest it shows */
    bool selected, selecting;
    bool news;                 /* the program wrote something im_term_news has not told yet */
    int from_line, from_col, to_line, to_col; /* the selection, lines as term_line counts them */
    float cw, ch;              /* a cell, in logical pixels */
};

/* ---- the program: Windows' ConPTY, found by name so that the library still loads where there is none ---- */
typedef HRESULT(WINAPI *create_fn)(COORD, HANDLE, HANDLE, DWORD, void **);
typedef HRESULT(WINAPI *resize_fn)(void *, COORD);
typedef void(WINAPI *close_fn)(void *);
static FARPROC conpty(const char *name) { return GetProcAddress(GetModuleHandleW(L"kernel32.dll"), name); }
static unsigned __stdcall reading(void *p) {
    im_term *t = p;
    char b[8192];
    DWORD n;
    while (ReadFile(t->from, b, sizeof b, &n, NULL) && n) {
        EnterCriticalSection(&t->lock);
        if (t->ngot + n > t->cap_got) {
            size_t cap = (t->ngot + n) * 2;
            char *g = realloc(t->got, cap);
            if (g) t->got = g, t->cap_got = cap;
        }
        if (t->ngot + n <= t->cap_got) memcpy(t->got + t->ngot, b, n), t->ngot += n;
        LeaveCriticalSection(&t->lock);
        im_wake(t->u);
    }
    return 0;
}
static void CALLBACK ended(void *p, BOOLEAN timed_out) {
    im_term *t = p;
    (void)timed_out;
    GetExitCodeProcess(t->process, &t->code);
    atomic_store(&t->ended, true);
    im_wake(t->u);
}
static void answer(void *ud, const char *bytes, size_t n) { /* the screen answers a question of the program's */
    im_term *t = ud;
    DWORD done;
    if (t->console) WriteFile(t->to, bytes, (DWORD)n, &done, NULL);
}
static im_term *term_open(ui *u, int cols, int rows) {
    im_term *t = calloc(1, sizeof *t);
    if (!t || !(t->screen = term_new(cols, rows, answer, t))) return free(t), NULL;
    InitializeCriticalSection(&t->lock);
    t->u = u, t->next = u->terms, u->terms = t;
    return t;
}
im_term *ui_term_open(ui *u, int cols, int rows) { return term_open(u, cols, rows); } /* for tests: a screen without a program */
void ui_term_feed(im_term *t, const char *bytes) { term_feed(t->screen, bytes, strlen(bytes)), t->news = t->u->dirty = true; }
const term *ui_term_screen(const im_term *t) { return t->screen; }
const char *ui_term_sent(im_term *t) { /* what went to the program since the last call */
    static char b[1024];
    size_t n = t->nsent < sizeof b - 1 ? t->nsent : sizeof b - 1;
    if (n) memcpy(b, t->sent, n);
    b[n] = 0, t->nsent = 0;
    return b;
}

im_term *im_term_start(ui *u, const char *command, const char *folder) {
    create_fn create = (create_fn)(void *)conpty("CreatePseudoConsole");
    WCHAR cmd[4096], dir[PATH_CAP], shell[PATH_CAP];
    HANDLE in_r = NULL, out_w = NULL;
    SIZE_T size = 0;
    STARTUPINFOEXW si = {.StartupInfo = {.cb = sizeof si, .dwFlags = STARTF_USESTDHANDLES}}; /* or it would get our own redirected ones */
    PROCESS_INFORMATION pi = {0};
    if (!create || (folder && !ui_wide(folder, dir, PATH_CAP))) return NULL;
    if (command && command[0]) {
        if (!ui_wide(command, cmd, 4096)) return NULL;
    } else {
        DWORD n = GetEnvironmentVariableW(L"COMSPEC", shell, PATH_CAP);
        wcscpy(cmd, n && n < PATH_CAP ? shell : L"cmd.exe");
    }
    im_term *t = term_open(u, 80, 24);
    if (!t) return NULL;
    bool ok = CreatePipe(&in_r, &t->to, NULL, 1 << 20) && CreatePipe(&t->from, &out_w, NULL, 0) &&
              SUCCEEDED(create((COORD){80, 24}, in_r, out_w, 0, &t->console));
    if (in_r) CloseHandle(in_r); /* the console has its own now */
    if (out_w) CloseHandle(out_w);
    InitializeProcThreadAttributeList(NULL, 1, 0, &size);
    ok = ok && (si.lpAttributeList = malloc(size)) && InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &size);
    ok = ok && UpdateProcThreadAttribute(si.lpAttributeList, 0, 0x00020016 /* PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE */, t->console, sizeof t->console, NULL, NULL);
    ok = ok && CreateProcessW(NULL, cmd, NULL, NULL, FALSE, EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT, NULL, folder ? dir : NULL, &si.StartupInfo, &pi);
    if (si.lpAttributeList) DeleteProcThreadAttributeList(si.lpAttributeList), free(si.lpAttributeList);
    if (!ok) return im_term_stop(t), NULL;
    CloseHandle(pi.hThread);
    t->process = pi.hProcess;
    t->reader = (HANDLE)_beginthreadex(NULL, 0, reading, t, 0, NULL);
    RegisterWaitForSingleObject(&t->waiter, t->process, ended, t, INFINITE, WT_EXECUTEONLYONCE);
    return t;
}
void im_term_stop(im_term *t) {
    if (!t) return;
    for (im_term **p = &t->u->terms; *p; p = &(*p)->next)
        if (*p == t) { *p = t->next; break; }
    if (t->waiter) UnregisterWaitEx(t->waiter, INVALID_HANDLE_VALUE); /* waits for `ended`, if it is running */
    if (t->process && WaitForSingleObject(t->process, 0) == WAIT_TIMEOUT) TerminateProcess(t->process, 1);
    if (t->to) CloseHandle(t->to);
    if (t->console) ((close_fn)(void *)conpty("ClosePseudoConsole"))(t->console); /* the reading thread goes on until this is done */
    if (t->reader) WaitForSingleObject(t->reader, 5000), CloseHandle(t->reader);
    if (t->from) CloseHandle(t->from);
    if (t->process) CloseHandle(t->process);
    DeleteCriticalSection(&t->lock);
    term_free(t->screen);
    free(t->got), free(t->sent), free(t);
}
/* Before each frame, for all of them: one that is not shown answers its program's questions too, and its output does not pile up. */
void ui_terms_read(ui *u) {
    for (im_term *t = u->terms; t; t = t->next) {
        EnterCriticalSection(&t->lock);
        if (t->ngot) term_feed(t->screen, t->got, t->ngot), t->ngot = 0, t->news = u->dirty = true;
        LeaveCriticalSection(&t->lock);
    }
}
void ui_terms_free(ui *u) {
    while (u->terms) im_term_stop(u->terms);
}
void im_term_send(im_term *t, const char *text) {
    size_t n = strlen(text);
    DWORD done;
    if (t->console) {
        if (!atomic_load(&t->ended)) WriteFile(t->to, text, (DWORD)n, &done, NULL);
        return;
    }
    char *s = realloc(t->sent, t->nsent + n + 1);
    if (s) memcpy(s + t->nsent, text, n), t->sent = s, t->nsent += n;
}
bool im_term_running(im_term *t, int *exit_code) {
    bool over = t->console && atomic_load(&t->ended);
    if (over && exit_code) *exit_code = (int)t->code;
    return !over;
}
const char *im_term_title(im_term *t) { return t->screen->title; }
bool im_term_news(im_term *t) {
    bool was = t->news;
    return t->news = false, was;
}

/* ---- the keyboard ---- */
static void key(im_term *t, int vk, int mods) {
    static const char *const fkeys[] = {"\x1bOP", "\x1bOQ", "\x1bOR", "\x1bOS", "\x1b[15~", "\x1b[17~", "\x1b[18~", "\x1b[19~", "\x1b[20~", "\x1b[21~", "\x1b[23~", "\x1b[24~"};
    const char *arrows = "DACB"; /* left, up, right, down */
    bool ctrl = mods & UI_CTRL, shift = mods & UI_SHIFT, alt = mods & UI_ALT;
    int with = 1 + (shift ? 1 : 0) + (alt ? 2 : 0) + (ctrl ? 4 : 0);
    char s[16] = "";
    if (vk >= VK_LEFT && vk <= VK_DOWN) {
        if (with > 1) snprintf(s, sizeof s, "\x1b[1;%d%c", with, arrows[vk - VK_LEFT]);
        else snprintf(s, sizeof s, t->screen->app_cursor ? "\x1bO%c" : "\x1b[%c", arrows[vk - VK_LEFT]);
    } else if (vk == VK_HOME || vk == VK_END) {
        if (with > 1) snprintf(s, sizeof s, "\x1b[1;%d%c", with, vk == VK_HOME ? 'H' : 'F');
        else snprintf(s, sizeof s, "\x1b[%c", vk == VK_HOME ? 'H' : 'F');
    } else if (vk == VK_INSERT || vk == VK_DELETE || vk == VK_PRIOR || vk == VK_NEXT) {
        int n = vk == VK_INSERT ? 2 : vk == VK_DELETE ? 3 : vk == VK_PRIOR ? 5 : 6;
        if (with > 1) snprintf(s, sizeof s, "\x1b[%d;%d~", n, with);
        else snprintf(s, sizeof s, "\x1b[%d~", n);
    } else if (vk >= VK_F1 && vk <= VK_F12) snprintf(s, sizeof s, "%s", fkeys[vk - VK_F1]);
    else if (vk == VK_RETURN) snprintf(s, sizeof s, alt || shift ? "\x1b\r" : "\r"); /* with Shift: a new line, where a plain Enter would send */
    else if (vk == VK_BACK) snprintf(s, sizeof s, ctrl ? "\x08" : "\x7f");
    else if (vk == VK_TAB) snprintf(s, sizeof s, shift ? "\x1b[Z" : "\t");
    else if (vk == VK_ESCAPE) snprintf(s, sizeof s, "\x1b");
    else if (ctrl && vk >= 'A' && vk <= 'Z') s[0] = (char)(vk - 'A' + 1); /* Ctrl+C is 3: the program's own to deal with */
    else if (ctrl && vk == VK_OEM_4) s[0] = 0x1b;
    else if (ctrl && vk == VK_OEM_5) s[0] = 0x1c;
    else if (ctrl && vk == VK_OEM_6) s[0] = 0x1d;
    else if (ctrl && vk == VK_SPACE) {
        DWORD done;
        if (t->console) WriteFile(t->to, "", 1, &done, NULL); /* a zero byte */
        return;
    } else return; /* letters come as text */
    im_term_send(t, s);
}

/* ---- selecting and the clipboard ---- */
static void ordered(const im_term *t, int *l0, int *c0, int *l1, int *c1) {
    bool swap = t->from_line > t->to_line || (t->from_line == t->to_line && t->from_col > t->to_col);
    *l0 = swap ? t->to_line : t->from_line, *c0 = swap ? t->to_col : t->from_col;
    *l1 = swap ? t->from_line : t->to_line, *c1 = swap ? t->from_col : t->to_col;
}
static bool in_selection(const im_term *t, int line, int col) {
    int l0, c0, l1, c1;
    if (!t->selected) return false;
    ordered(t, &l0, &c0, &l1, &c1);
    return (line > l0 || (line == l0 && col >= c0)) && (line < l1 || (line == l1 && col <= c1));
}
WCHAR *ui_term_selection(const im_term *t) { /* the selected text, lines without the room at their end. Caller frees */
    int l0, c0, l1, c1, n = 0;
    if (!t->selected) return NULL;
    ordered(t, &l0, &c0, &l1, &c1);
    WCHAR *out = malloc(((size_t)(l1 - l0 + 1) * ((size_t)t->screen->cols * 2 + 2) + 1) * sizeof *out);
    for (int line = l0; out && line <= l1; line++) {
        int cells, from = line == l0 ? c0 : 0, to = line == l1 ? c1 : t->screen->cols - 1, start = n;
        const term_cell *c = term_line(t->screen, line, &cells);
        for (int x = from; x <= to && x < cells; x++) {
            if (c[x].attr & TERM_REST) continue;
            if (c[x].ch >= 0x10000) out[n++] = (WCHAR)(0xd800 + ((c[x].ch - 0x10000) >> 10)), out[n++] = (WCHAR)(0xdc00 + ((c[x].ch - 0x10000) & 0x3ff));
            else out[n++] = (WCHAR)c[x].ch;
        }
        while (n > start && out[n - 1] == ' ') n--;
        if (line < l1) out[n++] = '\r', out[n++] = '\n';
    }
    if (out) out[n] = 0;
    return out;
}
static void copy(im_term *t) {
    WCHAR *s = ui_term_selection(t);
    if (s && s[0]) ui_to_clipboard(t->u, s, wcslen(s));
    free(s);
    t->selected = false, t->u->dirty = true;
}
void ui_term_paste(im_term *t, const WCHAR *s) { /* as if typed: lines end with Enter. A program that asked for it is told it was pasted */
    int n = WideCharToMultiByte(CP_UTF8, 0, s, -1, NULL, 0, NULL, NULL), k = 0;
    char *b = n > 1 ? malloc((size_t)n) : NULL;
    if (!b) return;
    WideCharToMultiByte(CP_UTF8, 0, s, -1, b, n, NULL, NULL);
    for (int i = 0; b[i]; i++) {
        if (b[i] == '\r' && b[i + 1] == '\n') continue;
        if (b[i] == 0x1b) continue; /* nothing pasted may look like a key */
        b[k++] = b[i] == '\n' ? '\r' : b[i];
    }
    b[k] = 0;
    if (t->screen->paste_marks) im_term_send(t, "\x1b[200~");
    im_term_send(t, b);
    if (t->screen->paste_marks) im_term_send(t, "\x1b[201~");
    free(b);
}
static void paste(im_term *t) {
    WCHAR *s = ui_from_clipboard(t->u);
    if (s) ui_term_paste(t, s);
    free(s);
}

/* ---- look ---- */
static ui_rgb color(ui *u, uint32_t c, ui_color otherwise) { return c == TERM_DEFAULT ? C(u, otherwise) : (ui_rgb)c; }
static int utf8(uint32_t c, char *o) {
    if (c < 0x80) return o[0] = (char)c, 1;
    if (c < 0x800) return o[0] = (char)(0xc0 | c >> 6), o[1] = (char)(0x80 | (c & 63)), 2;
    if (c < 0x10000) return o[0] = (char)(0xe0 | c >> 12), o[1] = (char)(0x80 | (c >> 6 & 63)), o[2] = (char)(0x80 | (c & 63)), 3;
    return o[0] = (char)(0xf0 | c >> 18), o[1] = (char)(0x80 | (c >> 12 & 63)), o[2] = (char)(0x80 | (c >> 6 & 63)), o[3] = (char)(0x80 | (c & 63)), 4;
}
static void draw(ui *u, ui_rect r, void *ud) {
    im_term *t = ud;
    const term *s = t->screen;
    int first = term_lines(s) - s->rows - t->back;
    float x0 = r.x + 4, y0 = r.y + 4;
    bool focused = u->focus && u->focus->ud == t && u->focus->keys;
    ui_fill(u, r, C(u, UI_field));
    for (int y = 0; y < s->rows; y++) {
        int cells, line = first + y;
        const term_cell *c = term_line(s, line, &cells);
        float top = y0 + (float)y * t->ch;
        for (int x = 0; x < cells;) { /* backgrounds, as far as they are the same */
            bool sel = in_selection(t, line, x), inv = (c[x].attr & TERM_INVERSE) != 0;
            uint32_t bg = inv ? c[x].fg : c[x].bg;
            int to = x + 1;
            while (to < cells && in_selection(t, line, to) == sel && ((c[to].attr & TERM_INVERSE) != 0) == inv && (inv ? c[to].fg : c[to].bg) == bg) to++;
            if (sel || inv || bg != TERM_DEFAULT)
                ui_fill(u, (ui_rect){x0 + (float)x * t->cw, top, (float)(to - x) * t->cw, t->ch}, sel ? C(u, UI_select) : color(u, bg, inv ? UI_text : UI_field));
            x = to;
        }
        for (int x = 0; x < cells;) { /* letters: plain ones in runs, the others one by one, so that each stays in its column */
            char b[512];
            int n = 0, from = x;
            bool sel = in_selection(t, line, x), inv = (c[x].attr & TERM_INVERSE) != 0, plain = c[x].ch < 0x80;
            uint32_t fg = inv ? c[x].bg : c[x].fg;
            uint8_t attr = c[x].attr;
            if (attr & TERM_REST || c[x].ch == ' ') { x++; continue; }
            do n += utf8(c[x].ch, b + n), x++;
            while (plain && x < cells && n < 500 && c[x].ch < 0x80 && c[x].attr == attr && (inv ? c[x].bg : c[x].fg) == fg && in_selection(t, line, x) == sel);
            b[n] = 0;
            ui_rgb ink = sel ? C(u, UI_select_text) : fg == TERM_DEFAULT ? C(u, inv ? UI_field : attr & TERM_BOLD ? UI_text_key : UI_text) : (ui_rgb)fg;
            ui_text(u, (ui_rect){x0 + (float)from * t->cw, top, (float)(x - from + 2) * t->cw, t->ch}, b, ink, UI_LEFT);
            if (attr & TERM_UNDER) ui_fill(u, (ui_rect){x0 + (float)from * t->cw, top + t->ch - 2, (float)(x - from) * t->cw, 1}, ink);
        }
    }
    if (s->cursor_on && !t->back && im_term_running(t, NULL)) {
        ui_rect k = {x0 + (float)s->cx * t->cw, y0 + (float)s->cy * t->ch, t->cw, t->ch};
        if (!focused) ui_frame(u, k, C(u, UI_text_dim));
        else if (u->caret_on) {
            char b[8];
            const term_cell *c = s->grid + (size_t)s->cy * (size_t)s->cols + s->cx;
            ui_fill(u, k, C(u, UI_text_key));
            b[utf8(c->ch, b)] = 0;
            if (c->ch != ' ') ui_text(u, (ui_rect){k.x, k.y, k.w * 2, k.h}, b, C(u, UI_field), UI_LEFT);
        }
    }
    int old = term_lines(s) - s->rows;
    if (old > 0) { /* how far back it is, at the right edge */
        float track = r.h - 6, h = fmaxf(16, track * (float)s->rows / (float)(old + s->rows));
        ui_fill(u, (ui_rect){r.x + r.w - 7, r.y + 3 + (track - h) * (1 - (float)t->back / (float)old), 4, h}, C(u, t->back ? UI_text_key : UI_edge));
    }
    ui_frame(u, r, C(u, focused ? UI_active : UI_edge));
}

/* ---- the widget ---- */
static void cell_at(const im_term *t, float x, float y, int *line, int *col) {
    const term *s = t->screen;
    int row = (int)floorf((y - 4) / t->ch), c = (int)floorf((x - 4) / t->cw);
    row = row < 0 ? 0 : row >= s->rows ? s->rows - 1 : row;
    *line = term_lines(s) - s->rows - t->back + row, *col = c < 0 ? 0 : c >= s->cols ? s->cols - 1 : c;
}
static bool word_cell(const term *s, int line, int col) {
    int n;
    const term_cell *c = term_line(s, line, &n);
    return col >= 0 && col < n && c[col].ch != ' ' && !strchr("\"'()[]{}<>|;,", (int)(c[col].ch < 128 ? c[col].ch : 'a'));
}
void im_terminal(ui *u, im_pos pos, float w, float h, im_term *t) {
    im_mouse m;
    im_keys k;
    bool mouse = im_canvas(u, pos, w, h, draw, t, &m), keys = im_canvas_keys(u, &k);
    ui_w *n = u->im.last;
    term *s = t->screen;
    ui_rect r = ui_w_rect(n);
    n->cursor = UI_IBEAM;
    /* as many cells as fit */
    t->cw = ui_text_width(u, "0000000000000000000000000000000000000000") / 40, t->ch = floorf(u->th.font_size * 1.45f + 0.5f);
    int cols = (int)((r.w - 14) / fmaxf(1, t->cw)), rows = (int)((r.h - 8) / fmaxf(1, t->ch));
    cols = cols < 2 ? 2 : cols > 500 ? 500 : cols, rows = rows < 1 ? 1 : rows > 200 ? 200 : rows;
    if (cols != s->cols || rows != s->rows) {
        term_resize(s, cols, rows);
        if (t->console) ((resize_fn)(void *)conpty("ResizePseudoConsole"))(t->console, (COORD){(SHORT)cols, (SHORT)rows});
        t->selected = false, u->dirty = true;
    }
    int old = term_lines(s) - s->rows;
    t->back = t->back > old ? old : t->back;
    if (keys && k.text) im_term_send(t, k.text), t->back = 0, t->selected = false;
    else if (keys) {
        bool ctrl = k.mods & UI_CTRL, shift = k.mods & UI_SHIFT;
        if ((ctrl && shift && k.key == 'C') || (ctrl && k.key == 'C' && t->selected) || (ctrl && k.key == VK_INSERT)) copy(t);
        else if ((ctrl && k.key == 'V') || (shift && k.key == VK_INSERT)) paste(t), t->back = 0;
        else if (shift && (k.key == VK_PRIOR || k.key == VK_NEXT)) t->back = (int)clampd(t->back + (k.key == VK_PRIOR ? s->rows - 1 : 1 - s->rows), 0, old);
        else if (k.key != VK_SHIFT && k.key != VK_CONTROL && k.key != VK_MENU) key(t, k.key, k.mods), t->back = 0;
        u->dirty = true;
    }
    if (mouse && m.wheel != 0) t->back = (int)clampd(t->back + (int)(m.wheel * 3), 0, old), u->dirty = true;
    if (mouse && m.pressed) cell_at(t, m.x, m.y, &t->from_line, &t->from_col), t->to_line = t->from_line, t->to_col = t->from_col, t->selected = false, t->selecting = true;
    if (mouse && m.double_click) { /* the word */
        cell_at(t, m.x, m.y, &t->from_line, &t->from_col), t->to_line = t->from_line, t->to_col = t->from_col, t->selecting = false;
        if ((t->selected = word_cell(s, t->from_line, t->from_col))) {
            while (word_cell(s, t->from_line, t->from_col - 1)) t->from_col--;
            while (word_cell(s, t->to_line, t->to_col + 1)) t->to_col++;
        }
    }
    if (m.held && t->selecting) {
        int line, col;
        cell_at(t, m.x, m.y, &line, &col);
        if (line != t->to_line || col != t->to_col) t->to_line = line, t->to_col = col, t->selected = true, u->dirty = true;
    } else t->selecting = false;
    if (mouse && m.right) { /* as in a console window: copies what is selected, or else pastes */
        if (t->selected) copy(t);
        else paste(t);
    }
}
