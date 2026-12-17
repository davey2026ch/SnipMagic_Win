# 设置 CF_HDROP(真实 PNG 文件) + HTML Format(data URI) 到剪贴板
import ctypes, ctypes.wintypes as wt, time, os, struct, base64, sys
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

def set_data(fmt, data):
    h = k.GlobalAlloc(2, len(data))
    p = k.GlobalLock(h)
    ctypes.memmove(p, data, len(data))
    k.GlobalUnlock(h)
    u.SetClipboardData(fmt, h)

p = sys.argv[1] if len(sys.argv) > 1 else r'F:\Projects\截图工具\测试文件\small400x300.png'
png = open(p, 'rb').read()
uri = 'data:image/png;base64,' + base64.b64encode(png).decode()
frag = '<p id="hdroptest">HDROPHTML</p><img src="' + uri + '">'
html = '<html><body><!--StartFragment-->' + frag + '<!--EndFragment--></body></html>'
header = 'Version:0.9\r\nStartHTML:%010d\r\nEndHTML:%010d\r\nStartFragment:%010d\r\nEndFragment:%010d\r\n'
h0 = header % (0, 0, 0, 0)
off = len(h0.encode())
pre = '<html><body><!--StartFragment-->'
b = html.encode(); pb = pre.encode(); fb = frag.encode()
h = header % (off, off + len(b), off + len(pb), off + len(pb) + len(fb))
cfhtml = (h + html).encode() + b'\0'
drop = struct.pack('<IiiII', 20, 0, 0, 0, 1) + (p + '\0').encode('utf-16-le') + b'\0\0'

for _ in range(20):
    if u.OpenClipboard(None):
        break
    time.sleep(0.05)
u.EmptyClipboard()
set_data(15, drop)
fmt = u.RegisterClipboardFormatW('HTML Format')
set_data(fmt, cfhtml)
# 也加 PNG 格式? 先只 HDROP+HTML
u.CloseClipboard()
print('set hdrop+html OK', len(cfhtml))
