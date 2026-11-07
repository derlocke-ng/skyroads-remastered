#!/usr/bin/env python3
"""Drive the original DOS game headless in DOSBox-X and capture exact screenshots.

Runs inside the devcontainer (needs dosbox-x, Xvfb, xdotool). Game files are
expected in /game (a copy of skyroads-dos/), captures go to /out.

usage: gt.py [--tag NAME] STEP [STEP ...]

Steps:
  wait:SECONDS      sleep
  key:KEYSYM        press a key (xdotool keysym, e.g. Return, F1, Escape, k)
  type:TEXT         type characters one by one
  shot[:NAME]       DOSBox-X screenshot (Ctrl-F5), renamed to NAME.png
  xshot[:NAME]      screenshot of the X display (debugging the rig itself)
  down:KEYS / up:KEYS  press / release keys without releasing others
  hold:KEYS:SECONDS hold key(s) down for a while; KEYS may be A+B (e.g. Tab+Right to fly)
  until:REF.png:KEY:TIMEOUT[:PCT]
                    press KEY every second until the screen matches REF.png
                    (< PCT% pixels differ, default 2) or TIMEOUT seconds pass
  waitfor:REF.png:TIMEOUT[:PCT]
                    wait (no key) until the screen matches REF.png

Example (explore the boot flow, one screenshot per step):
  gt.py --tag boot wait:6 shot:0 key:Return wait:2 shot:1 key:Return wait:2 shot:2
"""
import glob
import os
import shutil
import subprocess
import sys
import time

GAME = os.environ.get("GT_GAME", "/game")
OUT = os.environ.get("GT_OUT", "/out")
CONF = os.environ.get("GT_CONF", os.path.join(os.path.dirname(__file__), "gt.conf"))
DISPLAY = ":99"


def sh(*cmd, check=True, **kw):
    return subprocess.run(cmd, check=check, env={**os.environ, "DISPLAY": DISPLAY}, **kw)


def xdotool(*args):
    return sh("xdotool", *args, check=False, capture_output=True, text=True)


def find_window(timeout=30):
    end = time.time() + timeout
    while time.time() < end:
        r = xdotool("search", "--name", "DOSBox-X")
        ids = r.stdout.split()
        if ids:
            return ids[-1]
        time.sleep(0.5)
    raise SystemExit("DOSBox-X window not found")


def grab_frame(win):
    """Current 320x200 frame as raw RGB bytes."""
    geo = xdotool("getwindowgeometry", "--shell", win).stdout
    dims = dict(l.split("=") for l in geo.split())
    h = int(dims.get("HEIGHT", 400))
    r = subprocess.run(["import", "-display", DISPLAY, "-window", win, "png:-"], capture_output=True)
    c = subprocess.run(["convert", "png:-", "-crop", f"640x400+0+{h-400}", "+repage", "-sample", "320x200!",
                        "-depth", "8", "rgb:-"], input=r.stdout, capture_output=True)
    return c.stdout


def load_ref(path):
    r = subprocess.run(["convert", path, "-depth", "8", "rgb:-"], capture_output=True)
    return r.stdout


def frames_differ(a, b):
    if len(a) != len(b):
        return 1 << 30
    n = 0
    for i in range(0, len(a), 3):
        if a[i:i+3] != b[i:i+3]:
            n += 1
    return n


def newest_capture(before):
    files = set(glob.glob(os.path.join(OUT, "*.png"))) - before
    return max(files, key=os.path.getmtime) if files else None


def main():
    args = sys.argv[1:]
    tag = "gt"
    if args and args[0] == "--tag":
        tag = args[1]
        args = args[2:]
    if not args:
        print(__doc__)
        return 2

    os.makedirs(OUT, exist_ok=True)
    xvfb = subprocess.Popen(["Xvfb", DISPLAY, "-screen", "0", "800x600x24", "-nolisten", "tcp"],
                            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(1)
    log = open(os.path.join(OUT, f"{tag}.dosbox.log"), "w")
    dosbox = subprocess.Popen(["dosbox-x", "-conf", CONF, "-nopromptfolder", "-fastlaunch"],
                              env={**os.environ, "DISPLAY": DISPLAY, "SDL_VIDEODRIVER": "x11",
                                   "SDL_AUDIODRIVER": "dummy"},
                              stdout=log, stderr=subprocess.STDOUT)
    try:
        win = find_window()
        xdotool("windowactivate", "--sync", win)
        xdotool("windowfocus", "--sync", win)
        xdotool("mousemove", "--window", win, "160", "150")
        xdotool("windowraise", win)
        shots = 0
        for step in args:
            op, _, arg = step.partition(":")
            if dosbox.poll() is not None:
                print("dosbox exited early", file=sys.stderr)
                break
            if op == "wait":
                time.sleep(float(arg))
            elif op == "key":
                xdotool("keydown", arg)
                time.sleep(0.12)
                xdotool("keyup", arg)
                time.sleep(0.15)
            elif op == "type":
                for ch in arg:
                    xdotool("keydown", ch)
                    time.sleep(0.12)
                    xdotool("keyup", ch)
                    time.sleep(0.15)
            elif op == "down":
                for k in arg.split("+"):
                    xdotool("keydown", k)
                    time.sleep(0.03)
            elif op == "up":
                for k in arg.split("+"):
                    xdotool("keyup", k)
                    time.sleep(0.03)
            elif op == "hold":
                keys_, _, secs = arg.partition(":")
                ks = keys_.split("+")
                for k in ks:
                    xdotool("keydown", k)
                    time.sleep(0.05)
                time.sleep(float(secs))
                for k in reversed(ks):
                    xdotool("keyup", k)
                    time.sleep(0.05)
            elif op in ("until", "waitfor"):
                parts = arg.split(":")
                ref = load_ref(parts[0])
                key = parts[1] if op == "until" else None
                timeout = float(parts[2] if op == "until" else parts[1])
                pct = float(parts[3] if op == "until" and len(parts) > 3 else (parts[2] if op == "waitfor" and len(parts) > 2 else 2))
                end = time.time() + timeout
                ok = False
                while time.time() < end:
                    if frames_differ(grab_frame(win), ref) < 320 * 200 * pct / 100:
                        ok = True
                        break
                    if key and int(time.time() * 2) % 6 == 0:
                        xdotool("keydown", key); time.sleep(0.12); xdotool("keyup", key)
                    time.sleep(0.5)
                print(op, parts[0], "OK" if ok else "TIMEOUT")
            elif op == "xshot":
                dst = os.path.join(OUT, f"{tag}_x{arg or shots:>02}.png")
                sh("import", "-display", DISPLAY, "-window", "root", dst, check=False)
                print("xshot", dst)
            elif op == "shot":
                # Window is the 320x200 VGA frame pixel-doubled to 640x400 (no scaler),
                # so sampling every other pixel recovers the exact framebuffer.
                name = arg or f"{shots:02d}"
                dst = os.path.join(OUT, f"{tag}_{name}.png")
                geo = xdotool("getwindowgeometry", "--shell", win).stdout
                dims = dict(l.split("=") for l in geo.split())
                w, h = int(dims.get("WIDTH", 640)), int(dims.get("HEIGHT", 400))
                raw = dst + ".raw.png"
                sh("import", "-display", DISPLAY, "-window", win, raw, check=False)
                sh("convert", raw, "-crop", f"640x400+0+{h-400}", "+repage", "-sample", "320x200!",
                   "-define", "png:color-type=2", dst, check=False)
                os.remove(raw)
                print("shot", dst, f"(window {w}x{h})", f"t={time.monotonic():.3f}")
                shots += 1
            else:
                print("unknown step", step, file=sys.stderr)
    finally:
        dosbox.terminate()
        try:
            dosbox.wait(5)
        except subprocess.TimeoutExpired:
            dosbox.kill()
        xvfb.terminate()
        log.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
