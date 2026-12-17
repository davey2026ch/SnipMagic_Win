import ctypes, ctypes.wintypes as wt, time, os, struct
u=ctypes.WinDLL('user32', use_last_error=True); k=ctypes.WinDLL('kernel32', use_last_error=True)
u.OpenClipboard.argtypes=[ctypes.c_void_p]; u.OpenClipboard.restype=wt.BOOL
u.EmptyClipboard.restype=wt.BOOL
u.SetClipboardData.argtypes=[wt.UINT, ctypes.c_void_p]; u.SetClipboardData.restype=ctypes.c_void_p
u.CloseClipboard.restype=wt.BOOL
u.RegisterClipboardFormatW.argtypes=[wt.LPCWSTR]; u.RegisterClipboardFormatW.restype=wt.UINT
k.GlobalAlloc.argtypes=[wt.UINT, ctypes.c_size_t]; k.GlobalAlloc.restype=ctypes.c_void_p
k.GlobalLock.argtypes=[ctypes.c_void_p]; k.GlobalLock.restype=ctypes.c_void_p
k.GlobalUnlock.argtypes=[ctypes.c_void_p]

def set_data(fmt, data):
    h=k.GlobalAlloc(2,len(data)); p=k.GlobalLock(h); ctypes.memmove(p,data,len(data)); k.GlobalUnlock(h)
    u.SetClipboardData(fmt,h)

path=os.path.abspath(r'F:\Projects\截图工具\测试文件\html_strategy_20261217\host_insert_test.html')
files=[path]
drop=struct.pack('<IiiII',20,0,0,0,1)+ ''.join(f+'\0' for f in files).encode('utf-16-le') + b'\0\0'
# Wait DROPFILES size: pFiles(4)+pt(8)+fNC(4)+fWide(4)=20
frag='<p>HTMLTEST</p><img src="data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///ywAAAAAAQABAAACAUwAOw==">'
html='<html><body><!--StartFragment-->'+frag+'<!--EndFragment--></body></html>'
def make_cfhtml(html, frag):
    pre='<html><body><!--StartFragment-->'
    # simplified offsets computed bytes
    b=html.encode('utf-8'); fragb=frag.encode('utf-8'); preb=pre.encode('utf-8')
    header='Version:0.9\r\nStartHTML:%010d\r\nEndHTML:%010d\r\nStartFragment:%010d\r\nEndFragment:%010d\r\n'
    # compute header len with placeholders
    h0=header%(0,0,0,0)
    off=len(h0.encode())
    h=header%(off,off+len(b),off+len(preb),off+len(preb)+len(fragb))
    return (h+html).encode('utf-8')

for _ in range(20):
    if u.OpenClipboard(None): break
    time.sleep(.05)
u.EmptyClipboard()
set_data(15, drop)
fmt=u.RegisterClipboardFormatW('HTML Format')
set_data(fmt, make_cfhtml(html,frag)+b'\0')
u.CloseClipboard()
print('set hdrop+html')
