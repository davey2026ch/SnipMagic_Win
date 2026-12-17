# -*- coding: utf-8 -*-
"""v4.2.7 动态剪贴板前台跟踪端到端验证（真实程序 + Edge CDP + Foxmail + 冒充 Word）
A 浏览器前台复制：剪贴板无 HTML Format，Edge 粘贴事件只看到 image/png 文件（网页编辑器走上传）
B 切到 Foxmail 前台：剪贴板自动补上 HTML Format，Foxmail 写邮件正文能粘贴出截图
C 再切回浏览器：HTML Format 自动撤掉，Edge 仍只看到 image/png
D 切到 Word 类程序（winword.exe 测试窗）：自动补 HTML Format，width/height 已夹到 550/314
"""
import ctypes, ctypes.wintypes as wt, json, os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import delayed_helper as dh

HERE = os.path.dirname(os.path.abspath(__file__))
EDGE_PORT = '9336'
FAILS = []


def check(ok, what, extra=''):
    print(('[PASS] ' if ok else '[FAIL] ') + what + (('  <' + str(extra) + '>') if extra else ''))
    if not ok:
        FAILS.append(what)
    return ok


def edge_paste():
    out = subprocess.check_output(['node', os.path.join(HERE, '..', 'web_paste_verify_20261217',
                                                        'cdp_iframe_paste.mjs'), EDGE_PORT],
                                  text=True, timeout=30)
    return json.loads(out)['events'][-1]


def read_clip_html():
    u, k = dh.u, dh.k
    for _ in range(20):
        if u.OpenClipboard(None):
            break
        time.sleep(0.05)
    fmt = u.RegisterClipboardFormatW('HTML Format')
    hm = u.GetClipboardData(fmt)
    s = ''
    if hm:
        p = k.GlobalLock(hm)
        s = ctypes.string_at(p, min(k.GlobalSize(hm), 400000)).decode('utf-8', 'ignore')
        k.GlobalUnlock(hm)
    u.CloseClipboard()
    return s


def main():
    if not dh.activate_window('iframe designMode'):
        print('EDGE_TEST_PAGE_NOT_FOUND'); return 2
    time.sleep(0.5)
    proc, hwnd = dh.launch()
    dummy = None
    try:
        # 浏览器在前台时复制：...
        dh.capture_and_copy(hwnd, 120, 120, 820, 520)
        fm = dh.list_formats()
        check('HTML Format' not in fm, '浏览器前台复制：剪贴板没有 HTML Format', fm)
        check('PNG' in fm and '8' in fm, '浏览器前台复制：仍有 CF_DIB + PNG', fm)

        ev = edge_paste()
        items = ev.get('items') or []
        check(ev.get('htmlLen') == 0 and 'text/html' not in (ev.get('types') or []),
              'Edge 粘贴事件看不到 text/html（网页编辑器不会吃 data URI）', ev.get('types'))
        check(any(it.get('kind') == 'file' and it.get('type') == 'image/png' and
                  it.get('file', '').split(':')[1] not in ('', '0') for it in items),
              'Edge 粘贴事件拿到有效 image/png 文件（走上传）', items)
        check('data:image/png;base64,' in (ev.get('inner') or '') or ev.get('files'),
              'Edge 页面里图片正常显示', (ev.get('inner') or '')[:40])

        # 切到 Foxmail 前台：自动补 HTML Format，粘贴正文出现图片
        check(bool(dh.activate_window('写邮件')), '切到 Foxmail 写邮件窗口')
        time.sleep(0.5)
        fm = dh.list_formats()
        check('HTML Format' in fm, 'Foxmail 前台：剪贴板自动补上 HTML Format', fm)
        check('PNG' in fm and '8' in fm, 'Foxmail 前台：CF_DIB/PNG 仍在', fm)
        subprocess.run([sys.executable, os.path.join(HERE, 'foxmail_clear_paste.py'),
                        'foxmail_dynamic_paste.png'], timeout=20, check=True)
        html = read_clip_html()
        check('width="550"' in html and 'height="314"' in html,
              'Foxmail 前台拿到的 HTML 显示尺寸夹到 550x314', (html[html.find("<img"):html.find("<img") + 60]))

        # 切回浏览器：自动撤掉 HTML Format
        check(bool(dh.activate_window('iframe designMode')), '切回 Edge 测试页')
        time.sleep(0.5)
        fm = dh.list_formats()
        check('HTML Format' not in fm, '切回浏览器后：HTML Format 已自动撤掉', fm)
        ev = edge_paste()
        check(ev.get('htmlLen') == 0 and 'text/html' not in (ev.get('types') or []),
              '撤掉后 Edge 粘贴仍只看到图片文件', ev.get('types'))

        # Word 类（冒充 winword.exe）前台：自动补 HTML Format 且宽度夹到 550
        dummy_exe = os.path.join(dh.TESTDIR, 'winword.exe')
        shutil.copy2(os.path.join(HERE, 'dummy_window.exe'), dummy_exe)
        dummy = subprocess.Popen([dummy_exe])
        time.sleep(1.0)
        check(bool(dh.activate_window('办公软件测试窗口')), '切到 Word 类测试窗口')
        time.sleep(0.5)
        fm = dh.list_formats()
        check('HTML Format' in fm, 'Word 类前台：剪贴板自动补上 HTML Format', fm)
        html = read_clip_html()
        check('width="550"' in html and 'height="314"' in html,
              'Word 类前台：HTML 宽度/高度按 550x314 夹取（WPS 不溢出）',
              (html[html.find("<img"):html.find("<img") + 60]))

        # 切回浏览器再撤掉（为清空测试草稿）
        dh.activate_window('iframe designMode')
        time.sleep(0.4)
        fm = dh.list_formats()
        check('HTML Format' not in fm, '再次切回浏览器：HTML Format 再次撤掉', fm)
    finally:
        # 清空测试用的 Foxmail 写邮件正文，避免留测试图
        try:
            h = dh.activate_window('写邮件')
            if h:
                u = dh.u
                u.SetCursorPos.argtypes = [ctypes.c_int, ctypes.c_int]
                u.mouse_event.argtypes = [wt.DWORD] * 4 + [ctypes.c_size_t]
                try:
                    u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
                except Exception:
                    pass
                u.SetCursorPos(1000, 1150); time.sleep(0.2)
                u.mouse_event(2, 0, 0, 0, 0); time.sleep(0.05)
                u.mouse_event(4, 0, 0, 0, 0); time.sleep(0.3)
                for vk in (0x11, 0x41):
                    u.keybd_event(vk, 0, 0, 0)
                for vk in (0x41, 0x11):
                    u.keybd_event(vk, 0, 2, 0)
                time.sleep(0.2)
                u.keybd_event(0x2E, 0, 0, 0); u.keybd_event(0x2E, 0, 2, 0)
                time.sleep(0.3)
        except Exception:
            pass
        if dummy:
            dummy.terminate()
        try:
            os.remove(os.path.join(dh.TESTDIR, 'winword.exe'))
        except OSError:
            pass
        dh.close_app(proc, hwnd)

    print('\n结果：%s（失败 %d 项）' % ('全部通过' if not FAILS else '有失败项', len(FAILS)))
    return 0 if not FAILS else 1


if __name__ == '__main__':
    sys.exit(main())
