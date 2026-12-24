"""Open the plugin window through pedalboard, feed it audio, grab a screenshot, close it.

Run: .venv\\Scripts\\python.exe -I tools\\snap_ui.py [out.png] [--wait S] [--set name=value ...] [--vst3 path]
Writes the window picture (full size) and prints its size. The window stays open only a few seconds.
"""
import ctypes
import ctypes.wintypes as wt
import sys
import threading
import time
from pathlib import Path

import numpy as np
import pedalboard
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
user32 = ctypes.windll.user32
try:
    ctypes.windll.shcore.SetProcessDpiAwareness(2)
except Exception:
    pass


def find_window(pid, min_w=300):
    found = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def cb(hwnd, _):
        p = wt.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
        if p.value == pid and user32.IsWindowVisible(hwnd):
            r = wt.RECT()
            user32.GetWindowRect(hwnd, ctypes.byref(r))
            if r.right - r.left >= min_w:
                found.append((hwnd, r))
        return True

    user32.EnumWindows(cb, 0)
    return found


def print_window(hwnd):
    """Client area of a window even when other windows cover it (PrintWindow, PW_RENDERFULLCONTENT)."""
    gdi32 = ctypes.windll.gdi32
    cr = wt.RECT()
    user32.GetClientRect(hwnd, ctypes.byref(cr))
    w, h = cr.right, cr.bottom
    hdc = user32.GetDC(hwnd)
    mdc = gdi32.CreateCompatibleDC(hdc)
    bmp = gdi32.CreateCompatibleBitmap(hdc, w, h)
    gdi32.SelectObject(mdc, bmp)
    user32.PrintWindow(hwnd, mdc, 1 | 2)   # PW_CLIENTONLY | PW_RENDERFULLCONTENT

    class BIH(ctypes.Structure):
        _fields_ = [("biSize", wt.DWORD), ("biWidth", wt.LONG), ("biHeight", wt.LONG), ("biPlanes", wt.WORD),
                    ("biBitCount", wt.WORD), ("biCompression", wt.DWORD), ("biSizeImage", wt.DWORD),
                    ("biXPelsPerMeter", wt.LONG), ("biYPelsPerMeter", wt.LONG), ("biClrUsed", wt.DWORD),
                    ("biClrImportant", wt.DWORD)]

    bih = BIH(ctypes.sizeof(BIH), w, -h, 1, 32, 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(w * h * 4)
    gdi32.GetDIBits(mdc, bmp, 0, h, buf, ctypes.byref(bih), 0)
    gdi32.DeleteObject(bmp)
    gdi32.DeleteDC(mdc)
    user32.ReleaseDC(hwnd, hdc)
    return Image.frombuffer("RGB", (w, h), buf, "raw", "BGRX", 0, 1)


def main():
    args = sys.argv[1:]
    out = ROOT / "out" / "ui_snap.png"
    wait = 3.0
    sets = []
    vst3 = ROOT / "build/plugin/bin/YotaHaze.vst3"
    i = 0
    while i < len(args):
        a = args[i]
        if a == "--wait":
            wait = float(args[i + 1]); i += 2; continue
        if a == "--set":
            sets.append(args[i + 1]); i += 2; continue
        if a == "--vst3":
            vst3 = Path(args[i + 1]); i += 2; continue
        out = Path(a); i += 1
    if vst3.is_dir():
        vst3 = vst3 / "Contents" / "x86_64-win" / vst3.name
    plugin = pedalboard.load_plugin(str(vst3))
    for s in sets:
        k, _, v = s.partition("=")
        setattr(plugin, k, float(v) if v.replace(".", "", 1).lstrip("-").isdigit() else v)

    # Keep audio flowing so meters, reels and the spectrum move.
    stop = threading.Event()

    def feed():
        sr = 48000
        t = np.arange(sr // 4) / sr
        k = 0
        while not stop.is_set():
            ph = k * 0.25
            x = 0.25 * np.sin(2 * np.pi * (110 + 40 * np.sin(ph)) * (t + ph)) + 0.05 * np.random.randn(t.size)
            x = np.stack([x, x]).astype(np.float32)
            plugin.process(x, sr, buffer_size=512, reset=False)
            k += 1
            time.sleep(0.2)

    close = threading.Event()
    result = {}

    def grab():
        time.sleep(wait)
        wins = find_window(ctypes.windll.kernel32.GetCurrentProcessId())
        if wins:
            hwnd, r = max(wins, key=lambda w: (w[1].right - w[1].left) * (w[1].bottom - w[1].top))
            img = print_window(hwnd)
            out.parent.mkdir(parents=True, exist_ok=True)
            img.save(out)
            result["size"] = img.size
        close.set()

    threading.Thread(target=feed, daemon=True).start()
    threading.Thread(target=grab, daemon=True).start()
    plugin.show_editor(close)
    stop.set()
    if "size" in result:
        print(f"saved {out} {result['size'][0]}x{result['size'][1]}")
        return 0
    print("no plugin window found")
    return 1


if __name__ == "__main__":
    sys.exit(main())
