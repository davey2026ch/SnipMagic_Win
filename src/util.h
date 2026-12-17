#pragma once

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <memory>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <functional>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "msimg32.lib")
#pragma comment(lib, "imm32.lib")

namespace util {

inline std::wstring GetExeDir() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring p(buf);
    size_t pos = p.find_last_of(L"\\/");
    return pos == std::wstring::npos ? p : p.substr(0, pos);
}

inline std::wstring GetIniPath() {
    // 注意：util.h 不引入 version.h（避免循环），新 ini 名在此保持字面量，
    // 与 version.h 的 APP_INI_NAME 保持一致；改名时两处需同步
    std::wstring newPath = GetExeDir() + L"\\SnipMagic.ini";
    // 旧版配置迁移：截图工具.ini → SnipMagic.ini（保留 token 等用户配置）
    if (GetFileAttributesW(newPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::wstring legacy = GetExeDir() + L"\\截图工具.ini";
        if (GetFileAttributesW(legacy.c_str()) != INVALID_FILE_ATTRIBUTES) {
            MoveFileW(legacy.c_str(), newPath.c_str());
        }
    }
    return newPath;
}

inline std::wstring Format(const wchar_t* fmt, ...) {
    wchar_t buf[512];
    va_list ap;
    va_start(ap, fmt);
    _vsnwprintf_s(buf, _TRUNCATE, fmt, ap);
    va_end(ap);
    return buf;
}

// 去掉首尾空白（空格/Tab/换行/全角空格/零宽）
inline std::wstring TrimToken(const std::wstring& s) {
    if (s.empty()) return {};
    auto isBlank = [](wchar_t c) -> bool {
        return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n' ||
               c == L'\u00A0' || c == L'\u3000' || c == L'\u200B' || c == L'\uFEFF';
    };
    size_t b = 0, e = s.size();
    while (b < e && isBlank(s[b])) ++b;
    while (e > b && isBlank(s[e - 1])) --e;
    return s.substr(b, e - b);
}

inline std::wstring ToHex(COLORREF c) {
    wchar_t buf[16];
    swprintf_s(buf, L"#%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
    return buf;
}

inline COLORREF ParseHex(const std::wstring& s) {
    std::wstring t;
    for (wchar_t ch : s) {
        if (iswxdigit(static_cast<wint_t>(ch))) t.push_back(ch);
    }
    if (t.size() >= 6) {
        unsigned r = 0, g = 0, b = 0;
        swscanf_s(t.c_str(), L"%02x%02x%02x", &r, &g, &b);
        return RGB(r & 0xFF, g & 0xFF, b & 0xFF);
    }
    return RGB(0, 0, 0);
}

inline Gdiplus::Color ToGpColor(COLORREF c, BYTE alpha = 255) {
    return Gdiplus::Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c));
}

inline COLORREF FromGpColor(const Gdiplus::Color& c) {
    return RGB(c.GetR(), c.GetG(), c.GetB());
}

inline void InflateRectF(Gdiplus::RectF& r, float dx, float dy) {
    r.X -= dx; r.Y -= dy; r.Width += dx * 2; r.Height += dy * 2;
}

inline bool PtInRectF(const Gdiplus::RectF& r, float x, float y) {
    return x >= r.X && y >= r.Y && x <= r.X + r.Width && y <= r.Y + r.Height;
}

inline Gdiplus::RectF NormalizeRectF(float x1, float y1, float x2, float y2) {
    float l = (std::min)(x1, x2), t = (std::min)(y1, y2);
    float r = (std::max)(x1, x2), b = (std::max)(y1, y2);
    return Gdiplus::RectF(l, t, r - l, b - t);
}

// Distance from point to segment
inline float DistToSegment(float px, float py, float x1, float y1, float x2, float y2) {
    float dx = x2 - x1, dy = y2 - y1;
    float len2 = dx * dx + dy * dy;
    if (len2 < 1e-6f) {
        float ax = px - x1, ay = py - y1;
        return std::sqrt(ax * ax + ay * ay);
    }
    float t = ((px - x1) * dx + (py - y1) * dy) / len2;
    t = (std::max)(0.0f, (std::min)(1.0f, t));
    float cx = x1 + t * dx, cy = y1 + t * dy;
    float ax = px - cx, ay = py - cy;
    return std::sqrt(ax * ax + ay * ay);
}

// HSL <-> RGB for color wheel
inline void RGBtoHSL(COLORREF c, float& h, float& s, float& l) {
    float r = GetRValue(c) / 255.0f;
    float g = GetGValue(c) / 255.0f;
    float b = GetBValue(c) / 255.0f;
    float mx = (std::max)({r, g, b});
    float mn = (std::min)({r, g, b});
    l = (mx + mn) * 0.5f;
    if (mx == mn) { h = s = 0; return; }
    float d = mx - mn;
    s = l > 0.5f ? d / (2.0f - mx - mn) : d / (mx + mn);
    if (mx == r) h = (g - b) / d + (g < b ? 6.0f : 0.0f);
    else if (mx == g) h = (b - r) / d + 2.0f;
    else h = (r - g) / d + 4.0f;
    h *= 60.0f;
}

inline float Hue2RGB(float p, float q, float t) {
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0f / 6) return p + (q - p) * 6 * t;
    if (t < 0.5f) return q;
    if (t < 2.0f / 3) return p + (q - p) * (2.0f / 3 - t) * 6;
    return p;
}

inline COLORREF HSLtoRGB(float h, float s, float l) {
    if (s <= 0.0001f) {
        BYTE v = static_cast<BYTE>(l * 255);
        return RGB(v, v, v);
    }
    float q = l < 0.5f ? l * (1 + s) : l + s - l * s;
    float p = 2 * l - q;
    float hn = h / 360.0f;
    float r = Hue2RGB(p, q, hn + 1.0f / 3);
    float g = Hue2RGB(p, q, hn);
    float b = Hue2RGB(p, q, hn - 1.0f / 3);
    return RGB(static_cast<BYTE>(r * 255), static_cast<BYTE>(g * 255), static_cast<BYTE>(b * 255));
}

// 弹窗定位：以 owner 所在显示器的工作区居中（多屏时弹窗跟主窗口走，不固定在主屏）
// 返回窗口左上角坐标（屏幕坐标）
inline POINT CenterOnMonitorOf(HWND owner, int outerW, int outerH) {
    RECT wa = {};
    HMONITOR mon = owner ? MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST) : nullptr;
    MONITORINFO mi = { sizeof(mi) };
    if (mon && GetMonitorInfoW(mon, &mi)) {
        wa = mi.rcWork;
    } else {
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    }
    POINT pt;
    pt.x = wa.left + ((wa.right - wa.left) - outerW) / 2;
    pt.y = wa.top + ((wa.bottom - wa.top) - outerH) / 2;
    if (pt.x < wa.left) pt.x = wa.left;
    if (pt.y < wa.top) pt.y = wa.top;
    return pt;
}

inline int GetDpiForWindowSafe(HWND hwnd) {    UINT dpi = 96;
    // GetDpiForWindow is Win10 1607+
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        typedef UINT(WINAPI* Fn)(HWND);
        auto fn = reinterpret_cast<Fn>(GetProcAddress(user32, "GetDpiForWindow"));
        if (fn) {
            dpi = fn(hwnd);
            if (dpi > 0) return static_cast<int>(dpi);
        }
    }
    HDC hdc = GetDC(hwnd);
    if (hdc) {
        dpi = GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(hwnd, hdc);
    }
    return dpi > 0 ? static_cast<int>(dpi) : 96;
}

inline int Scale(int v, int dpi) {
    return MulDiv(v, dpi, 96);
}

// 某个屏幕坐标所在显示器的 DPI（鼠标跨屏时按"光标那块屏"算光标尺寸）
inline int DpiForPoint(POINT pt) {
    HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (mon) {
        typedef HRESULT(WINAPI* Fn)(HMONITOR, int, UINT*, UINT*);
        static Fn fn = nullptr;
        static bool inited = false;
        if (!inited) {
            inited = true;
            HMODULE sh = LoadLibraryW(L"shcore.dll");
            if (sh) fn = reinterpret_cast<Fn>(GetProcAddress(sh, "GetDpiForMonitor"));
        }
        if (fn) {
            UINT dx = 0, dy = 0;
            if (SUCCEEDED(fn(mon, 0 /*MDT_EFFECTIVE_DPI*/, &dx, &dy)) && dx > 0)
                return static_cast<int>(dx);
        }
    }
    return 96;
}

// 系统光标尺寸（按指定 DPI 取；Win10 1607+ 用 GetSystemMetricsForDpi）
inline int SystemCursorSize(int dpi) {
    typedef int(WINAPI* Fn)(int, UINT);
    static Fn fn = nullptr;
    static bool inited = false;
    if (!inited) {
        inited = true;
        HMODULE u = GetModuleHandleW(L"user32.dll");
        if (u) fn = reinterpret_cast<Fn>(GetProcAddress(u, "GetSystemMetricsForDpi"));
    }
    int v = fn ? fn(SM_CXCURSOR, static_cast<UINT>(dpi > 0 ? dpi : 96)) : 0;
    if (v <= 0) v = GetSystemMetrics(SM_CXCURSOR);
    return v > 0 ? v : 32;
}

// 把当前鼠标箭头画到 DC 上（originScreen = 该 DC 左上角对应的屏幕坐标）。
// BitBlt 抓屏本身不含光标，"要带箭头"的画面就得用它补画。
inline void DrawCursorOnDC(HDC dc, POINT originScreen) {
    if (!dc) return;
    CURSORINFO ci = { sizeof(CURSORINFO) };
    if (!GetCursorInfo(&ci)) return;
    if (!(ci.flags & CURSOR_SHOWING) || !ci.hCursor) return;

    const POINT pt = { ci.ptScreenPos.x - originScreen.x, ci.ptScreenPos.y - originScreen.y };
    const int dpi = DpiForPoint(ci.ptScreenPos);
    const int size = SystemCursorSize(dpi);

    // DrawIconEx 的 xy 是"图标左上角"，GetCursorInfo 给的却是热点（箭尖），
    // 两者按缩放比例换算；热点需要图标位图的原始尺寸
    ICONINFO ii = {};
    int hotspotX = 0, hotspotY = 0;
    int origW = size, origH = size;
    if (GetIconInfo(ci.hCursor, &ii)) {
        hotspotX = static_cast<int>(ii.xHotspot);
        hotspotY = static_cast<int>(ii.yHotspot);
        BITMAP bm = {};
        if (ii.hbmMask && GetObjectW(ii.hbmMask, sizeof(bm), &bm)) {
            origW = bm.bmWidth > 0 ? bm.bmWidth : size;
            origH = bm.bmHeight > 0 ? bm.bmHeight : size;
            if (origH >= origW * 2) origH = origW;   // 32 位带 alpha 的掩码是两倍高
        }
        if (ii.hbmColor) DeleteObject(ii.hbmColor);
        if (ii.hbmMask) DeleteObject(ii.hbmMask);
    }
    const int dx = pt.x - (origW > 0 ? MulDiv(hotspotX, size, origW) : 0);
    const int dy = pt.y - (origH > 0 ? MulDiv(hotspotY, size, origH) : 0);
    DrawIconEx(dc, dx, dy, ci.hCursor, size, size, 0, nullptr, DI_NORMAL);
}


// Create HBITMAP from GDI+ Bitmap
inline HBITMAP BitmapToHBITMAP(Gdiplus::Bitmap* bmp) {
    if (!bmp) return nullptr;
    HBITMAP hbm = nullptr;
    bmp->GetHBITMAP(Gdiplus::Color(0, 0, 0, 0), &hbm);
    return hbm;
}

inline std::unique_ptr<Gdiplus::Bitmap> HBITMAPToBitmap(HBITMAP hbm) {
    if (!hbm) return nullptr;
    return std::make_unique<Gdiplus::Bitmap>(hbm, nullptr);
}

// Pixelate a GDI+ bitmap region into a new bitmap
inline std::unique_ptr<Gdiplus::Bitmap> PixelateBitmap(Gdiplus::Bitmap* src, int x, int y, int w, int h, int block) {
    if (!src || w <= 0 || h <= 0 || block < 1) return nullptr;
    x = (std::max)(0, x);
    y = (std::max)(0, y);
    w = (std::min)(w, static_cast<int>(src->GetWidth()) - x);
    h = (std::min)(h, static_cast<int>(src->GetHeight()) - y);
    if (w <= 0 || h <= 0) return nullptr;

    auto out = std::make_unique<Gdiplus::Bitmap>(w, h, PixelFormat32bppARGB);
    Gdiplus::Graphics g(out.get());
    g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    g.SetSmoothingMode(Gdiplus::SmoothingModeNone);

    int sw = (std::max)(1, w / block);
    int sh = (std::max)(1, h / block);
    // Downscale then upscale for blocky mosaic
    Gdiplus::Bitmap tiny(sw, sh, PixelFormat32bppARGB);
    {
        Gdiplus::Graphics gt(&tiny);
        gt.SetInterpolationMode(Gdiplus::InterpolationModeLowQuality);
        gt.DrawImage(src, Gdiplus::Rect(0, 0, sw, sh), x, y, w, h, Gdiplus::UnitPixel);
    }
    g.DrawImage(&tiny, Gdiplus::Rect(0, 0, w, h), 0, 0, sw, sh, Gdiplus::UnitPixel);
    return out;
}

// 把位图按目标矩形贴到画布上，且不在四周留下「亮边」。
// GDI+ 默认把位图之外的透明像素也算进插值，因此只要目标矩形不是整数像素、
// 或发生了缩放，图像最外圈就会被抬亮成一圈浅浅的边框（粘贴图片时最明显）。
// wrap-mode 让边缘采样取图内像素：1:1 整位贴图仍然逐像素一致，缩放时也没有亮边。
inline void DrawImageNoEdgeHalo(Gdiplus::Graphics& g, Gdiplus::Image* img,
                                const Gdiplus::RectF& dst) {
    if (!img) return;
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    Gdiplus::ImageAttributes ia;
    ia.SetWrapMode(Gdiplus::WrapModeTileFlipXY);
    g.DrawImage(img, dst, 0, 0,
                static_cast<Gdiplus::REAL>(img->GetWidth()),
                static_cast<Gdiplus::REAL>(img->GetHeight()),
                Gdiplus::UnitPixel, &ia);
}

// Crop region from bitmap
inline std::unique_ptr<Gdiplus::Bitmap> CropBitmap(Gdiplus::Bitmap* src, int x, int y, int w, int h) {
    if (!src || w <= 0 || h <= 0) return nullptr;
    x = (std::max)(0, x);
    y = (std::max)(0, y);
    int maxW = static_cast<int>(src->GetWidth()) - x;
    int maxH = static_cast<int>(src->GetHeight()) - y;
    if (maxW <= 0 || maxH <= 0) return nullptr;
    w = (std::min)(w, maxW);
    h = (std::min)(h, maxH);
    auto out = std::make_unique<Gdiplus::Bitmap>(w, h, PixelFormat32bppARGB);
    Gdiplus::Graphics g(out.get());
    g.DrawImage(src, Gdiplus::Rect(0, 0, w, h), x, y, w, h, Gdiplus::UnitPixel);
    return out;
}

// Add a 1px border along the image edge (inside, size unchanged).
// Used for screenshots copied to external apps so they stay visible on white pages.
inline std::unique_ptr<Gdiplus::Bitmap> AddInnerBorder(Gdiplus::Bitmap* src,
                                                       Gdiplus::Color color) {
    if (!src) return nullptr;
    int w = static_cast<int>(src->GetWidth());
    int h = static_cast<int>(src->GetHeight());
    if (w <= 2 || h <= 2) return nullptr;
    auto out = std::make_unique<Gdiplus::Bitmap>(w, h, PixelFormat32bppARGB);
    Gdiplus::Graphics g(out.get());
    g.SetInterpolationMode(Gdiplus::InterpolationModeNearestNeighbor);
    g.SetSmoothingMode(Gdiplus::SmoothingModeNone);
    g.DrawImage(src, Gdiplus::Rect(0, 0, w, h), 0, 0, w, h, Gdiplus::UnitPixel);
    // Four explicit 1px edge fills — deterministic, unlike a 1px pen stroke
    // which can fall outside the bitmap due to pixel alignment.
    Gdiplus::SolidBrush b(color);
    g.FillRectangle(&b, 0, 0, w, 1);          // top
    g.FillRectangle(&b, 0, h - 1, w, 1);      // bottom
    g.FillRectangle(&b, 0, 0, 1, h);          // left
    g.FillRectangle(&b, w - 1, 0, 1, h);      // right
    return out;
}

// PNG 编码到内存（供剪贴板 PNG 格式等使用）
inline bool BitmapToPngMem(Gdiplus::Bitmap* bmp, std::vector<BYTE>& out) {
    out.clear();
    if (!bmp) return false;
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (!size) return false;
    std::vector<BYTE> buf(size);
    auto* info = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(num, size, info);
    CLSID clsid{};
    bool found = false;
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(info[i].MimeType, L"image/png") == 0) {
            clsid = info[i].Clsid;
            found = true;
            break;
        }
    }
    if (!found) return false;
    IStream* stream = nullptr;
    if (CreateStreamOnHGlobal(nullptr, TRUE, &stream) != S_OK) return false;
    bool ok = false;
    LARGE_INTEGER zero = {};
    if (bmp->Save(stream, &clsid, nullptr) == Gdiplus::Ok) {
        STATSTG stg{};
        if (stream->Seek(zero, STREAM_SEEK_SET, nullptr) == S_OK &&
            stream->Stat(&stg, STATFLAG_NONAME) == S_OK && stg.cbSize.QuadPart > 0) {
            out.resize(static_cast<size_t>(stg.cbSize.QuadPart));
            ULONG read = 0;
            if (stream->Read(out.data(), static_cast<ULONG>(out.size()), &read) == S_OK &&
                read == out.size()) {
                ok = true;
            }
        }
    }
    stream->Release();
    if (!ok) out.clear();
    return ok;
}

// ---------- CF_HTML（"HTML Format"）支持 ----------
// Foxmail 等网页式编辑器的写邮件窗口插图片只认 "HTML Format"（CF_HTML），
// 不认裸位图（CF_DIB）。该格式内容是一段 HTML，含一个 <img>。
// 图片源的选型（实测结论，2026-09-26）：
//  - Word 对剪贴板 HTML 里的图片只认 base64 内嵌（data URI），file:/// 路径
//    会被静默跳过（表现为空白页）；且 Word 优先消费 HTML 格式而非 CF_DIB；
//  - Foxmail 等编辑器对 file:/// 引用支持良好，但老 IE 内核对超过 32KB 的
//    data URI 不支持。
//  所以：src 用 data URI（Word/现代内核都吃），并挂 onerror 兜底回退到
//  file:/// 临时文件（老 IE 内核 data URI 超限时走这条）。
// 临时 PNG 文件仍会落盘（供兜底引用），超过 24 小时自动清理。

inline std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                                nullptr, 0, nullptr, nullptr);
    if (n <= 0) return {};
    std::string out(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()),
                        &out[0], n, nullptr, nullptr);
    return out;
}

inline std::string Base64Encode(const unsigned char* data, size_t len) {
    static const char* tbl =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((len + 2) / 3 * 4);
    for (size_t i = 0; i < len; i += 3) {
        unsigned v = static_cast<unsigned>(data[i]) << 16;
        if (i + 1 < len) v |= static_cast<unsigned>(data[i + 1]) << 8;
        if (i + 2 < len) v |= static_cast<unsigned>(data[i + 2]);
        out += tbl[(v >> 18) & 63];
        out += tbl[(v >> 12) & 63];
        out += (i + 1 < len) ? tbl[(v >> 6) & 63] : '=';
        out += (i + 2 < len) ? tbl[v & 63] : '=';
    }
    return out;
}

inline std::string Base64Encode(const std::vector<BYTE>& data) {
    return Base64Encode(data.data(), data.size());
}

// ---------- 复制目标识别：决定要不要往剪贴板放 CF_HTML ----------
// 背景（2026-12-17 修「粘贴到网页富文本编辑器，保存后图片丢失」）：
//   网页编辑器（wangEditor / UEditor 等）粘贴时如果看见 "HTML Format"，会直接采用
//   里面的 HTML（我们是 <img src="data:image/png;base64,...">），而不是走它自己的
//   「图片另存/上传」逻辑；这类系统的后端保存时又会过滤 data: 图片，结果保存后图片消失。
//   其他截图软件只放位图/PNG，编辑器便走自己的上传流程，所以正常。
//   而 Word/WPS/Foxmail 又确实需要 CF_HTML（WPS 靠它把整屏图夹到正文宽，Foxmail 只认它）。
//   所以按「截图前前台是哪个程序」自动分流：办公/邮件软件给 HTML，其余（浏览器、聊天、
//   网页壳应用等）只给 CF_DIB + PNG + 显式位图，跟主流截图软件一致。
inline std::wstring ProcessBaseNameLower(DWORD pid) {
    if (!pid) return L"";
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return L"";
    wchar_t path[1024] = {};
    DWORD len = 1024;
    std::wstring name;
    if (QueryFullProcessImageNameW(h, 0, path, &len)) {
        std::wstring s(path, len);
        size_t pos = s.find_last_of(L"\\/");
        name = (pos == std::wstring::npos) ? s : s.substr(pos + 1);
    }
    CloseHandle(h);
    for (auto& c : name) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    }
    return name;
}

// 当前前台窗口对应的进程名（小写，如 "chrome.exe"）；取不到返回空串
inline std::wstring ForegroundProcessName() {
    HWND fg = GetForegroundWindow();
    if (!fg) return L"";
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    return ProcessBaseNameLower(pid);
}

// 只有这些「办公 / 邮件」类程序才需要 CF_HTML：Word / Excel / PPT / Outlook / WPS /
// Foxmail / Thunderbird 等。浏览器、聊天软件、未知程序一律不给，避免网页编辑器误走
// data URI 分支。白名单之外要加就加在这里（名字按小写 exe 名）。
inline bool IsOfficeHtmlTarget(const std::wstring& exeName) {
    std::wstring n = exeName;
    for (auto& c : n) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
    }
    if (n.empty()) return false;
    static const wchar_t* kTargets[] = {
        L"winword.exe", L"excel.exe", L"powerpnt.exe", L"outlook.exe",
        L"onenote.exe",  L"mspub.exe", L"visio.exe",   L"olk.exe",
        L"wps.exe",      L"et.exe",    L"wpp.exe",
        L"foxmail.exe",  L"thunderbird.exe", L"betterbird.exe", L"winmail.exe",
        L"dreammail.exe", L"emclient.exe",
    };
    for (const wchar_t* t : kTargets) {
        if (n == t) return true;
    }
    return false;
}

// 剪贴板 HTML 引用的临时图片目录。只在「邮件客户端兼容」开关打开时才用得上，
// 默认完全不写这个目录（截图内容全程留在内存里）。
inline std::wstring ClipboardTempDir() {
    wchar_t temp[MAX_PATH] = {};
    if (!GetTempPathW(MAX_PATH, temp)) return L"";
    return std::wstring(temp) + L"SnipMagicClip";
}

// 删除失败（被杀软/索引服务短暂占用、只读属性）时重试几次，避免清理动作悄悄失效
inline bool DeleteFileRobust(const std::wstring& path) {
    for (int i = 0; i < 10; ++i) {
        if (DeleteFileW(path.c_str())) return true;
        SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_NORMAL);
        Sleep(20);
    }
    return false;
}

// 清空临时目录里的全部 PNG。
//   removeDir=true（启动/退出/关开关时用）：连空目录一起删掉，不留空壳；
//   removeDir=false（复制过程中用）：只删文件不删目录——反复「删目录→重建」
//   会撞上 Windows 的目录删除挂起，导致紧接着建文件失败。
inline void PurgeClipboardTempFiles(bool removeDir = true) {
    std::wstring dir = ClipboardTempDir();
    if (dir.empty()) return;
    WIN32_FIND_DATAW fd = {};
    HANDLE h = FindFirstFileW((dir + L"\\*.png").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            DeleteFileRobust(dir + L"\\" + fd.cFileName);
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (removeDir) {
        for (int i = 0; i < 5 && !RemoveDirectoryW(dir.c_str()); ++i) Sleep(10);
    }
}

// 生成 CF_HTML 并放上剪贴板。图片默认只以 data URI 内嵌，**完全不落盘**；
// 只有 allowTempFile=true（设置里勾了「邮件客户端兼容」）才会额外在
// %TEMP%\SnipMagicClip\ 写一张 PNG，给只认文件路径的邮件客户端取用。
// 文件名固定为 clip_current.png —— 每次覆盖同一份，磁盘上从数量上就不可能超过一张，
// 也就不需要在复制过程中删文件（少一次失败机会）。退出/启动/关开关时整体清掉。
// 任何一步失败都静默返回（CF_DIB / PNG 格式已在前面设置，不影响其他软件）。
// CF_HTML 规范：头部 4 个 10 位十进制偏移按 UTF-8 字节计算；四个字段名长度
// 各不相同（StartFragment: 是 14 字符），所以头长不固定——先格式化一次测出
// 实际头长，再回填真实偏移（偏移恒为 10 位数字，回填不改变头长）。
//
// ★ 粘贴到 Word / WPS 的显示尺寸（2026-12-11 修「图片溢出页面」）：
//   两个引擎脾气不同，本机实测结论：
//   · WPS Writer 12.1（本机默认 .docx 程序，连 Word.Application 这个 ProgID 也被它占了）：
//     **只认 <img> 的 width/height 属性**，按 px 解释、96dpi 折磅（1px = 0.75pt）；
//     CSS 的 width:100% / max-width / 400pt / 6.5in 全被忽略，退回图片原始像素；
//     而且图片比正文栏宽时**不会自动缩**——整屏截图就按 20in 插进去，溢出页面。
//   · Microsoft Word 16.0：同样只认属性，但比栏宽时会自己缩到栏宽。
//   实测对照（原图 2000×1000，A4+3.17cm 页边距的正文栏宽 415.3pt）：
//       width="2000"             WPS->1500pt（溢出）     Word->415.3pt（自动缩）
//       width="100%"             WPS->1500pt（属性无效）
//       style="width:100%"       WPS->1500pt（CSS 无效）
//       style="width:400pt"      WPS->1500pt（CSS 无效）
//       style="width:6.5in"      WPS->1500pt（CSS 无效）
//       width="400" height="200" WPS->300pt（生效）      Word->300pt（同样生效）
//   唯一管用的旋钮就是属性里那个像素数字 —— 于是把显示宽度夹到 A4 正文宽以内：
//   14.65cm ≈ 554px，取 550px（412.5pt，比栏宽窄 0.1cm，肉眼无差别）。
//   代价：Word 本来会自己缩到 415.3pt，现在 412.5pt（差 0.7%，看不出）；
//   收益：WPS 不再溢出。只影响「显示多大」——文档里存的仍是原始像素
//   （存成 docx 后 word/media 里还是 2000×1400），事后手动拉大不糊。
//   ini 里 CopyFitWidthPx 可改这个上限（0 = 不缩放，按原始像素插入）。
const int kWordFitWidthPx = 550;

// 算出 CF_HTML 里要写的显示尺寸（像素）：宽度超过 fitPx 就等比缩到 fitPx，
// 否则原样。放成独立函数是为了能脱离剪贴板做单元验证。
inline void HtmlDisplaySize(UINT w, UINT h, int fitPx, UINT& outW, UINT& outH) {
    outW = w;
    outH = h;
    if (fitPx > 0 && w > static_cast<UINT>(fitPx)) {
        outW = static_cast<UINT>(fitPx);
        outH = static_cast<UINT>(static_cast<double>(h) * fitPx / w + 0.5);
        if (outH < 1) outH = 1;
    }
}

// ---------- 剪贴板「按前台目标补/撤 CF_HTML」----------
// 浏览器/网页编辑器不能看到 "HTML Format"（会优先插 data URI 图片，保存时被后台过滤）；
// 但 Foxmail/Word/WPS 等办公/邮件软件又必须靠它贴图/控制显示宽度。
// 复制时先只放 CF_DIB + PNG（浏览器安全），同时记下这张图；主程序用 100ms 定时器盯前台
// 进程：切到 Foxmail/Word/WPS 时把 CF_HTML 补进当前剪贴板（不用重写位图），切回浏览器/其他
// 程序时再撤掉 HTML（重建 CF_DIB+PNG）。这样不再依赖「截图那一刻谁在前台」。
inline HWND& ClipboardOwnerWindow() {
    static HWND h = nullptr;
    return h;
}
inline void SetClipboardOwnerWindow(HWND h) { ClipboardOwnerWindow() = h; }

inline constexpr UINT_PTR kClipboardWatchTimerId = 4; // App WM_TIMER 里处理

struct ClipboardTargetState {
    bool active = false;      // 正在盯这份由本程序放入的剪贴板
    bool htmlPresent = false; // 当前剪贴板里是否已放 CF_HTML
    bool allowTempFile = false;
    int fitWidthPx = 550;
    UINT w = 0, h = 0;
    DWORD seq = 0;            // 最近一次由我们写入后的剪贴板序号
    HWND lastFg = nullptr;    // 上次检查时的前台窗口（没换前台就不必重复查进程）
    bool lastWantHtml = false;
    std::vector<BYTE> dib;    // CF_DIB 原始字节（撤 HTML 时重建用）
    std::vector<BYTE> png;    // PNG 字节
    std::vector<BYTE> html;   // 已生成的 CF_HTML 字节（含 NUL）
};
inline ClipboardTargetState& ClipboardTargetStateRef() {
    static ClipboardTargetState st;
    return st;
}
inline void ResetClipboardTargetState() {
    ClipboardTargetStateRef() = ClipboardTargetState{};
}

// 生成 CF_HTML 的完整字节（含末尾 NUL），同时按 allowTempFile 决定是否落临时 PNG。
inline std::vector<BYTE> BuildClipboardHtmlPayload(const std::vector<BYTE>& png, UINT w, UINT h,
                                                   bool allowTempFile, int fitWidthPx) {
    if (png.empty()) return {};

    // 文件形式的引用地址（只有开了兼容开关才生成）
    std::string uri;
    if (allowTempFile) {
        std::wstring dir = ClipboardTempDir();
        if (!dir.empty()) {
            CreateDirectoryW(dir.c_str(), nullptr); // 已存在时失败属正常
            std::wstring file = dir + L"\\clip_current.png";
            // TEMPORARY：提示缓存管理器尽量把内容留在内存、不做延迟写回
            HANDLE hf = INVALID_HANDLE_VALUE;
            for (int i = 0; i < 3; ++i) {
                hf = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                 FILE_ATTRIBUTE_TEMPORARY | FILE_ATTRIBUTE_NOT_CONTENT_INDEXED,
                                 nullptr);
                if (hf != INVALID_HANDLE_VALUE) break;
                Sleep(20);
            }
            if (hf != INVALID_HANDLE_VALUE) {
                DWORD written = 0;
                WriteFile(hf, png.data(), static_cast<DWORD>(png.size()), &written, nullptr);
                CloseHandle(hf);
                if (written == png.size()) {
                    // 文件路径 → file:/// URI（UTF-8 + 百分号编码，反斜杠转正斜杠）
                    std::wstring fwd = file;
                    for (auto& c : fwd) if (c == L'\\') c = L'/';
                    std::string utf8 = WideToUtf8(fwd);
                    uri = "file:///";
                    static const char* hex = "0123456789ABCDEF";
                    for (unsigned char c : utf8) {
                        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                            (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' ||
                            c == '~' || c == '/') {
                            uri += static_cast<char>(c);
                        } else {
                            uri += '%';
                            uri += hex[c >> 4];
                            uri += hex[c & 0x0F];
                        }
                    }
                }
            }
        }
    } else {
        // 默认模式：如果上一次开过兼容、磁盘上还留着那张图，顺手清掉（不删目录）
        PurgeClipboardTempFiles(false);
    }

    // 显示尺寸：比 fitWidthPx 宽就等比缩小（fitWidthPx<=0 表示不缩放，保持原始像素）
    UINT dw = w, dh = h;
    HtmlDisplaySize(w, h, fitWidthPx, dw, dh);

    std::string frag = "<img src=\"data:image/png;base64," + Base64Encode(png) +
                       "\" width=\"" + std::to_string(dw) + "\" height=\"" + std::to_string(dh) +
                       "\"";
    if (!uri.empty()) frag += " onerror=\"this.onerror=null;this.src='" + uri + "'\"";
    frag += ">";
    std::string pre = "<html><body>\r\n<!--StartFragment-->\r\n";
    std::string post = "\r\n<!--EndFragment-->\r\n</body></html>";
    std::string html = pre + frag + post;

    const char* kHeaderFmt =
        "Version:0.9\r\nStartHTML:%010zu\r\nEndHTML:%010zu\r\n"
        "StartFragment:%010zu\r\nEndFragment:%010zu\r\n";
    char header[128] = {};
    _snprintf_s(header, _TRUNCATE, kHeaderFmt, 0, 0, 0, 0);
    size_t headerLen = strlen(header); // 占位与真实值位数相同，头长不变
    _snprintf_s(header, _TRUNCATE, kHeaderFmt,
                headerLen, headerLen + html.size(),
                headerLen + pre.size(), headerLen + pre.size() + frag.size());
    if (strlen(header) != headerLen) return {}; // 头部长度异常则放弃，避免产出坏格式

    std::string full = std::string(header) + html;
    std::vector<BYTE> out(full.begin(), full.end());
    out.push_back(0); // 与老实现一致：剪贴板内存末尾带 NUL
    return out;
}

inline void SetClipboardHtmlFormat(UINT fmt, const std::vector<BYTE>& png, UINT w, UINT h,
                                   bool allowTempFile, int fitWidthPx = kWordFitWidthPx) {
    if (png.empty()) return;
    std::vector<BYTE> full = BuildClipboardHtmlPayload(png, w, h, allowTempFile, fitWidthPx);
    if (full.empty()) return;
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, full.size());
    if (!hMem) return;
    if (void* p = GlobalLock(hMem)) {
        memcpy(p, full.data(), full.size());
        GlobalUnlock(hMem);
        if (SetClipboardData(fmt, hMem) == nullptr) {
            GlobalFree(hMem); // 系统未接管，自己释放
        }
    } else {
        GlobalFree(hMem);
    }
}

// 把一段字节以指定剪贴板格式放进当前已打开的剪贴板（调用方保证已 OpenClipboard）
inline bool SetClipboardBytes(UINT fmt, const void* data, size_t len) {
    if (!fmt || !data || !len) return false;
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, len);
    if (!h) return false;
    if (void* p = GlobalLock(h)) {
        memcpy(p, data, len);
        GlobalUnlock(h);
        if (SetClipboardData(fmt, h) == nullptr) {
            GlobalFree(h);
            return false;
        }
        return true;
    }
    GlobalFree(h);
    return false;
}

// 给当前这份（仍是自己的）剪贴板补上 CF_HTML（不重写 CF_DIB/PNG）
inline bool AddClipboardHtmlNow(HWND owner, ClipboardTargetState& st) {
    UINT htmlFmt = RegisterClipboardFormatW(L"HTML Format");
    if (!htmlFmt) return false;
    if (st.html.empty()) {
        st.html = BuildClipboardHtmlPayload(st.png, st.w, st.h, st.allowTempFile, st.fitWidthPx);
    }
    if (st.html.empty()) return false;
    bool opened = false;
    for (int i = 0; i < 5 && !opened; ++i) {
        opened = OpenClipboard(owner) != FALSE;
        if (!opened) Sleep(10);
    }
    if (!opened) return false;
    if (GetClipboardOwner() != owner) {
        CloseClipboard();
        return false;
    }
    bool ok = SetClipboardBytes(htmlFmt, st.html.data(), st.html.size());
    CloseClipboard();
    if (ok) {
        st.htmlPresent = true;
        st.seq = GetClipboardSequenceNumber();
    }
    return ok;
}

// 把当前剪贴板里的 CF_HTML 撤掉：按保存的 CF_DIB+PNG 重建，浏览器恢复只看到位图
inline bool RemoveClipboardHtmlNow(HWND owner, ClipboardTargetState& st) {
    bool opened = false;
    for (int i = 0; i < 5 && !opened; ++i) {
        opened = OpenClipboard(owner) != FALSE;
        if (!opened) Sleep(10);
    }
    if (!opened) return false;
    if (GetClipboardOwner() != owner) {
        CloseClipboard();
        return false;
    }
    EmptyClipboard();
    bool ok = SetClipboardBytes(CF_DIB, st.dib.data(), st.dib.size());
    if (UINT pngFmt = RegisterClipboardFormatW(L"PNG")) {
        ok = SetClipboardBytes(pngFmt, st.png.data(), st.png.size()) && ok;
    }
    CloseClipboard();
    if (ok) {
        st.htmlPresent = false;
        std::vector<BYTE>().swap(st.html);
        st.seq = GetClipboardSequenceNumber();
        // HTML 撤掉后兼容用的临时 PNG 已无人引用，清掉（不删目录）
        PurgeClipboardTempFiles(false);
    }
    return ok;
}

// 主程序 WM_TIMER 每 100ms 调一次：剪贴板仍是自己刚放的那份时，按当前前台程序决定
// CF_HTML 的取/舍；一旦剪贴板被别的程序替换或清空，就停止监视并释放保存的数据。
inline void UpdateClipboardTargetWatch(HWND owner) {
    ClipboardTargetState& st = ClipboardTargetStateRef();
    if (!owner || !IsWindow(owner)) {
        ResetClipboardTargetState();
        return;
    }
    if (!st.active) {
        KillTimer(owner, kClipboardWatchTimerId);
        return;
    }
    if (GetClipboardOwner() != owner || GetClipboardSequenceNumber() != st.seq) {
        ResetClipboardTargetState();
        KillTimer(owner, kClipboardWatchTimerId);
        return;
    }
    HWND fgWnd = GetForegroundWindow();
    if (!fgWnd) return;
    if (fgWnd != st.lastFg) {
        st.lastFg = fgWnd;
        st.lastWantHtml = IsOfficeHtmlTarget(ForegroundProcessName());
    }
    if (st.lastWantHtml == st.htmlPresent) return;
    // 失败（例如别的程序正占着剪贴板）则清掉 lastFg，下一拍重试
    const bool ok = st.lastWantHtml ? AddClipboardHtmlNow(owner, st)
                                    : RemoveClipboardHtmlNow(owner, st);
    if (!ok) st.lastFg = nullptr;
}

// 是否存在非 255 的 alpha 像素（用于决定带透明底的内容复制时是否跳过边框，
// 避免在透明图边缘画出悬空的边框线破坏透明度）
inline bool BitmapHasAlpha(Gdiplus::Bitmap* bmp) {
    if (!bmp) return false;
    UINT w = bmp->GetWidth();
    UINT h = bmp->GetHeight();
    Gdiplus::BitmapData data;
    Gdiplus::Rect rc(0, 0, static_cast<INT>(w), static_cast<INT>(h));
    if (bmp->LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok)
        return false;
    bool has = false;
    for (UINT y = 0; y < h && !has; ++y) {
        const unsigned char* row = static_cast<const unsigned char*>(data.Scan0) + y * data.Stride;
        for (UINT x = 0; x < w; ++x) {
            if (row[x * 4 + 3] != 255) { has = true; break; }
        }
    }
    bmp->UnlockBits(&data);
    return has;
}

// Put GDI+ bitmap onto Windows clipboard as CF_DIB
// allowHtmlTempFile=true 时才会为 CF_HTML 生成临时 PNG 文件（见 SetClipboardHtmlFormat）
// fitWidthPx：CF_HTML 里的显示宽度上限（见 SetClipboardHtmlFormat 上面的实测说明），
//   超过就等比缩小，只影响 Word/邮件里"显示多大"，不影响 CF_DIB/PNG 的原始像素。
// includeHtml=false：完全不往剪贴板放 "HTML Format"（模式 2，只给 CF_DIB + PNG）。
// smartMode=1：立刻放 CF_HTML（旧行为）；smartMode<=0（默认）：先只放位图+PNG，
//   由 ClipboardOwnerWindow 的定时器按前台程序动态补/撤 CF_HTML：
//   Foxmail/Word/WPS 等切到前台才补，浏览器/其他程序保持没有 HTML。
// 只有设置了剪贴板拥有者窗口（SetClipboardOwnerWindow，主程序会设）时才启用动态监视；
// 独立测试/探针程序没有窗口，仍立即放入 HTML（受 includeHtml 控制）。
inline bool BitmapToClipboard(Gdiplus::Bitmap* bmp, bool allowHtmlTempFile = false,
                              int fitWidthPx = kWordFitWidthPx, bool includeHtml = true,
                              int smartMode = -1) {
    if (!bmp) return false;
    HWND owner = ClipboardOwnerWindow();
    if (owner && !IsWindow(owner)) owner = nullptr;
    const bool smartWatch = owner && includeHtml && smartMode <= 0;
    // 剪贴板可能被输入法、剪贴板历史等程序短暂占用，OpenClipboard 会失败；
    // 这里重试几次，避免整次复制（含临时文件清理）被悄悄跳过
    bool opened = false;
    for (int i = 0; i < 6 && !opened; ++i) {
        opened = OpenClipboard(owner) != FALSE;
        if (!opened) Sleep(20);
    }
    if (!opened) return false;
    EmptyClipboard();
    // 新一次复制开始：上一次的剪贴板监视状态作废
    ResetClipboardTargetState();

    UINT w = bmp->GetWidth();
    UINT h = bmp->GetHeight();
    Gdiplus::BitmapData data;
    Gdiplus::Rect rc(0, 0, static_cast<INT>(w), static_cast<INT>(h));
    if (bmp->LockBits(&rc, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &data) != Gdiplus::Ok) {
        CloseClipboard();
        return false;
    }

    BITMAPINFOHEADER bi = {};
    bi.biSize = sizeof(BITMAPINFOHEADER);
    bi.biWidth = static_cast<LONG>(w);
    bi.biHeight = -static_cast<LONG>(h); // top-down
    bi.biPlanes = 1;
    bi.biBitCount = 32;
    bi.biCompression = BI_RGB;
    bi.biSizeImage = w * h * 4;

    SIZE_T total = sizeof(BITMAPINFOHEADER) + static_cast<SIZE_T>(w) * h * 4;
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, total);
    if (!hMem) {
        bmp->UnlockBits(&data);
        CloseClipboard();
        return false;
    }
    unsigned char* dst = static_cast<unsigned char*>(GlobalLock(hMem));
    memcpy(dst, &bi, sizeof(BITMAPINFOHEADER));
    unsigned char* pixels = dst + sizeof(BITMAPINFOHEADER);
    const unsigned char* src = static_cast<const unsigned char*>(data.Scan0);
    int stride = data.Stride;
    for (UINT row = 0; row < h; ++row) {
        memcpy(pixels + row * w * 4, src + row * stride, w * 4);
        // Convert ARGB (premultiplied GDI+) to BGRX for clipboard
        unsigned char* line = pixels + row * w * 4;
        for (UINT col = 0; col < w; ++col) {
            unsigned char a = line[col * 4 + 3];
            if (a == 0) {
                line[col * 4 + 0] = 255; // B
                line[col * 4 + 1] = 255; // G
                line[col * 4 + 2] = 255; // R
                line[col * 4 + 3] = 0;
            } else if (a < 255) {
                // un-premultiply roughly then drop alpha
                line[col * 4 + 0] = static_cast<unsigned char>((std::min)(255, line[col * 4 + 0] * 255 / a));
                line[col * 4 + 1] = static_cast<unsigned char>((std::min)(255, line[col * 4 + 1] * 255 / a));
                line[col * 4 + 2] = static_cast<unsigned char>((std::min)(255, line[col * 4 + 2] * 255 / a));
                line[col * 4 + 3] = 0;
            } else {
                line[col * 4 + 3] = 0;
            }
            // GDI+ is BGRA already in memory on little-endian for 32bpp
        }
    }
    // 动态监视模式需要留住 CF_DIB 原始字节，切回浏览器时用来重建不含 HTML 的剪贴板
    std::vector<BYTE> dibCopy;
    if (smartWatch) dibCopy.assign(dst, dst + total);
    bmp->UnlockBits(&data);
    GlobalUnlock(hMem);
    SetClipboardData(CF_DIB, hMem);

    // PNG 内存编码一次，两处共用："PNG" 剪贴板格式（带透明）+ CF_HTML 引用的临时文件
    std::vector<BYTE> png;
    BitmapToPngMem(bmp, png);

    // 额外放一份 PNG（注册格式 "PNG"）：CF_DIB 不带透明度（透明处已填白），
    // 支持透明底的应用（微信 / Word / 支持贴透明图的新版应用）会优先读 PNG 格式，
    // 拿到的就是带 Alpha 通道的原图。失败不影响 CF_DIB。
    if (UINT pngFmt = RegisterClipboardFormatW(L"PNG")) {
        if (!png.empty()) {
            if (HGLOBAL hPng = GlobalAlloc(GMEM_MOVEABLE, png.size())) {
                if (void* p = GlobalLock(hPng)) {
                    memcpy(p, png.data(), png.size());
                    GlobalUnlock(hPng);
                    if (SetClipboardData(pngFmt, hPng) == nullptr) {
                        GlobalFree(hPng); // 系统未接管，自己释放
                    }
                } else {
                    GlobalFree(hPng);
                }
            }
        }
    }

    // 额外放一份 "HTML Format"（CF_HTML）：Foxmail/Word/WPS 等办公软件插图片需要该格式。
    // 默认把图片以 data URI 内嵌（不落盘）；只有开了「邮件客户端兼容」才额外写临时文件。
    // smartWatch：复制时先不放，由前台监视定时器在切到 Foxmail/Word/WPS 时补、切回浏览器时撤。
    // 失败不影响 CF_DIB / PNG。
    bool watchStarted = false;
    if (includeHtml) {
        if (UINT htmlFmt = RegisterClipboardFormatW(L"HTML Format")) {
            if (smartWatch) {
                ClipboardTargetState& st = ClipboardTargetStateRef();
                st.active = true;
                st.htmlPresent = false;
                st.allowTempFile = allowHtmlTempFile;
                st.fitWidthPx = fitWidthPx;
                st.w = w;
                st.h = h;
                st.dib = std::move(dibCopy);
                st.png = png;
                watchStarted = true;
            } else {
                SetClipboardHtmlFormat(htmlFmt, png, w, h, allowHtmlTempFile, fitWidthPx);
            }
        }
    } else {
        // 不给 HTML 时也顺手清掉之前开兼容留下、已用不到的临时 PNG（不删目录）
        PurgeClipboardTempFiles(false);
    }
    CloseClipboard();
    if (watchStarted && owner) {
        // 剪贴板序号要在 CloseClipboard 之后取（关闭剪贴板也会让序号变化）
        ClipboardTargetStateRef().seq = GetClipboardSequenceNumber();
        SetTimer(owner, kClipboardWatchTimerId, 100, nullptr);
        // 当前前台若是办公/邮件软件（例如截图后焦点还在那里），立刻补上 HTML
        UpdateClipboardTargetWatch(owner);
    }
    return true;
}

// Load bitmap from clipboard if available
inline std::unique_ptr<Gdiplus::Bitmap> BitmapFromClipboard() {
    if (!IsClipboardFormatAvailable(CF_DIB) && !IsClipboardFormatAvailable(CF_DIBV5)) {
        return nullptr;
    }
    if (!OpenClipboard(nullptr)) return nullptr;
    HANDLE h = GetClipboardData(CF_DIB);
    if (!h) {
        h = GetClipboardData(CF_DIBV5);
    }
    if (!h) {
        CloseClipboard();
        return nullptr;
    }
    const BITMAPINFOHEADER* bih = static_cast<const BITMAPINFOHEADER*>(GlobalLock(h));
    if (!bih) {
        CloseClipboard();
        return nullptr;
    }
    int w = bih->biWidth;
    int hgt = bih->biHeight;
    bool topDown = hgt < 0;
    if (topDown) hgt = -hgt;
    int bpp = bih->biBitCount;
    auto out = std::make_unique<Gdiplus::Bitmap>(w, hgt, PixelFormat32bppARGB);
    Gdiplus::BitmapData data;
    Gdiplus::Rect rc(0, 0, w, hgt);
    if (out->LockBits(&rc, Gdiplus::ImageLockModeWrite, PixelFormat32bppARGB, &data) == Gdiplus::Ok) {
        const unsigned char* bits = reinterpret_cast<const unsigned char*>(bih + 1);
        // skip color table for paletted
        if (bpp <= 8) {
            int colors = bih->biClrUsed ? bih->biClrUsed : (1 << bpp);
            bits += colors * sizeof(RGBQUAD);
        }
        int srcStride = ((w * bpp + 31) / 32) * 4;
        unsigned char* dst = static_cast<unsigned char*>(data.Scan0);
        for (int row = 0; row < hgt; ++row) {
            const unsigned char* srcRow = bits + (topDown ? row : (hgt - 1 - row)) * srcStride;
            unsigned char* dstRow = dst + row * data.Stride;
            for (int col = 0; col < w; ++col) {
                if (bpp == 32) {
                    dstRow[col * 4 + 0] = srcRow[col * 4 + 0];
                    dstRow[col * 4 + 1] = srcRow[col * 4 + 1];
                    dstRow[col * 4 + 2] = srcRow[col * 4 + 2];
                    dstRow[col * 4 + 3] = 255;
                } else if (bpp == 24) {
                    dstRow[col * 4 + 0] = srcRow[col * 3 + 0];
                    dstRow[col * 4 + 1] = srcRow[col * 3 + 1];
                    dstRow[col * 4 + 2] = srcRow[col * 3 + 2];
                    dstRow[col * 4 + 3] = 255;
                } else if (bpp == 16) {
                    WORD v = *reinterpret_cast<const WORD*>(srcRow + col * 2);
                    dstRow[col * 4 + 0] = static_cast<unsigned char>(((v) & 0x1F) * 255 / 31);
                    dstRow[col * 4 + 1] = static_cast<unsigned char>(((v >> 5) & 0x1F) * 255 / 31);
                    dstRow[col * 4 + 2] = static_cast<unsigned char>(((v >> 10) & 0x1F) * 255 / 31);
                    dstRow[col * 4 + 3] = 255;
                } else {
                    dstRow[col * 4 + 0] = 255;
                    dstRow[col * 4 + 1] = 255;
                    dstRow[col * 4 + 2] = 255;
                    dstRow[col * 4 + 3] = 255;
                }
            }
        }
        out->UnlockBits(&data);
    }
    GlobalUnlock(h);
    CloseClipboard();
    return out;
}

// 用户「下载」文件夹（导出/保存对话框的默认起始位置）
inline std::wstring DownloadsDir() {
    PWSTR p = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &p))) return L"";
    std::wstring dir = p;
    CoTaskMemFree(p);
    return dir;
}

// 文件是否存在（目录不算）
inline bool FileExists(const std::wstring& path) {
    if (path.empty()) return false;
    const DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// 当前时间 → 202611251526（建文件夹用）
inline std::wstring TimeStampCompact() {
    SYSTEMTIME st;
    GetLocalTime(&st);
    return Format(L"%04d%02d%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute);
}

// P1.png + 已有同名 → P1_001.png / P1_002.png …（三位序号，取第一个没用过的）
inline std::wstring NumberedPath(const std::wstring& path) {
    const size_t slash = path.find_last_of(L"\\/");
    const std::wstring dir = (slash == std::wstring::npos) ? L"" : path.substr(0, slash + 1);
    const std::wstring file = (slash == std::wstring::npos) ? path : path.substr(slash + 1);
    const size_t dot = file.find_last_of(L'.');
    const std::wstring stem = (dot == std::wstring::npos) ? file : file.substr(0, dot);
    const std::wstring ext = (dot == std::wstring::npos) ? L"" : file.substr(dot);
    for (int i = 1; i <= 999; ++i) {
        std::wstring cand = dir + stem + Format(L"_%03d", i) + ext;
        if (!FileExists(cand)) return cand;
    }
    return dir + stem + L"_" + Format(L"%u", GetTickCount()) + ext;
}

// 同名文件提示：0=取消 1=替换 2=追加序号再保存
inline int AskOverwriteChoice(HWND owner, const std::wstring& path) {
    typedef HRESULT(WINAPI* TaskDlgFn)(const TASKDIALOGCONFIG*, int*, int*, BOOL*);
    HMODULE comctl = GetModuleHandleW(L"comctl32.dll");
    auto fn = comctl ? reinterpret_cast<TaskDlgFn>(GetProcAddress(comctl, "TaskDialogIndirect")) : nullptr;

    std::wstring content = L"文件已存在：\r\n" + path + L"\r\n\r\n请选择替换已有文件，或追加序号后另存（如 P1_001.png）。";
    if (fn) {
        TASKDIALOG_BUTTON btns[2] = {
            { 1001, L"替换已有文件" },
            { 1002, L"追加序号再保存" },
        };
        TASKDIALOGCONFIG cfg = {};
        cfg.cbSize = sizeof(cfg);
        cfg.hwndParent = owner;
        cfg.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
        cfg.pszWindowTitle = L"保存图片";
        cfg.pszMainIcon = TD_WARNING_ICON;
        cfg.pszContent = content.c_str();
        cfg.pButtons = btns;
        cfg.cButtons = 2;
        cfg.nDefaultButton = 1002;
        int pressed = 0;
        if (SUCCEEDED(fn(&cfg, &pressed, nullptr, nullptr))) {
            if (pressed == 1001) return 1;
            if (pressed == 1002) return 2;
            return 0;
        }
    }
    const int r = MessageBoxW(owner,
                              (content + L"\r\n\r\n是 = 替换已有文件\r\n否 = 追加序号再保存（如 P1_001.png）").c_str(),
                              L"保存图片", MB_YESNOCANCEL | MB_ICONWARNING | MB_TOPMOST);
    if (r == IDYES) return 1;
    if (r == IDNO) return 2;
    return 0;
}

inline std::wstring OpenSaveDialog(HWND owner, bool save, const wchar_t* filter, const wchar_t* defExt,
                                   const wchar_t* defName, const wchar_t* title,
                                   const wchar_t* initialDir = nullptr,
                                   bool overwritePrompt = true) {
    wchar_t file[MAX_PATH] = {};
    if (defName) wcsncpy_s(file, defName, _TRUNCATE);
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = defExt;
    ofn.lpstrTitle = title;
    ofn.lpstrInitialDir = initialDir;
    ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST |
                (save ? (overwritePrompt ? OFN_OVERWRITEPROMPT : 0) : OFN_FILEMUSTEXIST);
    if (save) {
        if (!GetSaveFileNameW(&ofn)) return L"";
    } else {
        if (!GetOpenFileNameW(&ofn)) return L"";
    }
    return file;
}

inline std::wstring BrowseFolder(HWND owner, const wchar_t* title,
                                 const wchar_t* initialDir = nullptr) {
    // 优先用现代文件夹对话框（支持默认起始目录）
    IFileDialog* fd = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&fd)))) {
        std::wstring out;
        DWORD opts = 0;
        fd->GetOptions(&opts);
        fd->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        if (title) fd->SetTitle(title);
        if (initialDir && *initialDir) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(initialDir, nullptr, IID_PPV_ARGS(&item)))) {
                fd->SetFolder(item);
                item->Release();
            }
        }
        if (SUCCEEDED(fd->Show(owner))) {
            IShellItem* res = nullptr;
            if (SUCCEEDED(fd->GetResult(&res))) {
                PWSTR p = nullptr;
                if (SUCCEEDED(res->GetDisplayName(SIGDN_FILESYSPATH, &p))) {
                    out = p;
                    CoTaskMemFree(p);
                }
                res->Release();
            }
        }
        fd->Release();
        return out;
    }
    // 兜底：旧式对话框
    wchar_t path[MAX_PATH] = {};
    BROWSEINFOW bi = {};
    bi.hwndOwner = owner;
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return L"";
    BOOL ok = SHGetPathFromIDListW(pidl, path);
    CoTaskMemFree(pidl);
    return ok ? path : L"";
}

inline bool SaveBitmapToFile(Gdiplus::Bitmap* bmp, const std::wstring& path, bool jpg = false) {
    if (!bmp || path.empty()) return false;
    CLSID clsid;
    if (jpg) {
        // image/jpeg
        UINT num = 0, size = 0;
        Gdiplus::GetImageEncodersSize(&num, &size);
        if (!size) return false;
        std::vector<BYTE> buf(size);
        auto* info = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
        Gdiplus::GetImageEncoders(num, size, info);
        for (UINT i = 0; i < num; ++i) {
            if (wcscmp(info[i].MimeType, L"image/jpeg") == 0) {
                clsid = info[i].Clsid;
                Gdiplus::EncoderParameters params;
                params.Count = 1;
                params.Parameter[0].Guid = Gdiplus::EncoderQuality;
                params.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
                params.Parameter[0].NumberOfValues = 1;
                ULONG quality = 92;
                params.Parameter[0].Value = &quality;
                return bmp->Save(path.c_str(), &clsid, &params) == Gdiplus::Ok;
            }
        }
        return false;
    }
    // PNG default
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (!size) return false;
    std::vector<BYTE> buf(size);
    auto* info = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(num, size, info);
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(info[i].MimeType, L"image/png") == 0) {
            clsid = info[i].Clsid;
            return bmp->Save(path.c_str(), &clsid, nullptr) == Gdiplus::Ok;
        }
    }
    return false;
}

// Apply Shift constraint for shape drawing
inline void ConstrainSquare(float x0, float y0, float& x1, float& y1) {
    float dx = x1 - x0;
    float dy = y1 - y0;
    float adx = std::fabs(dx), ady = std::fabs(dy);
    float m = (std::max)(adx, ady);
    x1 = x0 + (dx < 0 ? -m : m);
    y1 = y0 + (dy < 0 ? -m : m);
}

// Constrain to 0/45/90 degrees for line/arrow
inline void ConstrainAngle(float x0, float y0, float& x1, float& y1) {
    float dx = x1 - x0, dy = y1 - y0;
    float ang = std::atan2(dy, dx);
    const float step = 3.14159265358979f / 4.0f; // 45°
    float snapped = std::round(ang / step) * step;
    float len = std::sqrt(dx * dx + dy * dy);
    x1 = x0 + std::cos(snapped) * len;
    y1 = y0 + std::sin(snapped) * len;
}

inline bool IsShiftDown() { return (GetKeyState(VK_SHIFT) & 0x8000) != 0; }
inline bool IsCtrlDown()  { return (GetKeyState(VK_CONTROL) & 0x8000) != 0; }

inline COLORREF SampleScreenColor(POINT pt) {
    HDC hdc = GetDC(nullptr);
    COLORREF c = GetPixel(hdc, pt.x, pt.y);
    ReleaseDC(nullptr, hdc);
    return c == CLR_INVALID ? RGB(0, 0, 0) : c;
}

} // namespace util

// Bring commonly used helpers into global namespace for call sites
using util::ToGpColor;
using util::FromGpColor;
using util::ToHex;
using util::ParseHex;
using util::NormalizeRectF;
using util::PtInRectF;
using util::DistToSegment;
using util::IsShiftDown;
using util::IsCtrlDown;
using util::ConstrainSquare;
using util::ConstrainAngle;
using util::Format;
