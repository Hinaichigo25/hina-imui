/* ui_dialog.c - Windows' own dialogs for choosing a file or folder, and the clipboard. */
#include "ui_int.h"
#include <stdlib.h>
#include <string.h>
#define COBJMACROS
#include <shobjidl.h>

static WCHAR *widen(const char *s) { /* caller frees; NULL for NULL */
    int n = s ? MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0) : 0;
    WCHAR *w = n > 0 ? malloc((size_t)n * sizeof *w) : NULL;
    if (w) MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

/* ---- the clipboard ---- */
bool ui_to_clipboard(ui *u, const WCHAR *s, size_t n) {
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, (n + 1) * sizeof *s); /* first: if this fails, what is there stays */
    WCHAR *d = h ? GlobalLock(h) : NULL;
    bool ok = false;
    if (d) {
        memcpy(d, s, n * sizeof *d);
        d[n] = 0;
        GlobalUnlock(h);
        bool open = OpenClipboard(u->hwnd);
        for (int i = 0; !open && i < 5; i++) Sleep(10), open = OpenClipboard(u->hwnd); /* clipboard tools hold it for a moment after each change */
        if (open) {
            EmptyClipboard();
            ok = SetClipboardData(CF_UNICODETEXT, h) != NULL; /* then it is Windows' */
            CloseClipboard();
        }
    }
    if (h && !ok) GlobalFree(h);
    return ok;
}
WCHAR *ui_from_clipboard(ui *u) {
    if (!OpenClipboard(u->hwnd)) return NULL;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    const WCHAR *s = h ? GlobalLock(h) : NULL;
    WCHAR *c = s ? _wcsdup(s) : NULL;
    if (s) GlobalUnlock(h);
    CloseClipboard();
    return c;
}
bool im_copy_text(ui *u, const char *text) {
    WCHAR *w = widen(text);
    bool ok = w && ui_to_clipboard(u, w, wcslen(w));
    free(w);
    return ok;
}

/* ---- choosing a file or folder ---- */
struct ui_ask { bool folder; WCHAR *title, *start, *kinds; char id[1]; };

static void ask_free(ui_ask *a) {
    if (a) free(a->title), free(a->start), free(a->kinds), free(a);
}
void ui_ask_free(ui *u) { ask_free(u->im.ask), u->im.ask = NULL; }

static void ask(ui *u, bool folder, const char *id, const char *title, const char *start, const char *kinds) {
    if (u->im.ask || u->im.asking) return; /* one at a time */
    ui_ask *a = calloc(1, sizeof *a + strlen(id));
    if (!a) return;
    strcpy(a->id, id);
    a->folder = folder, a->title = widen(title), a->kinds = widen(kinds);
    a->start = start && start[0] ? widen(start) : NULL;
    u->im.ask = a, u->dirty = true;
}
void im_pick_file(ui *u, const char *id, const char *title, const char *start, const char *kinds) { ask(u, false, id, title, start, kinds); }
void im_pick_folder(ui *u, const char *id, const char *title, const char *start) { ask(u, true, id, title, start, NULL); }
const char *im_picked(ui *u, const char *id) {
    struct im *m = &u->im;
    if (m->kind != EV_PICK || m->pick_taken || strcmp(id, m->what)) return NULL;
    m->pick_taken = true;
    return m->picked;
}
void ui_picked(ui *u, const char *id, const char *path) {
    u->im.picked = path, u->im.pick_taken = false;
    ui_event(u, EV_PICK, id);
    u->im.picked = NULL;
}

int ui_kinds(WCHAR *s, WCHAR **out, int max) {
    int n = 0;
    while (s && *s && n < max) {
        WCHAR *spec = wcschr(s, L'|');
        if (!spec) break;
        *spec++ = 0;
        WCHAR *next = wcschr(spec, L'|');
        if (next) *next++ = 0;
        out[n * 2] = s, out[n++ * 2 + 1] = spec;
        s = next;
    }
    return n;
}

/* The path, which the caller frees, or NULL: the user closed it. */
static char *choose(HWND owner, const ui_ask *a) {
    IFileOpenDialog *d = NULL;
    IShellItem *at = NULL, *got = NULL;
    WCHAR *path = NULL, *from = NULL;
    char *result = NULL;
    DWORD opt = 0;
    enum { KINDS = 16 };
    WCHAR *cut[KINDS * 2];
    COMDLG_FILTERSPEC kinds[KINDS];
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); /* fails if the app chose another way: then that has to do */
    if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&d))) {
        IFileOpenDialog_GetOptions(d, &opt);
        IFileOpenDialog_SetOptions(d, opt | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | (a->folder ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
        int n = a->folder ? 0 : ui_kinds(a->kinds, cut, KINDS);
        for (int i = 0; i < n; i++) kinds[i].pszName = cut[i * 2], kinds[i].pszSpec = cut[i * 2 + 1];
        if (n) IFileOpenDialog_SetFileTypes(d, (UINT)n, kinds);
        if (a->title) IFileOpenDialog_SetTitle(d, a->title);
        DWORD need = a->start ? GetFullPathNameW(a->start, 0, NULL, NULL) : 0; /* Windows wants all of it, and only \ */
        if (need && (from = malloc(need * sizeof *from)) && GetFullPathNameW(a->start, need, from, NULL) &&
            SUCCEEDED(SHCreateItemFromParsingName(from, NULL, &IID_IShellItem, (void **)&at))) IFileOpenDialog_SetFolder(d, at);
        if (SUCCEEDED(IFileOpenDialog_Show(d, owner)) && SUCCEEDED(IFileOpenDialog_GetResult(d, &got)) &&
            SUCCEEDED(IShellItem_GetDisplayName(got, SIGDN_FILESYSPATH, &path))) {
            int len = WideCharToMultiByte(CP_UTF8, 0, path, -1, NULL, 0, NULL, NULL);
            if (len > 0 && (result = malloc((size_t)len))) WideCharToMultiByte(CP_UTF8, 0, path, -1, result, len, NULL, NULL);
        }
        CoTaskMemFree(path);
        if (got) IShellItem_Release(got);
        if (at) IShellItem_Release(at);
        IFileOpenDialog_Release(d);
    }
    free(from);
    if (SUCCEEDED(co)) CoUninitialize();
    return result;
}

void ui_ask_run(ui *u) {
    ui_ask *a = u->im.ask;
    if (!a || u->im.busy || u->im.asking) return;
    u->im.ask = NULL;
    u->im.asking = true; /* the window still paints and runs frames behind the dialog */
    char *path = choose(u->hwnd, a);
    u->im.asking = false;
    if (path) ui_picked(u, a->id, path);
    free(path);
    ask_free(a);
    u->dirty = true;
}
