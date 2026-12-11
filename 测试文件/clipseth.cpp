// clipseth.exe —— 测试辅助：把 UTF-8 的 HTML 片段按 SnipMagic 的方式放成 CF_HTML
// 用法: clipseth.exe <片段文件路径>
// 输出: SET_OK / SET_FAIL
#include <windows.h>
#include <stdio.h>
#include <string>

static std::string ReadAllUtf8(const wchar_t* path) {
    std::string out;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return out;
    DWORD sz = GetFileSize(h, nullptr);
    out.resize(sz);
    DWORD rd = 0;
    if (sz) ReadFile(h, &out[0], sz, &rd, nullptr);
    out.resize(rd);
    CloseHandle(h);
    // 去掉 UTF-8 BOM
    if (out.size() >= 3 && (unsigned char)out[0] == 0xEF && (unsigned char)out[1] == 0xBB &&
        (unsigned char)out[2] == 0xBF)
        out.erase(0, 3);
    return out;
}

int main() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc < 2) { printf("usage\n"); return 2; }
    std::string frag = ReadAllUtf8(argv[1]);
    if (frag.empty()) { printf("SET_FAIL empty\n"); return 1; }

    std::string pre = "<html><body>\r\n<!--StartFragment-->\r\n";
    std::string post = "\r\n<!--EndFragment-->\r\n</body></html>";
    std::string html = pre + frag + post;

    const char* kHeaderFmt =
        "Version:0.9\r\nStartHTML:%010llu\r\nEndHTML:%010llu\r\n"
        "StartFragment:%010llu\r\nEndFragment:%010llu\r\n";
    char header[128] = {};
    sprintf_s(header, kHeaderFmt, 0ULL, 0ULL, 0ULL, 0ULL);
    size_t headerLen = strlen(header);
    sprintf_s(header, kHeaderFmt, (unsigned long long)headerLen,
              (unsigned long long)(headerLen + html.size()),
              (unsigned long long)(headerLen + pre.size()),
              (unsigned long long)(headerLen + pre.size() + frag.size()));
    if (strlen(header) != headerLen) { printf("SET_FAIL header\n"); return 1; }

    std::string full = std::string(header) + html;

    UINT cf = RegisterClipboardFormatW(L"HTML Format");
    if (!cf) { printf("SET_FAIL reg\n"); return 1; }
    if (!OpenClipboard(nullptr)) { printf("SET_FAIL open\n"); return 1; }
    EmptyClipboard();
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, full.size() + 1);
    if (!hMem) { CloseClipboard(); printf("SET_FAIL alloc\n"); return 1; }
    if (void* p = GlobalLock(hMem)) {
        memcpy(p, full.c_str(), full.size() + 1);
        GlobalUnlock(hMem);
        if (!SetClipboardData(cf, hMem)) { GlobalFree(hMem); CloseClipboard(); printf("SET_FAIL setdata\n"); return 1; }
        CloseClipboard();
        printf("SET_OK\n");
        return 0;
    }
    GlobalFree(hMem);
    CloseClipboard();
    printf("SET_FAIL lock\n");
    return 1;
}
