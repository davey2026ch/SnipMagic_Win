# 清空 Foxmail 写邮件正文后 Ctrl+V 当前剪贴板，并截图
import sys, time, ctypes, subprocess, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import delayed_helper as dh
u = dh.u
u.SetCursorPos.argtypes = [ctypes.c_int, ctypes.c_int]
u.mouse_event.argtypes = [dh.wt.DWORD, dh.wt.DWORD, dh.wt.DWORD, dh.wt.DWORD, ctypes.c_size_t]
try:
    u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
except Exception:
    pass

def key(v, up=False):
    u.keybd_event(v, 0, 2 if up else 0, 0)

def combo(mod, vk):
    key(mod); key(vk); key(vk, True); key(mod, True); time.sleep(0.2)

def main():
    out = sys.argv[1] if len(sys.argv) > 1 else 'foxmail_after_paste.png'
    h = dh.activate_window('写邮件')
    if not h:
        print('NO_FOXMAIL'); return 1
    u.SetCursorPos(1000, 1150); time.sleep(0.2)
    u.mouse_event(2, 0, 0, 0, 0); time.sleep(0.05)
    u.mouse_event(4, 0, 0, 0, 0); time.sleep(0.3)
    combo(0x11, 0x41)
    key(0x2E); key(0x2E, True); time.sleep(0.4)
    combo(0x11, 0x56)
    time.sleep(1.5)
    subprocess.run([r'F:\Projects\截图工具\测试文件\cap_screen.exe', 'screen',
                    os.path.join(os.path.dirname(os.path.abspath(__file__)), out)])
    return 0

if __name__ == '__main__':
    sys.exit(main())
