// 「选择」工具交互验证（真窗口 + 真鼠标消息，走生产代码路径）
//   1) 框选后只是选区：出现 8 个黑色手柄，没有变成浮动图层
//   2) 鼠标压在手柄上 → 光标变成对应的拉伸箭头；拖动可精确改选区大小
//   3) 鼠标在选区内部 → 四向箭头；按住拖动 → 抠成浮动图层、原位置填白
//   4) 浮动图层（抠出的 / 粘贴的）照样有手柄，拖动可改大小
// 编译见文件末尾注释。
#include "canvas.h"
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

static HWND g_frame = nullptr;
static Canvas* g_canvas = nullptr;

static LRESULT CALLBACK FrameProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

// 往画布发鼠标消息（坐标是画布客户区）
static void Mouse(uint32_t msg, int x, int y, WPARAM extra = 0) {
    LPARAM lp = MAKELPARAM(x, y);
    SendMessageW(g_canvas->Hwnd(), msg, extra, lp);
}

static const wchar_t* g_midShot = nullptr;   // 拖动中途截图（看「宽×高」提示）
static void Shot(const wchar_t* path);       // 见下文

static void Drag(int x1, int y1, int x2, int y2, bool ctrl = false) {
    Mouse(WM_MOUSEMOVE, x1, y1);
    Mouse(WM_LBUTTONDOWN, x1, y1, MK_LBUTTON | (ctrl ? MK_CONTROL : 0));
    const int steps = 8;
    for (int i = 1; i <= steps; ++i) {
        int x = x1 + (x2 - x1) * i / steps;
        int y = y1 + (y2 - y1) * i / steps;
        Mouse(WM_MOUSEMOVE, x, y, MK_LBUTTON | (ctrl ? MK_CONTROL : 0));
        if (g_midShot && i == steps) {
            UpdateWindow(g_canvas->Hwnd());
            Sleep(50);
            Shot(g_midShot);
            g_midShot = nullptr;
        }
    }
    Mouse(WM_LBUTTONUP, x2, y2, ctrl ? MK_CONTROL : 0);
    // 让重绘真正发生
    UpdateWindow(g_canvas->Hwnd());
}

// 把画布客户区从屏幕上抓下来存 PNG
static void Shot(const wchar_t* path) {
    HWND h = g_canvas->Hwnd();
    RECT rc;
    GetClientRect(h, &rc);
    POINT tl = { rc.left, rc.top };
    ClientToScreen(h, &tl);
    int w = rc.right - rc.left, hh = rc.bottom - rc.top;
    HDC screen = GetDC(nullptr);
    HDC mdc = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, hh);
    SelectObject(mdc, bmp);
    BitBlt(mdc, 0, 0, w, hh, screen, tl.x, tl.y, SRCCOPY);

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -hh;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HDC dibdc = CreateCompatibleDC(screen);
    HBITMAP dib = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    SelectObject(dibdc, dib);
    BitBlt(dibdc, 0, 0, w, hh, mdc, 0, 0, SRCCOPY);
    Bitmap out(w, hh, w * 4, PixelFormat32bppARGB, static_cast<BYTE*>(bits));
    CLSID png;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &png);
    out.Save(path, &png, nullptr);

    DeleteObject(dib);
    DeleteDC(dibdc);
    DeleteObject(bmp);
    DeleteDC(mdc);
    ReleaseDC(nullptr, screen);
}

// 把鼠标真的挪到某个图像坐标上，再问系统「现在显示的是什么光标」
static HCURSOR CursorAt(int clientX, int clientY) {
    POINT p = { clientX, clientY };
    ClientToScreen(g_canvas->Hwnd(), &p);
    HCURSOR got = nullptr;
    for (int attempt = 0; attempt < 3; ++attempt) {
        SetCursorPos(p.x, p.y);
        // 触发 WM_SETCURSOR（真实鼠标移动后系统会发，这里显式发一次更稳）
        SendMessageW(g_canvas->Hwnd(), WM_SETCURSOR, (WPARAM)g_canvas->Hwnd(),
                     MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
        Sleep(30);
        CURSORINFO ci = { sizeof(ci) };
        if (GetCursorInfo(&ci)) got = ci.hCursor;
        // 光标已经被系统按「鼠标下的窗口」重置过的话，再补一次
        POINT now = { 0, 0 };
        GetCursorPos(&now);
        if (now.x != p.x || now.y != p.y) continue;
        if (got && got != LoadCursorW(nullptr, IDC_ARROW)) break;
    }
    return got;
}

static bool SameCursor(HCURSOR got, LPCWSTR id) {
    HCURSOR want = LoadCursorW(nullptr, id);
    if (!(got && want && got == want)) {
        std::printf("                cursor got=%p want=%s(%p) arrow=%p\n",
                    (void*)got, id == IDC_SIZENWSE ? "SIZENWSE" :
                    id == IDC_SIZENS ? "SIZENS" : id == IDC_SIZEWE ? "SIZEWE" :
                    id == IDC_SIZEALL ? "SIZEALL" : "?", (void*)want,
                    (void*)LoadCursorW(nullptr, IDC_ARROW));
    }
    return got && want && got == want;
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    // 真 DPI：否则坐标会被系统虚拟化，鼠标位置对不上
    typedef BOOL(WINAPI* SetCtxFn)(HANDLE);
    if (auto f = reinterpret_cast<SetCtxFn>(
            GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext")))
        f(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)));

    GdiplusStartupInput si;
    ULONG_PTR tok = 0;
    GdiplusStartup(&tok, &si, nullptr);
    Settings().Load();

    HINSTANCE hi = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = FrameProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"RegionUITestFrame";
    RegisterClassExW(&wc);

    RECT want = { 0, 0, 1140, 560 };
    AdjustWindowRect(&want, WS_OVERLAPPEDWINDOW, FALSE);
    g_frame = CreateWindowExW(WS_EX_TOPMOST, L"RegionUITestFrame", L"选区交互测试",
                              WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                              80, 60, want.right - want.left, want.bottom - want.top,
                              nullptr, nullptr, hi, nullptr);
    if (!g_frame) { std::printf("create window failed\n"); return 2; }
    ShowWindow(g_frame, SW_SHOW);
    SetForegroundWindow(g_frame);
    UpdateWindow(g_frame);

    g_canvas = &Canvas::Instance();
    if (!g_canvas->Create(g_frame, hi)) { std::printf("canvas create failed\n"); return 2; }
    RECT crc;
    GetClientRect(g_frame, &crc);
    MoveWindow(g_canvas->Hwnd(), 0, 0, crc.right, crc.bottom, TRUE);

    Bitmap src(L"F:\\Projects\\截图工具\\测试文件\\_real_paste_result.png");
    if (src.GetLastStatus() != Ok) { std::printf("load png failed\n"); return 2; }
    int W = (int)src.GetWidth(), H = (int)src.GetHeight();
    auto base = std::unique_ptr<Bitmap>(src.Clone(0, 0, W, H, PixelFormat32bppARGB));
    auto* doc = new Document(std::move(base), 1, L"P1");
    doc->zoom = 1.0f;
    g_canvas->SetDocument(doc);
    g_canvas->SetTool(Tool::Select);
    UpdateWindow(g_canvas->Hwnd());
    Sleep(120);

    const int M = 16;   // 画布边距：图像 (0,0) 在客户区 (16,16)
    auto CX = [](int ix) { return M + ix; };
    auto CY = [](int iy) { return M + iy; };

    // ---- 1. 框选 ----
    Drag(CX(60), CY(60), CX(300), CY(160));
    Check(doc->hasRegion, "框选后存在选区");
    Check(!doc->hasRegion || (std::fabs(doc->regionL - 60) < 1.5f &&
                              std::fabs(doc->regionT - 60) < 1.5f &&
                              std::fabs(doc->regionR - 300) < 1.5f &&
                              std::fabs(doc->regionB - 160) < 1.5f),
          "选区边界 = 60,60 → 300,160");
    Check(doc->annotations.empty(), "框选只产生选区，没有生成浮动图层");
    Sleep(60);
    Shot(L"F:\\Projects\\截图工具\\测试文件\\_region_1_select.png");

    // ---- 2. 手柄光标 ----
    Check(SameCursor(CursorAt(CX(300), CY(160)), IDC_SIZENWSE), "右下角手柄 → 斜向拉伸光标");
    Check(SameCursor(CursorAt(CX(60), CY(60)), IDC_SIZENWSE), "左上角手柄 → 斜向拉伸光标");
    Check(SameCursor(CursorAt(CX(180), CY(60)), IDC_SIZENS), "上边中手柄 → 上下拉伸光标");
    Check(SameCursor(CursorAt(CX(300), CY(110)), IDC_SIZEWE), "右边中手柄 → 左右拉伸光标");
    Check(SameCursor(CursorAt(CX(180), CY(110)), IDC_SIZEALL), "选区内部 → 四向箭头（可拖动）");

    // ---- 3. 拖右下角手柄改大小 ----
    g_midShot = L"F:\\Projects\\截图工具\\测试文件\\_region_2_resizing.png";
    Drag(CX(300), CY(160), CX(340), CY(180));
    std::printf("                拖动后选区 = %.0f,%.0f → %.0f,%.0f\n",
                doc->regionL, doc->regionT, doc->regionR, doc->regionB);
    Check(std::fabs(doc->regionR - 340) < 1.5f && std::fabs(doc->regionB - 180) < 1.5f,
          "拖右下角把手柄 → 选区变成 280×120");
    Check(doc->annotations.empty(), "改选区大小不会生成浮动图层");
    Sleep(60);
    Shot(L"F:\\Projects\\截图工具\\测试文件\\_region_2_resized.png");

    // ---- 3b. Ctrl+拖动 = 复制一份出来，原位置保持原样 ----
    {
        Color before70;
        doc->base->GetPixel(70, 70, &before70);
        Drag(CX(180), CY(110), CX(200), CY(130), true);
        bool copied = (doc->annotations.size() == 1);
        Color after70;
        doc->base->GetPixel(70, 70, &after70);
        std::printf("                Ctrl+拖动后：图层数=%d，原位像素 %d,%d,%d → %d,%d,%d\n",
                    (int)doc->annotations.size(), before70.GetR(), before70.GetG(),
                    before70.GetB(), after70.GetR(), after70.GetG(), after70.GetB());
        Check(copied, "Ctrl+拖动生成了一个浮动图层（复制）");
        Check(after70.GetR() == before70.GetR() && after70.GetG() == before70.GetG() &&
              after70.GetB() == before70.GetB(), "Ctrl+拖动时原位置内容保留（没被填白）");
        // 清掉这个复制件，后面的用例重新来
        if (!doc->annotations.empty()) {
            doc->ClearSelection();
            doc->annotations.clear();
        }
        doc->ClearRegion();
    }

    // ---- 4. 选区内部拖动 → 抠成浮动图层，原位置填白 ----
    Drag(CX(60), CY(60), CX(340), CY(180));   // 重新框一个同样的选区
    Check(doc->hasRegion, "重新框选成功");
    int before = doc->Width();
    Drag(CX(180), CY(110), CX(220), CY(140));
    Check(!doc->hasRegion, "拖动后选区消失（内容变成图层）");
    Check(doc->annotations.size() == 1, "生成了 1 个浮动图层");
    if (doc->annotations.size() == 1) {
        RectF b;
        doc->annotations[0]->GetBounds(b);
        std::printf("                图层位置 %.0f,%.0f 大小 %.0fx%.0f（原选区 280×120）\n",
                    b.X, b.Y, b.Width, b.Height);
        Check(std::fabs(b.Width - 280) < 2 && std::fabs(b.Height - 120) < 2,
              "图层尺寸与原选区一致（280×120）");
        Check(doc->annotations[0]->type == AnnType::Image, "是图片图层");
        Color c;
        doc->base->GetPixel(70, 70, &c);
        std::printf("                原位置像素 = %d,%d,%d\n", c.GetR(), c.GetG(), c.GetB());
        Check(c.GetR() > 250 && c.GetG() > 250 && c.GetB() > 250, "原位置已被填白");
    }
    Sleep(60);
    Shot(L"F:\\Projects\\截图工具\\测试文件\\_region_3_float.png");

    // ---- 5. 浮动图层：拖手柄改大小（280×120 → 305×135）----
    if (!doc->annotations.empty()) {
        RectF b0;
        doc->annotations[0]->GetBounds(b0);
        int sx = (int)(b0.X + b0.Width), sy = (int)(b0.Y + b0.Height);
        Drag(CX(sx), CY(sy), CX(sx + 25), CY(sy + 15));
        RectF b1;
        doc->annotations[0]->GetBounds(b1);
        std::printf("                图层拖角后 %.0f×%.0f → %.0fx%.0f\n",
                    b0.Width, b0.Height, b1.Width, b1.Height);
        Check(std::fabs(b1.Width - (b0.Width + 25)) < 2 &&
              std::fabs(b1.Height - (b0.Height + 15)) < 2,
              "浮动图层拖手柄可自由改大小");
        Sleep(60);
        Shot(L"F:\\Projects\\截图工具\\测试文件\\_region_4_layer_resized.png");
    }
    (void)before;

    // ---- 6. Ctrl+X 剪切选区：内容进剪贴板，原位置填白 ----
    size_t layers0 = doc->annotations.size();
    doc->SetRegion(400, 200, 500, 260);
    int cw = 100, chh = 60;
    bool cut = g_canvas->CutSelection();
    Check(cut, "剪切选区成功");
    {
        Color c;
        doc->base->GetPixel(420, 220, &c);
        std::printf("               剪切后原位像素 = %d,%d,%d\n", c.GetR(), c.GetG(), c.GetB());
        Check(c.GetR() > 250 && c.GetG() > 250 && c.GetB() > 250, "剪切后原位置被填白");
    }
    {
        auto buf = GlobalPasteBuffer().Clone();
        std::printf("               剪贴板内容 %dx%d（选区 %dx%d）\n",
                    buf ? (int)buf->GetWidth() : -1, buf ? (int)buf->GetHeight() : -1, cw, chh);
        Check(buf && (int)buf->GetWidth() == cw && (int)buf->GetHeight() == chh,
              "剪贴板内容 = 选区大小");
    }

    // ---- 7. 粘贴 → 新的浮动图层，且带着手柄可继续调大小 ----
    doc->ClearRegion();
    g_canvas->PasteFromBuffer();
    Check(doc->annotations.size() == layers0 + 1, "粘贴后多了一个浮动图层");
    if (doc->GetSelected()) {
        RectF b;
        doc->GetSelected()->GetBounds(b);
        std::printf("               粘贴图层 %.0fx%.0f，已选中（可见手柄）\n", b.Width, b.Height);
        Check(std::fabs(b.Width - cw) < 2 && std::fabs(b.Height - chh) < 2,
              "粘贴图层尺寸 = 剪切时的大小");
    } else {
        Check(false, "粘贴后图层处于选中态（可拖手柄）");
    }
    Sleep(60);
    Shot(L"F:\\Projects\\截图工具\\测试文件\\_region_5_paste.png");

    std::printf("\n%s (fail=%d)\n", g_fail ? "FAILED" : "ALL PASS", g_fail);
    // 退出前按主程序的顺序释放：先断开画布对文档的引用，再删文档，最后关 GDI+
    GlobalPasteBuffer().Clear();
    Canvas::Instance().ReleaseGdiplusCache();
    delete doc;
    DestroyWindow(g_frame);
    std::fflush(stdout);
    // 静态对象（Canvas/App）里还留着 GDI+ 句柄，正常 return 会在 GDI+ 关闭后析构而崩，
    // 测试程序直接退出即可
    ExitProcess(static_cast<UINT>(g_fail ? 1 : 0));
    return g_fail ? 1 : 0;
}
