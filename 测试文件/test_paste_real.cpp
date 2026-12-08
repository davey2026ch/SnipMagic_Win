// 用用户提供的真图跑一遍：框选 → 复制 → 粘贴 → 合成，导出结果图，
// 并统计粘贴块边缘是否出现「比周围更亮的一圈」。
#include "document.h"
#include "settings.h"
#include <cstdio>
#include <cmath>

using namespace Gdiplus;

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "[PASS]" : "[FAIL]", what);
    if (!ok) ++g_fail;
}

int main(int argc, char** argv) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    GdiplusStartupInput si;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &si, nullptr);
    Settings().Load();

    const wchar_t* path = L"F:\\Projects\\截图工具\\测试文件\\_real_paste_result.png";
    Bitmap src(path);
    if (src.GetLastStatus() != Ok) {
        std::printf("无法打开 %ls\n", path);
        return 2;
    }
    int W = (int)src.GetWidth(), H = (int)src.GetHeight();
    std::printf("原图 %dx%d\n", W, H);

    auto base = std::unique_ptr<Bitmap>(src.Clone(0, 0, W, H, PixelFormat32bppARGB));
    Document doc(std::move(base), 1, L"P1");

    // 模拟「选择」工具框选一段文字（与用户截图位置接近）
    doc.SetRegion(236.6f, 306.4f, 470.2f, 356.8f);
    Check(doc.CopySelectionToClipboard(nullptr), "复制选区");

    auto buf = GlobalPasteBuffer().Clone();
    Check(buf != nullptr, "拿到应用内粘贴缓冲");
    if (!buf) return 1;
    int bw = (int)buf->GetWidth(), bh = (int)buf->GetHeight();
    std::printf("选区图 %dx%d\n", bw, bh);

    // 粘贴到下方空白处（带小数的落点，模拟真实拖拽/缩放后的坐标）
    auto pasted = doc.CreatePasteFrom(GlobalPasteBuffer().Clone(), 600.42f, 372.73f);
    Check(pasted != nullptr, "粘贴图层");
    if (!pasted) return 1;
    int px = (int)pasted->rect.X, py = (int)pasted->rect.Y;
    std::printf("粘贴落点 (%d,%d)\n", px, py);
    doc.annotations.push_back(std::move(pasted));

    auto out = doc.RenderComposite();
    Check(out != nullptr, "合成输出");
    if (!out) return 1;

    // 逐像素：粘贴块必须与复制缓冲一致
    int changed = 0;
    for (int y = 0; y < bh; ++y)
        for (int x = 0; x < bw; ++x) {
            Color a, b;
            buf->GetPixel(x, y, &a);
            out->GetPixel(px + x, py + y, &b);
            if (a.GetR() != b.GetR() || a.GetG() != b.GetG() || a.GetB() != b.GetB()) ++changed;
        }
    std::printf("与复制缓冲不一致像素=%d / 共 %d\n", changed, bw * bh);
    Check(changed == 0, "粘贴块逐像素一致（无边框、无发虚）");

    // 保存便于肉眼查看
    CLSID pngClsid;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &pngClsid);
    out->Save(L"F:\\Projects\\截图工具\\测试文件\\_real_paste_result.png", &pngClsid, nullptr);
    std::printf("已保存 测试文件/_real_paste_result.png\n");

    GlobalPasteBuffer().Clear();
    std::printf("\n%s (fail=%d)\n", g_fail ? "FAILED" : "ALL PASS", g_fail);
    return g_fail ? 1 : 0;
}
