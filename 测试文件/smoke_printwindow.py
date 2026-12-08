import subprocess, time, ctypes
from ctypes import wintypes

try:
    ctypes.windll.user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
except Exception:
    pass

exe = r"F:\Projects\截图工具\dist\截图大师SnipMagic.exe"
p = subprocess.Popen([exe])
time.sleep(4)
u = ctypes.windll.user32
g = ctypes.windll.gdi32
found = []


@ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
def cb(h, l):
    if u.IsWindowVisible(h):
        n = u.GetWindowTextLengthW(h)
        if n:
            b = ctypes.create_unicode_buffer(n + 1)
            u.GetWindowTextW(h, b, n + 1)
            if "SnipMagic" in b.value:
                found.append((h, b.value))
    return True


u.EnumWindows(cb, 0)
h = found[0][0]
r = wintypes.RECT()
u.GetWindowRect(h, ctypes.byref(r))
w, hh = r.right - r.left, r.bottom - r.top
print("window", w, hh, "cloaked:", end=" ")
dwm = ctypes.WinDLL("dwmapi")
cloak = ctypes.c_int(0)
dwm.DwmGetWindowAttribute(h, 14, ctypes.byref(cloak), ctypes.sizeof(cloak))
print(cloak.value)

hdc = u.GetWindowDC(h)
mdc = g.CreateCompatibleDC(hdc)
bmp = g.CreateCompatibleBitmap(hdc, w, hh)
g.SelectObject(mdc, bmp)
ok = u.PrintWindow(h, mdc, 2)  # PW_RENDERFULLCONTENT
print("PrintWindow", ok)

class BITMAPINFOHEADER(ctypes.Structure):
    _fields_ = [("biSize", wintypes.DWORD), ("biWidth", wintypes.LONG),
                ("biHeight", wintypes.LONG), ("biPlanes", wintypes.WORD),
                ("biBitCount", wintypes.WORD), ("biCompression", wintypes.DWORD),
                ("biSizeImage", wintypes.DWORD), ("biXPelsPerMeter", wintypes.LONG),
                ("biYPelsPerMeter", wintypes.LONG), ("biClrUsed", wintypes.DWORD),
                ("biClrImportant", wintypes.DWORD)]

bi = BITMAPINFOHEADER()
bi.biSize = ctypes.sizeof(bi)
bi.biWidth = w
bi.biHeight = -hh
bi.biPlanes = 1
bi.biBitCount = 32
bi.biCompression = 0
buf = ctypes.create_string_buffer(w * hh * 4)
lines = g.GetDIBits(mdc, bmp, 0, hh, buf, ctypes.byref(bi), 0)
print("GetDIBits lines", lines)

from PIL import Image
img = Image.frombuffer("RGB", (w, hh), buf, "raw", "BGRX", 0, 1)
img.save(r"F:\Projects\截图工具\测试文件\_smoke_printwindow.png")
print("saved")

g.DeleteObject(bmp)
g.DeleteDC(mdc)
u.ReleaseDC(h, hdc)
u.PostMessageW(h, 0x0010, 0, 0)
time.sleep(2)
print("alive after close:", p.poll() is None)
if p.poll() is None:
    p.terminate()
