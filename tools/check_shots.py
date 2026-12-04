#!/usr/bin/env python3
"""Look at the screenshots the smoke test took and say whether the game ran.

  check_shots.py DIRECTORY

Reads the PNGs through ImageMagick, so it needs nothing but the standard library.
"""
import subprocess
import sys


def load(path):
    raw = subprocess.run(["convert", path, "-depth", "8", "rgb:-"],
                         check=True, capture_output=True).stdout
    size = subprocess.run(["identify", "-format", "%w %h", path],
                          check=True, capture_output=True, text=True).stdout.split()
    return int(size[0]), int(size[1]), raw


def changed(a, b, rows=None):
    """Share of pixels that differ, over all rows or the given range of rows."""
    w, h, pa = a
    pb = b[2]
    y0, y1 = rows or (0, h)
    n = 0
    for i in range(y0 * w * 3, y1 * w * 3, 3):
        if pa[i:i + 3] != pb[i:i + 3]:
            n += 1
    return n / ((y1 - y0) * w)


def share(img, test):
    w, h, p = img
    return sum(1 for i in range(0, len(p), 3) if test(p[i], p[i + 1], p[i + 2])) / (w * h)


def main():
    d = sys.argv[1]
    names = ["1-title", "2-story", "3-level", "4-moved", "5-fired"]
    s = {n: load("%s/%s.png" % (d, n)) for n in names}
    h = s["1-title"][1]
    checks = [
        ("the title shows its green logo",
         share(s["1-title"], lambda r, g, b: g > 150 and r < 140 and b < 120) > 0.02),
        ("fire leads to the story", changed(s["1-title"], s["2-story"]) > 0.03),
        ("fire again starts the level", changed(s["2-story"], s["3-level"]) > 0.15),
        ("the level is not a blank screen",
         share(s["3-level"], lambda r, g, b: r + g + b > 90) > 0.3),
        ("walking and turning change the view",
         changed(s["3-level"], s["4-moved"], (0, h * 2 // 3)) > 0.10),
        ("firing changes the picture", changed(s["4-moved"], s["5-fired"]) > 0.0005),
    ]
    bad = 0
    for what, ok in checks:
        print("%s  %s" % ("ok  " if ok else "FAIL", what))
        bad += not ok
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
