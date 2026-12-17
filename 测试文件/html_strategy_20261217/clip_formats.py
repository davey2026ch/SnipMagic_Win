import ctypes, ctypes.wintypes as wt, sys, time
u = ctypes.WinDLL('user32', use_last_error=True)
k = ctypes.WinDLL('kernel32', use_last_error=True)
u.OpenClipboard.argtypes = [ctypes.c_void_p]
u.OpenClipboard.restype = wt.BOOL
u.EnumClipboardFormats.argtypes = [wt.UINT]
u.EnumClipboardFormats.restype = wt.UINT
u.GetClipboardFormatNameW.argtypes = [wt.UINT, wt.LPWSTR, ctypes.c_int]
u.GetClipboardData.argtypes = [wt.UINT]
u.GetClipboardData.restype = ctypes.c_void_p
k.GlobalSize.argtypes = [ctypes.c_void_p]
k.GlobalSize.restype = ctypes.c_size_t
k.GlobalLock.argtypes = [ctypes.c_void_p]
k.GlobalLock.restype = ctypes.c_void_p
k.GlobalUnlock.argtypes = [ctypes.c_void_p]

for _ in range(20):
    if u.OpenClipboard(None):
        break
    time.sleep(.05)
else:
    print('OPEN_FAIL')
    sys.exit(1)

names = {1: 'CF_TEXT', 2: 'CF_BITMAP', 3: 'CF_METAFILEPICT', 8: 'CF_DIB',
         9: 'CF_PALETTE', 13: 'CF_UNICODETEXT', 15: 'CF_HDROP', 16: 'CF_LOCALE', 17: 'CF_DIBV5'}
fmt = 0
fmt = 0
rows = []
while True:
    fmt = u.EnumClipboardFormats(fmt)
    if not fmt:
        break
    if fmt in names:
        name = names[fmt]
    else:
        buf = ctypes.create_unicode_buffer(256)
        u.GetClipboardFormatNameW(fmt, buf, 256)
        name = '"' + buf.value + '"'
    h = u.GetClipboardData(fmt)
    size = k.GlobalSize(h) if h else 0
    extra = ''
    if h and fmt in (8, 17):
        p = k.GlobalLock(h)
        if p:
            bi = ctypes.cast(p, ctypes.POINTER(ctypes.c_long * 11)).contents
            extra = ' w=%d h=%d bpp=%d comp=%d' % (bi[1], bi[2], bi[4], bi[5])
            k.GlobalUnlock(h)
    rows.append('%3d %-18s size=%s%s' % (fmt, name, size, extra))
u.CloseClipboard()
print('\n'.join(rows))
