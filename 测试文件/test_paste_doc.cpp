// 端到端验证：走真实的「框选 → 复制 → 粘贴 → 合成」路径，
// 检查应用内粘贴进来的那块图（1:1、合成导出后）与复制缓冲逐像素一致，
// 也就是四周没有多出任何「浅色边框」。
// 编译（zig）：
//   zig c++ -target x86_64-windows-gnu -std=c++17 -DUNICODE -D_UNICODE -DNOMINMAX \
//     -DWIN32_LEAN_AND_MEAN -D__USE_MINGW_ANSI_STDIO=0 -Isrc -o 测试文件/test_paste_doc.exe \
//     测试文件/test_paste_doc.cpp src/document.cpp src/annotation.cpp src/settings.cpp \
//     src/gifcodec.cpp -lgdiplus -lgdi32 -luser32 -lshell32 -lshlwapi -lole32 -luuid \
//     -lcomctl32 -lcomdlg32 -static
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

static std::unique_ptr<Bitmap> MakePage(int w, int h) {
    auto bmp = std::make_unique<Bitmap>(w, h, PixelFormat32bppARGB);
    Graphics g(bmp.get());
    g.Clear(Color(255, 172, 174, 178));           // 纸底（浅灰）
    g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    FontFamily fam(L"Microsoft YaHei");
    Font font(&fam, 15, FontStyleRegular, UnitPixel);
    SolidBrush ink(Color(255, 40, 40, 44));
    g.DrawString(L"如存在侵权及滥用行为，我司承担相应的法律责任", -1, &font,
                 PointF(20, 40), &ink);
    return bmp;
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    GdiplusStartupInput si;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &si, nullptr);
    Settings().Load();

    auto base = MakePage(400, 220);
    Document doc(std::move(base), 1, L"P1");

    // 框选：故意用带小数的坐标（真实拖拽会出现）
    doc.SetRegion(30.4f, 35.6f, 250.4f, 75.2f);
    Check(doc.CopySelectionToClipboard(nullptr), "复制选区成功");

    auto buffered = GlobalPasteBuffer().Clone();
    Check(buffered != nullptr, "应用内粘贴缓冲已写入");
    if (!buffered) return 1;

    // 粘贴：故意给带小数的落点（真实路径 ClientToImage 就是浮点）
    auto pasted = doc.CreatePasteFrom(GlobalPasteBuffer().Clone(), 120.37f, 130.81f);
    Check(pasted != nullptr, "粘贴生成图层");
    if (!pasted) return 1;
    int px = (int)pasted->rect.X, py = (int)pasted->rect.Y;
    int pw = (int)buffered->GetWidth(), ph = (int)buffered->GetHeight();
    std::printf("               粘贴落点=(%d,%d) 尺寸=%dx%d\n", px, py, pw, ph);

    doc.annotations.push_back(std::move(pasted));

    // 合成输出（= 保存/导出看到的结果）
    auto out = doc.RenderComposite();
    Check(out != nullptr, "合成输出成功");
    if (!out) return 1;

    // 逐像素比较：粘贴块内部必须与复制缓冲完全一致（差异 0 才算没有重采样/边框）
    int maxDiff = 0, changed = 0;
    for (int y = 0; y < ph; ++y)
        for (int x = 0; x < pw; ++x) {
            Color a, b;
            buffered->GetPixel(x, y, &a);
            out->GetPixel(px + x, py + y, &b);
            int d = std::abs((int)a.GetR() - (int)b.GetR()) +
                    std::abs((int)a.GetG() - (int)b.GetG()) +
                    std::abs((int)a.GetB() - (int)b.GetB());
            if (d) ++changed;
            if (d > maxDiff) maxDiff = d;
        }
    std::printf("               与复制缓冲不一致像素=%d 最大色差=%d\n", changed, maxDiff);
    Check(changed == 0, "粘贴块逐像素等于复制缓冲（无重采样、无边框）");

    // 外溢专项：粘贴块外侧一圈必须还是原底图（没有亮边外溢）
    int spill = 0;
    auto page1 = MakePage(400, 220);
    for (int x = px - 1; x <= px + pw; ++x) {
        Color want, got;
        page1->GetPixel(x, py - 1, &want);
        out->GetPixel(x, py - 1, &got);
        if (want.GetR() != got.GetR() || want.GetG() != got.GetG() || want.GetB() != got.GetB()) ++spill;
    }
    for (int y = py - 1; y <= py + ph; ++y) {
        Color want, got;
        page1->GetPixel(px - 1, y, &want);
        out->GetPixel(px - 1, y, &got);
        if (want.GetR() != got.GetR() || want.GetG() != got.GetG() || want.GetB() != got.GetB()) ++spill;
    }
    std::printf("               粘贴块外侧异常像素=%d\n", spill);
    Check(spill == 0, "粘贴块外侧没有多画任何边线");

    // 跨页签：复制到另一张文档再粘贴
    auto base2 = MakePage(360, 200);
    Document doc2(std::move(base2), 2, L"P2");
    auto pasted2 = doc2.CreatePasteFrom(GlobalPasteBuffer().Clone(), 40.62f, 50.28f);
    Check(pasted2 != nullptr, "跨页签粘贴生成图层");
    if (pasted2) {
        int qx = (int)pasted2->rect.X, qy = (int)pasted2->rect.Y;
        doc2.annotations.push_back(std::move(pasted2));
        auto out2 = doc2.RenderComposite();
        int changed2 = 0;
        if (out2) {
            for (int y = 0; y < ph; ++y)
                for (int x = 0; x < pw; ++x) {
                    Color a, b;
                    buffered->GetPixel(x, y, &a);
                    out2->GetPixel(qx + x, qy + y, &b);
                    if (a.GetR() != b.GetR() || a.GetG() != b.GetG() || a.GetB() != b.GetB())
                        ++changed2;
                }
        }
        std::printf("               跨页签不一致像素=%d\n", changed2);
        Check(out2 && changed2 == 0, "跨页签粘贴同样逐像素一致（无边框）");
    }

    GlobalPasteBuffer().Clear();
    std::printf("\n%s (fail=%d)\n", g_fail ? "FAILED" : "ALL PASS", g_fail);
    return g_fail ? 1 : 0;
}
