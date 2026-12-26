/*
 * direct_c.h - the parts of Direct2D and DirectWrite this library uses, callable from C with any compiler. In Microsoft's
 * own headers, DirectWrite is C++ only and Direct2D has the types but not the functions.
 * An object starts with a pointer to its table of functions; the numbers are places in that table, which never change.
 */
#ifndef HINA_IMUI_DIRECT_C_H
#define HINA_IMUI_DIRECT_C_H

#define COBJMACROS /* IUnknown and the image writer have proper C macros everywhere */
#include <windows.h>
#include <unknwn.h>
#include <wincodec.h>
#undef COBJMACROS /* MinGW has them for Direct2D too: ours are used instead */
#include <d2d1.h>

typedef struct IDWriteFactory5 IDWriteFactory5;
typedef struct IDWriteFontCollection IDWriteFontCollection;
typedef struct IDWriteFontCollection1 IDWriteFontCollection1;
typedef struct IDWriteFontFallback IDWriteFontFallback;
typedef struct IDWriteFontFallbackBuilder IDWriteFontFallbackBuilder;
typedef struct IDWriteFontFile IDWriteFontFile;
typedef struct IDWriteFontSet IDWriteFontSet;
typedef struct IDWriteFontSetBuilder1 IDWriteFontSetBuilder1;
typedef struct IDWriteInlineObject IDWriteInlineObject;
typedef struct IDWriteTextFormat IDWriteTextFormat;
typedef struct IDWriteTextFormat1 IDWriteTextFormat1;
typedef struct IDWriteTextLayout IDWriteTextLayout;
typedef struct IDWriteTypography IDWriteTypography;

enum { DWRITE_FACTORY_TYPE_SHARED = 0, DWRITE_FONT_WEIGHT_NORMAL = 400, DWRITE_FONT_STYLE_NORMAL = 0, DWRITE_FONT_STRETCH_NORMAL = 5,
       DWRITE_TRIMMING_GRANULARITY_CHARACTER = 1, DWRITE_WORD_WRAPPING_WRAP = 0, DWRITE_WORD_WRAPPING_NO_WRAP = 1, DWRITE_LINE_SPACING_METHOD_UNIFORM = 1,
       DWRITE_TEXT_ALIGNMENT_TRAILING = 1, DWRITE_TEXT_ALIGNMENT_CENTER = 2 };
typedef struct DWRITE_UNICODE_RANGE { UINT32 first, last; } DWRITE_UNICODE_RANGE;
typedef struct DWRITE_TEXT_RANGE { UINT32 startPosition, length; } DWRITE_TEXT_RANGE;
typedef struct DWRITE_FONT_FEATURE { UINT32 nameTag, parameter; } DWRITE_FONT_FEATURE;
typedef struct DWRITE_TRIMMING { int granularity; UINT32 delimiter, delimiterCount; } DWRITE_TRIMMING;
typedef struct DWRITE_TEXT_METRICS {
    FLOAT left, top, width, widthIncludingTrailingWhitespace, height, layoutWidth, layoutHeight;
    UINT32 maxBidiReorderingDepth, lineCount;
} DWRITE_TEXT_METRICS;
typedef struct DWRITE_HIT_TEST_METRICS {
    UINT32 textPosition, length;
    FLOAT left, top, width, height;
    UINT32 bidiLevel;
    BOOL isText, isTrimmed;
} DWRITE_HIT_TEST_METRICS;

DEFINE_GUID(IID_IDWriteFactory5, 0x958db99a, 0xbe2a, 0x4f09, 0xaf, 0x7d, 0x65, 0x18, 0x98, 0x03, 0xd1, 0xd3);
DEFINE_GUID(IID_IDWriteTextFormat1, 0x5f174b49, 0x0d8b, 0x4cfb, 0x8b, 0xca, 0xf1, 0xcc, 0xe9, 0xd0, 0x6c, 0x67);
HRESULT WINAPI DWriteCreateFactory(int type, REFIID iid, IUnknown **out);

/* CALL(result, name, place, (parameters), (arguments)) defines  result name(parameters). CALLV: no result.
 * Direct2D's are called d2_name, because MinGW already has macros with the long names. */
#define CALL(R, name, at, params, args) \
    static inline R name params { typedef R (WINAPI *fn) params; return ((fn)(*(void ***)self)[at]) args; }
#define CALLV(name, at, params, args) \
    static inline void name params { typedef void (WINAPI *fn) params; ((fn)(*(void ***)self)[at]) args; }

/* ---- DirectWrite ---- */
CALL(HRESULT, IDWriteFactory5_CreateFontFileReference, 7, (IDWriteFactory5 *self, const WCHAR *path, const FILETIME *written,
      IDWriteFontFile **out), (self, path, written, out))
CALL(HRESULT, IDWriteFactory5_CreateTextFormat, 15, (IDWriteFactory5 *self, const WCHAR *family, IDWriteFontCollection *from,
      int weight, int style, int stretch, FLOAT size, const WCHAR *locale, IDWriteTextFormat **out), (self, family, from,
      weight, style, stretch, size, locale, out))
CALL(HRESULT, IDWriteFactory5_CreateTypography, 16, (IDWriteFactory5 *self, IDWriteTypography **out), (self, out))
CALL(HRESULT, IDWriteTypography_AddFontFeature, 3, (IDWriteTypography *self, DWRITE_FONT_FEATURE f), (self, f))
CALL(HRESULT, IDWriteFactory5_CreateTextLayout, 18, (IDWriteFactory5 *self, const WCHAR *s, UINT32 n, IDWriteTextFormat *f,
      FLOAT w, FLOAT h, IDWriteTextLayout **out), (self, s, n, f, w, h, out))
CALL(HRESULT, IDWriteFactory5_CreateEllipsisTrimmingSign, 20, (IDWriteFactory5 *self, IDWriteTextFormat *f,
      IDWriteInlineObject **out), (self, f, out))
CALL(HRESULT, IDWriteFactory5_GetSystemFontFallback, 26, (IDWriteFactory5 *self, IDWriteFontFallback **out), (self, out))
CALL(HRESULT, IDWriteFactory5_CreateFontFallbackBuilder, 27, (IDWriteFactory5 *self, IDWriteFontFallbackBuilder **out), (self,
      out))
CALL(HRESULT, IDWriteFactory5_CreateFontSetBuilder, 36, (IDWriteFactory5 *self, IDWriteFontSetBuilder1 **out), (self, out))
CALL(HRESULT, IDWriteFactory5_CreateFontCollectionFromFontSet, 37, (IDWriteFactory5 *self, IDWriteFontSet *set,
      IDWriteFontCollection1 **out), (self, set, out))
CALL(HRESULT, IDWriteFontSetBuilder1_CreateFontSet, 6, (IDWriteFontSetBuilder1 *self, IDWriteFontSet **out), (self, out))
CALL(HRESULT, IDWriteFontSetBuilder1_AddFontFile, 7, (IDWriteFontSetBuilder1 *self, IDWriteFontFile *file), (self, file))
CALL(HRESULT, IDWriteFontFallbackBuilder_AddMapping, 3, (IDWriteFontFallbackBuilder *self, const DWRITE_UNICODE_RANGE *ranges,
      UINT32 nranges, const WCHAR **families, UINT32 nfamilies, IDWriteFontCollection *from, const WCHAR *locale,
      const WCHAR *base, FLOAT scale), (self, ranges, nranges, families, nfamilies, from, locale, base, scale))
CALL(HRESULT, IDWriteFontFallbackBuilder_AddMappings, 4, (IDWriteFontFallbackBuilder *self, IDWriteFontFallback *more), (self,
      more))
CALL(HRESULT, IDWriteFontFallbackBuilder_CreateFontFallback, 5, (IDWriteFontFallbackBuilder *self, IDWriteFontFallback **out),
      (self, out))
CALL(HRESULT, IDWriteTextFormat_SetWordWrapping, 5, (IDWriteTextFormat *self, int how), (self, how))
CALL(HRESULT, IDWriteTextFormat_SetLineSpacing, 10, (IDWriteTextFormat *self, int how, FLOAT height, FLOAT baseline), (self,
      how, height, baseline))
CALL(HRESULT, IDWriteTextFormat1_SetFontFallback, 34, (IDWriteTextFormat1 *self, IDWriteFontFallback *fallback), (self,
      fallback))
CALL(HRESULT, IDWriteTextLayout_SetTextAlignment, 3, (IDWriteTextLayout *self, int how), (self, how))
CALL(HRESULT, IDWriteTextLayout_SetTrimming, 9, (IDWriteTextLayout *self, const DWRITE_TRIMMING *how,
      IDWriteInlineObject *sign), (self, how, sign))
CALL(HRESULT, IDWriteTextLayout_SetTypography, 40, (IDWriteTextLayout *self, IDWriteTypography *t, DWRITE_TEXT_RANGE where),
      (self, t, where))
CALL(HRESULT, IDWriteTextLayout_SetFontStyle, 33, (IDWriteTextLayout *self, int style, DWRITE_TEXT_RANGE where), (self, style, where))
CALL(HRESULT, IDWriteTextLayout_SetFontSize, 35, (IDWriteTextLayout *self, FLOAT size, DWRITE_TEXT_RANGE where), (self, size, where))
CALL(HRESULT, IDWriteTextLayout_SetUnderline, 36, (IDWriteTextLayout *self, BOOL on, DWRITE_TEXT_RANGE where), (self, on, where))
CALL(HRESULT, IDWriteTextLayout_HitTestTextRange, 66, (IDWriteTextLayout *self, UINT32 at, UINT32 length, FLOAT x, FLOAT y,
      DWRITE_HIT_TEST_METRICS *out, UINT32 room, UINT32 *count), (self, at, length, x, y, out, room, count))
CALL(HRESULT, IDWriteTextLayout_SetMaxWidth, 28, (IDWriteTextLayout *self, FLOAT w), (self, w))
CALL(HRESULT, IDWriteTextLayout_GetMetrics, 60, (IDWriteTextLayout *self, DWRITE_TEXT_METRICS *out), (self, out))
CALL(HRESULT, IDWriteTextLayout_HitTestPoint, 64, (IDWriteTextLayout *self, FLOAT x, FLOAT y, BOOL *trailing, BOOL *inside,
      DWRITE_HIT_TEST_METRICS *out), (self, x, y, trailing, inside, out))
CALL(HRESULT, IDWriteTextLayout_HitTestTextPosition, 65, (IDWriteTextLayout *self, UINT32 at, BOOL trailing, FLOAT *x,
      FLOAT *y, DWRITE_HIT_TEST_METRICS *out), (self, at, trailing, x, y, out))

/* ---- Direct2D ---- */
CALL(HRESULT, d2_CreatePathGeometry, 10, (ID2D1Factory *self, ID2D1PathGeometry **out), (self, out))
CALL(HRESULT, d2_CreateStrokeStyle, 11, (ID2D1Factory *self, const D2D1_STROKE_STYLE_PROPERTIES *how, const FLOAT *dashes,
      UINT32 n, ID2D1StrokeStyle **out), (self, how, dashes, n, out))
CALL(HRESULT, d2_CreateWicBitmapRenderTarget, 13, (ID2D1Factory *self, IWICBitmap *bitmap,
      const D2D1_RENDER_TARGET_PROPERTIES *how, ID2D1RenderTarget **out), (self, bitmap, how, out))
CALL(HRESULT, d2_CreateHwndRenderTarget, 14, (ID2D1Factory *self, const D2D1_RENDER_TARGET_PROPERTIES *how,
      const D2D1_HWND_RENDER_TARGET_PROPERTIES *window, ID2D1HwndRenderTarget **out), (self, how, window, out))
CALL(HRESULT, d2_CreateSolidColorBrush, 8, (ID2D1RenderTarget *self, const D2D1_COLOR_F *color,
      const D2D1_BRUSH_PROPERTIES *how, ID2D1SolidColorBrush **out), (self, color, how, out))
CALL(HRESULT, d2_CreateGradientStopCollection, 9, (ID2D1RenderTarget *self, const D2D1_GRADIENT_STOP *stops,
      UINT32 n, D2D1_GAMMA gamma, D2D1_EXTEND_MODE extend, ID2D1GradientStopCollection **out), (self, stops, n, gamma, extend,
      out))
CALL(HRESULT, d2_CreateLinearGradientBrush, 10, (ID2D1RenderTarget *self,
      const D2D1_LINEAR_GRADIENT_BRUSH_PROPERTIES *line, const D2D1_BRUSH_PROPERTIES *how, ID2D1GradientStopCollection *stops,
      ID2D1LinearGradientBrush **out), (self, line, how, stops, out))
CALL(HRESULT, d2_CreateBitmap, 4, (ID2D1RenderTarget *self, D2D1_SIZE_U size, const void *pixels, UINT32 pitch,
      const D2D1_BITMAP_PROPERTIES *how, ID2D1Bitmap **out), (self, size, pixels, pitch, how, out))
CALL(UINT32, d2_GetMaximumBitmapSize, 55, (ID2D1RenderTarget *self), (self))
/* This one is of the newer ID2D1DeviceContext, which every render target also is since Windows 8: it scales down well. */
enum { D2_NEAREST = 0, D2_LINEAR = 1, D2_HIGH_QUALITY = 5 };
static const GUID IID_ui_DeviceContext = {0xe8f7fe7a, 0x191c, 0x466d, {0xad, 0x95, 0x97, 0x56, 0x78, 0xbd, 0xa9, 0x98}};
CALLV(d2_DrawBitmap, 85, (void *self, ID2D1Bitmap *b, const D2D1_RECT_F *to, FLOAT opacity, int how, const D2D1_RECT_F *from,
      const void *perspective), (self, b, to, opacity, how, from, perspective))
CALLV(d2_DrawLine, 15, (ID2D1RenderTarget *self, D2D1_POINT_2F a, D2D1_POINT_2F b, ID2D1Brush *brush,
      FLOAT width, ID2D1StrokeStyle *style), (self, a, b, brush, width, style))
CALLV(d2_FillRectangle, 17, (ID2D1RenderTarget *self, const D2D1_RECT_F *r, ID2D1Brush *brush), (self, r, brush))
CALLV(d2_DrawEllipse, 20, (ID2D1RenderTarget *self, const D2D1_ELLIPSE *e, ID2D1Brush *brush, FLOAT width,
      ID2D1StrokeStyle *style), (self, e, brush, width, style))
CALLV(d2_FillEllipse, 21, (ID2D1RenderTarget *self, const D2D1_ELLIPSE *e, ID2D1Brush *brush), (self, e, brush))
CALLV(d2_DrawGeometry, 22, (ID2D1RenderTarget *self, ID2D1Geometry *g, ID2D1Brush *brush, FLOAT width,
      ID2D1StrokeStyle *style), (self, g, brush, width, style))
CALLV(d2_FillGeometry, 23, (ID2D1RenderTarget *self, ID2D1Geometry *g, ID2D1Brush *brush, ID2D1Brush *opacity),
      (self, g, brush, opacity))
CALLV(d2_DrawTextLayout, 28, (ID2D1RenderTarget *self, D2D1_POINT_2F at, IDWriteTextLayout *text,
      ID2D1Brush *brush, D2D1_DRAW_TEXT_OPTIONS how), (self, at, text, brush, how))
CALLV(d2_SetTransform, 30, (ID2D1RenderTarget *self, const D2D1_MATRIX_3X2_F *m), (self, m))
CALLV(d2_SetTextAntialiasMode, 34, (ID2D1RenderTarget *self, D2D1_TEXT_ANTIALIAS_MODE mode), (self, mode))
CALLV(d2_PushAxisAlignedClip, 45, (ID2D1RenderTarget *self, const D2D1_RECT_F *r, D2D1_ANTIALIAS_MODE mode),
      (self, r, mode))
CALLV(d2_PopAxisAlignedClip, 46, (ID2D1RenderTarget *self), (self))
CALLV(d2_Clear, 47, (ID2D1RenderTarget *self, const D2D1_COLOR_F *color), (self, color))
CALLV(d2_BeginDraw, 48, (ID2D1RenderTarget *self), (self))
CALL(HRESULT, d2_EndDraw, 49, (ID2D1RenderTarget *self, D2D1_TAG *tag1, D2D1_TAG *tag2), (self, tag1, tag2))
CALL(D2D1_WINDOW_STATE, d2_CheckWindowState, 57, (ID2D1HwndRenderTarget *self), (self))
CALL(HRESULT, d2_Resize, 58, (ID2D1HwndRenderTarget *self, const D2D1_SIZE_U *size), (self, size))
CALLV(d2_SetColor, 8, (ID2D1SolidColorBrush *self, const D2D1_COLOR_F *color), (self, color))
CALL(HRESULT, d2_Open, 17, (ID2D1PathGeometry *self, ID2D1GeometrySink **out), (self, out))
CALLV(d2_SetFillMode, 3, (ID2D1GeometrySink *self, D2D1_FILL_MODE mode), (self, mode))
CALLV(d2_BeginFigure, 5, (ID2D1GeometrySink *self, D2D1_POINT_2F at, D2D1_FIGURE_BEGIN how), (self, at, how))
CALLV(d2_EndFigure, 8, (ID2D1GeometrySink *self, D2D1_FIGURE_END how), (self, how))
CALL(HRESULT, d2_Close, 9, (ID2D1GeometrySink *self), (self))
CALLV(d2_AddLine, 10, (ID2D1GeometrySink *self, D2D1_POINT_2F to), (self, to))
CALLV(d2_AddBezier, 11, (ID2D1GeometrySink *self, const D2D1_BEZIER_SEGMENT *s), (self, s))
CALLV(d2_AddQuadraticBezier, 12, (ID2D1GeometrySink *self, const D2D1_QUADRATIC_BEZIER_SEGMENT *s), (self, s))
CALLV(d2_AddArc, 14, (ID2D1GeometrySink *self, const D2D1_ARC_SEGMENT *s), (self, s))
CALL(HRESULT, d2_CombineWithGeometry, 11, (ID2D1Geometry *self, ID2D1Geometry *other, D2D1_COMBINE_MODE how,
      const D2D1_MATRIX_3X2_F *move, FLOAT error, ID2D1SimplifiedGeometrySink *out), (self, other, how, move, error, out))
CALL(HRESULT, d2_Widen, 16, (ID2D1Geometry *self, FLOAT width, ID2D1StrokeStyle *style, const D2D1_MATRIX_3X2_F *move,
      FLOAT error, ID2D1SimplifiedGeometrySink *out), (self, width, style, move, error, out))
#undef CALL
#undef CALLV

#endif
