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
enum { ASK_FILE, ASK_FILES, ASK_FOLDER, ASK_SAVE };
struct ui_ask { int what; WCHAR *title, *start, *kinds; char id[1]; };

static void ask_free(ui_ask *a) {
    if (a) free(a->title), free(a->start), free(a->kinds), free(a);
}
void ui_ask_free(ui *u) { ask_free(u->im.ask), u->im.ask = NULL; }

static void ask(ui *u, int what, const char *id, const char *title, const char *start, const char *kinds) {
    if (u->im.ask || u->im.asking) return; /* one at a time */
    ui_ask *a = calloc(1, sizeof *a + strlen(id));
    if (!a) return;
    strcpy(a->id, id);
    a->what = what, a->title = widen(title), a->kinds = widen(kinds);
    a->start = start && start[0] ? widen(start) : NULL;
    u->im.ask = a, u->dirty = true;
}
void im_pick_file(ui *u, const char *id, const char *title, const char *start, const char *kinds) { ask(u, ASK_FILE, id, title, start, kinds); }
void im_pick_files(ui *u, const char *id, const char *title, const char *start, const char *kinds) { ask(u, ASK_FILES, id, title, start, kinds); }
void im_pick_folder(ui *u, const char *id, const char *title, const char *start) { ask(u, ASK_FOLDER, id, title, start, NULL); }
void im_pick_save(ui *u, const char *id, const char *title, const char *start, const char *kinds) { ask(u, ASK_SAVE, id, title, start, kinds); }
const char *im_picked(ui *u, const char *id) {
    struct im *m = &u->im;
    if (m->kind != EV_PICK || !m->npicked || strcmp(id, m->what)) return NULL;
    return m->npicked--, *m->picked++;
}
void ui_picked(ui *u, const char *id, const char *const *paths, int n) {
    u->im.picked = paths, u->im.npicked = n;
    ui_event(u, EV_PICK, id);
    u->im.picked = NULL, u->im.npicked = 0;
}
const char *im_asking(ui *u) { return u->im.ask ? u->im.ask->id : NULL; }
void im_answer(ui *u, const char *const *paths, int n) {
    ui_ask *a = u->im.ask;
    if (!a || u->im.busy) return;
    u->im.ask = NULL;
    if (n > 0) ui_picked(u, a->id, paths, a->what == ASK_FILES ? n : 1);
    ask_free(a);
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

/* What an app gives as `start`, cut into the folder and, for saving, the suggested name. Windows wants all of the folder's
 * path, and only \. Both NULL when there is none; the caller frees them. */
void ui_ask_start(const WCHAR *start, bool save, WCHAR **folder, WCHAR **name) {
    *folder = *name = NULL;
    WCHAR *s = start && start[0] ? _wcsdup(start) : NULL;
    if (!s) return;
    DWORD is = GetFileAttributesW(s);
    if (save && (is == INVALID_FILE_ATTRIBUTES || !(is & FILE_ATTRIBUTE_DIRECTORY))) {
        WCHAR *cut = s;
        for (WCHAR *p = s; *p; p++)
            if (*p == '/' || *p == '\\' || (*p == ':' && p == s + 1)) cut = p + 1;
        if (*cut) *name = _wcsdup(cut);
        *cut = 0;
    }
    DWORD need = s[0] ? GetFullPathNameW(s, 0, NULL, NULL) : 0;
    if (need && (*folder = malloc(need * sizeof **folder)) && !GetFullPathNameW(s, need, *folder, NULL)) free(*folder), *folder = NULL;
    free(s);
}
static char *path_of(IShellItem *it) { /* caller frees */
    WCHAR *path = NULL;
    char *result = NULL;
    if (FAILED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &path))) return NULL;
    int len = WideCharToMultiByte(CP_UTF8, 0, path, -1, NULL, 0, NULL, NULL);
    if (len > 0 && (result = malloc((size_t)len))) WideCharToMultiByte(CP_UTF8, 0, path, -1, result, len, NULL, NULL);
    CoTaskMemFree(path);
    return result;
}
/* The paths, how many in *count; the caller frees each and the array. NULL: the user closed it. */
static char **choose(HWND owner, const ui_ask *a, int *count) {
    IFileDialog *d = NULL;
    IShellItem *at = NULL, *got = NULL;
    IShellItemArray *all = NULL;
    WCHAR *folder = NULL, *name = NULL;
    char **result = NULL;
    DWORD opt = 0, n = 0;
    enum { KINDS = 16 };
    WCHAR *cut[KINDS * 2];
    COMDLG_FILTERSPEC kinds[KINDS];
    bool save = a->what == ASK_SAVE, several = a->what == ASK_FILES;
    *count = 0;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED); /* fails if the app chose another way: then that has to do */
    if (SUCCEEDED(CoCreateInstance(save ? &CLSID_FileSaveDialog : &CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                   save ? &IID_IFileSaveDialog : &IID_IFileOpenDialog, (void **)&d))) { /* both begin with IFileDialog's functions */
        IFileDialog_GetOptions(d, &opt);
        IFileDialog_SetOptions(d, opt | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | (save ? FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST
                                  : a->what == ASK_FOLDER ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST) | (several ? FOS_ALLOWMULTISELECT : 0));
        int nk = a->what == ASK_FOLDER ? 0 : ui_kinds(a->kinds, cut, KINDS);
        for (int i = 0; i < nk; i++) kinds[i].pszName = cut[i * 2], kinds[i].pszSpec = cut[i * 2 + 1];
        if (nk) IFileDialog_SetFileTypes(d, (UINT)nk, kinds);
        if (save && nk && !wcsncmp(cut[1], L"*.", 2)) { /* with one set, Windows adds the ending of the kind that is chosen */
            WCHAR ext[32];
            size_t len = wcscspn(cut[1] + 2, L";");
            if (len && len < 32 && !wcschr(L"*?", cut[1][2])) memcpy(ext, cut[1] + 2, len * sizeof *ext), ext[len] = 0, IFileDialog_SetDefaultExtension(d, ext);
        }
        if (a->title) IFileDialog_SetTitle(d, a->title);
        ui_ask_start(a->start, save, &folder, &name);
        if (folder && SUCCEEDED(SHCreateItemFromParsingName(folder, NULL, &IID_IShellItem, (void **)&at))) IFileDialog_SetFolder(d, at);
        if (name) IFileDialog_SetFileName(d, name);
        if (SUCCEEDED(IFileDialog_Show(d, owner))) {
            if (several && SUCCEEDED(IFileOpenDialog_GetResults((IFileOpenDialog *)d, &all))) IShellItemArray_GetCount(all, &n);
            else if (!several && SUCCEEDED(IFileDialog_GetResult(d, &got))) n = 1;
        }
        if (n) result = calloc(n, sizeof *result);
        for (DWORD i = 0; result && i < n; i++) {
            if (several && FAILED(IShellItemArray_GetItemAt(all, i, &got))) continue;
            if ((result[*count] = path_of(got))) ++*count;
            IShellItem_Release(got);
            got = NULL;
        }
        if (got) IShellItem_Release(got);
        if (all) IShellItemArray_Release(all);
        if (at) IShellItem_Release(at);
        IFileDialog_Release(d);
    }
    free(folder), free(name);
    if (SUCCEEDED(co)) CoUninitialize();
    return result;
}

void ui_ask_run(ui *u) {
    ui_ask *a = u->im.ask;
    int n;
    if (!a || u->im.busy || u->im.asking) return;
    u->im.ask = NULL;
    u->im.asking = true; /* the window still paints and runs frames behind the dialog */
    char **paths = choose(u->hwnd, a, &n);
    u->im.asking = false;
    if (n) ui_picked(u, a->id, (const char *const *)paths, n);
    for (int i = 0; i < n; i++) free(paths[i]);
    free(paths);
    ask_free(a);
    u->dirty = true;
}
