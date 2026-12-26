/* ui_win.c - the OS window: messages, scaling, Japanese input, and drawing to the screen or a PNG. */
#include "ui_int.h"
#include <dwmapi.h>
#include <imm.h>
#include <math.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windowsx.h>

static D2D1_RENDER_TARGET_PROPERTIES target_props(void) {
    D2D1_RENDER_TARGET_PROPERTIES p;
    memset(&p, 0, sizeof p);
    p.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    p.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    p.dpiX = p.dpiY = 96; /* one Direct2D unit is one device pixel; ui.scale does the rest */
    return p;
}

static bool make_target(ui *u, bool vsync) {
    RECT r;
    GetClientRect(u->hwnd, &r);
    D2D1_RENDER_TARGET_PROPERTIES p = target_props();
    D2D1_HWND_RENDER_TARGET_PROPERTIES h;
    memset(&h, 0, sizeof h);
    p.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
    h.hwnd = u->hwnd;
    h.pixelSize.width = (UINT32)r.right, h.pixelSize.height = (UINT32)r.bottom;
    h.presentOptions = vsync ? D2D1_PRESENT_OPTIONS_NONE : D2D1_PRESENT_OPTIONS_IMMEDIATELY;
    return SUCCEEDED(d2_CreateHwndRenderTarget(u->d2d, &p, &h, &u->hrt));
}
static void drop_target(ui *u) {
    if (!u->hrt) return;
    ui_pictures_drop(u, u->hrt);
    IUnknown_Release((IUnknown *)u->hrt);
    u->hrt = NULL;
}
static ULONGLONG drawn; /* when the window was last painted */
static void paint(ui *u) {
    drawn = GetTickCount64();
    if (!u->hrt && !make_target(u, true)) return;
    ui_frame_now(u);
    u->dirty = false;
    d2_BeginDraw((ID2D1RenderTarget *)u->hrt);
    ui_paint(u, (ID2D1RenderTarget *)u->hrt);
    /* the graphics device can vanish (driver update, remote desktop): start again with a new one */
    if (d2_EndDraw((ID2D1RenderTarget *)u->hrt, NULL, NULL) == (HRESULT)D2DERR_RECREATE_TARGET) drop_target(u), u->dirty = true;
}

static int mods(void) {
    return (GetKeyState(VK_SHIFT) < 0 ? UI_SHIFT : 0) | (GetKeyState(VK_CONTROL) < 0 ? UI_CTRL : 0) | (GetKeyState(VK_MENU) < 0 ? UI_ALT : 0);
}
static void fit(ui *u, HWND h) {
    RECT r;
    GetClientRect(h, &r);
    ui_resize(u, (float)r.right / u->scale, (float)r.bottom / u->scale);
    if (!u->full_now && !u->maximized && !IsIconic(h)) u->normal_w = u->w, u->normal_h = u->h;
}
/* Fullscreen covers the whole screen, also when the window was maximized, and has no edges to pull. */
static void go_full(ui *u, HWND h, bool on) {
    const UINT keep = SWP_NOOWNERZORDER | SWP_FRAMECHANGED;
    float w = u->normal_w, t = u->normal_h;
    if (on) {
        MONITORINFO mi = {.cbSize = sizeof mi};
        RECT *r = &mi.rcMonitor;
        GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
        u->before.length = sizeof u->before;
        GetWindowPlacement(h, &u->before);
        u->style = GetWindowLongPtrW(h, GWL_STYLE);
        u->full_now = true;
        SetWindowLongPtrW(h, GWL_STYLE, (u->style & ~(LONG_PTR)(WS_OVERLAPPEDWINDOW | WS_MAXIMIZE)) | (LONG_PTR)WS_POPUP);
        SetWindowPos(h, HWND_TOP, r->left, r->top, r->right - r->left, r->bottom - r->top, keep);
    } else {
        bool zoomed = u->before.showCmd == SW_SHOWMAXIMIZED;
        u->full_now = false;
        SetWindowLongPtrW(h, GWL_STYLE, u->style & ~(LONG_PTR)WS_MAXIMIZE); /* the placement maximizes it again */
        SetWindowPlacement(h, &u->before);
        SetWindowPos(h, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | keep);
        if (!zoomed) fit(u, h);
        if (zoomed) u->normal_w = w, u->normal_h = t;
    }
}
static bool place_now(const ui *u, ui_place *p) {
    WINDOWPLACEMENT n = {.length = sizeof n};
    if (u->full_now) n = u->before;
    else if (!GetWindowPlacement(u->hwnd, &n)) return false;
    const RECT *r = &n.rcNormalPosition;
    *p = (ui_place){r->left, r->top, (float)(r->right - r->left) / u->scale, (float)(r->bottom - r->top) / u->scale, ui_is_maximized(u)};
    return true;
}
bool ui_get_place(const ui *u, ui_place *p) {
    if (!u->placing && u->hwnd && IsWindow(u->hwnd)) return place_now(u, p);
    if (u->place.w > 0) *p = u->place;
    return u->place.w > 0;
}
void ui_set_place(ui *u, const ui_place *p) {
    if (!(p->w > 0 && p->h > 0)) return; /* nothing was saved yet */
    u->place = *p, u->placing = true, u->resize = false;
    u->place.w = fminf(fmaxf(p->w, u->min_w), 16384), u->place.h = fminf(fmaxf(p->h, u->min_h), 16384);
    u->normal_w = u->place.w, u->normal_h = u->place.h;
    if (!u->hwnd) ui_resize(u, u->normal_w, u->normal_h);
}
static void put_place(ui *u, HWND h) {
    const ui_place p = u->place;
    bool shown = IsWindowVisible(h);
    float scale;
    u->placing = false;
    do { /* again if that brought it to a monitor with another scaling */
        WINDOWPLACEMENT n = {.length = sizeof n};
        if (!GetWindowPlacement(h, &n)) return;
        scale = u->scale;
        int w = (int)(p.w * scale + 0.5f), t = (int)(p.h * scale + 0.5f);
        RECT *r = &n.rcNormalPosition, bar = {p.x + 40, p.y, p.x + w - 40, p.y + 30}; /* enough of the title to take hold of */
        if (MonitorFromRect(&bar, MONITOR_DEFAULTTONULL)) r->left = p.x, r->top = p.y;
        r->right = r->left + w, r->bottom = r->top + t;
        n.flags = 0, n.showCmd = !shown ? SW_HIDE : p.maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
        SetWindowPlacement(h, &n);
    } while (u->scale != scale && !(shown && p.maximized));
    u->normal_w = p.w, u->normal_h = p.h;
    u->start_max = !shown && p.maximized;
}
/* What the app asked for during its frame function happens here, after it: these calls send the window messages of their own. */
static void ime_follow(ui *u);
static void follow_app(ui *u) {
    HWND h = u->hwnd;
    if (!h || u->im.busy || !IsWindow(h)) return;
    if (u->retitle) {
        WCHAR t[1024] = {0};
        MultiByteToWideChar(CP_UTF8, 0, u->taskbar[0] ? u->taskbar : u->title, -1, t, 1023);
        SetWindowTextW(h, t);
        u->retitle = false;
    }
    if (u->im.drops && !u->accepts) DragAcceptFiles(h, TRUE), u->accepts = true;
    if (u->placing && !u->full_now && !IsIconic(h)) put_place(u, h);
    if (u->full != u->full_now) go_full(u, h, u->full);
    if (u->resize && !u->full_now && !IsZoomed(h) && !IsIconic(h)) {
        u->resize = false;
        SetWindowPos(h, NULL, 0, 0, (int)(u->normal_w * u->scale + 0.5f), (int)(u->normal_h * u->scale + 0.5f), SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    ui_later_run(u);
    ui_ask_run(u);
    ui_shell_follow(u);
    ime_follow(u); /* the frame may have moved the focus */
}
static void dropped(ui *u, HDROP d) {
    UINT n = DragQueryFileW(d, 0xffffffff, NULL, 0), got = 0;
    POINT at = {0, 0};
    char **all = calloc(n ? n : 1, sizeof *all);
    for (UINT i = 0; all && i < n; i++) {
        UINT len = DragQueryFileW(d, i, NULL, 0) + 1;
        WCHAR *w = calloc(len, sizeof *w);
        if (w && (all[got] = malloc((size_t)len * 3)) && DragQueryFileW(d, i, w, len) &&
            WideCharToMultiByte(CP_UTF8, 0, w, -1, all[got], (int)len * 3, NULL, NULL)) got++;
        else free(all[got]), all[got] = NULL;
        free(w);
    }
    DragQueryPoint(d, &at);
    DragFinish(d);
    ui_mouse_move(u, (float)at.x / u->scale, (float)at.y / u->scale);
    if (got) ui_drop(u, (const char *const *)all, (int)got);
    for (UINT i = 0; i < got; i++) free(all[i]);
    free(all);
}

/* ---- Japanese and other IMEs ---- */
static void ime_place(ui *u) { /* puts the candidate list under the caret */
    ui_w *w = u->focus;
    HIMC c = ui_types(w) ? ImmGetContext(u->hwnd) : NULL;
    if (!c) return;
    ui_rect r = ui_caret_rect(u, w);
    POINT at = {(LONG)(r.x * u->scale), (LONG)((r.y + r.h + 2) * u->scale)};
    CANDIDATEFORM cf = {0, CFS_CANDIDATEPOS, at, {0, 0, 0, 0}};
    COMPOSITIONFORM co = {CFS_POINT, at, {0, 0, 0, 0}};
    ImmSetCandidateWindow(c, &cf);
    ImmSetCompositionWindow(c, &co);
    ImmReleaseContext(u->hwnd, c);
}
static WCHAR *ime_string(HIMC c, DWORD what) {
    LONG n = ImmGetCompositionStringW(c, what, NULL, 0);
    if (n < 0) return NULL;
    WCHAR *s = calloc((size_t)n / sizeof(WCHAR) + 1, sizeof *s);
    if (s && n) ImmGetCompositionStringW(c, what, s, (DWORD)n);
    return s;
}
static void ime_text(ui *u, LPARAM lp) {
    HIMC c = ImmGetContext(u->hwnd);
    if (!c) return;
    WCHAR *done = lp & GCS_RESULTSTR ? ime_string(c, GCS_RESULTSTR) : NULL;
    if (done) ui_compose(u, L"", 0), ui_type(u, done);
    WCHAR *now = lp & GCS_COMPSTR ? ime_string(c, GCS_COMPSTR) : NULL;
    if (now) ui_compose(u, now, (int)(ImmGetCompositionStringW(c, GCS_CURSORPOS, NULL, 0) & 0xffff));
    free(done);
    free(now);
    ImmReleaseContext(u->hwnd, c);
    ime_place(u);
}

static HIMC saved_ime;
static bool ime_on = true;
static void ime_follow(ui *u) { /* the IME is only switched on inside text boxes */
    bool want = ui_types(u->focus) || (u->focus && u->focus->keys);
    if (want == ime_on) return;
    if (want) ImmAssociateContext(u->hwnd, saved_ime);
    else saved_ime = ImmAssociateContext(u->hwnd, NULL);
    ime_on = want;
}

static void show_cursor(const ui *u) {
    static const LPCSTR id[] = {IDC_ARROW, IDC_IBEAM, IDC_SIZEWE, IDC_SIZENS, IDC_SIZENWSE, IDC_SIZENESW, IDC_SIZEALL, IDC_HAND, IDC_CROSS};
    SetCursor(LoadCursorW(NULL, (LPCWSTR)id[ui_cursor(u)]));
}

/* Real time since the last tick, so a timer and a running animation never count the same moment twice. */
static LARGE_INTEGER ticked;
static double seconds_of(LARGE_INTEGER t) {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return (double)t.QuadPart / (double)f.QuadPart;
}
static double since_tick(LARGE_INTEGER *now) {
    QueryPerformanceCounter(now);
    return ticked.QuadPart ? seconds_of((LARGE_INTEGER){.QuadPart = now->QuadPart - ticked.QuadPart}) : 0;
}
static void tick_now(ui *u) {
    LARGE_INTEGER now;
    double s = since_tick(&now);
    ticked = now;
    /* what moves should not jump after the app was busy, but what waits really waited that long */
    ui_tick(u, s > 0.1 && (u->animate || u->capture || ui_list_moving(u)) ? 0.1 : s);
}
/* Sets the timer for when ui_tick next has something to do: never, most of the time. A timer and not only the sleep in ui_run,
 * because it also works while Windows runs a loop of its own, such as for resizing or a system dialog. */
static bool alarm_on;
static double alarm_at; /* in seconds_of's clock, 0 once it went off */
static void set_alarm(const ui *u) {
    LARGE_INTEGER now;
    double s = u->dirty && !IsIconic(u->hwnd) ? 0.05 : ui_next_tick(u), past = since_tick(&now);
    if (s < 0) {
        if (alarm_on) KillTimer(u->hwnd, 1);
        alarm_on = false, alarm_at = 0;
        return;
    }
    if (!alarm_on && past > 0.1) ticked = now, past = 0; /* in a loop of Windows, where sleep_now does not do it: the wait begins now */
    s = fmax(s - past, 0.01);
    double f = seconds_of(now), at = f + s;
    if (alarm_at > 0 && alarm_at <= at + 0.002) return; /* soon enough. Setting it at every message would keep it from going off */
    SetTimer(u->hwnd, 1, (UINT)fmin(ceil(s * 1000), USER_TIMER_MAXIMUM), NULL);
    alarm_on = true, alarm_at = at;
}

/* Windows says when something in the folders of the theme, the layout and the icons changes, so that nobody has to keep looking. */
static HANDLE folders[3];
static int folder_count(void) {
    int n = 0;
    while (n < 3 && folders[n]) n++;
    return n;
}
static void folders_close(void) {
    for (int i = 0; i < 3; i++) {
        if (folders[i]) FindCloseChangeNotification(folders[i]);
        folders[i] = NULL;
    }
}
static void folders_watch(const ui *u) {
    static char seen[3][PATH_CAP];
    const char *now[3] = {u->wtheme.path, u->wlayout.path, u->wicons.path};
    bool same = true;
    for (int i = 0; i < 3; i++) same &= !ui_copy(seen[i], PATH_CAP, now[i]);
    if (same && folder_count()) return;
    folders_close();
    for (int i = 0, n = 0; i < 3; i++) {
        char dir[PATH_CAP];
        WCHAR w[PATH_CAP];
        snprintf(dir, sizeof dir, "%s", now[i]);
        char *a = strrchr(dir, '/'), *b = strrchr(dir, '\\'), *end = a > b ? a : b;
        if (i < 2 && end) *end = 0; /* the first two are files */
        else if (i < 2) snprintf(dir, sizeof dir, "%s", *dir ? "." : "");
        if (!*dir || !ui_wide(dir, w, PATH_CAP)) continue;
        HANDLE h = FindFirstChangeNotificationW(w, FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_SIZE);
        if (h != INVALID_HANDLE_VALUE) folders[n++] = h;
    }
}
/* Sleeps until there is a message. */
static void sleep_now(ui *u) {
    int n = folder_count();
    DWORD got = MsgWaitForMultipleObjectsEx((DWORD)n, folders, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    tick_now(u); /* whatever this message starts to wait for has not slept */
    if (got >= (DWORD)n) return;
    u->look_t = 1, FindNextChangeNotification(folders[got]); /* for a while: an editor may write in several steps */
    set_alarm(u);
}

static LRESULT handle(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    ui *u = (ui *)GetWindowLongPtrW(h, GWLP_USERDATA);
    static WCHAR high;
    static DWORD last;
    static POINT at;
    static int clicks;
    float x = (float)GET_X_LPARAM(lp) / u->scale, y = (float)GET_Y_LPARAM(lp) / u->scale;
    switch (m) {
    case WM_PAINT:
        ValidateRect(h, NULL);
        paint(u);
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED) return 0;
        if (u->hrt) {
            D2D1_SIZE_U s = {LOWORD(lp), HIWORD(lp)};
            if (FAILED(d2_Resize(u->hrt, &s))) drop_target(u);
        }
        u->maximized = wp == SIZE_MAXIMIZED;
        fit(u, h);
        paint(u);
        return 0;
    case WM_DPICHANGED: {
        const RECT *r = (const RECT *)lp;
        u->scale = (float)LOWORD(wp) / 96;
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        fit(u, h);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        ((MINMAXINFO *)lp)->ptMinTrackSize = (POINT){(LONG)(u->min_w * u->scale), (LONG)(u->min_h * u->scale)};
        return 0;
    }
    /* The window keeps its normal style, so Win+arrows, edge snapping and animations work,
     * but our drawing covers all of it: the frame, title bar and buttons are ours. */
    case WM_NCCALCSIZE:
        if (!wp) break;
        if (!u->full_now && IsZoomed(h)) { /* Windows makes maximized windows a frame too big: use the area without the taskbar */
            MONITORINFO mi = {.cbSize = sizeof mi};
            GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi);
            if (EqualRect(&mi.rcWork, &mi.rcMonitor)) mi.rcWork.bottom--; /* leaves a hidden taskbar reachable */
            ((NCCALCSIZE_PARAMS *)lp)->rgrc[0] = mi.rcWork;
        }
        return 0;
    case WM_NCHITTEST: {
        POINT c = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(h, &c);
        int e = ui_frame_hit(u, (float)c.x / u->scale, (float)c.y / u->scale);
        static const int ht[] = {HTCLIENT, HTLEFT, HTRIGHT, HTCLIENT, HTTOP, HTTOPLEFT, HTTOPRIGHT, HTCLIENT, HTBOTTOM, HTBOTTOMLEFT, HTBOTTOMRIGHT};
        return e == UI_CAPTION ? HTCAPTION : ht[e];
    }
    case WM_NCACTIVATE: /* -1: do not draw the standard frame */
        u->focused = wp != 0, u->dirty = true;
        return DefWindowProcW(h, m, wp, -1);
    case WM_MOUSEMOVE: {
        TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        ui_set_mods(u, mods());
        ui_mouse_move(u, x, y);
        show_cursor(u);
        return 0;
    }
    case WM_MOUSELEAVE:
        if (!u->capture && !u->drag && !u->panning) ui_mouse_move(u, -1000, -1000);
        return 0;
    case WM_LBUTTONDOWN: {
        if (u->panning) return 0; /* the left button waits for the other one */
        DWORD now = (DWORD)GetMessageTime();
        bool close_by = abs(GET_X_LPARAM(lp) - at.x) <= GetSystemMetrics(SM_CXDOUBLECLK) && abs(GET_Y_LPARAM(lp) - at.y) <= GetSystemMetrics(SM_CYDOUBLECLK);
        clicks = close_by && now - last <= GetDoubleClickTime() ? clicks % 3 + 1 : 1;
        last = now, at = (POINT){GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        SetCapture(h);
        ui_mouse_down(u, x, y, clicks, mods());
        ime_follow(u);
        show_cursor(u);
        return 0;
    }
    case WM_LBUTTONUP:
        if (u->panning) return 0;
        ui_set_mods(u, mods());
        ui_mouse_up(u, x, y);
        show_cursor(u);
        ReleaseCapture(); /* last: it sends WM_CAPTURECHANGED at once, which cancels a click still in progress */
        switch (ui_command(u)) {
        case UI_MINIMIZE: ShowWindow(h, SW_MINIMIZE); break;
        case UI_MAXIMIZE: ShowWindow(h, IsZoomed(h) ? SW_RESTORE : SW_MAXIMIZE); break;
        case UI_CLOSE: PostMessageW(h, WM_CLOSE, 0, 0); break;
        }
        return 0;
    case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        ui_set_mods(u, mods());
        if (m == WM_MBUTTONDOWN) ui_mouse_middle(u, x, y);
        if (u->panning) return 0; /* the other one is down already */
        ui_pan_start(u, x, y, m == WM_MBUTTONDOWN);
        if (u->panning) SetCapture(h);
        return 0;
    case WM_RBUTTONUP: case WM_MBUTTONUP: {
        bool was = u->panning, moved;
        ui_set_mods(u, mods());
        moved = ui_pan_end(u, x, y, m == WM_MBUTTONUP);
        if (was && !u->panning) ReleaseCapture();
        if (m == WM_RBUTTONUP && !moved && !u->panning) ui_mouse_right(u, x, y);
        show_cursor(u);
        ime_follow(u);
        return 0;
    }
    case WM_CLOSE:
        if (ui_close(u)) break;
        if (!u->quit && IsIconic(h)) ShowWindow(h, SW_RESTORE); /* closed from the taskbar: show what the app asks */
        return 0;
    case WM_CAPTURECHANGED:
        if ((HWND)lp != h) u->capture = u->pan = NULL, u->panning = u->pan_moved = false, u->hover_t = 0, u->press = 0, u->pop_drag = -1, ui_drag_end(u);
        return 0;
    case WM_MOUSEWHEEL: {
        POINT c = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)}; /* of the screen, unlike the other mouse messages */
        ScreenToClient(h, &c);
        ui_set_mods(u, mods());
        ui_mouse_move(u, (float)c.x / u->scale, (float)c.y / u->scale);
        ui_wheel(u, (float)GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA);
        return 0;
    }
    case WM_DROPFILES: dropped(u, (HDROP)wp); return 0;
    case WM_SYSKEYDOWN: case WM_KEYDOWN: {
        if (wp == VK_PROCESSKEY) return 0; /* the IME took it */
        MSG typed;
        u->im.key_taken = false;
        /* A canvas that takes the keyboard gets what types as text only: the letter is on its way as a WM_CHAR. */
        if (m == WM_KEYDOWN && u->focus && u->focus->keys && !u->open && !u->drop && !u->over &&
            PeekMessageW(&typed, h, WM_CHAR, WM_CHAR, PM_NOREMOVE) && typed.wParam >= 32 && typed.wParam != 127)
            return 0;
        bool used = ui_key(u, (int)wp, mods() | (lp & (1 << 30) ? UI_REPEAT : 0));
        if (u->im.key_taken) /* a shortcut does not also type its letter, say into a text box it just opened */
            while (PeekMessageW(&typed, h, m == WM_KEYDOWN ? WM_CHAR : WM_SYSCHAR, m == WM_KEYDOWN ? WM_DEADCHAR : WM_SYSDEADCHAR, PM_REMOVE)) {}
        ime_follow(u);
        if (m == WM_SYSKEYDOWN && !used && wp != VK_F10) break;
        return 0;
    }
    case WM_CHAR: {
        WCHAR c = (WCHAR)wp, s[3] = {c, 0, 0};
        if (IS_HIGH_SURROGATE(c)) return high = c, 0;
        if (IS_LOW_SURROGATE(c)) s[0] = high, s[1] = c;
        if (c >= 32 && c != 127 && !(u->open || (u->drop && !ui_types(u->drop)))) ui_type(u, s);
        return 0;
    }
    case WM_IME_SETCONTEXT: /* we draw the unfinished text ourselves */
        lp &= ~(LPARAM)ISC_SHOWUICOMPOSITIONWINDOW;
        break;
    case WM_IME_STARTCOMPOSITION: ime_place(u); return 0;
    case WM_IME_COMPOSITION: ime_text(u, lp); return 0;
    case WM_IME_ENDCOMPOSITION: ui_compose(u, L"", 0); return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) != HTCLIENT) break;
        show_cursor(u);
        return TRUE;
    case WM_TIMER: /* see set_alarm, which follows */
        alarm_at = 0;
        tick_now(u);
        if (u->dirty && GetTickCount64() - drawn > 30) InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_DESTROY:
        ui_shell_close(u);
        if (!u->placing) place_now(u, &u->place);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    ui *u = (ui *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!u) return DefWindowProcW(h, m, wp, lp);
    LRESULT r;
    if (!ui_shell_proc(u, h, m, wp, lp, &r)) r = handle(h, m, wp, lp);
    if (m != WM_DESTROY && m != WM_NCDESTROY && u->hwnd == h && !u->im.busy) set_alarm(u);
    return r;
}

/* The first icon in the exe's resources, which Explorer shows for it too. */
static BOOL CALLBACK first_icon(HMODULE m, LPCWSTR type, LPWSTR name, LONG_PTR out) {
    (void)type;
    for (int i = 0; i < 2; i++) {
        int s = GetSystemMetrics(i ? SM_CXICON : SM_CXSMICON);
        ((HICON *)out)[i] = (HICON)LoadImageW(m, name, IMAGE_ICON, s, s, LR_SHARED);
    }
    return FALSE;
}
static bool open_window(ui *u) {
    /* both fail harmlessly when already set */
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSEXW wc = {.cbSize = sizeof wc, .lpfnWndProc = proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"HinaImui"};
    HICON own[2] = {NULL, NULL}; /* small, big */
    EnumResourceNamesW(wc.hInstance, (LPCWSTR)RT_GROUP_ICON, first_icon, (LONG_PTR)own);
    wc.hIconSm = own[0], wc.hIcon = own[1] ? own[1] : LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    RegisterClassExW(&wc);
    u->hwnd = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, NULL, NULL, wc.hInstance, NULL);
    if (!u->hwnd) return false;
    atomic_store(&u->im.wnd, u->hwnd);
    ui_copy_window(u->hwnd);
    UINT dpi = GetDpiForWindow(u->hwnd);
    u->scale = (float)dpi / 96;
    DWORD square = 1, none = 0xFFFFFFFE;
    DwmSetWindowAttribute(u->hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE: do not round */, &square, sizeof square);
    DwmSetWindowAttribute(u->hwnd, 34 /* DWMWA_BORDER_COLOR: none, we draw ours */, &none, sizeof none);
    SetWindowLongPtrW(u->hwnd, GWLP_USERDATA, (LONG_PTR)u);
    SetWindowPos(u->hwnd, NULL, 0, 0, (int)(u->normal_w * u->scale + 0.5f), (int)(u->normal_h * u->scale + 0.5f),
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    u->quit = u->full_now = u->resize = u->accepts = false, u->retitle = true;
    fit(u, u->hwnd);
    return true;
}
enum { STILL, ANIMATED, SCROLLING };
static int moving(const ui *u) {
    if (IsIconic(u->hwnd) || (u->hrt && d2_CheckWindowState(u->hrt) & D2D1_WINDOW_STATE_OCCLUDED)) return STILL;
    if (ui_list_moving(u)) return SCROLLING;
    return u->animate || atomic_load(&u->im.wake) ? ANIMATED : STILL;
}

int ui_run(ui *u) {
    if (!open_window(u)) return 1;
    ime_follow(u);
    bool hidden = ui_shell_hidden(u); /* the first frame said so: not even for a moment */
    follow_app(u);
    if (u->start_max && u->full_now) u->before.showCmd = SW_SHOWMAXIMIZED; /* for when fullscreen ends */
    if (!hidden) ShowWindow(u->hwnd, u->start_max && !u->full_now ? SW_SHOWMAXIMIZED : SW_SHOWDEFAULT);
    if (!hidden || u->full_now) u->start_max = false; /* else for when it is shown */
    tick_now(u);
    MSG m = {0};
    while (m.message != WM_QUIT) {
        int how = moving(u);
        if (how == STILL) { /* idle: sleep until something happens, or until the timer */
            folders_watch(u);
            set_alarm(u);
            if (!PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
                sleep_now(u);
                continue;
            }
            if (m.message == WM_QUIT) break;
            tick_now(u); /* the time before this message: what it starts begins to wait now */
            TranslateMessage(&m);
            DispatchMessageW(&m);
        } else {
            /* scrolling follows the screen's own rate, 144 Hz or more; about 60 a second is plenty for the rest */
            ULONGLONG since = GetTickCount64() - drawn;
            if (how == ANIMATED && since < 15) MsgWaitForMultipleObjects(0, NULL, FALSE, (DWORD)(15 - since), QS_ALLINPUT);
            if (how == SCROLLING || GetTickCount64() - drawn >= 15) paint(u);
            while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
                if (m.message == WM_QUIT) break;
                TranslateMessage(&m);
                DispatchMessageW(&m);
            }
            tick_now(u);
        }
        follow_app(u);
        /* not while animating: the next step paints anyway, and a WM_PAINT would draw everything twice */
        if (u->dirty && u->hwnd && moving(u) == STILL) InvalidateRect(u->hwnd, NULL, FALSE);
    }
    atomic_store(&u->im.wnd, NULL);
    ui_copy_window(NULL);
    ui_jobs_end(u); /* before the app frees what they work on */
    folders_close();
    drop_target(u);
    u->hwnd = NULL;
    return 0;
}

bool ui_bench(ui *u, int n, double *avg, double *worst) {
    if (!open_window(u)) return false;
    ShowWindow(u->hwnd, SW_SHOWNOACTIVATE);
    drop_target(u);
    if (!make_target(u, false)) return false;
    ui_w *list = NULL;
    for (int i = 0; i < u->npanels; i++)
        for (ui_w *w = u->panels[i]->first; w; w = w->next)
            if (w->kind == &ui_kind_list && (!list || w->rows > list->rows)) list = w;
    if (!list) return false;
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    double sum = 0, top = 0;
    MSG m;
    for (int i = -20; i < n; i++) { /* the first frames warm the glyph caches */
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        list->scroll = list->scroll_to = fmod((i + 20) * 137.0, (double)ui_list_max(list));
        QueryPerformanceCounter(&a);
        paint(u);
        QueryPerformanceCounter(&b);
        double ms = (double)(b.QuadPart - a.QuadPart) * 1000 / (double)f.QuadPart;
        if (i >= 0) sum += ms, top = ms > top ? ms : top;
    }
    *avg = sum / n, *worst = top;
    drop_target(u);
    atomic_store(&u->im.wnd, NULL);
    SetWindowLongPtrW(u->hwnd, GWLP_USERDATA, 0);
    DestroyWindow(u->hwnd);
    u->hwnd = NULL;
    return true;
}

bool ui_shot(ui *u, const char *path, int W, int H, float scale) {
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    IWICImagingFactory *wf = NULL;
    IWICBitmap *bm = NULL;
    IWICStream *st = NULL;
    IWICBitmapEncoder *en = NULL;
    IWICBitmapFrameEncode *fr = NULL;
    ID2D1RenderTarget *rt = NULL;
    WCHAR wp[PATH_CAP] = {0};
    if (path) ui_wide(path, wp, PATH_CAP);
    D2D1_RENDER_TARGET_PROPERTIES p = target_props();
    float old = u->scale;
    bool ok = false;
    u->scale = scale;
    ui_resize(u, (float)W / scale, (float)H / scale);
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&wf)) &&
        SUCCEEDED(IWICImagingFactory_CreateBitmap(wf, (UINT)W, (UINT)H, &GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bm)) &&
        SUCCEEDED(d2_CreateWicBitmapRenderTarget(u->d2d, bm, &p, &rt))) {
        ui_tick(u, 0);
        ui_frame_now(u);
        d2_BeginDraw(rt);
        ui_paint(u, rt);
        ok = SUCCEEDED(d2_EndDraw(rt, NULL, NULL));
        if (path) ok = ok && SUCCEEDED(IWICImagingFactory_CreateStream(wf, &st)) &&
             SUCCEEDED(IWICStream_InitializeFromFilename(st, wp, GENERIC_WRITE)) &&
             SUCCEEDED(IWICImagingFactory_CreateEncoder(wf, &GUID_ContainerFormatPng, NULL, &en)) &&
             SUCCEEDED(IWICBitmapEncoder_Initialize(en, (IStream *)st, WICBitmapEncoderNoCache)) &&
             SUCCEEDED(IWICBitmapEncoder_CreateNewFrame(en, &fr, NULL)) && SUCCEEDED(IWICBitmapFrameEncode_Initialize(fr, NULL)) &&
             SUCCEEDED(IWICBitmapFrameEncode_WriteSource(fr, (IWICBitmapSource *)bm, NULL)) && SUCCEEDED(IWICBitmapFrameEncode_Commit(fr)) &&
             SUCCEEDED(IWICBitmapEncoder_Commit(en));
    }
    if (fr) IWICBitmapFrameEncode_Release(fr);
    if (en) IWICBitmapEncoder_Release(en);
    if (st) IWICStream_Release(st);
    if (rt) ui_pictures_drop(u, rt), IUnknown_Release((IUnknown *)rt);
    if (bm) IWICBitmap_Release(bm);
    if (wf) IWICImagingFactory_Release(wf);
    if (SUCCEEDED(co)) CoUninitialize();
    u->scale = old;
    return ok;
}
