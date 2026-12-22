/* ui_pic.c - pictures from memory: uploading them to the graphics card, very large ones in parts, and drawing them. */
#include "ui_int.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ui_picture {
    ui *u;
    ui_picture *next;
    const uint8_t *px;         /* the app's, */
    uint8_t *own;              /* unless it came from a file */
    int w, h;
    bool alpha;
    ID2D1Bitmap *bmp;          /* what is on the graphics card, for the target `on` */
    ID2D1RenderTarget *on;
    float area[4];             /* the part of the picture it shows: x, y, w, h */
    bool reduced;              /* with fewer pixels than that part has */
};

static void drop(ui_picture *p) {
    if (p->bmp) IUnknown_Release((IUnknown *)p->bmp);
    p->bmp = NULL, p->on = NULL;
}
ui_picture *ui_picture_new(ui *u) {
    ui_picture *p = calloc(1, sizeof *p);
    if (p) p->u = u, p->next = u->pictures, u->pictures = p;
    return p;
}
void ui_picture_free(ui_picture *p) {
    if (!p) return;
    for (ui_picture **at = &p->u->pictures; *at; at = &(*at)->next)
        if (*at == p) { *at = p->next; break; }
    drop(p);
    free(p->own);
    free(p);
}
void ui_picture_set(ui_picture *p, const uint8_t *bgra, int w, int h, bool alpha) {
    if (w <= 0 || h <= 0) bgra = NULL;
    if (p->px == bgra && p->w == w && p->h == h && p->alpha == alpha) return;
    drop(p);
    p->px = bgra, p->w = w, p->h = h, p->alpha = alpha;
    p->u->dirty = true;
}
void ui_pictures_drop(ui *u, const void *target) {
    for (ui_picture *p = u->pictures; p; p = p->next)
        if (!target || p->on == target) drop(p);
}
void ui_pictures_free(ui *u) {
    free(u->files);
    u->files = NULL;
    while (u->pictures) ui_picture_free(u->pictures);
}

/* ---- from files: anything Windows can read, which is PNG, JPEG, GIF, BMP, TIFF and what the user installed (HEIC, WebP) ---- */
/* A photo says how the camera was held. This turns the pixels upright: `how` is EXIF's orientation, 1 to 8. */
static uint8_t *upright(uint8_t *px, UINT *w, UINT *h, int how) {
    UINT W = *w, H = *h, nw = how > 4 ? H : W, nh = how > 4 ? W : H;
    uint8_t *out = how > 1 && how <= 8 ? malloc((size_t)nw * nh * 4) : NULL;
    if (!out) return px;
    for (UINT y = 0; y < nh; y++)
        for (UINT x = 0; x < nw; x++) {
            UINT sx = x, sy = y;
            switch (how) {
            case 2: sx = W - 1 - x; break;
            case 3: sx = W - 1 - x, sy = H - 1 - y; break;
            case 4: sy = H - 1 - y; break;
            case 5: sx = y, sy = x; break;
            case 6: sx = y, sy = H - 1 - x; break;
            case 7: sx = W - 1 - y, sy = H - 1 - x; break;
            case 8: sx = W - 1 - y, sy = x; break;
            }
            memcpy(out + ((size_t)y * nw + x) * 4, px + ((size_t)sy * W + sx) * 4, 4);
        }
    free(px);
    *w = nw, *h = nh;
    return out;
}
static uint8_t *decode(const char *path, int *w, int *h, bool *alpha) { /* caller frees */
    WCHAR wide[PATH_CAP];
    IWICImagingFactory *f = NULL;
    IWICBitmapDecoder *d = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *to = NULL;
    IWICMetadataQueryReader *about = NULL;
    uint8_t *px = NULL;
    UINT W = 0, H = 0;
    if (!ui_wide(path, wide, PATH_CAP)) return NULL;
    HRESULT co = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f)) &&
        SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(f, wide, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d)) &&
        SUCCEEDED(IWICBitmapDecoder_GetFrame(d, 0, &frame)) && SUCCEEDED(IWICImagingFactory_CreateFormatConverter(f, &to)) &&
        SUCCEEDED(IWICFormatConverter_Initialize(to, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(IWICFormatConverter_GetSize(to, &W, &H)) && W && H && W <= 65535 && H <= 65535 && (px = malloc((size_t)W * H * 4))) {
        if ((size_t)W * H * 4 > 0xffffffffu || FAILED(IWICFormatConverter_CopyPixels(to, NULL, W * 4, W * H * 4, px))) free(px), px = NULL;
        int how = 1;
        if (px && SUCCEEDED(IWICBitmapFrameDecode_GetMetadataQueryReader(frame, &about))) {
            static const WCHAR *const where[] = {L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}"};
            for (int i = 0; i < 2 && how == 1; i++) {
                PROPVARIANT v;
                PropVariantInit(&v);
                if (SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(about, where[i], &v)) && v.vt == VT_UI2) how = v.uiVal;
                PropVariantClear(&v);
            }
        }
        if (px) px = upright(px, &W, &H, how);
    }
    if (about) IWICMetadataQueryReader_Release(about);
    if (to) IWICFormatConverter_Release(to);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (d) IWICBitmapDecoder_Release(d);
    if (f) IWICImagingFactory_Release(f);
    if (SUCCEEDED(co)) CoUninitialize();
    if (!px) return NULL;
    *w = (int)W, *h = (int)H, *alpha = false;
    for (size_t i = 3, n = (size_t)W * H * 4; i < n && !*alpha; i += 4) *alpha = px[i] != 255;
    return px;
}
ui_picture *ui_picture_load(ui *u, const char *path) {
    int w, h;
    bool alpha;
    uint8_t *px = decode(path, &w, &h, &alpha);
    ui_picture *p = px ? ui_picture_new(u) : NULL;
    if (!p) return free(px), NULL;
    p->own = px;
    ui_picture_set(p, px, w, h, alpha);
    return p;
}
void ui_picture_size(const ui_picture *p, int *w, int *h) { *w = p ? p->w : 0, *h = p ? p->h : 0; }

/* Those drawn by their path are kept, the latest ones: up to FILES of them and about FILES_BYTES of pixels. A file that
 * changed is read again; one that cannot be read is not tried again until it changes. */
#define FILES 48
#define FILES_BYTES (384u << 20)
struct kept_file { char path[PATH_CAP]; FILETIME t; ULONGLONG looked; ui_picture *p; unsigned used; bool tried; };
static size_t bytes_of(const struct kept_file *k) { return k->p ? (size_t)k->p->w * (size_t)k->p->h * 4 : 0; }
static ui_picture *of_file(ui *u, const char *path) {
    if (!path || !*path || (!u->files && !(u->files = calloc(FILES, sizeof *u->files)))) return NULL;
    struct kept_file *k = NULL, *old = &u->files[0];
    size_t total = 0;
    ULONGLONG now = GetTickCount64();
    u->file_clock++;
    for (struct kept_file *f = u->files; f < u->files + FILES; f++) {
        if (f->tried && !strcmp(f->path, path)) k = f;
        if (!f->tried || (old->tried && f->used < old->used)) old = f;
        total += bytes_of(f);
    }
    if (k && now - k->looked > 1000) { /* is it still the same file? */
        FILETIME t = {0};
        k->looked = now;
        if (!ui_file_time(path, &t) || CompareFileTime(&t, &k->t)) ui_picture_free(k->p), k->tried = false, k = NULL;
    }
    if (!k) {
        k = old;
        ui_picture_free(k->p);
        memset(k, 0, sizeof *k);
        snprintf(k->path, sizeof k->path, "%s", path);
        ui_file_time(path, &k->t);
        k->tried = true, k->looked = now, k->p = ui_picture_load(u, path);
        total += bytes_of(k);
        while (total > FILES_BYTES) { /* the ones not drawn for longest make room */
            struct kept_file *least = NULL;
            for (struct kept_file *f = u->files; f < u->files + FILES; f++)
                if (f != k && f->p && (!least || f->used < least->used)) least = f;
            if (!least) break;
            total -= bytes_of(least);
            ui_picture_free(least->p), least->p = NULL, least->tried = false;
        }
    }
    k->used = u->file_clock;
    return k->p;
}
bool ui_picture_file_size(ui *u, const char *path, int *w, int *h) {
    const ui_picture *p = of_file(u, path);
    ui_picture_size(p, w, h);
    return p != NULL;
}
void ui_draw_picture_file(ui *u, ui_rect r, const char *path, const ui_pose *pose) { ui_draw_picture(u, r, of_file(u, path), pose); }

/* A pixel with its colors multiplied by its alpha, rounded. Red and blue go in one number, so this is fast on any processor. */
static uint32_t times_alpha(uint32_t p) {
    uint32_t a = p >> 24, rb = (p & 0xff00ff) * a + 0x800080, g = (p >> 8 & 0xff) * a + 0x80;
    rb = (rb + (rb >> 8 & 0xff00ff)) >> 8 & 0xff00ff; /* the same as / 255 */
    return a << 24 | rb | ((g + (g >> 8)) & 0xff00);
}
/* Direct2D wants colors already multiplied by alpha. `ready`: they are. */
static ID2D1Bitmap *upload(ID2D1RenderTarget *rt, const uint8_t *from, size_t pitch, int w, int h, bool alpha, bool ready) {
    uint8_t *own = NULL;
    if (alpha && !ready) {
        if (!(own = malloc((size_t)w * (size_t)h * 4))) return NULL;
        for (int y = 0; y < h; y++) {
            const uint8_t *s = from + (size_t)y * pitch;
            uint8_t *d = own + (size_t)y * (size_t)w * 4;
            for (int x = 0; x < w; x++, s += 4, d += 4) {
                uint32_t c;
                memcpy(&c, s, 4), c = times_alpha(c), memcpy(d, &c, 4);
            }
        }
        from = own, pitch = (size_t)w * 4;
    }
    D2D1_BITMAP_PROPERTIES how = {{DXGI_FORMAT_B8G8R8A8_UNORM, alpha ? D2D1_ALPHA_MODE_PREMULTIPLIED : D2D1_ALPHA_MODE_IGNORE}, 96, 96};
    D2D1_SIZE_U size = {(UINT32)w, (UINT32)h};
    ID2D1Bitmap *b = NULL;
    if (FAILED(d2_CreateBitmap(rt, size, from, (UINT32)pitch, &how, &b))) b = NULL;
    free(own);
    return b;
}
/* A smaller copy: each pixel is the average of what it covers. One row at a time, so huge pictures need little memory. */
static uint8_t *reduce(const ui_picture *p, int w, int h) {
    float *row = malloc((size_t)(w + 1) * 4 * sizeof *row), *sum = calloc((size_t)w * 4, sizeof *sum);
    uint8_t *out = malloc((size_t)w * (size_t)h * 4);
    double kx = (double)w / p->w, ky = (double)h / p->h;
    int at = 0;
    for (int y = 0; row && sum && out && y < p->h; y++) {
        const uint8_t *s = p->px + (size_t)y * (size_t)p->w * 4;
        memset(row, 0, (size_t)(w + 1) * 4 * sizeof *row);
        for (int x = 0; x < p->w; x++, s += 4) {
            double from = x * kx, to = from + kx;
            int d = (int)from < w ? (int)from : w - 1;
            float a = p->alpha ? (float)s[3] / 255 : 1, c[4] = {(float)s[0] * a, (float)s[1] * a, (float)s[2] * a, a * 255};
            float over = to > d + 1 ? (float)(to - (d + 1)) : 0, in = (float)kx - over;
            for (int i = 0; i < 4; i++) row[d * 4 + i] += c[i] * in, row[d * 4 + 4 + i] += c[i] * over;
        }
        double to = (y + 1) * ky;
        float over = to > at + 1 ? (float)(to - (at + 1)) : 0, in = (float)ky - over;
        for (int i = 0; i < w * 4; i++) sum[i] += row[i] * in;
        if (to < at + 1 - 1e-6 && y < p->h - 1) continue;
        for (int i = 0; i < w * 4; i++) {
            out[(size_t)at * (size_t)w * 4 + (size_t)i] = (uint8_t)fminf(255, sum[i] + 0.5f);
            sum[i] = row[i] * over;
        }
        if (++at == h) break;
    }
    if (at < h) free(out), out = NULL; /* out of memory */
    free(row);
    free(sum);
    return out;
}

static const float cosine[4] = {1, 0, -1, 0}, sine[4] = {0, 1, 0, -1};
/* The part of the picture that is in view: x0, y0, x1, y1 in its own pixels. */
static void in_view(ui_rect v, const ui_picture *p, const ui_pose *o, float out[4]) {
    float c = cosine[o->turns & 3], s = sine[o->turns & 3], lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
    for (int i = 0; i < 4; i++) {
        float a = (v.x + (i & 1 ? v.w : 0) - o->cx) / o->zoom, b = (v.y + (i & 2 ? v.h : 0) - o->cy) / o->zoom;
        if (o->flip_h) a = -a;
        if (o->flip_v) b = -b;
        float q[2] = {a * c + b * s + (float)p->w / 2, b * c - a * s + (float)p->h / 2};
        for (int k = 0; k < 2; k++) lo[k] = fminf(lo[k], q[k]), hi[k] = fmaxf(hi[k], q[k]);
    }
    out[0] = fmaxf(0, floorf(lo[0])), out[1] = fmaxf(0, floorf(lo[1]));
    out[2] = fminf((float)p->w, ceilf(hi[0])), out[3] = fminf((float)p->h, ceilf(hi[1]));
}
static void area(ui_picture *p, int x, int y, int w, int h) {
    p->area[0] = (float)x, p->area[1] = (float)y, p->area[2] = (float)w, p->area[3] = (float)h;
}
/* Makes sure p->bmp has what is in view. A picture larger than the graphics card takes gets a smaller copy while most of it
 * is in view, and only the part around the view, in full detail, when zoomed in. */
static bool ready(ui_picture *p, ui_rect view, const ui_pose *o) {
    ID2D1RenderTarget *rt = p->u->rt;
    int max = (int)d2_GetMaximumBitmapSize(rt), room = max < 8192 ? max : 8192;
    size_t pitch = (size_t)p->w * 4;
    if (p->on != rt) drop(p);
    if (p->w <= max && p->h <= max) {
        if (p->bmp) return true;
        p->bmp = upload(rt, p->px, pitch, p->w, p->h, p->alpha, false);
        p->on = rt, p->reduced = false;
        area(p, 0, 0, p->w, p->h);
        return p->bmp != NULL;
    }
    float v[4];
    in_view(view, p, o, v);
    if (v[2] <= v[0] || v[3] <= v[1]) return false;
    bool part = v[2] - v[0] <= (float)room && v[3] - v[1] <= (float)room;
    if (p->bmp && p->reduced == !part && v[0] >= p->area[0] && v[1] >= p->area[1] && v[2] <= p->area[0] + p->area[2] &&
        v[3] <= p->area[1] + p->area[3]) return true;
    drop(p);
    p->on = rt, p->reduced = !part;
    if (part) {
        int w = p->w < room ? p->w : room, h = p->h < room ? p->h : room;
        int x = (int)((v[0] + v[2]) / 2) - w / 2, y = (int)((v[1] + v[3]) / 2) - h / 2;
        x = x < 0 ? 0 : x > p->w - w ? p->w - w : x, y = y < 0 ? 0 : y > p->h - h ? p->h - h : y;
        p->bmp = upload(rt, p->px + (size_t)y * pitch + (size_t)x * 4, pitch, w, h, p->alpha, false);
        area(p, x, y, w, h);
    } else {
        double k = (double)room / (p->w > p->h ? p->w : p->h);
        int w = (int)(p->w * k), h = (int)(p->h * k);
        w = w < 1 ? 1 : w, h = h < 1 ? 1 : h;
        uint8_t *less = reduce(p, w, h);
        if (less) p->bmp = upload(rt, less, (size_t)w * 4, w, h, p->alpha, true);
        free(less);
        area(p, 0, 0, p->w, p->h);
    }
    return p->bmp != NULL;
}

void ui_draw_picture(ui *u, ui_rect r, ui_picture *p, const ui_pose *pose) {
    ui_pose o = {0};
    if (pose) o = *pose;
    if (!u->rt || !p || !p->px || r.w <= 0 || r.h <= 0) return;
    float pw = (float)(o.turns & 1 ? p->h : p->w), ph = (float)(o.turns & 1 ? p->w : p->h);
    if (o.zoom <= 0) o.zoom = fminf(r.w / pw, r.h / ph), o.cx = r.x + r.w / 2, o.cy = r.y + r.h / 2;
    void *dc = NULL;
    if (!ready(p, r, &o) || FAILED(IUnknown_QueryInterface((IUnknown *)u->rt, &IID_ui_DeviceContext, &dc))) return;
    float z = o.zoom * u->scale, c = cosine[o.turns & 3], s = sine[o.turns & 3], sx = o.flip_h ? -z : z, sy = o.flip_v ? -z : z;
    float w = pw * z, h = ph * z, l = p->area[0] - (float)p->w / 2, t = p->area[1] - (float)p->h / 2;
    D2D1_RECT_F to = {l, t, l + p->area[2], t + p->area[3]};
    D2D1_MATRIX_3X2_F m, none;
    memset(&m, 0, sizeof m);
    memset(&none, 0, sizeof none);
    none._11 = none._22 = 1;
    m._11 = c * sx, m._12 = s * sy, m._21 = -s * sx, m._22 = c * sy;
    /* its corner on a whole pixel, so a picture at 100% stays exactly as it is */
    m._31 = floorf(o.cx * u->scale - w / 2 + 0.5f) + w / 2, m._32 = floorf(o.cy * u->scale - h / 2 + 0.5f) + h / 2;
    ui_clip(u, r);
    d2_SetTransform(u->rt, &m);
    d2_DrawBitmap(dc, p->bmp, &to, u->alpha, o.sharp ? D2_NEAREST : z < 1 ? D2_HIGH_QUALITY : D2_LINEAR, NULL, NULL);
    d2_SetTransform(u->rt, &none);
    ui_unclip(u);
    IUnknown_Release((IUnknown *)dc);
}
void ui_opacity(ui *u, float a) { u->alpha = fmaxf(0, fminf(a, 1)) * u->faded; }
