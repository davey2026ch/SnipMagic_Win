# 触发 Windows 自带截图（Win+Shift+S），拖一块区域，然后列剪贴板格式/内容
# 仅用于对照「其他截图软件」的剪贴板格式；结束按 Esc 收尾
import ctypes, ctypes.wintypes as wt, time, subprocess, sys, os

u = ctypes.WinDLL('user32', use_last_error=True)
u.SetCursorPos.argtypes = [ctypes.c_int, ctypes.c_int]
u.GetSystemMetrics.argtypes = [ctypes.c_int]
u.VkKeyScanW.argtypes = [wt.WCHAR]
u.VkKeyScanW.restype = ctypes.c_short
u.MapVirtualKeyW.argtypes = [wt.UINT, wt.UINT]
u.MapVirtualKeyW.restype = wt.UINT
u.keybd_event.argtypes = [wt.BYTE, wt.BYTE, wt.DWORD, ctypes.c_size_t]
u.mouse_event.argtypes = [wt.DWORD, wt.DWORD, wt.DWORD, wt.DWORD, ctypes.c_size_t]

def key(vk, up=False, scan=None):
    flags = 2 if up else 0
    if scan is not None:
        u.keybd_event(vk, scan, flags | 8, 0)  # KEYEVENTF_SCANCODE? maybe not needed
    else:
        u.keybd_event(vk, 0, flags, 0)

sw = u.GetSystemMetrics(0)
sh = u.GetSystemMetrics(1)
print('screen', sw, sh)

# Win+Shift+S
u.keybd_event(0x5B, 0, 0, 0)
u.keybd_event(0x10, 0, 0, 0)
u.keybd_event(0x53, 0, 0, 0)
time.sleep(0.05)
u.keybd_event(0x53, 0, 2, 0)
u.keybd_event(0x10, 0, 2, 0)
u.keybd_event(0x5B, 0, 2, 0)
time.sleep(2.0)

x0, y0 = 400, 300
x1, y1 = 800, 600
u.SetCursorPos(x0, y0)
time.sleep(0.2)
u.mouse_event(2, 0, 0, 0, 0)  # LEFTDOWN
time.sleep(0.1)
for i in range(1, 11):
    u.SetCursorPos(x0 + (x1 - x0) * i // 10, y0 + (y1 - y0) * i // 10)
    time.sleep(0.03)
u.mouse_event(4, 0, 0, 0, 0)  # LEFTUP
time.sleep(1.5)
# Esc 收尾（若界面还在）
u.keybd_event(0x1B, 0, 0, 0)
time.sleep(0.05)
u.keybd_event(0x1B, 0, 2, 0)
time.sleep(0.5)

here = os.path.dirname(os.path.abspath(__file__))
subprocess.run([sys.executable, os.path.join(here, 'clip_formats.py')])
