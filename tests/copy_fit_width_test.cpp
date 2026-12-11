// 复制到剪贴板时 CF_HTML 图片尺寸的单元验证：
//  1) 宽图（1920×1080）→ HTML 里 width 应被夹到 550，高按比例 309，纵横比保持
//  2) 小图（400×300）→ 不缩放，原样 400×300
//  3) fitWidthPx=0  → 不缩放（1920×1080 原样）
//  4) CF_DIB 仍是原始像素（1600 宽的图，DIB 头里 biWidth 必须是 1600）
// 构建：
//   zig c++ -target x86_64-windows-gnu -std=c++17 -DUNICODE -D_UNICODE -DNOMINMAX \
//     -DWIN32_LEAN_AND_MEAN -D__USE_MINGW_ANSI_STDIO=0 -o _fitw_test.exe tests/copy_fit_width_test.cpp \
//     -lgdiplus -lgdi32 -luser32 -lshell32 -lshlwapi -lole32 -luuid -lcomctl32 -lcomdlg32 -static
#include "util.h"
#include <cstdio>
#include <string>

using namespace Gdiplus;

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "[PASS]" : "[FAIL]", what);
    if (!ok) ++g_fail;
}

static std::string ReadClipHtml() {
    std::string out;
    UINT fmt = RegisterClipboardFormatW(L"HTML Format");
    if (!fmt) return out;
    for (int i = 0; i < 6; ++i) if (OpenClipboard(nullptr)) break; else Sleep(20);
    HANDLE h = GetClipboardData(fmt);
    if (h) {
        if (const char* p = static_cast<const char*>(GlobalLock(h))) {
            out.assign(p, strnlen(p, GlobalSize(h)));
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

// 从 HTML 里抠出 <img ... width="N" height="M"
static bool ParseImgSize(const std::string& html, int& w, int& h) {
    size_t i = html.find("<img");
    if (i == std::string::npos) return false;
    size_t wpos = html.find("width=\"", i);
    size_t hpos = html.find("height=\"", i);
    if (wpos == std::string::npos || hpos == std::string::npos) return false;
    w = atoi(html.c_str() + wpos + 7);
    h = atoi(html.c_str() + hpos + 8);
    return true;
}

static bool ReadDibWidth(int& outW) {
    bool ok = false;
    for (int i = 0; i < 6; ++i) if (OpenClipboard(nullptr)) break; else Sleep(20);
    if (HANDLE h = GetClipboardData(CF_DIB)) {
        if (const BITMAPINFOHEADER* bi = static_cast<const BITMAPINFOHEADER*>(GlobalLock(h))) {
            outW = bi->biWidth;
            ok = true;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return ok;
}

int main() {
    GdiplusStartupInput si;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &si, nullptr);

    struct Case { int w, h, fit, expW, expH; const char* name; };
    Case cases[] = {
        {1920, 1080, 550, 550, 309, "大图 1920x1080 夹到 550x309"},
        {400, 300, 550, 400, 300, "小图 400x300 不放大"},
        {1920, 1080, 0, 1920, 1080, "fit=0 时不缩放"},
        {1080, 2400, 550, 550, 1222, "竖长图夹宽后按比例算高"},
    };

    for (const auto& c : cases) {
        Bitmap bmp(c.w, c.h, PixelFormat32bppARGB);
        {
            Graphics g(&bmp);
            g.Clear(Color(255, 30, 120, 200));
        }
        bool okCopy = util::BitmapToClipboard(&bmp, false, c.fit);
        std::string html = ReadClipHtml();
        int gw = -1, gh = -1;
        bool parsed = ParseImgSize(html, gw, gh);
        char msg[256];
        _snprintf_s(msg, _TRUNCATE, "%s: copy=%d size=%dx%d (期望 %dx%d)", c.name, okCopy ? 1 : 0,
                    gw, gh, c.expW, c.expH);
        Check(okCopy && parsed && gw == c.expW && gh == c.expH, msg);
    }

    // 原始像素不变：1600x900 的大图，CF_DIB 里仍是 1600
    {
        Bitmap bmp(1600, 900, PixelFormat32bppARGB);
        Graphics(&bmp).Clear(Color(255, 10, 10, 10));
        util::BitmapToClipboard(&bmp, false, 550);
        int dibW = -1;
        bool ok = ReadDibWidth(dibW) && dibW == 1600;
        Check(ok, "CF_DIB 保留原始像素宽度 1600");
    }

    GdiplusShutdown(tok);
    std::printf(g_fail ? "\n结果：%d 项失败\n" : "\n结果：全部通过\n", g_fail);
    return g_fail ? 1 : 0;
}
