// 极简按键/窗口聚焦工具（验证用）：activate <标题片段>  或  send <标题片段> <组合键>
// 组合键支持: ctrl+v / ctrl+c / alt+f4 / enter / n
#include <windows.h>
#include <cstdio>
#include <string>

static HWND FindSub(const std::wstring& sub) {
    struct Ctx { const std::wstring* s; HWND hit; } ctx{&sub, nullptr};
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        Ctx* c = reinterpret_cast<Ctx*>(lp);
        if (!IsWindowVisible(h)) return TRUE;
        wchar_t b[512] = {};
        GetWindowTextW(h, b, 511);
        if (wcsstr(b, c->s->c_str())) { c->hit = h; return FALSE; }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));
    return ctx.hit;
}

static void Key(WORD vk, bool up) {
    keybd_event(static_cast<BYTE>(vk), 0, up ? KEYEVENTF_KEYUP : 0, 0);
}

static void Ctrl(WORD vk) {
    Key(VK_CONTROL, false); Key(vk, false); Key(vk, true); Key(VK_CONTROL, true);
}

int main() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc < 3) { printf("usage: sendkeys activate|send <title> [combo]\n"); return 2; }
    std::wstring mode = argv[1], title = argv[2];
    std::wstring combo = (argc >= 4) ? argv[3] : L"";

    HWND h = FindSub(title);
    if (!h) { printf("WIN_NOT_FOUND\n"); return 1; }
    ShowWindow(h, SW_MAXIMIZE);
    SetForegroundWindow(h);
    Sleep(700);
    if (mode == L"activate") { printf("OK\n"); return 0; }
    if (mode == L"click") {
        if (argc < 5) { printf("usage: click <title> <x> <y>\n"); return 2; }
        int x = _wtoi(argv[3]), y = _wtoi(argv[4]);
        RECT r = {};
        GetWindowRect(h, &r);
        // 窗口已最大化，客户区左上角约等于窗口左上角（无边框重叠）
        SetCursorPos(r.left + x, r.top + y);
        Sleep(150);
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        Sleep(80);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        Sleep(300);
        printf("CLICK\n");
        return 0;
    }

    if (combo == L"ctrl+v") Ctrl('V');
    else if (combo == L"ctrl+c") Ctrl('C');
    else if (combo == L"alt+f4") { Key(VK_MENU, false); Key(VK_F4, false); Key(VK_F4, true); Key(VK_MENU, true); }
    else if (combo == L"enter") { Key(VK_RETURN, false); Key(VK_RETURN, true); }
    else if (combo == L"n") { Key('N', false); Key('N', true); }
    else { printf("UNKNOWN_COMBO\n"); return 2; }
    printf("SENT\n");
    return 0;
}
