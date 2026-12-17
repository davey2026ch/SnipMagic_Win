# 在 Foxmail 写邮件窗口正文里 Ctrl+V，然后截图看效果
import ctypes, ctypes.wintypes as wt, time, sys, subprocess, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import delayed_helper as dh

u = ctypes.WinDLL('user32', use_last_error=True)
u.SetCursorPos.argtypes = [ctypes.c_int, ctypes.c_int]
u.mouse_event.argtypes = [wt.DWORD, wt.DWORD, wt.DWORD, wt.DWORD, ctypes.c_size_t]

def click(x, y):
    u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
    u.SetCursorPos(x, y); time.sleep(0.2)
    u.mouse_event(2, 0, 0, 0, 0); time.sleep(0.06)
    u.mouse_event(4, 0, 0, 0, 0); time.sleep(0.3)

def key(vk, up=False):
    u.keybd_event(vk, 0, 2 if up else 0, 0)

def ctrl_v():
    key(0x11); key(0x56); key(0x56, True); key(0x11, True); time.sleep(2.0)

def main():
    x = int(sys.argv[1]) if len(sys.argv) > 1 else 1000
    y = int(sys.argv[2]) if len(sys.argv) > 2 else 1150
    h = dh.activate_window('写邮件')
    if not h:
        print('NO_FOXMAIL'); return 1
    b = ctypes.create_unicode_buffer(512); u.GetWindowTextW(h, b, 512)
    print('activated:', b.value)
    click(x, y)
    ctrl_v()
    time.sleep(1.0)
    subprocess.run([r'F:\Projects\截图工具\测试文件\cap_screen.exe', 'screen',
                    r'F:\Projects\截图工具\测试文件\html_strategy_20261217\foxmail_after_paste.png'])
    return 0

if __name__ == '__main__':
    sys.exit(main())
