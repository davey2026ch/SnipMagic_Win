// 简易截图工具：整屏 BitBlt 或按窗口 PrintWindow（验证用）
// 用法: cap_screen.exe screen <out.png>  |  cap_screen.exe window:<标题片段> <out.png>
#include <windows.h>
#include <gdiplus.h>
#include <string>
#include <cstdio>

using namespace Gdiplus;

static HWND FindByTitleSubstr(const std::wstring& sub) {
    struct Ctx { const std::wstring* s; HWND hit; } ctx{&sub, nullptr};
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        Ctx* c = reinterpret_cast<Ctx*>(lp);
        if (!IsWindowVisible(h)) return TRUE;
        wchar_t buf[512] = {};
        GetWindowTextW(h, buf, 511);
        if (wcsstr(buf, c->s->c_str())) { c->hit = h; return FALSE; }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.hit;
}

static bool g_half = false;

static bool SaveHbitmap(HBITMAP hb, const wchar_t* out) {
    BITMAP bm = {};
    GetObject(hb, sizeof(bm), &bm);
    Bitmap bmp(bm.bmWidth, bm.bmHeight, PixelFormat32bppARGB);
    {
        Graphics g(&bmp);
        HDC dc = g.GetHDC();
        HDC mem = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(mem, hb);
        BitBlt(dc, 0, 0, bm.bmWidth, bm.bmHeight, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteDC(mem);
        g.ReleaseHDC(dc);
    }
    CLSID pngClsid;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &pngClsid); // image/png
    if (g_half) {
        // 缩小一半，方便查看/减小文件体积
        Bitmap small(bm.bmWidth / 2, bm.bmHeight / 2, PixelFormat32bppARGB);
        Graphics gs(&small);
        gs.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        gs.DrawImage(&bmp, 0, 0, bm.bmWidth / 2, bm.bmHeight / 2);
        return small.Save(out, &pngClsid, nullptr) == Ok;
    }
    return bmp.Save(out, &pngClsid, nullptr) == Ok;
}

int main() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc < 3) { printf("usage\n"); return 2; }
    std::wstring mode = argv[1];
    const wchar_t* out = argv[2];
    if (argc >= 4 && std::wstring(argv[3]) == L"half") g_half = true;

    GdiplusStartupInput si;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &si, nullptr);
    bool ok = false;

    if (mode == L"screen") {
        int x = GetSystemMetrics(SM_XVIRTUALSCREEN), y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int w = GetSystemMetrics(SM_CXVIRTUALSCREEN), h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        HDC sdc = GetDC(nullptr);
        HDC mem = CreateCompatibleDC(sdc);
        HBITMAP hb = CreateCompatibleBitmap(sdc, w, h);
        HGDIOBJ old = SelectObject(mem, hb);
        BitBlt(mem, 0, 0, w, h, sdc, x, y, SRCCOPY | CAPTUREBLT);
        SelectObject(mem, old);
        ok = SaveHbitmap(hb, out);
        DeleteObject(hb);
        DeleteDC(mem);
        ReleaseDC(nullptr, sdc);
    } else if (mode.rfind(L"windowblt:", 0) == 0) {
        // 直接从屏幕抓窗口所在矩形（要求窗口在前台且未被遮挡）
        HWND hwnd = FindByTitleSubstr(mode.substr(10));
        if (hwnd) {
            RECT r = {};
            GetWindowRect(hwnd, &r);
            int w = r.right - r.left, h = r.bottom - r.top;
            HDC sdc = GetDC(nullptr);
            HDC mem = CreateCompatibleDC(sdc);
            HBITMAP hb = CreateCompatibleBitmap(sdc, w, h);
            HGDIOBJ old = SelectObject(mem, hb);
            BitBlt(mem, 0, 0, w, h, sdc, r.left, r.top, SRCCOPY | CAPTUREBLT);
            SelectObject(mem, old);
            ok = SaveHbitmap(hb, out);
            DeleteObject(hb);
            DeleteDC(mem);
            ReleaseDC(nullptr, sdc);
        }
    } else if (mode.rfind(L"window:", 0) == 0) {
        HWND hwnd = FindByTitleSubstr(mode.substr(7));
        if (hwnd) {
            RECT r = {};
            GetWindowRect(hwnd, &r);
            int w = r.right - r.left, h = r.bottom - r.top;
            HDC sdc = GetDC(nullptr);
            HDC mem = CreateCompatibleDC(sdc);
            HBITMAP hb = CreateCompatibleBitmap(sdc, w, h);
            HGDIOBJ old = SelectObject(mem, hb);
            PrintWindow(hwnd, mem, 0x00000002 /*PW_RENDERFULLCONTENT*/);
            SelectObject(mem, old);
            ok = SaveHbitmap(hb, out);
            DeleteObject(hb);
            DeleteDC(mem);
            ReleaseDC(nullptr, sdc);
        }
    }

    GdiplusShutdown(tok);
    printf(ok ? "CAP_OK\n" : "CAP_FAIL\n");
    return ok ? 0 : 1;
}
