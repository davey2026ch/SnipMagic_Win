# 在 clip_probe 生成的剪贴板上追加自定义格式 text/html（测试 Foxmail/Chromium 对它的反应）
import ctypes, ctypes.wintypes as wt, time, sys
u = ctypes.WinDLL('user32', use_last_error=True)
k = ctypes.WinDLL('kernel32', use_last_error=True)
u.OpenClipboard.argtypes = [ctypes.c_void_p]; u.OpenClipboard.restype = wt.BOOL
u.SetClipboardData.argtypes = [wt.UINT, ctypes.c_void_p]; u.SetClipboardData.restype = ctypes.c_void_p
u.CloseClipboard.restype = wt.BOOL
u.RegisterClipboardFormatW.argtypes = [wt.LPCWSTR]; u.RegisterClipboardFormatW.restype = wt.UINT
k.GlobalAlloc.argtypes = [wt.UINT, ctypes.c_size_t]; k.GlobalAlloc.restype = ctypes.c_void_p
k.GlobalLock.argtypes = [ctypes.c_void_p]; k.GlobalLock.restype = ctypes.c_void_p
k.GlobalUnlock.argtypes = [ctypes.c_void_p]

val = sys.argv[1] if len(sys.argv) > 1 else '<p>MARKER</p>'
name = sys.argv[2] if len(sys.argv) > 2 else 'text/html'
fmt = u.RegisterClipboardFormatW(name)
d = val.encode('utf-8') + b'\0'
for _ in range(20):
    if u.OpenClipboard(None):
        break
    time.sleep(0.05)
h = k.GlobalAlloc(2, len(d))
p = k.GlobalLock(h)
ctypes.memmove(p, d, len(d))
k.GlobalUnlock(h)
r = u.SetClipboardData(fmt, h)
u.CloseClipboard()
print('set', name, bool(r), 'len', len(d))
