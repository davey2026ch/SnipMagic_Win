# 在现有剪贴板(由 clip_probe 设好 CF_DIB/PNG)上追加 CF_HDROP(可不存在路径) + CF_HTML(同一张图)
import ctypes, ctypes.wintypes as wt, time, struct, base64, sys, os
u = ctypes.WinDLL('user32', use_last_error=True)
k = ctypes.WinDLL('kernel32', use_last_error=True)
u.OpenClipboard.argtypes = [ctypes.c_void_p]; u.OpenClipboard.restype = wt.BOOL
u.SetClipboardData.argtypes = [wt.UINT, ctypes.c_void_p]; u.SetClipboardData.restype = ctypes.c_void_p
u.CloseClipboard.restype = wt.BOOL
u.RegisterClipboardFormatW.argtypes = [wt.LPCWSTR]; u.RegisterClipboardFormatW.restype = wt.UINT
k.GlobalAlloc.argtypes = [wt.UINT, ctypes.c_size_t]; k.GlobalAlloc.restype = ctypes.c_void_p
k.GlobalLock.argtypes = [ctypes.c_void_p]; k.GlobalLock.restype = ctypes.c_void_p
k.GlobalUnlock.argtypes = [ctypes.c_void_p]

drop_path = sys.argv[1] if len(sys.argv) > 1 else r'F:\Projects\截图工具\测试文件\nonexistent_clipboard_probe.png'
png_path = sys.argv[2] if len(sys.argv) > 2 else r'F:\Projects\截图工具\测试文件\small400x300.png'
frag_override = sys.argv[3] if len(sys.argv) > 3 else None

def set_data(fmt, data):
    h = k.GlobalAlloc(2, len(data)); p = k.GlobalLock(h)
    ctypes.memmove(p, data, len(data)); k.GlobalUnlock(h)
    return bool(u.SetClipboardData(fmt, h))

for _ in range(20):
    if u.OpenClipboard(None): break
    time.sleep(0.05)

if drop_path != 'NONE':
    drop = struct.pack('<IiiII', 20, 0, 0, 0, 1) + (drop_path + '\0').encode('utf-16-le') + b'\0\0'
    print('hdrop', set_data(15, drop), os.path.exists(drop_path))

if frag_override == 'NONE':
    u.CloseClipboard(); sys.exit(0)
png = open(png_path, 'rb').read()
uri = 'data:image/png;base64,' + base64.b64encode(png).decode()
frag = '<img src="' + uri + '" width="500" height="375">'
if frag_override and frag_override != 'DEFAULT':
    frag = frag_override
html = '<html><body><!--StartFragment-->' + frag + '<!--EndFragment--></body></html>'
header = 'Version:0.9\r\nStartHTML:%010d\r\nEndHTML:%010d\r\nStartFragment:%010d\r\nEndFragment:%010d\r\n'
h0 = header % (0, 0, 0, 0)
off = len(h0.encode()); pre = '<html><body><!--StartFragment-->'
b = html.encode(); pb = pre.encode(); fb = frag.encode()
h = header % (off, off + len(b), off + len(pb), off + len(pb) + len(fb))
payload = (h + html).encode() + b'\0'
fmt = u.RegisterClipboardFormatW('HTML Format')
print('html', set_data(fmt, payload), len(payload))
u.CloseClipboard()
