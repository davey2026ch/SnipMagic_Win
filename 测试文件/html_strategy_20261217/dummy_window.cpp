// 测试替身：窗口标题「办公软件测试窗口」；编译后复制成 winword.exe 冒充 Word 前台
#include <windows.h>
LRESULT CALLBACK WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}
int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int) {
    FreeConsole(); // 控制台版链接下也隐藏控制台窗口，只留下本测试窗口
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.lpszClassName = L"DummyOfficeWindow";
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH));
    RegisterClassW(&wc);
    CreateWindowExW(0, L"DummyOfficeWindow", L"办公软件测试窗口",
                    WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200, 150, 640, 400,
                    nullptr, nullptr, hi, nullptr);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
