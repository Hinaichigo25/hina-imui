/* ui_win.c - the OS window: messages, scaling, Japanese input, and drawing to the screen or a PNG. */
#include "ui_int.h"
#include <dwmapi.h>
#include <imm.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wincodec.h>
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
    return SUCCEEDED(ID2D1Factory_CreateHwndRenderTarget(u->d2d, &p, &h, &u->hrt));
}
static void drop_target(ui *u) {
    if (u->hrt) ID2D1HwndRenderTarget_Release(u->hrt);
    u->hrt = NULL;
}
static ULONGLONG drawn; /* when the window was last painted */
static void paint(ui *u) {
    drawn = GetTickCount64();
    if (!u->hrt && !make_target(u, true)) return;
    ui_frame_now(u);
    u->dirty = false;
    ID2D1HwndRenderTarget_BeginDraw(u->hrt);
    ui_paint(u, (ID2D1RenderTarget *)u->hrt);
    /* the graphics device can vanish (driver update, remote desktop): start again with a new one */
    if (ID2D1HwndRenderTarget_EndDraw(u->hrt, NULL, NULL) == (HRESULT)D2DERR_RECREATE_TARGET) drop_target(u), u->dirty = true;
}

static int mods(void) {
    return (GetKeyState(VK_SHIFT) < 0 ? UI_SHIFT : 0) | (GetKeyState(VK_CONTROL) < 0 ? UI_CTRL : 0);
}
static void fit(ui *u, HWND h) {
    RECT r;
    GetClientRect(h, &r);
    ui_resize(u, (float)r.right / u->scale, (float)r.bottom / u->scale);
}

/* ---- Japanese and other IMEs ---- */
static void ime_place(ui *u) { /* puts the candidate list under the caret */
    ui_w *w = u->focus;
    HIMC c = w && w->type == W_TEXT ? ImmGetContext(u->hwnd) : NULL;
    if (!c) return;
    ui_rect r = ui_w_rect(w);
    float x = r.x + 6 - w->view_x + ui_caret_x(u, w, w->caret);
    POINT at = {(LONG)(x * u->scale), (LONG)((r.y + r.h) * u->scale)};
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
    bool want = u->focus && u->focus->type == W_TEXT;
    if (want == ime_on) return;
    if (want) ImmAssociateContext(u->hwnd, saved_ime);
    else saved_ime = ImmAssociateContext(u->hwnd, NULL);
    ime_on = want;
}

static void show_cursor(const ui *u) {
    static const LPCSTR id[] = {IDC_ARROW, IDC_IBEAM, IDC_SIZEWE, IDC_SIZENS, IDC_SIZENWSE, IDC_SIZENESW};
    SetCursor(LoadCursorW(NULL, (LPCWSTR)id[ui_cursor(u)]));
}

/* Real time since the last tick, so a timer and a running animation never count the same moment twice. */
static void tick_now(ui *u) {
    static LARGE_INTEGER last;
    LARGE_INTEGER f, now;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&now);
    double s = last.QuadPart ? (double)(now.QuadPart - last.QuadPart) / (double)f.QuadPart : 0;
    last = now;
    ui_tick(u, s < 0.1 ? s : 0.1);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    ui *u = (ui *)GetWindowLongPtrW(h, GWLP_USERDATA);
    static WCHAR high;
    static DWORD last;
    static POINT at;
    static int clicks;
    if (!u) return DefWindowProcW(h, m, wp, lp);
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
            if (FAILED(ID2D1HwndRenderTarget_Resize(u->hrt, &s))) drop_target(u);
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
        if (IsZoomed(h)) { /* Windows makes maximized windows a frame too big: use the area without the taskbar */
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
        ui_mouse_move(u, x, y);
        show_cursor(u);
        return 0;
    }
    case WM_MOUSELEAVE:
        if (!u->capture && !u->drag) ui_mouse_move(u, -1000, -1000);
        return 0;
    case WM_LBUTTONDOWN: {
        DWORD now = (DWORD)GetMessageTime();
        bool close_by = abs(GET_X_LPARAM(lp) - at.x) <= GetSystemMetrics(SM_CXDOUBLECLK) && abs(GET_Y_LPARAM(lp) - at.y) <= GetSystemMetrics(SM_CYDOUBLECLK);
        clicks = close_by && now - last <= GetDoubleClickTime() ? clicks % 3 + 1 : 1;
        last = now, at = (POINT){GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        SetCapture(h);
        ui_mouse_down(u, x, y, clicks, mods());
        ime_follow(u);
        return 0;
    }
    case WM_LBUTTONUP:
        ui_mouse_up(u, x, y);
        ReleaseCapture(); /* last: it sends WM_CAPTURECHANGED at once, which cancels a click still in progress */
        switch (ui_command(u)) {
        case UI_MINIMIZE: ShowWindow(h, SW_MINIMIZE); break;
        case UI_MAXIMIZE: ShowWindow(h, IsZoomed(h) ? SW_RESTORE : SW_MAXIMIZE); break;
        case UI_CLOSE: PostMessageW(h, WM_CLOSE, 0, 0); break;
        }
        return 0;
    case WM_RBUTTONUP:
        ui_mouse_right(u, x, y);
        ime_follow(u);
        return 0;
    case WM_CAPTURECHANGED:
        if ((HWND)lp != h) u->capture = NULL, u->press = 0, u->pop_drag = -1, ui_drag_end(u);
        return 0;
    case WM_MOUSEWHEEL:
        ui_wheel(u, (float)GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA);
        return 0;
    case WM_SYSKEYDOWN:
        if (wp != VK_F10) break;
        ui_key(u, VK_F10, mods());
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_PROCESSKEY) return 0; /* the IME took it */
        ui_key(u, (int)wp, mods());
        ime_follow(u);
        return 0;
    case WM_CHAR: {
        WCHAR c = (WCHAR)wp, s[3] = {c, 0, 0};
        if (IS_HIGH_SURROGATE(c)) return high = c, 0;
        if (IS_LOW_SURROGATE(c)) s[0] = high, s[1] = c;
        if (c >= 32 && c != 127 && !(u->open || u->drop)) ui_type(u, s);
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
    case WM_TIMER: /* also keeps animation alive while Windows runs its own resize loop */
        tick_now(u);
        if (u->dirty && GetTickCount64() - drawn > 30) InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

static bool open_window(ui *u) {
    /* both fail harmlessly when already set */
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSEXW wc = {.cbSize = sizeof wc, .lpfnWndProc = proc, .hInstance = GetModuleHandleW(NULL), .lpszClassName = L"HinaImui"};
    wc.hIcon = LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
    RegisterClassExW(&wc);
    WCHAR t[128] = {0};
    MultiByteToWideChar(CP_UTF8, 0, u->title, -1, t, 127);
    u->hwnd = CreateWindowExW(0, wc.lpszClassName, t, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 800, 600, NULL, NULL, wc.hInstance, NULL);
    if (!u->hwnd) return false;
    atomic_store(&u->im.wnd, u->hwnd);
    UINT dpi = GetDpiForWindow(u->hwnd);
    u->scale = (float)dpi / 96;
    DWORD square = 1, none = 0xFFFFFFFE;
    DwmSetWindowAttribute(u->hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE: do not round */, &square, sizeof square);
    DwmSetWindowAttribute(u->hwnd, 34 /* DWMWA_BORDER_COLOR: none, we draw ours */, &none, sizeof none);
    SetWindowLongPtrW(u->hwnd, GWLP_USERDATA, (LONG_PTR)u);
    SetWindowPos(u->hwnd, NULL, 0, 0, (int)(u->base_w * u->scale), (int)(u->base_h * u->scale),
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    fit(u, u->hwnd);
    return true;
}
enum { STILL, ANIMATED, SCROLLING };
static int moving(const ui *u) {
    if (IsIconic(u->hwnd) || (u->hrt && ID2D1HwndRenderTarget_CheckWindowState(u->hrt) & D2D1_WINDOW_STATE_OCCLUDED)) return STILL;
    for (int i = 0; i < u->npanels; i++)
        for (const ui_w *w = u->panels[i]->first; w; w = w->next)
            if (w->type == W_LIST && w->scroll != w->scroll_to) return SCROLLING;
    return u->animate || atomic_load(&u->im.wake) ? ANIMATED : STILL;
}

int ui_run(ui *u) {
    if (!open_window(u)) return 1;
    ime_follow(u);
    ShowWindow(u->hwnd, SW_SHOWDEFAULT);
    SetTimer(u->hwnd, 1, 50, NULL);
    MSG m = {0};
    while (m.message != WM_QUIT) {
        int how = moving(u);
        if (how == STILL) { /* idle: sleep until something happens */
            if (GetMessageW(&m, NULL, 0, 0) <= 0) break;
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
        /* not while animating: the next step paints anyway, and a WM_PAINT would draw everything twice */
        if (u->dirty && u->hwnd && moving(u) == STILL) InvalidateRect(u->hwnd, NULL, FALSE);
    }
    atomic_store(&u->im.wnd, NULL);
    ui_jobs_end(u); /* before the app frees what they work on */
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
            if (w->type == W_LIST && (!list || w->rows > list->rows)) list = w;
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
    ui_wide(path, wp, PATH_CAP);
    D2D1_RENDER_TARGET_PROPERTIES p = target_props();
    float old = u->scale;
    bool ok = false;
    u->scale = scale;
    ui_resize(u, (float)W / scale, (float)H / scale);
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&wf)) &&
        SUCCEEDED(IWICImagingFactory_CreateBitmap(wf, (UINT)W, (UINT)H, &GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bm)) &&
        SUCCEEDED(ID2D1Factory_CreateWicBitmapRenderTarget(u->d2d, bm, &p, &rt))) {
        ui_tick(u, 0);
        ui_frame_now(u);
        ID2D1RenderTarget_BeginDraw(rt);
        ui_paint(u, rt);
        ok = SUCCEEDED(ID2D1RenderTarget_EndDraw(rt, NULL, NULL)) && SUCCEEDED(IWICImagingFactory_CreateStream(wf, &st)) &&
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
    if (rt) ID2D1RenderTarget_Release(rt);
    if (bm) IWICBitmap_Release(bm);
    if (wf) IWICImagingFactory_Release(wf);
    if (SUCCEEDED(co)) CoUninitialize();
    u->scale = old;
    return ok;
}
