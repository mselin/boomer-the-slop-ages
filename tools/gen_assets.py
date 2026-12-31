#!/usr/bin/env python3
"""Generate every picture, table and map of BOOMER: THE SLOP AGES.

Nothing is drawn by hand in a paint program: wall textures, monsters,
weapons, the status bar face and the title picture are all built here from
rectangles, ellipses and a little noise.

Outputs (into the directory given as argv[1], default "build"):
  assets.c     all data as C arrays
  assets.h     their declarations and the constants shared with the game
  sheet.png    PC-side contact sheet of the textures and sprites (needs Pillow)
  title.png    PC-side preview of the title picture (needs Pillow)
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from font import TEXT_FONT

OUT = sys.argv[1] if len(sys.argv) > 1 else "build"

# ---------------------------------------------------------------- palette
# 12-bit Amiga colours.  Colour 0 is "nothing here": in the 3D view the
# copper puts the ceiling and floor gradient there.
PALETTE = [0x000, 0x111, 0x334, 0x667, 0x99A, 0xEEE, 0x152, 0x3A2,
           0x9F3, 0x421, 0x853, 0xEB8, 0x712, 0xD32, 0xFC2, 0x46C]
(BG, BLACK, DGREY, GREY, LGREY, WHITE, DGREEN, GREEN,
 SLIME, DBROWN, BROWN, SKIN, DRED, RED, GOLD, BLUE) = range(16)
# One step darker, for walls in the distance and walls facing east/west.
DARKER = [0, 1, 1, 2, 3, 4, 1, 6, 7, 1, 9, 10, 1, 12, 10, 2]

VIEW_W, VIEW_H = 80, 48     # the 3D view, in 4x4 pixel blocks
TEX = 32                    # textures and sprites are 32x32
WPN_W, WPN_H = 40, 30       # the weapon in the player's hands


class Canvas:
    def __init__(self, w=TEX, h=TEX, fill=0):
        self.w, self.h = w, h
        self.p = [[fill] * w for _ in range(h)]

    def px(self, x, y, c):
        x, y = int(x), int(y)
        if 0 <= x < self.w and 0 <= y < self.h:
            self.p[y][x] = c

    def get(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.p[y][x]
        return 0

    def rect(self, x0, y0, x1, y1, c):
        for y in range(int(y0), int(y1) + 1):
            for x in range(int(x0), int(x1) + 1):
                self.px(x, y, c)

    def ell(self, cx, cy, rx, ry, c, hi=None, lo=None):
        """Filled ellipse; hi/lo shade the upper left and lower right."""
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                dx, dy = (x - cx) / rx, (y - cy) / ry
                d = dx * dx + dy * dy
                if d <= 1.0:
                    col = c
                    if hi is not None and (dx + 0.45) ** 2 + (dy + 0.5) ** 2 < 0.16:
                        col = hi
                    elif lo is not None and (dx * 0.6 + dy) > 0.55:
                        col = lo
                    self.px(x, y, col)

    def line(self, x0, y0, x1, y1, c, wide=1):
        n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
        for i in range(n + 1):
            t = i / n
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            for k in range(wide):
                self.px(round(x) + k, round(y), c)

    def outline(self, c=BLACK):
        add = []
        for y in range(self.h):
            for x in range(self.w):
                if self.p[y][x] == 0 and any(self.get(x + a, y + b) not in (0,)
                                             for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                    add.append((x, y))
        for x, y in add:
            self.p[y][x] = c
        return self

    def remap(self, table):
        o = Canvas(self.w, self.h)
        o.p = [[table.get(v, v) for v in row] for row in self.p]
        return o

    def columns(self):
        return bytes(self.p[y][x] for x in range(self.w) for y in range(self.h))


# ---------------------------------------------------------------- walls
def stone(seed=1, mortar=DGREY):
    rnd = random.Random(seed)
    c = Canvas(fill=GREY)
    for y in range(TEX):
        for x in range(TEX):
            r = rnd.random()
            c.p[y][x] = LGREY if r < 0.16 else DGREY if r > 0.9 else GREY
    for row in range(4):                   # four courses of blocks
        y0 = row * 8
        c.rect(0, y0 + 7, 31, y0 + 7, mortar)
        c.rect(0, y0, 31, y0, LGREY)
        off = 0 if row % 2 == 0 else 8
        for x in (off, off + 16):
            c.rect(x % 32, y0, x % 32, y0 + 7, mortar)
            c.rect((x + 1) % 32, y0 + 1, (x + 1) % 32, y0 + 6, LGREY)
    return c


def drips(c, seed, cols=(GREEN, SLIME, DGREEN), top=0, amount=9):
    rnd = random.Random(seed)
    c.rect(0, top, 31, top + 1, cols[0])
    for _ in range(amount):
        x = rnd.randrange(0, 31)
        n = rnd.randrange(4, 22)
        w = rnd.choice((2, 2, 3))
        for y in range(top, top + n):
            for k in range(w):
                c.px(x + k, y, cols[1] if k == 0 else cols[0])
        c.ell(x + w / 2 - 0.5, top + n, w / 2 + 0.6, 1.6, cols[0], hi=cols[1])
        c.px(x + w - 1, top + n - 1, cols[2])
    return c


def tex_stone():
    return stone(1)


def tex_slime():
    return drips(stone(2), 7)


def planks(c, x0, y0, x1, y1, seed=3):
    rnd = random.Random(seed)
    for x in range(x0, x1 + 1):
        edge = (x - x0) % 6 == 5
        for y in range(y0, y1 + 1):
            c.px(x, y, DBROWN if edge or rnd.random() < 0.12 else BROWN)


def tex_wood():
    c = Canvas()
    planks(c, 0, 0, 31, 31)
    for y in (3, 27):
        c.rect(0, y, 31, y + 1, DGREY)
        for x in range(2, 32, 6):
            c.px(x, y, LGREY)
    return c


def door(lock):
    c = stone(4)
    c.rect(3, 2, 28, 31, BLACK)
    planks(c, 4, 3, 27, 31, 5)
    for y in (7, 24):
        c.rect(4, y, 27, y + 2, DGREY)
        c.rect(4, y, 27, y, GREY)
        for x in range(6, 27, 5):
            c.px(x, y + 1, LGREY)
    if lock:
        c.rect(12, 12, 19, 21, GOLD)
        c.rect(12, 12, 19, 12, WHITE)
        c.rect(13, 21, 19, 21, BROWN)
        c.ell(15.5, 15.5, 1.6, 1.6, BLACK)
        c.rect(15, 16, 16, 19, BLACK)
        for y in range(2, 32):
            c.px(3, y, RED if y % 4 < 2 else DRED)
            c.px(28, y, RED if y % 4 < 2 else DRED)
    else:
        c.ell(22, 16, 2.4, 2.4, GOLD)
        c.ell(22, 16, 1.0, 1.0, BROWN)
    return c


def tex_banner():
    c = stone(6)
    c.rect(7, 1, 24, 2, GOLD)
    for y in range(3, 28):
        w = 8 if y < 22 else 8 - (y - 22)
        for x in range(16 - w, 16 + w):
            c.px(x, y, RED if (x + y // 3) % 7 else DRED)
        c.px(16 - w, y, DRED)
        c.px(15 + w, y, DRED)
    # a gold B, for Boomer
    rows = bytes.fromhex(TEXT_FONT["B"])
    for j, r in enumerate(rows):
        for i in range(5):
            if r >> (4 - i) & 1:
                c.rect(11 + i * 2, 6 + j * 2, 12 + i * 2, 7 + j * 2, GOLD)
    return c


def tex_books():
    rnd = random.Random(8)
    c = Canvas(fill=DBROWN)
    for shelf in range(4):
        y0 = shelf * 8
        c.rect(0, y0 + 7, 31, y0 + 7, BROWN)
        x = 1
        while x < 30:
            w = rnd.choice((2, 2, 3))
            h = rnd.choice((5, 6, 6))
            col = rnd.choice((RED, BLUE, GREEN, DRED, GOLD, LGREY, DGREEN))
            c.rect(x, y0 + 7 - h, x + w - 1, y0 + 6, col)
            c.px(x, y0 + 8 - h, WHITE if col != LGREY else GREY)
            x += w + (1 if rnd.random() < 0.2 else 0)
    c.rect(0, 0, 0, 31, BROWN)
    c.rect(31, 0, 31, 31, BROWN)
    return c


def tex_exit():
    c = stone(9)
    c.rect(5, 6, 26, 31, BLACK)
    for x in range(7, 26, 4):               # portcullis
        c.rect(x, 6, x + 1, 31, GREY)
        c.rect(x, 6, x, 31, LGREY)
    for y in (12, 20, 28):
        c.rect(5, y, 26, y, GREY)
    c.rect(4, 0, 27, 5, DGREEN)
    for i, ch in enumerate("EXIT"):         # 5x5 letters cut from the font
        rows = bytes.fromhex(TEXT_FONT[ch])
        for j in range(5):
            r = rows[(0, 1, 3, 5, 6)[j]]
            for k in range(5):
                if r >> (4 - k) & 1:
                    c.px(5 + i * 6 + k, j, SLIME)
    return c


def tex_torch():
    c = stone(10)
    c.rect(15, 14, 16, 26, DBROWN)
    c.rect(13, 13, 18, 14, GREY)
    c.ell(15.5, 9, 3.2, 4.5, RED)
    c.ell(15.5, 10, 2.2, 3.2, GOLD)
    c.ell(15.5, 11, 1.0, 1.6, WHITE)
    c.px(15, 3, RED)
    c.px(17, 5, GOLD)
    return c


def tex_goo():
    c = stone(11, mortar=DGREEN).remap({GREY: DGREEN, LGREY: GREEN, DGREY: BLACK})
    rnd = random.Random(12)
    for _ in range(7):
        x, y = rnd.randrange(3, 29), rnd.randrange(3, 29)
        c.ell(x, y, 2.4, 2.4, GREEN, hi=SLIME, lo=DGREEN)
    c.ell(16, 15, 5, 3.4, WHITE)            # it is watching
    c.ell(16, 15, 2.2, 3.0, DRED)
    c.ell(16, 15, 1.0, 2.0, BLACK)
    return c


def tex_brick():
    c = Canvas(fill=DRED)
    rnd = random.Random(21)
    for y in range(TEX):
        for x in range(TEX):
            if rnd.random() < 0.14:
                c.p[y][x] = RED
    for row in range(8):                    # eight courses of small bricks
        y0 = row * 4
        c.rect(0, y0 + 3, 31, y0 + 3, DBROWN)
        for x in range(0 if row % 2 == 0 else 4, 32, 8):
            c.rect(x, y0, x, y0 + 2, DBROWN)
    return c


def tex_blue():
    return stone(22).remap({GREY: BLUE, DGREY: DGREY, LGREY: LGREY})


def sign(board, edge, seed):
    """A board on a stone wall, for a picture that says what is behind the
    door next to it."""
    c = stone(seed)
    c.rect(3, 5, 28, 26, edge)
    c.rect(4, 6, 27, 25, board)
    for x, y in ((5, 7), (26, 7), (5, 24), (26, 24)):   # nails
        c.px(x, y, edge)
    return c


def arrow(c, right):
    """A white arrow along the bottom of a sign's board."""
    pts = [(8, 21, 25, 22), (7, 19, 7, 24), (6, 20, 6, 23), (5, 21, 5, 22)]
    for x0, y0, x1, y1 in pts:
        if right:
            x0, x1 = 31 - x1, 31 - x0
        c.rect(x0, y0, x1, y1, WHITE)
    return c


def tex_sign_key(right):
    c = sign(DBROWN, BLACK, 23)
    c.ell(9, 12, 3.6, 3.6, GOLD, hi=WHITE)
    c.ell(9, 12, 1.3, 1.3, DBROWN)
    c.rect(12, 11, 24, 12, GOLD)
    c.rect(19, 13, 20, 15, GOLD)
    c.rect(23, 13, 24, 16, GOLD)
    return arrow(c, right)


def tex_sign_exit(right):
    c = sign(DGREEN, BLACK, 24)
    y = 7
    for j in range(7):                      # the 5x7 font, rows of 2 and 1
        tall = 2 if j % 2 == 0 else 1
        for i, ch in enumerate("EXIT"):
            r = bytes.fromhex(TEXT_FONT[ch])[j]
            for k in range(5):
                if r >> (4 - k) & 1:
                    c.rect(5 + i * 6 + k, y, 5 + i * 6 + k, y + tall - 1, SLIME)
        y += tall
    return arrow(c, right)


def tex_sign_king(right):
    c = sign(DRED, BLACK, 25)
    c.rect(8, 13, 23, 16, GOLD)             # a crown
    for x in (8, 15, 22):
        c.rect(x, 8, x + 1, 13, GOLD)
        c.px(x, 7, WHITE)
        c.px(x + 1, 7, WHITE)
    for x in (11, 12, 19, 20):
        c.rect(x, 10, x, 13, GOLD)
    c.rect(8, 17, 23, 17, BROWN)
    for x in (11, 15, 20):
        c.px(x, 15, RED)
    return arrow(c, right)


TEXTURES = [("STONE", tex_stone), ("SLIME", tex_slime), ("WOOD", tex_wood),
            ("DOOR", lambda: door(False)), ("LOCKED", lambda: door(True)),
            ("BANNER", tex_banner), ("BOOKS", tex_books), ("EXIT", tex_exit),
            ("TORCH", tex_torch), ("GOO", tex_goo),
            ("BRICK", tex_brick), ("BLUE", tex_blue), # the signs come in pairs, arrow left then arrow right: render.c swaps
            # the two when it shows a wall from its other side
            ("SIGN_KEY_L", lambda: tex_sign_key(False)), ("SIGN_KEY_R", lambda: tex_sign_key(True)),
            ("SIGN_EXIT_L", lambda: tex_sign_exit(False)), ("SIGN_EXIT_R", lambda: tex_sign_exit(True)),
            ("SIGN_KING_L", lambda: tex_sign_king(False)), ("SIGN_KING_R", lambda: tex_sign_king(True))]


# ---------------------------------------------------------------- monsters
def blob(squash=0.0, hurt=False):
    c = Canvas()
    rx, ry = 11 + squash * 2, 8.5 - squash * 1.5
    cy = 31 - ry - 1
    c.ell(15.5, cy, rx, ry, GREEN, hi=SLIME, lo=DGREEN)
    for dx in (-8, -2, 6):                  # it leaks
        c.rect(15 + dx, cy + ry - 2, 16 + dx, 31, GREEN)
    ey = cy - 2
    for ex in (11, 20):
        c.ell(ex, ey, 2.6, 2.6, WHITE)
        c.ell(ex + (0.6 if ex < 16 else -0.6), ey + 0.5, 1.1, 1.1, BLACK)
    c.line(8, ey - 5, 13, ey - 3, BLACK)
    c.line(23, ey - 5, 18, ey - 3, BLACK)
    c.rect(11, cy + 3, 20, cy + 5, DRED)
    for x in (11, 14, 17, 20):
        c.px(x, cy + 3, WHITE)
    if hurt:
        c = c.remap({GREEN: SLIME, SLIME: WHITE, DGREEN: GREEN, DRED: RED})
    return c.outline()


def puddle(col=(GREEN, SLIME, DGREEN), crown=False, hat=False):
    c = Canvas()
    c.ell(15.5, 28.5, 13, 2.6, col[0], lo=col[2])
    c.ell(10, 28, 3, 1, col[1])
    c.ell(21, 29, 2, 0.8, col[1])
    c.ell(15, 26.5, 1.6, 1.6, WHITE)
    c.px(15, 27, BLACK)
    if crown:
        c.rect(18, 22, 26, 26, GOLD)
        for x in (18, 22, 26):
            c.rect(x, 20, x, 22, GOLD)
        c.px(22, 24, RED)
    if hat:
        for y in range(18, 28):
            w = (y - 18) * 0.6
            c.rect(20 - w, y, 20 + w, y, BLUE)
        c.rect(13, 27, 27, 28, BLUE)
        c.rect(15, 25, 25, 25, GOLD)
    return c.outline()


def mage(step=0, cast=False, hurt=False):
    c = Canvas()
    for y in range(13, 32):                 # robe
        w = 4 + (y - 13) * 0.42
        sway = (1 if step and y > 26 else 0)
        for x in range(int(16 - w + sway), int(16 + w + sway)):
            c.px(x, y, BLUE if (x - 16 - sway) < w * 0.35 else DGREY)
    c.rect(15, 17, 16, 31, DGREY)
    c.rect(11, 20, 20, 21, GOLD)            # belt
    c.ell(15.5, 10, 4.2, 4.2, BLACK)        # hood: only eyes inside
    c.px(14, 10, SLIME)
    c.px(17, 10, SLIME)
    for y in range(0, 8):                   # pointed hat
        w = y * 0.55
        c.rect(15.5 - w, y, 15.5 + w, y, BLUE)
    c.rect(9, 7, 22, 8, BLUE)
    c.rect(11, 6, 20, 6, GOLD)
    sx = 25 if not cast else 24             # staff with a slop orb
    top = 6 if not cast else 2
    c.rect(sx, top + 3, sx, 30 - step, BROWN)
    c.ell(sx, top + 1, 2.4 + cast, 2.4 + cast, GREEN, hi=WHITE if cast else SLIME)
    if cast:
        c.line(20, 15, 24, 9, BLUE, 2)
        c.line(11, 15, 6, 8, BLUE, 2)
        c.ell(5, 6, 2, 2, SLIME, hi=WHITE)
    else:
        c.line(20, 15, 24, 17 - step, BLUE, 2)
        c.line(11, 15, 8, 19 + step, BLUE, 2)
    if hurt:
        c = c.remap({BLUE: WHITE, DGREY: LGREY, BLACK: RED})
    return c.outline()


def king(step=0, hurt=False):
    c = Canvas()
    rx, ry = 14 + step, 12 - step
    cy = 30 - ry
    c.ell(15.5, cy, rx, ry, GREEN, hi=SLIME, lo=DGREEN)
    for dx in (-11, -5, 3, 9):
        c.rect(15 + dx, cy + ry - 3, 16 + dx, 31, GREEN)
    top = int(cy - ry)
    c.rect(9, top - 2, 22, top + 2, GOLD)   # crown
    for x in (9, 13, 18, 22):
        c.rect(x, top - 5, x, top - 2, GOLD)
        c.px(x, top - 6, RED)
    c.rect(9, top + 2, 22, top + 2, BROWN)
    c.px(12, top, RED)
    c.px(15, top, BLUE)
    c.px(19, top, RED)
    ey = cy - 3
    for ex in (9, 15.5, 22):                # three eyes, one more than needed
        c.ell(ex, ey, 2.6, 2.8, WHITE)
        c.ell(ex, ey + 0.6, 1.1, 1.3, DRED)
    c.line(5, ey - 5, 11, ey - 3, BLACK)
    c.line(26, ey - 5, 20, ey - 3, BLACK)
    c.rect(7, cy + 2, 24, cy + 7, BLACK)
    c.rect(8, cy + 3, 23, cy + 6, DRED)
    for x in range(8, 24, 3):
        c.rect(x, cy + 3, x + 1, cy + 4, WHITE)
        c.px(x + 1, cy + 6, WHITE)
    if hurt:
        c = c.remap({GREEN: SLIME, SLIME: WHITE, DGREEN: GREEN, DRED: RED})
    return c.outline()


def ball(big=False):
    c = Canvas()
    r = 4.5 if big else 3.5
    c.ell(15.5, 15.5, r, r, GREEN, hi=WHITE, lo=DGREEN)
    c.px(10, 19, SLIME)
    c.px(21, 12, SLIME)
    return c.outline()


def splat(n):
    rnd = random.Random(20 + n)
    c = Canvas()
    r = 5 + n * 4
    for _ in range(18 + n * 10):
        a = rnd.random() * 6.283
        d = rnd.random() ** 0.5 * r
        c.ell(15.5 + math.cos(a) * d, 15.5 + math.sin(a) * d * 0.8, 1.4, 1.4,
              rnd.choice((GREEN, SLIME, GREEN, DGREEN)))
    if n == 0:
        c.ell(15.5, 15.5, 3, 3, WHITE)
    return c


# ---------------------------------------------------------------- things
def coffee():
    c = Canvas()
    c.rect(11, 21, 19, 30, WHITE)
    c.rect(18, 21, 19, 30, LGREY)
    c.rect(11, 21, 19, 22, BROWN)
    c.rect(20, 23, 22, 23, WHITE)
    c.rect(22, 23, 22, 27, WHITE)
    c.rect(20, 27, 22, 27, WHITE)
    c.rect(12, 25, 16, 26, RED)             # "#1 KNIGHT"
    for x, y in ((13, 18), (14, 16), (16, 17), (17, 15), (15, 13)):
        c.px(x, y, LGREY)
    return c.outline()


def bolts():
    c = Canvas()
    for i, x in enumerate((11, 15, 19)):
        c.rect(x, 19, x, 30, LGREY)
        c.px(x, 18, WHITE)
        c.px(x, 17, WHITE)
        c.rect(x - 1, 28, x + 1, 30, RED)
    c.rect(10, 24, 20, 25, BROWN)
    return c.outline()


def shot():
    c = Canvas()
    c.ell(15.5, 26, 5.5, 4.5, BROWN, hi=SKIN, lo=DBROWN)
    c.rect(13, 19, 18, 21, DBROWN)
    c.rect(12, 21, 19, 21, GOLD)
    c.px(15, 26, BLACK)
    c.px(17, 27, BLACK)
    c.px(14, 28, BLACK)
    return c.outline()


def key():
    c = Canvas()
    c.ell(11, 18, 3.5, 3.5, GOLD, hi=WHITE)
    c.ell(11, 18, 1.2, 1.2, 0)
    c.rect(14, 17, 24, 18, GOLD)
    c.rect(21, 19, 21, 21, GOLD)
    c.rect(24, 19, 24, 22, GOLD)
    return c.outline()


def gun_item():
    c = Canvas()
    c.rect(8, 25, 22, 27, GREY)
    c.rect(8, 25, 22, 25, LGREY)
    c.rect(22, 23, 25, 29, GREY)            # the flared muzzle
    c.rect(25, 22, 26, 30, GOLD)
    c.rect(3, 26, 9, 29, BROWN)
    c.rect(3, 28, 5, 31, BROWN)
    c.rect(12, 24, 13, 24, GOLD)
    return c.outline()


def gold():
    c = Canvas()
    for x, y in ((12, 29), (18, 29), (15, 26), (9, 30), (21, 30), (15, 29)):
        c.ell(x, y, 2.6, 1.5, GOLD, hi=WHITE, lo=BROWN)
    c.px(20, 23, WHITE)
    c.px(10, 25, WHITE)
    return c.outline()


def barrel():
    c = Canvas()
    for y in range(12, 31):
        w = 7 + (1 if 15 < y < 27 else 0)
        for x in range(16 - w, 16 + w):
            c.px(x, y, DBROWN if (x % 4 == 0 or x > 19) else BROWN)
    for y in (14, 21, 28):
        c.rect(8, y, 23, y, GREY)
        c.rect(9, y, 12, y, LGREY)
    c.ell(15.5, 12, 6.5, 1.6, BROWN, lo=DBROWN)
    return c.outline()


def candles():
    c = Canvas()
    c.rect(15, 12, 16, 29, GREY)
    c.rect(12, 30, 19, 31, GREY)
    c.rect(9, 12, 22, 12, GREY)
    for x in (9, 15, 22):
        c.rect(x, 7, x + (1 if x == 15 else 0), 11, WHITE)
        c.px(x, 6, GOLD)
        c.px(x, 5, GOLD)
        c.px(x, 4, RED)
    return c.outline()


def bones():
    c = Canvas()
    c.ell(11, 27, 3.4, 3, WHITE, lo=LGREY)
    c.px(10, 27, BLACK)
    c.px(13, 27, BLACK)
    c.rect(10, 30, 13, 30, LGREY)
    c.line(16, 30, 26, 27, WHITE)
    c.line(17, 26, 25, 30, LGREY)
    c.px(26, 26, WHITE)
    c.px(16, 31, WHITE)
    return c.outline()


SPRITES = [
    ("BLOB_A", lambda: blob(0)), ("BLOB_B", lambda: blob(1)),
    ("BLOB_HURT", lambda: blob(0.5, True)), ("BLOB_DEAD", puddle),
    ("MAGE_A", lambda: mage(0)), ("MAGE_B", lambda: mage(1)),
    ("MAGE_CAST", lambda: mage(0, cast=True)), ("MAGE_HURT", lambda: mage(0, hurt=True)),
    ("MAGE_DEAD", lambda: puddle((BLUE, LGREY, DGREY), hat=True)),
    ("KING_A", lambda: king(0)), ("KING_B", lambda: king(1)),
    ("KING_HURT", lambda: king(0, True)), ("KING_DEAD", lambda: puddle(crown=True)),
    ("BALL", ball), ("SPLAT_A", lambda: splat(0)), ("SPLAT_B", lambda: splat(1)),
    ("COFFEE", coffee), ("BOLTS", bolts), ("SHOT", shot), ("KEY", key),
    ("GUN", gun_item), ("GOLD", gold), ("BARREL", barrel), ("CANDLES", candles),
    ("BONES", bones),
]


# ---------------------------------------------------------------- weapons
def hand(c, x, y):
    c.ell(x, y, 3.5, 3, SKIN, lo=BROWN)
    c.rect(x - 3, y + 3, x + 3, WPN_H - 1, GREY)       # mail sleeve
    for yy in range(int(y) + 3, WPN_H, 2):
        c.rect(x - 3, yy, x + 3, yy, LGREY)


def cane(swing):
    c = Canvas(WPN_W, WPN_H)
    if not swing:
        c.line(30, 29, 22, 6, BROWN, 3)
        c.line(30, 29, 22, 6, DBROWN)
        c.line(22, 6, 18, 3, BROWN, 3)
        c.line(18, 3, 14, 6, BROWN, 3)
        c.line(14, 6, 14, 9, BROWN, 3)
        hand(c, 29, 23)
    else:
        c.line(36, 29, 12, 12, BROWN, 3)
        c.line(36, 29, 12, 12, DBROWN)
        c.line(12, 12, 6, 12, BROWN, 3)
        c.line(6, 12, 4, 16, BROWN, 3)
        c.line(4, 16, 6, 19, BROWN, 3)
        for x, y in ((9, 6), (3, 9), (15, 7)):          # whoosh
            c.line(x, y, x + 5, y - 2, WHITE)
        hand(c, 33, 26)
    return c.outline()


def crossbow(fired):
    c = Canvas(WPN_W, WPN_H)
    for x in range(3, 37):                               # the bow
        y = 12 + ((x - 19.5) / 16.5) ** 2 * 6
        c.rect(x, y, x, y + 1, BROWN)
        c.px(x, y + 2, DBROWN)
    if fired:
        c.line(3, 19, 36, 19, WHITE)
    else:
        c.line(3, 19, 19, 25, WHITE)
        c.line(36, 19, 20, 25, WHITE)
    for y in range(9, WPN_H):                            # the stock
        w = 2 + (y - 9) * 0.12
        c.rect(19.5 - w, y, 19.5 + w, y, BROWN)
        c.px(19.5 + w, y, DBROWN)
    c.rect(18, 24, 21, 25, GOLD)
    if not fired:
        c.rect(19, 4, 20, 24, LGREY)                     # the bolt
        c.rect(19, 2, 20, 4, WHITE)
        c.px(19, 1, WHITE)
        c.rect(18, 21, 21, 23, RED)
    hand(c, 26, 27)
    return c.outline()


def blunderbuss(fire):
    c = Canvas(WPN_W, WPN_H)
    for y in range(8, WPN_H):                            # barrel, seen from behind
        w = 3 + (y - 8) * 0.16
        for x in range(int(20 - w), int(20 + w) + 1):
            c.px(x, y, LGREY if x < 19 else GREY if x < 22 else DGREY)
    c.ell(20, 8, 7, 3.4, GOLD, hi=WHITE, lo=BROWN)       # the bell
    c.ell(20, 8, 4.6, 2.0, BLACK)
    c.rect(15, 17, 25, 18, GOLD)
    c.rect(14, 24, 26, WPN_H - 1, BROWN)
    c.rect(24, 24, 26, WPN_H - 1, DBROWN)
    hand(c, 11, 26)
    c = c.outline()
    if fire:
        for a in range(12):
            ang = a * math.pi / 6 + 0.2
            r = 9 if a % 2 else 6
            c.line(20, 7, 20 + math.cos(ang) * r * 1.5, 7 + math.sin(ang) * r * 0.9, RED, 2)
        c.ell(20, 7, 7, 4.5, GOLD)
        c.ell(20, 7, 4, 2.6, WHITE)
    return c


WEAPONS = [cane(False), cane(True), crossbow(False), crossbow(True),
           blunderbuss(False), blunderbuss(True)]


# ---------------------------------------------------------------- the face
def face(mood):
    """The Boomer, 32x32: kettle helmet, eyebrows and a serious moustache."""
    c = Canvas(32, 32, fill=BLACK)
    c.ell(15.5, 18, 10, 11, SKIN, lo=BROWN)
    c.ell(15.5, 8, 12, 6.5, LGREY, hi=WHITE, lo=GREY)    # helmet
    c.rect(2, 11, 29, 13, GREY)
    c.rect(2, 11, 29, 11, WHITE)
    c.rect(15, 2, 16, 10, GREY)
    ey = 17
    if mood == 3:                                        # out cold
        for ex in (11, 20):
            c.line(ex - 2, ey - 2, ex + 2, ey + 2, BLACK)
            c.line(ex - 2, ey + 2, ex + 2, ey - 2, BLACK)
    elif mood == 1:                                      # ouch
        for ex in (11, 20):
            c.line(ex - 2, ey - 1, ex + 1, ey, BLACK)
            c.line(ex - 2, ey + 1, ex + 1, ey, BLACK)
    else:
        for ex in (11, 20):
            c.rect(ex - 2, ey - 1, ex + 2, ey + 1, WHITE)
            c.rect(ex - 1 + (mood == 2), ey - 1, ex + (mood == 2), ey + 1, BLUE)
            c.px(ex + (mood == 2), ey, BLACK)
    for ex, s in ((11, 1), (20, -1)):                    # bushy brows
        down = 0 if mood == 2 else 1
        c.line(ex - 3 * s, ey - 4, ex + 3 * s, ey - 4 + down * 1, WHITE)
        c.line(ex - 3 * s, ey - 3, ex + 3 * s, ey - 3 + down * 1, LGREY)
    c.rect(15, 18, 16, 21, BROWN)                        # nose
    c.px(14, 21, BROWN)
    c.px(17, 21, BROWN)
    if mood == 1 or mood == 3:
        c.ell(15.5, 26.5, 2.6, 2.2, BLACK)
        c.rect(14, 25, 17, 25, WHITE)
    elif mood == 2:
        c.rect(11, 25, 20, 26, WHITE)
        c.rect(11, 27, 20, 27, DRED)
    for s in (-1, 1):                                    # the moustache
        for i in range(8):
            y = 22 + (i * i) / 12
            c.rect(15.5 + s * (i + 0.5), y, 15.5 + s * (i + 0.5), y + 2 - i // 5, WHITE)
        c.px(15.5 + s * 8, 28, LGREY)
    c.rect(4, 14, 5, 22, GREY)                           # mail coif
    c.rect(26, 14, 27, 22, GREY)
    return c


def planar(rows, width):
    """Chunky rows -> four bitplanes, plane after plane."""
    out = bytearray()
    for p in range(4):
        for row in rows:
            for x0 in range(0, width, 8):
                b = 0
                for x in range(8):
                    b = b << 1 | (row[x0 + x] >> p & 1)
                out.append(b)
    return bytes(out)


# ---------------------------------------------------------------- title
def title_picture():
    rnd = random.Random(1992)
    W, H = 320, 192
    img = Canvas(W, H)
    wall = stone(1).remap({GREY: DGREY, LGREY: DGREY, DGREY: BLACK})
    wall2 = stone(1).remap({LGREY: GREY, GREY: DGREY, DGREY: BLACK})
    for y in range(H):
        for x in range(W):
            # a pool of torch light in the middle of the wall
            d = ((x - 160) / 190.0) ** 2 + ((y - 70) / 110.0) ** 2
            lit = d + ((x * 7 + y * 13) % 5) / 25.0 < 0.55
            img.p[y][x] = (wall2 if lit else wall).p[y % 32][x % 32]
    # BOOMER, eight screen pixels per font pixel, oozing
    x0, y0, S = 20, 22, 8
    mask = [[0] * W for _ in range(H)]
    for i, ch in enumerate("BOOMER"):
        rows = bytes.fromhex(TEXT_FONT[ch])
        for j, r in enumerate(rows):
            for k in range(5):
                if r >> (4 - k) & 1:
                    for y in range(S):
                        for x in range(S):
                            mask[y0 + j * S + y][x0 + i * 48 + k * S + x] = 1
    yb = y0 + 7 * S
    for x in range(x0, x0 + 6 * 48, 4):                  # the drips
        if mask[yb - 1][x] and mask[yb - 1][x + 3] and rnd.random() < 0.6:
            n = rnd.randrange(6, 46)
            w = rnd.choice((3, 4, 4))
            for y in range(yb, yb + n):
                for k in range(w):
                    mask[y][x + k] = 1
            for yy in range(-2, 3):
                for xx in range(-1, w + 1):
                    if (xx - (w - 1) / 2) ** 2 + yy * yy <= (w / 2 + 1) ** 2:
                        mask[yb + n + yy][x + xx] = 1
    def m(x, y):
        return 0 <= x < W and 0 <= y < H and mask[y][x]
    for y in range(H):
        for x in range(W):
            if m(x, y):
                if not m(x - 2, y - 2):
                    col = SLIME
                elif not m(x + 2, y + 2):
                    col = DGREEN
                else:
                    col = GREEN
                img.p[y][x] = col
            elif any(m(x + a, y + b) for a in (-2, -1, 0, 1, 2) for b in (-2, -1, 0, 1, 2)):
                img.p[y][x] = BLACK
            elif m(x - 5, y - 5):
                img.p[y][x] = BLACK                      # drop shadow
    def text(s, y, scale, col, shadow=BLACK):
        w = len(s) * 6 * scale
        xs = (W - w) // 2
        for i, ch in enumerate(s):
            rows = bytes.fromhex(TEXT_FONT.get(ch, "00" * 7))
            for j, r in enumerate(rows):
                for k in range(5):
                    if r >> (4 - k) & 1:
                        x, yy = xs + (i * 6 + k) * scale, y + j * scale
                        img.rect(x + scale, yy + scale, x + 2 * scale - 1, yy + 2 * scale - 1, shadow)
        for i, ch in enumerate(s):
            rows = bytes.fromhex(TEXT_FONT.get(ch, "00" * 7))
            for j, r in enumerate(rows):
                for k in range(5):
                    if r >> (4 - k) & 1:
                        x, yy = xs + (i * 6 + k) * scale, y + j * scale
                        img.rect(x, yy, x + scale - 1, yy + scale - 1, col)
                        if scale > 2:
                            img.rect(x, yy, x + scale - 1, yy, WHITE)
    text("THE SLOP AGES", 132, 3, GOLD)
    return img


# ---------------------------------------------------------------- levels
# # stone   S slimy stone  W wood  B banner  K books  T torch  G goo
# R brick   M blue stone
# D door    L locked door  X exit
# 1 2  3 4  5 6   signs beside a door, to the key, the exit, the king: the
#           odd one has its arrow to the west or north, the even one to the
#           east or south, whichever side the wall is seen from
# Signposts further from the doors are listed after each map as
# (x, y, what, arrow, face): the wall at x,y shows the sign on the one face
# named (N, E, S or W, the side one stands on to see it) and plain stone on
# the others, with the arrow pointing that way on the map.
# > < ^ v player start and heading
# b blob    m prompt wizard  Q the slop king
# c coffee  a bolts  s shot  k key  u blunderbuss  g gold
# o barrel  i candles  n bones
LEVELS = [
    ("I: THE GUNK GATE", (0x223, 0x001, 0x100, 0x432), """
##################MMMMMM
#>..#.....T...........cM
#...D..b..D....b...M...M
#...#.....#........M.a.M
##D###SSS####D####MM...M
#.....S.g.S......#..b..M
#..b..S...D..o...RRRDRRR
#.....SSSSS......D....kR
#o..i............1..m..R
#WWWDW#####BB####R...g.R
W...a.W..........RRRRRRR
W..b..W...b..b...L....XX
W.....D....n.....3.c..XX
Wu..c.W..i....o..#######
WWWWWWW#################
""", [
        # to the key: east from the start, or along the corridor in the south
        (2, 0, "key", "E", "S"), (7, 0, "key", "E", "S"), (15, 0, "key", "E", "S"),
        (23, 3, "key", "S", "W"), (6, 5, "key", "S", "W"), (8, 9, "key", "E", "N"),
        (15, 4, "key", "E", "S"),
        # and back to the exit, through the wooden room
        (20, 10, "exit", "W", "N"), (14, 9, "exit", "W", "N"), (7, 9, "exit", "W", "N"),
        (5, 9, "exit", "W", "N"), (6, 11, "exit", "S", "W"), (10, 14, "exit", "E", "N"),
    ]),
    ("II: HALL OF HALLUCINATIONS", (0x224, 0x001, 0x001, 0x235), """
############################
#>...K.....K...m...K......g#
#....K..b..K.......K..b....#
#....D.....D...o...D.....a.#
#KK.KK.....KKKDKKKKK..RRRRRR
#....#..i..#.......#..2...kR
#.c..#.....#..b.b..#..D..m.R
#....###D###.......#..R....R
#..b...#.#....m....#..RRRRRR
#......#.#######D###.......#
WWWDWWW#.......#......b..c.#
W......W..b....#..SSS......#
W.a..m.D.......T..SgS...b..#
W......W...s...#..SDS......#
WWWWWWWWT#L3####.......o...#
Wc.....W...#..........m....#
W..n...W.b.MMMMMMMMMMMMMMMMM
Ws.....D...D....b......c.XXM
W......W...M..i.......a..XXM
WWWWWWWW###MMMMMMMMMMMMMMMMM
""", [
        (3, 0, "key", "E", "S"), (8, 0, "key", "E", "S"), (15, 0, "key", "E", "S"),
        (24, 4, "key", "W", "N"), (0, 6, "key", "N", "E"), (18, 9, "key", "E", "S"),
        # the exit is behind the locked door in the middle of the south
        (19, 7, "exit", "N", "E"), (23, 0, "exit", "W", "S"), (13, 0, "exit", "W", "S"),
        (5, 2, "exit", "S", "E"), (9, 7, "exit", "W", "N"), (13, 14, "exit", "W", "N"),
        (11, 16, "exit", "S", "W"), (15, 19, "exit", "E", "N"),
    ]),
    ("III: THRONE OF SLOP", (0x132, 0x010, 0x010, 0x253), """
################RRRRRRRRRR
#>....S.........S....c.a.R
#.....D...b.....D........R
#..a..S......b..S..m.....R
#SS.SSS.........MMMMDMMMMM
W.....S..m......G........M
W.b...SSSSSDSSSSG..b..b..M
W.....S.c.....s.G........M
W..o..S....o....GGGGL5GGGG
W.....D.........G.......G#
WS.SSSS..b...b..G.g...g.G#
W.....S........kG.......G#
W.s.c.SSSSSSSSSS6...Q...G#
W.....D..a.s.c..L.......G#
W.n...S.........G.g...g.G#
WWWWWWWSSSSSSSSSGGGGGGGGG#
##########################
""", [
        (3, 0, "king", "E", "S"), (11, 0, "king", "E", "S"), (22, 4, "king", "W", "N"),
        (0, 7, "king", "S", "E"), (3, 15, "king", "E", "N"), (10, 15, "king", "E", "N"),
        # both doors of the throne room are locked; the key is in the middle room
        (4, 0, "key", "E", "S"), (10, 6, "key", "E", "N"), (6, 8, "key", "S", "W"),
    ]),
]
WALLS = {"#": 1, "S": 2, "W": 3, "D": 4, "L": 5, "B": 6, "K": 7, "X": 8, "T": 9, "G": 10,
         "R": 11, "M": 12,
         "1": 13, "2": 14, "3": 19, "4": 20, "5": 25, "6": 26}
# A sign's wall number is 13 + 6 * what + 2 * faces + arrow: what is key,
# exit, king; faces is 0 for both, 1 for the north or west face only, 2 for
# the south or east face only; arrow is 0 west or north, 1 east or south.
SIGN_BASE = 13
SIGN_KINDS = ("key", "exit", "king")
THINGS = "bmQcaskugoin"            # thing type = index + 1
HEADINGS = {">": 0, "v": 256, "<": 512, "^": 768}
MAP_W = 32


def build_level(text, signs=()):
    rows = text.strip("\n").split("\n")
    w = max(len(r) for r in rows)
    assert w <= MAP_W and len(rows) <= MAP_W, "map too large"
    cells = bytearray(MAP_W * MAP_W)
    things, start = [], None
    for y, row in enumerate(rows):
        for x, ch in enumerate(row.ljust(w, "#")):
            if ch in WALLS:
                cells[y * MAP_W + x] = WALLS[ch]
            elif ch in HEADINGS:
                start = (x, y, HEADINGS[ch])
            elif ch in THINGS:
                things.append((THINGS.index(ch) + 1, x, y))
            else:
                assert ch == ".", "unknown map character %r" % ch
    assert start, "no player start"
    for x, y, what, arrow, face in signs:
        i = y * MAP_W + x
        assert cells[i] and cells[i] not in (WALLS["D"], WALLS["L"], WALLS["X"]) \
            and cells[i] < SIGN_BASE, "no plain wall for the sign at %d,%d" % (x, y)
        fx, fy = {"N": (0, -1), "S": (0, 1), "W": (-1, 0), "E": (1, 0)}[face]
        assert 0 <= x + fx < w and 0 <= y + fy < len(rows) and \
            cells[(y + fy) * MAP_W + x + fx] == 0, "the sign at %d,%d faces a wall" % (x, y)
        assert (face in "NS") == (arrow in "WE"), "the arrow at %d,%d leaves its wall" % (x, y)
        cells[i] = SIGN_BASE + 6 * SIGN_KINDS.index(what) + \
            2 * (1 if face in "NW" else 2) + (arrow in "ES")
    # the map must be closed, and the exit or the king must be reachable
    seen, todo, goal = set(), [start[:2]], False
    while todo:
        x, y = todo.pop()
        if (x, y) in seen:
            continue
        assert 0 < x < w - 1 and 0 < y < len(rows) - 1, "map leaks at %d,%d" % (x, y)
        seen.add((x, y))
        for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            v = cells[(y + b) * MAP_W + x + a]
            if v == WALLS["X"]:
                goal = True
            if v in (0, WALLS["D"], WALLS["L"]):
                todo.append((x + a, y + b))
    for t, x, y in things:
        assert (x, y) in seen, "thing at %d,%d is walled in" % (x, y)
        goal = goal or t == THINGS.index("Q") + 1
    assert goal, "no way out"
    assert WALLS["L"] not in cells or THINGS.index("k") + 1 in [t for t, _, _ in things], \
        "a locked door and no key"
    assert len(things) <= 60
    return cells, things, start


def gradient(cols):
    """48 background colours: ceiling from the top down to the horizon,
    then the floor."""
    def mix(a, b, t):
        out = 0
        for sh in (8, 4, 0):
            ca, cb = a >> sh & 15, b >> sh & 15
            out |= int(round(ca + (cb - ca) * t)) << sh
        return out
    half = VIEW_H // 2
    return ([mix(cols[0], cols[1], (y / (half - 1)) ** 0.7) for y in range(half)] +
            [mix(cols[2], cols[3], (y / (half - 1)) ** 1.4) for y in range(half)])


# ---------------------------------------------------------------- output
def c_array(f, decl, data, per=16, fmt="%d"):
    f.write("const %s = {\n" % decl)
    for i in range(0, len(data), per):
        f.write(" " + ",".join(fmt % v for v in data[i:i + per]) + ",\n")
    f.write("};\n")


def main():
    os.makedirs(OUT, exist_ok=True)
    tex = [fn() for _, fn in TEXTURES]
    spr = [fn() for _, fn in SPRITES]
    levels = [build_level(t, sg) for _, _, t, sg in LEVELS]

    with open(os.path.join(OUT, "assets.h"), "w") as h:
        h.write("/* generated by tools/gen_assets.py */\n#ifndef ASSETS_H\n#define ASSETS_H\n")
        h.write("#define VIEW_W %d\n#define VIEW_H %d\n#define TEX %d\n" % (VIEW_W, VIEW_H, TEX))
        h.write("#define WPN_W %d\n#define WPN_H %d\n#define MAP_W %d\n" % (WPN_W, WPN_H, MAP_W))
        h.write("#define NTEX %d\n#define NSPR %d\n#define NLEVELS %d\n" % (len(tex), len(spr), len(levels)))
        for i, (n, _) in enumerate(TEXTURES):
            h.write("#define W_%s %d\n" % (n, i + 1))
        for i, (n, _) in enumerate(SPRITES):
            h.write("#define S_%s %d\n" % (n, i))
        for i, n in enumerate(("BLOB", "MAGE", "KING", "COFFEE", "BOLTS", "SHOT", "KEY",
                               "GUN", "GOLD", "BARREL", "CANDLES", "BONES")):
            h.write("#define T_%s %d\n" % (n, i + 1))
        h.write("""
extern const unsigned short palette[16];
extern const unsigned char tex_data[NTEX * 3][TEX * TEX];   /* three shades each, column by column */
extern const unsigned char spr_data[NSPR][TEX * TEX];
extern const unsigned char wpn_data[6][WPN_W * WPN_H];
extern const unsigned char font8[64][8];                    /* ASCII 32-95 */
extern const unsigned char face_data[4][4 * 32 * 4];        /* planar, 32x32 */
extern const unsigned char title_data[4 * 40 * 192];        /* planar, 320x192 */
extern const short sintab[1024 + 256];                      /* 2.14, a quarter longer for cosine */
extern const unsigned int steptab[512];                    /* 32/height as 16.16 */
extern const unsigned char c2ptab[256][4];
extern const unsigned char level_map[NLEVELS][MAP_W * MAP_W];
extern const unsigned char level_things[NLEVELS][64][3];    /* type, x, y; type 0 ends */
extern const unsigned short level_start[NLEVELS][3];        /* x, y, heading */
extern const unsigned short level_grad[NLEVELS][VIEW_H];
extern const char *const level_name[NLEVELS];
#endif
""")

    with open(os.path.join(OUT, "assets.c"), "w") as f:
        f.write('/* generated by tools/gen_assets.py */\n#include "assets.h"\n')
        c_array(f, "unsigned short palette[16]", PALETTE, fmt="0x%03x")
        f.write("const unsigned char tex_data[NTEX * 3][TEX * TEX] = {\n")
        for t in tex:
            shade = t
            for _ in range(3):
                f.write("{" + ",".join(map(str, shade.columns())) + "},\n")
                shade = shade.remap(dict(enumerate(DARKER)))
        f.write("};\n")
        f.write("const unsigned char spr_data[NSPR][TEX * TEX] = {\n")
        for s in spr:
            f.write("{" + ",".join(map(str, s.columns())) + "},\n")
        f.write("};\n")
        f.write("const unsigned char wpn_data[6][WPN_W * WPN_H] = {\n")
        for w in WEAPONS:
            f.write("{" + ",".join(map(str, w.columns())) + "},\n")
        f.write("};\n")
        f.write("const unsigned char font8[64][8] = {\n")
        for code in range(32, 96):
            rows = bytes.fromhex(TEXT_FONT.get(chr(code), "00" * 7))
            f.write("{" + ",".join(str(r << 2) for r in rows) + ",0},\n")
        f.write("};\n")
        f.write("const unsigned char face_data[4][4 * 32 * 4] = {\n")
        for mood in range(4):
            f.write("{" + ",".join(map(str, planar(face(mood).p, 32))) + "},\n")
        f.write("};\n")
        title = title_picture()
        c_array(f, "unsigned char title_data[4 * 40 * 192]", planar(title.p, 320), 40)
        c_array(f, "short sintab[1024 + 256]",
                [int(round(math.sin(i * math.pi / 512) * 16384)) for i in range(1280)])
        c_array(f, "unsigned int steptab[512]",
                [0] + [min(0xFFFFFFFF, (TEX << 16) // h) for h in range(1, 512)], 8, "%dU")
        f.write("const unsigned char c2ptab[256][4] = {\n")
        for i in range(256):
            f.write("{" + ",".join(str((0xF0 if i >> (4 + p) & 1 else 0) | (0x0F if i >> p & 1 else 0))
                                   for p in range(4)) + "},\n")
        f.write("};\n")
        f.write("const unsigned char level_map[NLEVELS][MAP_W * MAP_W] = {\n")
        for cells, _, _ in levels:
            f.write("{" + ",".join(map(str, cells)) + "},\n")
        f.write("};\n")
        f.write("const unsigned char level_things[NLEVELS][64][3] = {\n")
        for _, things, _ in levels:
            f.write("{" + ",".join("{%d,%d,%d}" % t for t in things) + "},\n")
        f.write("};\n")
        f.write("const unsigned short level_start[NLEVELS][3] = {\n")
        for _, _, s in levels:
            f.write("{%d,%d,%d},\n" % s)
        f.write("};\n")
        f.write("const unsigned short level_grad[NLEVELS][VIEW_H] = {\n")
        for _, cols, _, _ in LEVELS:
            f.write("{" + ",".join("0x%03x" % v for v in gradient(cols)) + "},\n")
        f.write("};\n")
        f.write("const char *const level_name[NLEVELS] = {%s};\n" %
                ",".join('"%s"' % n for n, _, _, _ in LEVELS))

    try:
        from PIL import Image
    except ImportError:
        return
    rgb = [((c >> 8) * 17, (c >> 4 & 15) * 17, (c & 15) * 17) for c in PALETTE]
    rgb[0] = (60, 0, 60)
    items = tex + spr + WEAPONS + [face(m) for m in range(4)]
    sheet = Image.new("RGB", (10 * 42, ((len(items) + 9) // 10) * 34), (30, 30, 30))
    for i, c in enumerate(items):
        for y in range(c.h):
            for x in range(c.w):
                sheet.putpixel((i % 10 * 42 + x, i // 10 * 34 + y), rgb[c.p[y][x]])
    sheet.resize((sheet.width * 3, sheet.height * 3), Image.NEAREST).save(os.path.join(OUT, "sheet.png"))
    im = Image.new("RGB", (320, 192))
    for y in range(192):
        for x in range(320):
            im.putpixel((x, y), rgb[title.p[y][x]] if title.p[y][x] else (0, 0, 0))
    im.save(os.path.join(OUT, "title.png"))


if __name__ == "__main__":
    main()
