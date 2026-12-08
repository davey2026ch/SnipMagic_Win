// 复现「应用内粘贴后图像四周出现浅浅边框」的绘制成因。
// 思路：把一块浅灰底 + 深色文字的位图，按 ImageAnn::Draw 的方式
// （InterpolationModeHighQualityBicubic + DrawImage(image, RectF)）贴到画布位图上，
// 分别在「整数坐标 / 小数坐标 / 放大缩小」三种情形下检查粘贴块最外圈像素是否被抬亮。
#include "util.h"
#include <cstdio>
#include <cmath>

using namespace Gdiplus;

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "[PASS]" : "[FAIL]", what);
    if (!ok) ++g_fail;
}

// 造一块「纸底 + 字」的源图
static std::unique_ptr<Bitmap> MakeSource(int w, int h) {
    auto bmp = std::make_unique<Bitmap>(w, h, PixelFormat32bppARGB);
    Graphics g(bmp.get());
    g.Clear(Color(255, 172, 174, 178));
    SolidBrush ink(Color(255, 40, 40, 44));
    for (int i = 0; i < 6; ++i) {
        g.FillRectangle(&ink, 6 + i * 14, 8, 8, h - 16); // 若干竖条当文字
    }
    return bmp;
}

struct Stats { int brightEdge; int maxR; };

// 统计粘贴块四边最外圈相对底图被抬亮的像素数（差值 > 6 记为异常）
static Stats ScanEdge(Bitmap* canvas, int px, int py, int pw, int ph,
                      Color baseColor) {
    Stats s{0, 0};
    BitmapData bd;
    Rect rc(0, 0, static_cast<INT>(canvas->GetWidth()), static_cast<INT>(canvas->GetHeight()));
    if (canvas->LockBits(&rc, ImageLockModeRead, PixelFormat32bppARGB, &bd) != Ok) {
        std::printf("LockBits failed\n");
        return s;
    }
    auto at = [&](int x, int y) -> Color {
        auto* row = reinterpret_cast<BYTE*>(bd.Scan0) + static_cast<size_t>(y) * static_cast<size_t>(std::abs(bd.Stride));
        auto* p = reinterpret_cast<DWORD*>(row) + x;
        DWORD v = *p;
        return Color(255, (BYTE)(v & 0xFF), (BYTE)((v >> 8) & 0xFF), (BYTE)((v >> 16) & 0xFF));
    };
    auto bright = [&](int x, int y) {
        if (x < 0 || y < 0 || x >= (int)canvas->GetWidth() || y >= (int)canvas->GetHeight()) return;
        Color c = at(x, y);
        int dr = (int)c.GetR() - (int)baseColor.GetR();
        int dg = (int)c.GetG() - (int)baseColor.GetG();
        int db = (int)c.GetB() - (int)baseColor.GetB();
        int d = (dr + dg + db) / 3;
        if (d > s.maxR) s.maxR = d;
        if (d > 6) ++s.brightEdge;
    };
    for (int x = px; x < px + pw; ++x) { bright(x, py); bright(x, py + ph - 1); }
    for (int y = py; y < py + ph; ++y) { bright(px, y); bright(px + pw - 1, y); }
    canvas->UnlockBits(&bd);
    return s;
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("start\n");
    GdiplusStartupInput si;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &si, nullptr);

    const int W = 400, H = 240;
    const int PW = 160, PH = 60;
    Color bg(255, 172, 174, 178);
    auto src = MakeSource(PW, PH);
    std::printf("src ok\n");

    // 情形 1：整数坐标、1:1 直接贴（理论上不该有任何边）
    {
        auto canvas = std::make_unique<Bitmap>(W, H, PixelFormat32bppARGB);
        { Graphics g(canvas.get()); g.Clear(bg); }
        { Graphics g(canvas.get());
          g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
          g.DrawImage(src.get(), RectF(40, 60, (REAL)PW, (REAL)PH)); }
        Stats s = ScanEdge(canvas.get(), 40, 60, PW, PH, bg);
        std::printf("整数 1:1        亮边像素=%d 最大抬亮=%d\n", s.brightEdge, s.maxR);
        Check(s.brightEdge == 0, "整数坐标 1:1 粘贴不应出现亮边");
    }

    // 情形 2：小数坐标（粘贴位置来自 ClientToImage 的浮点结果）
    {
        auto canvas = std::make_unique<Bitmap>(W, H, PixelFormat32bppARGB);
        { Graphics g(canvas.get()); g.Clear(bg); }
        { Graphics g(canvas.get());
          g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
          g.DrawImage(src.get(), RectF(40.37f, 60.62f, (REAL)PW, (REAL)PH)); }
        Stats s = ScanEdge(canvas.get(), 40, 60, PW, PH, bg);
        std::printf("小数 1:1        亮边像素=%d 最大抬亮=%d\n", s.brightEdge, s.maxR);
        Check(s.brightEdge == 0, "小数坐标 1:1 粘贴不应出现亮边");
    }

    // 情形 3：缩放到 0.77（画布 zoom != 1 时走的就是这条路）
    {
        const float z = 0.77f;
        auto canvas = std::make_unique<Bitmap>(W, H, PixelFormat32bppARGB);
        { Graphics g(canvas.get()); g.Clear(bg); }
        { Graphics g(canvas.get());
          g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
          g.DrawImage(src.get(), RectF(40, 60, PW * z, PH * z)); }
        Stats s = ScanEdge(canvas.get(), 40, 60, (int)std::ceil(PW * z), (int)std::ceil(PH * z), bg);
        std::printf("缩放 0.77       亮边像素=%d 最大抬亮=%d\n", s.brightEdge, s.maxR);
        // 缩放情形只要有明显「整圈亮线」就是问题；这里只打印，供对比
    }

    GdiplusShutdown(tok);
    std::printf("\n%s (fail=%d)\n", g_fail ? "FAILED" : "ALL PASS", g_fail);
    return g_fail ? 1 : 0;
}
