"""ライブを 0.3 秒ごとに撮る。ファイル名は曲の時刻(ゲームのウィンドウのタイトル "LIVE 12.34" から読む)。
使い方: python livecap6.py Gameのフォルダ 出力フォルダ 最長の秒数
前提: README の「撮って確かめる」の一時パッチを当てた Release ビルド。撮影中はほかの操作をしない(前面を取り返す)。"""
import ctypes, ctypes.wintypes as wt, os, re, subprocess, sys, time
from PIL import ImageGrab
game_dir, out_dir, max_sec = sys.argv[1], sys.argv[2], float(sys.argv[3])
interval, after_end = 0.3, 12.0
u = ctypes.windll.user32
u.SetProcessDPIAware()
os.makedirs(out_dir, exist_ok=True)
env = dict(os.environ, DS_TEMP_START='l')
p = subprocess.Popen([os.path.join(game_dir, r'x64\Release\Game.exe')], cwd=game_dir, env=env)
def find_hwnd(pid):
    found = []
    @ctypes.WINFUNCTYPE(ctypes.c_bool, wt.HWND, wt.LPARAM)
    def cb(h, l):
        q = wt.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(q))
        if q.value == pid and u.IsWindowVisible(h): found.append(h)
        return True
    u.EnumWindows(cb, 0)
    return found[0] if found else None
h = None
for _ in range(120):
    h = find_hwnd(p.pid)
    if h: break
    time.sleep(0.25)
k32 = ctypes.windll.kernel32
def force_front(h):
    # 前のゲームを閉じた直後は、別のウィンドウが前面を持っていて SetForegroundWindow だけでは負ける。
    # 前面のウィンドウの入力に一時的につないでから前面へ出す。
    fg = u.GetForegroundWindow()
    cur = k32.GetCurrentThreadId()
    fgt = u.GetWindowThreadProcessId(fg, None) if fg else 0
    if fgt and fgt != cur: u.AttachThreadInput(cur, fgt, True)
    u.ShowWindow(h, 9); u.BringWindowToTop(h); u.SetForegroundWindow(h)
    if fgt and fgt != cur: u.AttachThreadInput(cur, fgt, False)
for _ in range(60):
    force_front(h)
    if u.GetForegroundWindow() == h: break
    time.sleep(0.25)
print('foreground' if u.GetForegroundWindow() == h else 'NOT foreground at start')
last_front = 0.0
buf = ctypes.create_unicode_buffer(128)
t0 = time.perf_counter(); nxt = 0.0; last_live = -1.0; last_change = 0.0; saved = skipped = 0
while time.perf_counter() - t0 < max_sec:
    if p.poll() is not None: print('exited'); break
    now = time.perf_counter() - t0
    if now < nxt: time.sleep(0.005); continue
    nxt = now + interval
    u.GetWindowTextW(h, buf, 128)
    m = re.match(r'^LIVE ([0-9.]+)', buf.value)
    if not m: continue
    live = float(m.group(1))
    if live != last_live: last_live, last_change = live, now
    elif now - last_change > after_end: print('end after live', live); break
    tag = '%06.2f' % live if now - last_change <= 0.5 else '%06.2f_end%04.1f' % (live, now - last_change)
    if u.GetForegroundWindow() != h:
        skipped += 1
        if now - last_front > 1.0: force_front(h); last_front = now
        continue
    r = wt.RECT(); u.GetClientRect(h, ctypes.byref(r))
    pt = wt.POINT(0, 0); u.ClientToScreen(h, ctypes.byref(pt))
    wa = wt.RECT(); u.SystemParametersInfoW(0x30, 0, ctypes.byref(wa), 0)
    x1 = min(pt.x + r.right, wa.right); y1 = min(pt.y + r.bottom, wa.bottom) - 60
    ImageGrab.grab(bbox=(pt.x, pt.y, x1, y1)).save(os.path.join(out_dir, tag + '.jpg'), quality=88)
    saved += 1
print('saved', saved, 'skipped(not foreground)', skipped)
p.kill()
