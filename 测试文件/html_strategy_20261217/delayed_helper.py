# -*- coding: utf-8 -*-
"""延迟渲染 CF_HTML 验证辅助：启动真实 SnipMagic，截图并复制，列剪贴板格式/调用测试读取器"""
import ctypes, ctypes.wintypes as wt, os, shutil, subprocess, sys, time

u = ctypes.WinDLL('user32', use_last_error=True)
k = ctypes.WinDLL('kernel32', use_last_error=True)
u.FindWindowW.restype = ctypes.c_void_p
u.FindWindowW.argtypes = [wt.LPCWSTR, wt.LPCWSTR]
u.GetWindowTextW.argtypes = [ctypes.c_void_p, wt.LPWSTR, ctypes.c_int]
u.GetWindowRect.argtypes = [ctypes.c_void_p, ctypes.POINTER(wt.RECT)]
u.SetForegroundWindow.argtypes = [ctypes.c_void_p]
u.ShowWindow.argtypes = [ctypes.c_void_p, ctypes.c_int]
u.PostMessageW.argtypes = [ctypes.c_void_p, wt.UINT, wt.WPARAM, wt.LPARAM]
u.IsWindowVisible.argtypes = [ctypes.c_void_p]; u.IsWindowVisible.restype = wt.BOOL
u.EnumWindows.argtypes = [ctypes.c_void_p, wt.LPARAM]
u.GetWindowThreadProcessId.argtypes = [ctypes.c_void_p, ctypes.POINTER(wt.DWORD)]
u.OpenClipboard.argtypes = [ctypes.c_void_p]; u.OpenClipboard.restype = wt.BOOL
u.CloseClipboard.restype = wt.BOOL
u.EnumClipboardFormats.argtypes = [wt.UINT]; u.EnumClipboardFormats.restype = wt.UINT
u.GetClipboardFormatNameW.argtypes = [wt.UINT, wt.LPWSTR, ctypes.c_int]
u.GetClipboardData.argtypes = [wt.UINT]; u.GetClipboardData.restype = ctypes.c_void_p
u.keybd_event.argtypes = [wt.BYTE, wt.BYTE, wt.DWORD, ctypes.c_size_t]
k.GlobalLock.argtypes = [ctypes.c_void_p]; k.GlobalLock.restype = ctypes.c_void_p
k.GlobalUnlock.argtypes = [ctypes.c_void_p]
k.GlobalSize.argtypes = [ctypes.c_void_p]; k.GlobalSize.restype = ctypes.c_size_t
k.QueryFullProcessImageNameW.argtypes = [ctypes.c_void_p, wt.DWORD, wt.LPWSTR, ctypes.POINTER(wt.DWORD)]
k.OpenProcess.argtypes = [wt.DWORD, wt.BOOL, wt.DWORD]; k.OpenProcess.restype = ctypes.c_void_p
k.CloseHandle.argtypes = [ctypes.c_void_p]

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
TESTDIR = os.path.join(HERE, 'app_delayed')
EXE_SRC = os.path.join(ROOT, 'out', 'bin', 'SnipMagic.exe')
READER = os.path.join(HERE, 'html_reader.exe')


def kill_app():
    subprocess.run(['taskkill', '/F', '/IM', 'SnipMagic.exe'], capture_output=True)
    time.sleep(0.6)


def launch():
    kill_app()
    os.makedirs(TESTDIR, exist_ok=True)
    shutil.copy2(EXE_SRC, os.path.join(TESTDIR, 'SnipMagic.exe'))
    with open(os.path.join(TESTDIR, 'SnipMagic.ini'), 'w', encoding='utf-8') as f:
        f.write('[Settings]\r\nHotkey=Ctrl+Shift+R\r\nHotkeyModifiers=6\r\nHotkeyVk=82\r\n'
                'LongHotkey=Ctrl+Shift+E\r\nLongHotkeyModifiers=6\r\nLongHotkeyVk=69\r\n')
    proc = subprocess.Popen([os.path.join(TESTDIR, 'SnipMagic.exe')], cwd=TESTDIR)
    hwnd = None
    for _ in range(100):
        hwnd = u.FindWindowW('ScreenshotToolMainWindow', None)
        if hwnd:
            break
        time.sleep(0.1)
    time.sleep(1.2)
    return proc, hwnd


def close_app(proc, hwnd):
    u.PostMessageW(hwnd, 0x0010, 0, 0)
    time.sleep(1.0)
    for _ in range(20):
        mb = u.FindWindowW('#32770', None)
        if mb:
            u.PostMessageW(mb, 0x0111, 7, 0)
            break
        time.sleep(0.2)
    for _ in range(80):
        if proc.poll() is not None:
            break
        time.sleep(0.1)
    if proc.poll() is None:
        proc.terminate()
    kill_app()


def post_mouse(hwnd, msg, x, y, wp=0):
    u.PostMessageW(hwnd, msg, wp, (y << 16) | (x & 0xFFFF))


def capture_and_copy(hwnd, x0=120, y0=120, x1=820, y1=520):
    u.PostMessageW(hwnd, 0x0312, 1, 0)  # WM_HOTKEY
    ov = None
    for _ in range(100):
        ov = u.FindWindowW('ScreenshotToolCaptureOverlay', None)
        if ov:
            break
        time.sleep(0.05)
    if not ov:
        raise RuntimeError('no overlay')
    time.sleep(0.9)
    post_mouse(ov, 0x0200, x0, y0)
    post_mouse(ov, 0x0201, x0, y0, 1)
    for kk in range(1, 6):
        post_mouse(ov, 0x0200, x0 + (x1 - x0) * kk // 5, y0 + (y1 - y0) * kk // 5, 1)
        time.sleep(0.04)
    post_mouse(ov, 0x0202, x1, y1)
    time.sleep(1.6)
    u.PostMessageW(hwnd, 0x0111, 108, 0)  # ID_CMD_COPY
    time.sleep(1.0)


def list_formats(verbose=True):
    for _ in range(20):
        if u.OpenClipboard(None):
            break
        time.sleep(0.05)
    names = {}
    fmt = 0
    rows = []
    while True:
        fmt = u.EnumClipboardFormats(fmt)
        if not fmt:
            break
        if fmt in (8, 17, 2, 13, 1, 15):
            row = str(fmt)
        else:
            buf = ctypes.create_unicode_buffer(128)
            u.GetClipboardFormatNameW(fmt, buf, 128)
            row = buf.value
        rows.append(row)
    u.CloseClipboard()
    if verbose:
        print('CLIP_FORMATS:', rows)
    return rows


def run_reader_as(exe_name):
    """复制 html_reader.exe 成 exe_name 运行，返回输出与退出码"""
    dst = os.path.join(TESTDIR, exe_name)
    if not os.path.exists(dst):
        shutil.copy2(READER, dst)
    r = subprocess.run([dst], capture_output=True, text=True, timeout=10)
    return r.stdout.strip(), r.returncode


def activate_window(substr, maximize=False):
    res = []
    @ctypes.WINFUNCTYPE(wt.BOOL, ctypes.c_void_p, wt.LPARAM)
    def cb(h, l):
        if u.IsWindowVisible(h):
            b = ctypes.create_unicode_buffer(512)
            u.GetWindowTextW(h, b, 512)
            if substr in b.value:
                res.append(h)
        return True
    u.EnumWindows(ctypes.cast(cb, ctypes.c_void_p), 0)
    if not res:
        return None
    h = res[0]
    if maximize:
        u.ShowWindow(h, 3)
    u.keybd_event(0x12, 0, 0, 0); u.keybd_event(0x12, 0, 2, 0)
    u.SetForegroundWindow(h)
    time.sleep(0.5)
    return h


if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'copy'
    if cmd == 'copy':
        proc, hwnd = launch()
        capture_and_copy(hwnd)
        list_formats()
        out, rc = run_reader_as('html_reader.exe')
        print('reader(html_reader.exe request):', rc, out)
        out, rc = run_reader_as('winword.exe')
        print('reader(winword.exe request):', rc, out)
        close_app(proc, hwnd)
