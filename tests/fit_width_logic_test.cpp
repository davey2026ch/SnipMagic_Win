// 纯逻辑验证（不需要剪贴板 / 不依赖桌面是否锁屏）：
//  1) HtmlDisplaySize 的夹宽与等比计算
//  2) 设置里 CopyFitWidthPx 的 ini 读取、默认值、异常值夹取
// 构建：
//   zig c++ -target x86_64-windows-gnu -std=c++17 -DUNICODE -D_UNICODE -DNOMINMAX \
//     -DWIN32_LEAN_AND_MEAN -D__USE_MINGW_ANSI_STDIO=0 -Isrc -o <dir>/_fitw_logic.exe \
//     tests/fit_width_logic_test.cpp src/settings.cpp -lgdiplus -lgdi32 -luser32 -lshell32 -static
#include "settings.h"
#include "util.h"
#include <cstdio>

static int g_fail = 0;
static void Check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "[PASS]" : "[FAIL]", what);
    if (!ok) ++g_fail;
}

static void SizeCase(UINT w, UINT h, int fit, UINT ew, UINT eh, const char* name) {
    UINT dw = 0, dh = 0;
    util::HtmlDisplaySize(w, h, fit, dw, dh);
    char msg[256];
    _snprintf_s(msg, _TRUNCATE, "%s (fit=%d) 得到 %ux%u，期望 %ux%u", name, fit, dw, dh, ew, eh);
    Check(dw == ew && dh == eh, msg);
}

int main() {
    // ---- 显示尺寸计算 ----
    SizeCase(1920, 1080, 550, 550, 309, "整屏截图夹到正文宽");
    SizeCase(2000, 1400, 550, 550, 385, "4:3 截图夹宽后保比例");
    SizeCase(400, 300, 550, 400, 300, "小图不放大");
    SizeCase(550, 400, 550, 550, 400, "正好等于上限不动");
    SizeCase(551, 400, 550, 550, 399, "刚超上限 1px 也缩");
    SizeCase(1920, 1080, 0, 1920, 1080, "fit=0 不缩放");
    SizeCase(1920, 1080, -1, 1920, 1080, "负数按不缩放处理");
    SizeCase(2000, 20, 550, 550, 6, "超宽扁图高度四舍五入不为 0");
    SizeCase(3000, 1, 550, 550, 1, "极扁图高度至少 1");

    // ---- 设置读取 ----
    {
        AppSettings s;
        s.Load();
        // 由外部脚本准备的 ini 决定期望值，用环境变量传进来
        wchar_t exp[32] = {};
        GetEnvironmentVariableW(L"FITW_EXPECT", exp, 31);
        int want = exp[0] ? _wtoi(exp) : 550;
        char msg[128];
        _snprintf_s(msg, _TRUNCATE, "ini 里 CopyFitWidthPx 读成 %d（期望 %d）", s.copyFitWidthPx, want);
        Check(s.copyFitWidthPx == want, msg);
    }

    std::printf(g_fail ? "\n结果：%d 项失败\n" : "\n结果：全部通过\n", g_fail);
    return g_fail ? 1 : 0;
}
