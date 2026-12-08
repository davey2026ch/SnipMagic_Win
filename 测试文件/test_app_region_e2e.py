"""真实程序端到端验证（不依赖键盘热键）：
1. 启动 SnipMagic
2. 直接给主窗口发 WM_COMMAND(ID_CMD_CAPTURE) 进入截图状态
3. 在遮罩窗口上模拟拖拽，截一块区域 → 生成一个页签
4. 在画布上模拟「选择」框选 → 截图看是否出现 8 个黑色手柄
5. 拖右下角手柄放大选区 → 截图对比大小
"""
import ctypes
import subprocess
import time
from ctypes import wintypes

from PIL import Image

u = ctypes.windll.user32
g = ctypes.windll.gdi32

try:
    u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
except Exception:
    pass

EXE = r"F:\Projects\截图工具\out\bin\SnipMagic.exe"
OUT = r"F:\Projects\截图工具\测试文件"
ID_CMD_CAPTURE = 100


def find_windows(cls=None, title_contains=None):
    res = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(h, l):
        if not u.IsWindowVisible(h):
            return True
        buf = ctypes.create_unicode_buffer(256)
        u.GetClassNameW(h, buf, 256)
        cls_name = buf.value
        tbuf = ctypes.create_unicode_buffer(256)
        u.GetWindowTextW(h, tbuf, 256)
        title = tbuf.value
        ok = True
        if cls and cls_name != cls:
            ok = False
        if title_contains and title_contains not in title:
            ok = False
        if ok:
            res.append((h, cls_name, title))
        return True

    u.EnumWindows(cb, 0)
    return res


def grab(hwnd, path):
    r = wintypes.RECT()
    u.GetWindowRect(hwnd, ctypes.byref(r))
    w, hh = r.right - r.left, r.bottom - r.top
    hdc = u.GetWindowDC(hwnd)
    mdc = g.CreateCompatibleDC(hdc)
    bmp = g.CreateCompatibleBitmap(hdc, w, hh)
    g.SelectObject(mdc, bmp)
    u.PrintWindow(hwnd, mdc, 2)

    class BIH(ctypes.Structure):
        _fields_ = [("biSize", wintypes.DWORD), ("biWidth", wintypes.LONG),
                    ("biHeight", wintypes.LONG), ("biPlanes", wintypes.WORD),
                    ("biBitCount", wintypes.WORD), ("biCompression", wintypes.DWORD),
                    ("biSizeImage", wintypes.DWORD), ("biXPelsPerMeter", wintypes.LONG),
                    ("biYPelsPerMeter", wintypes.LONG), ("biClrUsed", wintypes.DWORD),
                    ("biClrImportant", wintypes.DWORD)]

    bi = BIH()
    bi.biSize = ctypes.sizeof(bi)
    bi.biWidth = w
    bi.biHeight = -hh
    bi.biPlanes = 1
    bi.biBitCount = 32
    buf = ctypes.create_string_buffer(w * hh * 4)
    g.GetDIBits(mdc, bmp, 0, hh, buf, ctypes.byref(bi), 0)
    Image.frombuffer("RGB", (w, hh), buf, "raw", "BGRX", 0, 1).save(path)
    g.DeleteObject(bmp)
    g.DeleteDC(mdc)
    u.ReleaseDC(hwnd, hdc)
    return w, hh


def mouse(hwnd, msg, x, y, extra=0):
    u.SendMessageW(hwnd, msg, extra, (y << 16) | (x & 0xFFFF))


def drag(hwnd, x1, y1, x2, y2, steps=10):
    mouse(hwnd, 0x0200, x1, y1)                    # WM_MOUSEMOVE
    mouse(hwnd, 0x0201, x1, y1, 1)                 # WM_LBUTTONDOWN + MK_LBUTTON
    for i in range(1, steps + 1):
        mouse(hwnd, 0x0200, x1 + (x2 - x1) * i // steps, y1 + (y2 - y1) * i // steps, 1)
    mouse(hwnd, 0x0202, x2, y2, 0)                 # WM_LBUTTONUP
    time.sleep(0.25)


proc = subprocess.Popen([EXE])
time.sleep(3.5)
mains = find_windows(title_contains="SnipMagic")
if not mains:
    print("FAIL: 主窗口没找到")
    proc.kill()
    raise SystemExit(1)
main = mains[0][0]
print("主窗口", hex(main))

# 1) 进截图状态
u.PostMessageW(main, 0x0111, ID_CMD_CAPTURE, 0)   # WM_COMMAND
time.sleep(1.2)
ov = find_windows(cls="ScreenshotToolCaptureOverlay")
print("遮罩窗口", ov)
if not ov:
    print("FAIL: 截图遮罩没出现")
    proc.kill()
    raise SystemExit(1)
ovh = ov[0][0]

# 2) 在遮罩上拖一块区域完成截图（屏幕坐标）
drag(ovh, 300, 250, 900, 620)
time.sleep(1.5)

w, h = grab(main, OUT + r"\_app_1_doc.png")
print("截完图主窗口", w, h)

# 3) 找画布子窗口
canvas = None
child = u.GetWindow(main, 5)  # GW_CHILD
while child:
    b = ctypes.create_unicode_buffer(128)
    u.GetClassNameW(child, b, 128)
    if b.value == "ScreenshotToolCanvas":
        canvas = child
        break
    child = u.GetWindow(child, 2)  # GW_HWNDNEXT
print("画布窗口", hex(canvas) if canvas else None)
if not canvas:
    print("FAIL: 画布没找到")
    proc.kill()
    raise SystemExit(1)

# 4) 选择工具框一块区域
drag(canvas, 120, 120, 420, 300)
time.sleep(0.4)
grab(main, OUT + r"\_app_2_region.png")
print("已框选，截图已存")

# 5) 拖右下角手柄把选区放大
drag(canvas, 420, 300, 520, 360)
time.sleep(0.4)
grab(main, OUT + r"\_app_3_resized.png")
print("已拖手柄，截图已存")

u.PostMessageW(main, 0x0010, 0, 0)
time.sleep(1.5)
if proc.poll() is None:
    proc.terminate()
print("done")
