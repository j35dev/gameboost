// Applies the packaged crest to the GameBoost window's title bar and taskbar button.
// Kept in C because CreateIconIndirect and the alpha-preserving area resample are Win32/GDI work.

#include <windows.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>

static HICON g_big_icon = NULL;
static HICON g_small_icon = NULL;

typedef struct {
    DWORD pid;
    HWND fallback;
    HWND titled;
} WindowSearch;

static BOOL CALLBACK find_window_cb(HWND hwnd, LPARAM param) {
    WindowSearch *search = (WindowSearch *)param;
    DWORD pid = 0;
    (void)GetWindowThreadProcessId(hwnd, &pid);
    if (pid != search->pid || !IsWindowVisible(hwnd)) return TRUE;
    if (GetWindow(hwnd, GW_OWNER) != NULL) return TRUE;
    wchar_t title[128];
    if (GetWindowTextW(hwnd, title, 128) <= 0) return TRUE;
    if (wcscmp(title, L"GameBoost") == 0) {
        search->titled = hwnd;
        return FALSE;
    }
    if (!search->fallback) search->fallback = hwnd;
    return TRUE;
}

// Fits the straight-alpha RGBA source inside a transparent size x size square,
// area-resampling in premultiplied alpha, then returns a 32bpp HICON.
static HICON icon_from_rgba(const unsigned char *rgba, int sw, int sh, int size) {
    if (!rgba || sw <= 0 || sh <= 0 || size < 8 || size > 256) return NULL;

    BITMAPV5HEADER bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.bV5Size = sizeof(BITMAPV5HEADER);
    bi.bV5Width = size;
    bi.bV5Height = -size;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask = 0x00FF0000u;
    bi.bV5GreenMask = 0x0000FF00u;
    bi.bV5BlueMask = 0x000000FFu;
    bi.bV5AlphaMask = 0xFF000000u;

    void *color_bits = NULL;
    HBITMAP color = CreateDIBSection(NULL, (BITMAPINFO *)&bi, DIB_RGB_COLORS, &color_bits, NULL, 0);
    if (!color || !color_bits) {
        if (color) DeleteObject(color);
        return NULL;
    }

    int mask_stride = ((size + 15) / 16) * 2;
    unsigned char *mask_bits = (unsigned char *)malloc((size_t)mask_stride * (size_t)size);
    if (!mask_bits) {
        DeleteObject(color);
        return NULL;
    }
    memset(mask_bits, 0xFF, (size_t)mask_stride * (size_t)size);

    int pad = size >= 32 ? (size + 15) / 16 : 1;
    int box = size - 2 * pad;
    int dw = (int)((double)box * (double)sw / (double)sh + 0.5);
    if (dw < 1) dw = 1;
    if (dw > box) dw = box;
    int dh = box;
    double dx0 = (double)(size - dw) * 0.5;
    double dy0 = (double)(size - dh) * 0.5;
    double dx1 = dx0 + (double)dw;
    double dy1 = dy0 + (double)dh;

    unsigned char *dst = (unsigned char *)color_bits;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            size_t di = ((size_t)y * (size_t)size + (size_t)x) * 4u;
            dst[di + 0] = 0;
            dst[di + 1] = 0;
            dst[di + 2] = 0;
            dst[di + 3] = 0;

            double ix0 = (double)x > dx0 ? (double)x : dx0;
            double iy0 = (double)y > dy0 ? (double)y : dy0;
            double ix1 = (double)(x + 1) < dx1 ? (double)(x + 1) : dx1;
            double iy1 = (double)(y + 1) < dy1 ? (double)(y + 1) : dy1;
            if (ix1 <= ix0 || iy1 <= iy0) continue;

            double sx0 = (ix0 - dx0) * (double)sw / (double)dw;
            double sy0 = (iy0 - dy0) * (double)sh / (double)dh;
            double sx1 = (ix1 - dx0) * (double)sw / (double)dw;
            double sy1 = (iy1 - dy0) * (double)sh / (double)dh;

            int px0 = (int)floor(sx0);
            int py0 = (int)floor(sy0);
            int px1 = (int)ceil(sx1);
            int py1 = (int)ceil(sy1);
            if (px0 < 0) px0 = 0;
            if (py0 < 0) py0 = 0;
            if (px1 > sw) px1 = sw;
            if (py1 > sh) py1 = sh;

            double sum_r = 0.0, sum_g = 0.0, sum_b = 0.0, sum_a = 0.0, area_sum = 0.0;
            for (int py = py0; py < py1; py++) {
                double wy = fmin(sy1, (double)(py + 1)) - fmax(sy0, (double)py);
                if (wy <= 0.0) continue;
                for (int px = px0; px < px1; px++) {
                    double wx = fmin(sx1, (double)(px + 1)) - fmax(sx0, (double)px);
                    if (wx <= 0.0) continue;
                    double weight = wx * wy;
                    const unsigned char *src = rgba + ((size_t)py * (size_t)sw + (size_t)px) * 4u;
                    double a = (double)src[3] / 255.0;
                    sum_a += a * weight;
                    sum_r += (double)src[0] * a * weight;
                    sum_g += (double)src[1] * a * weight;
                    sum_b += (double)src[2] * a * weight;
                    area_sum += weight;
                }
            }
            if (area_sum <= 0.0 || sum_a <= 0.0) continue;

            double a = sum_a / area_sum;
            double r = (sum_r / sum_a) / 255.0;
            double g = (sum_g / sum_a) / 255.0;
            double b = (sum_b / sum_a) / 255.0;
            int ai = (int)(a * 255.0 + 0.5);
            int ri = (int)(r * 255.0 + 0.5);
            int gi = (int)(g * 255.0 + 0.5);
            int bi8 = (int)(b * 255.0 + 0.5);
            if (ai < 1) ai = 1;
            if (ai > 255) ai = 255;
            if (ri > 255) ri = 255;
            if (gi > 255) gi = 255;
            if (bi8 > 255) bi8 = 255;

            dst[di + 0] = (unsigned char)bi8;
            dst[di + 1] = (unsigned char)gi;
            dst[di + 2] = (unsigned char)ri;
            dst[di + 3] = (unsigned char)ai;

            // CreateBitmap wants bottom-up scan lines; clear the AND-mask bit where the pixel is visible.
            size_t row = (size_t)(size - 1 - y) * (size_t)mask_stride;
            mask_bits[row + (size_t)(x >> 3)] &= (unsigned char)~(0x80u >> (x & 7));
        }
    }

    HBITMAP mask = CreateBitmap(size, size, 1, 1, mask_bits);
    free(mask_bits);
    if (!mask) {
        DeleteObject(color);
        return NULL;
    }

    ICONINFO info;
    info.fIcon = TRUE;
    info.xHotspot = 0;
    info.yHotspot = 0;
    info.hbmMask = mask;
    info.hbmColor = color;
    HICON icon = CreateIconIndirect(&info);
    DeleteObject(mask);
    DeleteObject(color);
    return icon;
}

int gameboost_set_window_icon(const unsigned char *rgba, size_t len, uint64_t w, uint64_t h) {
    if (!rgba || w == 0 || h == 0 || w > 4096 || h > 4096) return -1;
    if (len < w * h * 4) return -1;

    WindowSearch search;
    search.pid = GetCurrentProcessId();
    search.fallback = NULL;
    search.titled = NULL;
    EnumWindows(find_window_cb, (LPARAM)&search);
    HWND hwnd = search.titled ? search.titled : search.fallback;
    if (!hwnd) return 0;

    int big_size = GetSystemMetrics(SM_CXICON);
    if (big_size < 64) big_size = 64;
    if (big_size > 256) big_size = 256;
    int small_size = GetSystemMetrics(SM_CXSMICON);
    if (small_size < 16) small_size = 16;
    if (small_size > 64) small_size = 64;

    HICON big_hicon = icon_from_rgba(rgba, (int)w, (int)h, big_size);
    HICON small_hicon = icon_from_rgba(rgba, (int)w, (int)h, small_size);
    if (!big_hicon || !small_hicon) {
        if (big_hicon) DestroyIcon(big_hicon);
        if (small_hicon) DestroyIcon(small_hicon);
        return -2;
    }

    g_big_icon = big_hicon;
    g_small_icon = small_hicon;
    (void)SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)big_hicon);
    (void)SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)small_hicon);
    (void)SetClassLongPtrW(hwnd, GCLP_HICON, (LONG_PTR)big_hicon);
    (void)SetClassLongPtrW(hwnd, GCLP_HICONSM, (LONG_PTR)small_hicon);
    (void)RedrawWindow(hwnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
    return 1;
}
