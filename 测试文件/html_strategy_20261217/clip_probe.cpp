// 探针：按生产 util::BitmapToClipboard 放一张 900x500 位图到剪贴板
// usage: clip_probe.exe <0|1 includeHtml> [0|1 tempFile]
#include "util.h"
#include <cstdio>

using namespace Gdiplus;
int main(int argc, char** argv) {
    int inc = (argc >= 2) ? atoi(argv[1]) : 0;
    int tmp = (argc >= 3) ? atoi(argv[2]) : 0;
    GdiplusStartupInput si;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &si, nullptr);
    {
        Bitmap bmp(900, 500, PixelFormat32bppARGB);
        Graphics g(&bmp);
        g.Clear(Color(255, 40, 110, 210));
        SolidBrush br(Color(255, 250, 200, 40));
        g.FillRectangle(&br, 100, 80, 300, 160);
        bool ok = util::BitmapToClipboard(&bmp, tmp != 0, 550, inc != 0);
        std::printf("includeHtml=%d temp=%d copy=%s\n", inc, tmp, ok ? "OK" : "FAIL");
    }
    GdiplusShutdown(tok);
    return 0;
}
