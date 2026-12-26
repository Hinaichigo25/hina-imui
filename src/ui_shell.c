/* ui_shell.c - what an app does outside its window: an icon beside the clock with a menu, notifications, one running copy,
 * starting with Windows, and opening links. ui_win.c calls in here from its window procedure and after each frame. */
#include "ui_int.h"
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TRAY_MSG (WM_APP + 71)
#define COPY_MAGIC 0x48494d55u /* "HIMU": a text from a second copy */
struct ui_shell {
    ui_menu menu;              /* the im_item calls after im_tray */
    char tip[128], tip_shown[128];
    unsigned seen;             /* the frame that called im_tray */
    bool icon;                 /* the icon is there */
    bool note;                 /* a notification is up: it needs the icon, also in an app without im_tray */
    bool note_new;
    WCHAR note_title[64], note_text[256];
    int show;                  /* im_window_show: 1 show, -1 hide, 0 as it is */
    UINT taskbar_made;         /* Explorer started again: the icon is gone */
};
static struct ui_shell *shell(ui *u) {
    if (!u->shell && !(u->shell = calloc(1, sizeof *u->shell))) abort();
    return u->shell;
}
void ui_shell_free(ui *u) {
    free(u->shell);
    u->shell = NULL;
}

/* ---- the icon beside the clock ---- */
void im_tray(ui *u, const char *tip) {
    struct ui_shell *s = shell(u);
    s->seen = u->im.serial, s->menu.popup = true, s->menu.n = 0;
    ui_copy(s->tip, sizeof s->tip, tip ? tip : "");
    u->im.menu = &s->menu, u->im.in = 0;
}
bool im_tray_clicked(ui *u) { return ui_told(u, "tray", NULL); }
bool ui_shell_hidden(const ui *u) { return u->shell && u->shell->show < 0; }
static void front(ui *u, HWND h) {
    if (u->start_max && !IsWindowVisible(h)) ShowWindow(h, SW_SHOWMAXIMIZED); /* it began hidden, and ui_set_place wants it so */
    u->start_max = false;
    ui_window_front(h);
}
void im_window_show(ui *u, bool show) { shell(u)->show = show ? 1 : -1; }
void im_notify(ui *u, const char *title, const char *text) {
    struct ui_shell *s = shell(u);
    MultiByteToWideChar(CP_UTF8, 0, title ? title : "", -1, s->note_title, 63), s->note_title[63] = 0;
    MultiByteToWideChar(CP_UTF8, 0, text ? text : "", -1, s->note_text, 255), s->note_text[255] = 0;
    s->note_new = true;
}
bool im_notify_clicked(ui *u) { return ui_told(u, "notify", NULL); }

/* The menu as Windows shows it: ids are the item's place + 1. Sliders have no place in it. */
HMENU ui_tray_menu(ui *u) {
    const ui_menu *m = &shell(u)->menu;
    HMENU top = CreatePopupMenu(), subs[MENU_MAX + 1] = {0};
    for (int i = 0; top && i < m->n; i++) {
        const menu_item *it = &m->it[i];
        HMENU to = it->in ? subs[it->in] : top;
        WCHAR t[160] = L"";
        if (!to || it->kind == MI_SLIDER) continue;
        MultiByteToWideChar(CP_UTF8, 0, it->text, -1, t, 159);
        if (it->kind == MI_LINE) AppendMenuW(to, MF_SEPARATOR, 0, NULL);
        else if (it->kind == MI_SUB && (subs[i + 1] = CreatePopupMenu())) AppendMenuW(to, MF_POPUP | (it->off ? MF_GRAYED : 0), (UINT_PTR)subs[i + 1], t);
        else if (it->kind == MI_ITEM) AppendMenuW(to, MF_STRING | (it->off ? MF_GRAYED : 0) | (it->box && it->on ? MF_CHECKED : 0), (UINT_PTR)i + 1, t);
    }
    return top;
}
void ui_tray_pick(ui *u, int id) { /* the item with this id was picked */
    struct ui_shell *s = shell(u);
    if (id > 0 && id <= s->menu.n && !s->menu.it[id - 1].off) ui_event(u, EV_ITEM, &s->menu.it[id - 1]);
}
static void tray_menu(ui *u, HWND h) {
    struct ui_shell *s = shell(u);
    HMENU m = s->menu.n ? ui_tray_menu(u) : NULL;
    POINT at;
    if (!m) return;
    GetCursorPos(&at);
    SetForegroundWindow(h); /* or a click elsewhere would not close it */
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, at.x, at.y, 0, h, NULL);
    PostMessageW(h, WM_NULL, 0, 0);
    DestroyMenu(m);
    ui_tray_pick(u, id);
}
static void icon_data(const ui *u, NOTIFYICONDATAW *d) {
    HICON icon = (HICON)GetClassLongPtrW(u->hwnd, GCLP_HICONSM);
    *d = (NOTIFYICONDATAW){.cbSize = sizeof *d, .hWnd = u->hwnd, .uID = 1, .uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP, .uCallbackMessage = TRAY_MSG};
    d->hIcon = icon ? icon : (HICON)GetClassLongPtrW(u->hwnd, GCLP_HICON);
    MultiByteToWideChar(CP_UTF8, 0, u->shell->tip, -1, d->szTip, 127);
}
/* After each frame: makes the icon, the notification and the window what the app asked for. */
void ui_shell_follow(ui *u) {
    struct ui_shell *s = u->shell;
    NOTIFYICONDATAW d;
    if (!s || !u->hwnd) return;
    bool wanted = s->seen == u->im.serial || s->note || s->note_new;
    if (!s->taskbar_made) s->taskbar_made = RegisterWindowMessageW(L"TaskbarCreated");
    if (wanted && !s->icon) {
        icon_data(u, &d);
        s->icon = Shell_NotifyIconW(NIM_ADD, &d);
        ui_copy(s->tip_shown, sizeof s->tip_shown, s->tip);
    } else if (!wanted && s->icon) {
        icon_data(u, &d);
        Shell_NotifyIconW(NIM_DELETE, &d);
        s->icon = false;
    } else if (s->icon && strcmp(s->tip, s->tip_shown)) {
        icon_data(u, &d);
        Shell_NotifyIconW(NIM_MODIFY, &d);
        ui_copy(s->tip_shown, sizeof s->tip_shown, s->tip);
    }
    if (s->note_new && s->icon) {
        icon_data(u, &d);
        d.uFlags |= NIF_INFO, d.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
        d.hBalloonIcon = (HICON)GetClassLongPtrW(u->hwnd, GCLP_HICON);
        wcscpy(d.szInfoTitle, s->note_title), wcscpy(d.szInfo, s->note_text);
        s->note = Shell_NotifyIconW(NIM_MODIFY, &d);
    }
    s->note_new = false;
    if (s->show < 0) ShowWindow(u->hwnd, SW_HIDE);
    if (s->show > 0) front(u, u->hwnd);
    s->show = 0;
}
void ui_window_front(HWND h) {
    if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    else if (!IsWindowVisible(h)) ShowWindow(h, SW_SHOW);
    SetForegroundWindow(h);
}
void ui_shell_close(ui *u) { /* the window is going */
    NOTIFYICONDATAW d;
    if (!u->shell || !u->shell->icon) return;
    icon_data(u, &d);
    Shell_NotifyIconW(NIM_DELETE, &d);
    u->shell->icon = u->shell->note = false;
}
/* From the window procedure. True: it was ours, and *out is the answer. */
bool ui_shell_proc(ui *u, HWND h, UINT m, WPARAM wp, LPARAM lp, LRESULT *out) {
    struct ui_shell *s = u->shell;
    (void)wp;
    *out = 0;
    if (m == WM_COPYDATA) {
        const COPYDATASTRUCT *c = (const COPYDATASTRUCT *)lp;
        char text[4096];
        if (!c || c->dwData != COPY_MAGIC) return false;
        if (u->quit) return true; /* not taken: we are closing, and the other copy goes on when we are gone */
        size_t n = c->cbData < sizeof text ? c->cbData : sizeof text - 1;
        if (n) memcpy(text, c->lpData, n);
        text[n] = 0;
        front(u, h);
        ui_tell(u, "second start", text);
        return *out = 1, true;
    }
    if (!s) return false;
    if (s->taskbar_made && m == s->taskbar_made) return s->icon = false, u->dirty = true, true; /* ui_shell_follow puts it back */
    if (m != TRAY_MSG) return false;
    switch (LOWORD(lp)) {
    case WM_LBUTTONUP: ui_tell(u, "tray", NULL); break;
    case WM_RBUTTONUP: case WM_CONTEXTMENU: tray_menu(u, h); break;
    case NIN_BALLOONUSERCLICK: s->note = false, ui_tell(u, "notify", NULL); break;
    case NIN_BALLOONTIMEOUT: case NIN_BALLOONHIDE: s->note = false, u->dirty = true; break;
    }
    return true;
}

/* ---- one running copy: the first holds a name, and says in shared memory which window is its own ---- */
static HANDLE copy_mutex, copy_map;
static UINT64 *copy_window;
static bool copy_answered;
static bool copy_names(const char *name, WCHAR *mutex, WCHAR *map, int cap) {
    WCHAR wide[128];
    if (!name || !ui_wide(name, wide, 128)) return false;
    for (WCHAR *c = wide; *c; c++)
        if (*c == '\\') *c = '/'; /* a \ would name another place */
    swprintf(mutex, (size_t)cap, L"Local\\hina-imui.%ls", wide);
    swprintf(map, (size_t)cap, L"Local\\hina-imui.%ls.window", wide);
    return true;
}
void ui_copy_window(HWND h) { /* ui_run says which window, and NULL when it is gone */
    if (copy_window) *copy_window = (UINT64)(UINT_PTR)h;
}
bool ui_only_copy_wait(const char *name, const char *hand_over, int wait_ms) {
    WCHAR mutex[200], map[200];
    if (!copy_names(name, mutex, map, 200)) return true;
    HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(UINT64), map);
    UINT64 *w = m ? MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(UINT64)) : NULL;
    ULONGLONG since = GetTickCount64();
    copy_answered = false;
    for (;;) { /* until the first one takes it, or is gone. Without a window it is still starting, or closing */
        HANDLE held = CreateMutexW(NULL, FALSE, mutex);
        if (!held || GetLastError() != ERROR_ALREADY_EXISTS) { /* cannot tell: better two copies than none */
            if (w) *w = 0; /* one that crashed left its window there */
            return copy_mutex = held, copy_map = m, copy_window = w, true;
        }
        CloseHandle(held); /* or the name would stay for as long as we wait for it to go */
        HWND to = w ? (HWND)(UINT_PTR)*w : NULL;
        if (to && IsWindow(to)) {
            const char *text = hand_over ? hand_over : "";
            COPYDATASTRUCT c = {.dwData = COPY_MAGIC, .cbData = (DWORD)strlen(text) + 1, .lpData = (void *)(UINT_PTR)text};
            DWORD_PTR answer = 0, pid = 0;
            GetWindowThreadProcessId(to, (DWORD *)&pid);
            AllowSetForegroundWindow((DWORD)pid);
            bool heard = SendMessageTimeoutW(to, WM_COPYDATA, 0, (LPARAM)&c, SMTO_ABORTIFHUNG, 3000, &answer) != 0;
            copy_answered = heard && answer;
            if (copy_answered || (!heard && IsWindow(to))) break; /* it hangs. Not asked again: it may still get to the first message */
        }
        if (GetTickCount64() - since >= (ULONGLONG)wait_ms) break;
        Sleep(50);
    }
    if (w) UnmapViewOfFile(w);
    if (m) CloseHandle(m);
    return false;
}
bool ui_only_copy(const char *name, const char *hand_over) { return copy_mutex || ui_only_copy_wait(name, hand_over, 30000); } /* asked twice: it already holds the name */
bool ui_only_copy_answered(void) { return copy_answered; }
void ui_only_copy_end(void) { /* for tests: lets go of the name */
    if (copy_window) UnmapViewOfFile(copy_window);
    if (copy_map) CloseHandle(copy_map);
    if (copy_mutex) CloseHandle(copy_mutex);
    copy_window = NULL, copy_map = copy_mutex = NULL;
}
bool im_second_start(ui *u, const char **handed) { return ui_told(u, "second start", handed); }

/* ---- starting with Windows: a line in the user's own Run key ---- */
#define RUN_KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"
static bool own_command(const char *args, WCHAR *out, int cap) { /* "C:\path\app.exe" args */
    WCHAR exe[PATH_CAP], wargs[512] = L"";
    DWORD n = GetModuleFileNameW(NULL, exe, PATH_CAP);
    if (!n || n >= PATH_CAP || (args && !ui_wide(args, wargs, 512))) return false;
    return swprintf(out, (size_t)cap, wargs[0] ? L"\"%ls\" %ls" : L"\"%ls\"", exe, wargs) > 0;
}
bool ui_autostart_in(const WCHAR *key, const char *name, const char *args, bool on) {
    WCHAR wname[128], cmd[PATH_CAP + 600];
    HKEY k;
    if (!ui_wide(name, wname, 128) || !own_command(args, cmd, PATH_CAP + 600)) return false;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key, 0, NULL, 0, KEY_SET_VALUE, NULL, &k, NULL) != ERROR_SUCCESS) return false;
    LSTATUS r = on ? RegSetValueExW(k, wname, 0, REG_SZ, (const BYTE *)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(WCHAR))) : RegDeleteValueW(k, wname);
    RegCloseKey(k);
    return r == ERROR_SUCCESS || (!on && r == ERROR_FILE_NOT_FOUND);
}
bool ui_autostarts_in(const WCHAR *key, const char *name) { /* there is such a line, and it starts this program */
    WCHAR wname[128], cmd[PATH_CAP + 600], is[PATH_CAP + 600] = L"";
    DWORD size = sizeof is - sizeof(WCHAR);
    if (!ui_wide(name, wname, 128) || !own_command(NULL, cmd, PATH_CAP + 600)) return false;
    if (RegGetValueW(HKEY_CURRENT_USER, key, wname, RRF_RT_REG_SZ, NULL, is, &size) != ERROR_SUCCESS) return false;
    return !_wcsnicmp(is, cmd, wcslen(cmd));
}
bool ui_autostart(const char *name, const char *args, bool on) { return ui_autostart_in(RUN_KEY, name, args, on); }
bool ui_autostarts(const char *name) { return ui_autostarts_in(RUN_KEY, name); }

/* ---- links: only what a browser or mail program opens, never a file or a program ---- */
bool ui_url_ok(const char *url) {
    static const char *const starts[] = {"https://", "http://", "mailto:"};
    for (int i = 0; url && i < 3; i++)
        if (!_strnicmp(url, starts[i], strlen(starts[i])) && url[strlen(starts[i])]) return true;
    return false;
}
bool ui_open_url(const char *url) {
    WCHAR wide[2048];
    if (!ui_url_ok(url) || !ui_wide(url, wide, 2048)) return false;
    return (INT_PTR)ShellExecuteW(NULL, L"open", wide, NULL, NULL, SW_SHOWNORMAL) > 32;
}
