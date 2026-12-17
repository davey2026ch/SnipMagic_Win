// 验证「网页粘贴后保存丢图」修复：剪贴板按目标程序分流 CF_HTML + 设置/分类逻辑
// 构建（在任意目录）：
//   zig c++ -target x86_64-windows-gnu -std=c++17 -DUNICODE -D_UNICODE -DNOMINMAX \
//     -DWIN32_LEAN_AND_MEAN -D__USE_MINGW_ANSI_STDIO=0 -Isrc -o <dir>/_html_strategy_test.exe \
//     tests/clip_html_strategy_test.cpp src/settings.cpp \
//     -lgdiplus -lgdi32 -luser32 -lshell32 -lshlwapi -lole32 -luuid -lcomctl32 -lcomdlg32 -static
#include "settings.h"
#include "util.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace Gdiplus;

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "[PASS]" : "[FAIL]", what);
    if (!ok) ++g_fail;
}

static std::vector<BYTE> ReadClipFormat(const wchar_t* name) {
    std::vector<BYTE> out;
    UINT fmt = RegisterClipboardFormatW(name);
    if (!fmt) return out;
    for (int i = 0; i < 10; ++i) {
        if (OpenClipboard(nullptr)) break;
        Sleep(20);
    }
    if (HANDLE h = GetClipboardData(fmt)) {
        if (const void* p = GlobalLock(h)) {
            const BYTE* b = static_cast<const BYTE*>(p);
            out.assign(b, b + GlobalSize(h));
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return out;
}

static bool HasClipFormat(const wchar_t* name) {
    UINT fmt = RegisterClipboardFormatW(name);
    if (!fmt) return false;
    for (int i = 0; i < 10; ++i) {
        if (OpenClipboard(nullptr)) break;
        Sleep(20);
    }
    bool has = GetClipboardData(fmt) != nullptr;
    CloseClipboard();
    return has;
}

static std::string ReadClipHtml() {
    std::vector<BYTE> b = ReadClipFormat(L"HTML Format");
    if (b.empty()) return "";
    return std::string(reinterpret_cast<const char*>(b.data()),
                       strnlen(reinterpret_cast<const char*>(b.data()), b.size()));
}

static bool ReadClipDibWidth(int& w) {
    bool ok = false;
    for (int i = 0; i < 10; ++i) {
        if (OpenClipboard(nullptr)) break;
        Sleep(20);
    }
    if (HANDLE h = GetClipboardData(CF_DIB)) {
        if (const BITMAPINFOHEADER* bi = static_cast<const BITMAPINFOHEADER*>(GlobalLock(h))) {
            w = bi->biWidth;
            ok = true;
            GlobalUnlock(h);
        }
    }
    CloseClipboard();
    return ok;
}

static int PngInt(const std::vector<BYTE>& p, size_t off) {
    return (p[off] << 24) | (p[off + 1] << 16) | (p[off + 2] << 8) | p[off + 3];
}

int main() {
    // ---------- 1. 目标程序分类 ----------
    Check(util::IsOfficeHtmlTarget(L"WINWORD.EXE"), "WinWord 大写进程名识别为办公");
    Check(util::IsOfficeHtmlTarget(L"wps.exe"), "WPS 文字识别为办公");
    Check(util::IsOfficeHtmlTarget(L"et.exe"), "WPS 表格识别为办公");
    Check(util::IsOfficeHtmlTarget(L"wpp.exe"), "WPS 演示识别为办公");
    Check(util::IsOfficeHtmlTarget(L"Foxmail.exe"), "Foxmail 识别为办公/邮件");
    Check(util::IsOfficeHtmlTarget(L"outlook.exe"), "Outlook 识别为办公/邮件");
    Check(!util::IsOfficeHtmlTarget(L"chrome.exe"), "Chrome 不给 HTML");
    Check(!util::IsOfficeHtmlTarget(L"msedge.exe"), "Edge 不给 HTML");
    Check(!util::IsOfficeHtmlTarget(L"firefox.exe"), "Firefox 不给 HTML");
    Check(!util::IsOfficeHtmlTarget(L"WeChat.exe"), "微信不给 HTML");
    Check(!util::IsOfficeHtmlTarget(L"WXWork.exe"), "企业微信不给 HTML");
    Check(!util::IsOfficeHtmlTarget(L""), "空目标不给 HTML");

    // ---------- 2. 设置读取与分流逻辑 ----------
    {
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::wstring ini = util::GetIniPath();
        DeleteFileW(ini.c_str());

        AppSettings s;
        s.Load();
        Check(s.clipboardHtmlMode == 0, "无 ini 时 ClipboardHtmlMode 默认 0（智能动态）");

        // 写盘 / 读回
        s.clipboardHtmlMode = 2;
        s.Save();
        AppSettings r;
        r.Load();
        Check(r.clipboardHtmlMode == 2, "ClipboardHtmlMode=2 写 ini 后能读回");
        s.clipboardHtmlMode = 1;
        s.Save();
        r.Load();
        Check(r.clipboardHtmlMode == 1, "ClipboardHtmlMode=1 写 ini 后能读回");
        s.clipboardHtmlMode = 0;
        s.Save();
        r.Load();
        Check(r.clipboardHtmlMode == 0, "ClipboardHtmlMode=0 写 ini 后能读回");
    }

    // ---------- 3. 真实剪贴板内容 ----------
    {
        GdiplusStartupInput si;
        ULONG_PTR tok = 0;
        GdiplusStartup(&tok, &si, nullptr);
        {
            Bitmap bmp(800, 600, PixelFormat32bppARGB);
            Graphics g(&bmp);
            g.Clear(Color(255, 20, 120, 220));

            // 3a) 网页场景：不放 HTML
            bool ok = util::BitmapToClipboard(&bmp, false, 550, false);
            Check(ok, "includeHtml=false 复制成功");
            Check(!HasClipFormat(L"HTML Format"), "includeHtml=false 时剪贴板没有 HTML Format");
            Check(HasClipFormat(L"PNG"), "includeHtml=false 时仍有 PNG 格式");
            int dibW = 0;
            Check(ReadClipDibWidth(dibW) && dibW == 800, "CF_DIB 宽 800 原始像素");
            std::vector<BYTE> png = ReadClipFormat(L"PNG");
            bool pngOk = png.size() > 24 && png[0] == 0x89 && png[1] == 'P' && png[2] == 'N' &&
                         png[3] == 'G' && PngInt(png, 16) == 800 && PngInt(png, 20) == 600;
            Check(pngOk, "PNG 剪贴板数据是合法 800x600 PNG");

            // 3b) 办公场景：仍放 HTML，且宽度夹到 550
            ok = util::BitmapToClipboard(&bmp, false, 550, true);
            Check(ok, "includeHtml=true 复制成功");
            std::string html = ReadClipHtml();
            Check(!html.empty() && html.rfind("Version:0.9", 0) == 0, "HTML Format 存在且头部版本正确");
            Check(html.find("data:image/png;base64,") != std::string::npos,
                  "HTML 里图片以 data URI 内嵌");
            Check(html.find("width=\"550\" height=\"413\"") != std::string::npos,
                  "HTML 显示尺寸夹到 550x413（原图 800x600）");
            Check(html.find("onerror=") == std::string::npos,
                  "未开邮件兼容时 HTML 不带临时文件 onerror");

            // 3c) 邮件兼容开着但目标为网页：不落盘
            util::PurgeClipboardTempFiles(true);
            std::wstring tmpFile = util::ClipboardTempDir() + L"\\clip_current.png";
            ok = util::BitmapToClipboard(&bmp, true, 550, false);
            Check(ok && !util::FileExists(tmpFile), "includeHtml=false 即使兼容开关开着也不写临时 PNG");

            // 3d) 邮件兼容开着且目标为邮件：写固定名临时 PNG，内容即剪贴板 PNG
            ok = util::BitmapToClipboard(&bmp, true, 550, true);
            html = ReadClipHtml();
            bool tempOk = util::FileExists(tmpFile);
            Check(ok && tempOk, "includeHtml=true + 兼容开关 → 写临时 PNG");
            Check(html.find("onerror=") != std::string::npos &&
                      html.find("file:///") != std::string::npos,
                  "邮件兼容时 HTML 带 file:/// 回退引用");
            util::PurgeClipboardTempFiles(true);
            Check(!util::FileExists(tmpFile), "清理后临时 PNG 已删除");
        }
        GdiplusShutdown(tok);
    }

    std::printf(g_fail ? "\n结果：%d 项失败\n" : "\n结果：全部通过\n", g_fail);
    return g_fail ? 1 : 0;
}
