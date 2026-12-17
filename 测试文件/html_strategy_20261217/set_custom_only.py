# 清空剪贴板后只放一种格式（默认自定义 text/html，内容 <img src=data:... width=... height=...>）
import ctypes, ctypes.wintypes as wt, time, sys, base64
u = ctypes.WinDLL('user32', use_last_error=True)
k = ctypes.WinDLL('kernel32', use_last_error=True)
u.OpenClipboard.argtypes = [ctypes.c_void_p]; u.OpenClipboard.restype = wt.BOOL
u.EmptyClipboard.restype = wt.BOOL
u.SetClipboardData.argtypes = [wt.UINT, ctypes.c_void_p]; u.SetClipboardData.restype = ctypes.c_void_p
u.CloseClipboard.restype = wt.BOOL
u.RegisterClipboardFormatW.argtypes = [wt.LPCWSTR]; u.RegisterClipboardFormatW.restype = wt.UINT
k.GlobalAlloc.argtypes = [wt.UINT, ctypes.c_size_t]; k.GlobalAlloc.restype = ctypes.c_void_p
k.GlobalLock.argtypes = [ctypes.c_void_p]; k.GlobalLock.restype = ctypes.c_void_p
k.GlobalUnlock.argtypes = [ctypes.c_void_p]

name = sys.argv[1] if len(sys.argv) > 1 else 'text/html'
png_path = sys.argv[2] if len(sys.argv) > 2 else r'F:\Projects\截图工具\测试文件\small400x300.png'
w = sys.argv[3] if len(sys.argv) > 3 else '500'
h = sys.argv[4] if len(sys.argv) > 4 else '375'
png = open(png_path, 'rb').read()
uri = 'data:image/png;base64,' + base64.b64encode(png).decode()
val = '<img src="' + uri + '" width="' + w + '" height="' + h + '">'
fmt = u.RegisterClipboardFormatW(name)
d = val.encode('utf-8') + b'\0'
for _ in range(20):
    if u.OpenClipboard(None):
        break
    time.sleep(0.05)
u.EmptyClipboard()
hmem = k.GlobalAlloc(2, len(d))
p = k.GlobalLock(hmem)
ctypes.memmove(p, d, len(d))
k.GlobalUnlock(hmem)
r = u.SetClipboardData(fmt, hmem)
u.CloseClipboard()
print('set only', name, bool(r), 'len', len(d))
