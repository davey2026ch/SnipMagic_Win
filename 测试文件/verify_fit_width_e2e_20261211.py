# -*- coding: utf-8 -*-
"""真实程序端到端验证 v4.2.5：截图 → 复制 → 读剪贴板 HTML 里图片的显示尺寸。
不依赖键盘热键、不依赖 PIL。
1. 启动 out/bin/SnipMagic.exe
2. 给主窗口发 WM_COMMAND(ID_CMD_CAPTURE=100) 进入截图状态，在遮罩上拖一块区域
3. 发 WM_COMMAND(ID_CMD_COPY=108) 复制
4. 读回 "HTML Format" 里的 <img width=... height=...>，核对是否被夹到 ≤550
"""
import ctypes
import re
import subprocess
import time
from ctypes import wintypes

u = ctypes.windll.user32
k = ctypes.windll.kernel32

try:
    u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
except Exception:
    pass

EXE = r"F:\Projects\截图工具\out\bin\SnipMagic.exe"
ID_CMD_CAPTURE = 100
ID_CMD_COPY = 108

fails = []


def check(ok, msg):
    print(("[PASS] " if ok else "[FAIL] ") + msg, flush=True)
    if not ok:
        fails.append(msg)


def find_windows(cls=None, title_contains=None):
    res = []

    def cb(h, l):
        if not u.IsWindowVisible(h):
            return True
        if cls:
            b = ctypes.create_unicode_buffer(128)
            u.GetClassNameW(h, b, 128)
            if b.value != cls:
                return True
        if title_contains:
            b = ctypes.create_unicode_buffer(256)
            u.GetWindowTextW(h, b, 256)
            if title_contains not in b.value:
                return True
        res.append(h)
        return True

    CB = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    u.EnumWindows(CB(cb), 0)
    return res


def mouse(hwnd, msg, x, y, extra=0):
    u.SendMessageW(hwnd, msg, extra, (y << 16) | (x & 0xFFFF))


def drag(hwnd, x1, y1, x2, y2, steps=12):
    mouse(hwnd, 0x0200, x1, y1)
    mouse(hwnd, 0x0201, x1, y1, 1)
    for i in range(1, steps + 1):
        mouse(hwnd, 0x0200, x1 + (x2 - x1) * i // steps, y1 + (y2 - y1) * i // steps, 1)
    mouse(hwnd, 0x0202, x2, y2, 0)
    time.sleep(0.3)


def read_html():
    # 64 位下必须声明指针型返回值，否则句柄被截断成 32 位，GlobalLock 会读出野指针
    u.RegisterClipboardFormatW.restype = wintypes.UINT
    u.GetClipboardData.restype = ctypes.c_void_p
    u.GetClipboardData.argtypes = [wintypes.UINT]
    k.GlobalLock.restype = ctypes.c_void_p
    k.GlobalLock.argtypes = [ctypes.c_void_p]
    k.GlobalSize.restype = ctypes.c_size_t
    k.GlobalSize.argtypes = [ctypes.c_void_p]
    k.GlobalUnlock.argtypes = [ctypes.c_void_p]
    u.OpenClipboard(None)
    try:
        fmt = u.RegisterClipboardFormatW("HTML Format")
        h = u.GetClipboardData(fmt)
        if not h:
            return ""
        size = k.GlobalSize(h)
        p = k.GlobalLock(h)
        try:
            data = ctypes.string_at(p, size)
        finally:
            k.GlobalUnlock(h)
        return data.decode("utf-8", "replace")
    finally:
        u.CloseClipboard()


# 先清掉可能已经在跑的老实例，避免热键/单实例互抢
subprocess.run(["taskkill", "/IM", "SnipMagic.exe", "/F"], capture_output=True)
time.sleep(1.0)

proc = subprocess.Popen([EXE])
time.sleep(4.0)
mains = find_windows(title_contains="SnipMagic")
check(bool(mains), "程序启动并出现主窗口")
if not mains:
    proc.kill()
    raise SystemExit(1)
main = mains[0]

u.PostMessageW(main, 0x0111, ID_CMD_CAPTURE, 0)
time.sleep(1.5)
ov = find_windows(cls="ScreenshotToolCaptureOverlay")
check(bool(ov), "截图遮罩出现")
if not ov:
    proc.kill()
    raise SystemExit(1)

# 截一块明显宽于 550px 的区域
drag(ov[0], 200, 200, 1500, 900)
time.sleep(1.5)

u.PostMessageW(main, 0x0111, ID_CMD_COPY, 0)
time.sleep(1.2)

html = read_html()
check("HTML Format" in html or "<img" in html, "剪贴板里有 HTML 片段（长度 %d）" % len(html))
m = re.search(r'width="(\d+)"\s+height="(\d+)"', html)
check(m is not None, "片段里能读到 width/height 属性")
if m:
    w, h = int(m.group(1)), int(m.group(2))
    print("  剪贴板声明尺寸：%d x %d px（约 %.1f x %.1f pt）" % (w, h, w * 0.75, h * 0.75))
    check(w <= 550, "宽被夹到 550 以内（实际 %d）" % w)
    check(w >= 500, "没有缩过头（实际 %d，避免误缩成小图）" % w)
    check(abs(w * 2 / h - 2.86) < 0.15 or abs(w / h - 1300 / 700) < 0.1,
          "宽高比基本保持（原选区约 1300x700）")

u.PostMessageW(main, 0x0010, 0, 0)  # WM_CLOSE
time.sleep(1.5)
if proc.poll() is None:
    proc.terminate()
print("\n结果：" + ("全部通过" if not fails else "%d 项失败" % len(fails)))
raise SystemExit(0 if not fails else 1)
