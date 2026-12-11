// 端到端验证用：把指定 PNG 走**生产代码路径**（util::BitmapToClipboard）放进剪贴板。
// 用法: _fitw_copy.exe <png路径> [fitWidthPx]
#include "util.h"
#include <cstdio>

using namespace Gdiplus;

int main() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc < 2) { std::printf("usage: _fitw_copy.exe <png> [fit]\n"); return 2; }
    int fit = (argc >= 3) ? _wtoi(argv[2]) : 550;

    GdiplusStartupInput si;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &si, nullptr);
    {
        Bitmap bmp(argv[1]);
        if (bmp.GetLastStatus() != Ok) { std::printf("LOAD_FAIL\n"); return 1; }
        std::printf("src=%ux%u fit=%d\n", bmp.GetWidth(), bmp.GetHeight(), fit);
        bool ok = util::BitmapToClipboard(&bmp, false, fit);
        std::printf(ok ? "COPY_OK\n" : "COPY_FAIL\n");
    }
    GdiplusShutdown(tok);
    return 0;
}
