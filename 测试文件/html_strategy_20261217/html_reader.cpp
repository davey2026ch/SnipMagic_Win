// 测试用：模拟一个带窗口的剪贴板读取方（进程名决定是否被当作办公软件）。
// 用法: html_reader.exe   → 用隐藏窗口 OpenClipboard，读 "HTML Format"，打印长度/开头
#include <windows.h>
#include <cstdio>
#include <string>

static LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    return DefWindowProcW(h, m, w, l);
}

int main() {
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"HtmlReaderTestWnd";
    RegisterClassW(&wc);
    HWND h = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPED, 0, 0, 10, 10,
                             nullptr, nullptr, wc.hInstance, nullptr);
    if (!OpenClipboard(h)) { std::printf("OPEN_FAIL err=%lu\n", GetLastError()); return 2; }
    UINT fmt = RegisterClipboardFormatW(L"HTML Format");
    bool avail = IsClipboardFormatAvailable(fmt) != 0;
    HANDLE mem = GetClipboardData(fmt);
    SIZE_T sz = 0;
    std::string head;
    if (mem) {
        sz = GlobalSize(mem);
        if (const char* p = static_cast<const char*>(GlobalLock(mem))) {
            head.assign(p, sz < 80 ? sz : 80);
            GlobalUnlock(mem);
        }
    }
    CloseClipboard();
    std::printf("avail=%d got=%d size=%zu head=%s\n", avail ? 1 : 0, mem ? 1 : 0,
                static_cast<size_t>(sz), head.c_str());
    for (auto& c : head) if (c == '\r' || c == '\n') c = ' ';
    DestroyWindow(h);
    return mem ? 0 : 1;
}
