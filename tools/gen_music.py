#!/usr/bin/env python3
"""Sound for BOOMER: THE SLOP AGES.  Every sample is computed here: two
looping waveforms for the tune, three drums and the sound effects.
Writes build/sound.c and build/sound.h."""
import math
import os
import random
import sys

OUT = sys.argv[1] if len(sys.argv) > 1 else "build"
RATE = 8287                       # period 428
PAL = 3546895
rnd = random.Random(1987)


def clip(v):
    return max(-127, min(127, int(round(v))))


def env(i, n, attack=0.02, power=2.0):
    t = i / n
    return min(1.0, t / attack) * (1 - t) ** power


def render(seconds, fn):
    n = int(seconds * RATE) & ~1
    return [clip(fn(i / RATE, i, n) * 127) for i in range(n)]


def lowpass(s, k):
    out, y = [], 0.0
    for v in s:
        y += (v - y) * k
        out.append(clip(y))
    return out


def noise():
    return rnd.uniform(-1, 1)


def tone(t, f0, f1, dur):
    """Phase of a sweep from f0 to f1 over dur seconds."""
    return 2 * math.pi * (f0 * t + (f1 - f0) * t * t / (2 * dur))


def saw(ph):
    return (ph / (2 * math.pi)) % 1.0 * 2 - 1


def square(ph):
    return 1.0 if math.sin(ph) >= 0 else -1.0


# ---- sound effects, in the order of the SFX_ enum in plat.h
def sfx_cane():
    return lowpass(render(0.16, lambda t, i, n: noise() * env(i, n, 0.3, 1.5)), 0.35)


def sfx_bow():
    return render(0.22, lambda t, i, n: (saw(tone(t, 620, 140, 0.22)) * 0.7 +
                                         noise() * 0.5 * (1 - i / n) ** 8) * env(i, n, 0.01, 2.5))


def sfx_boom():
    return lowpass(render(0.55, lambda t, i, n: (noise() + square(tone(t, 90, 30, 0.55)) * 0.6) *
                          env(i, n, 0.005, 2.2) * 1.4), 0.45)


def sfx_splat():
    return lowpass(render(0.18, lambda t, i, n: (noise() * 0.8 + math.sin(tone(t, 420, 90, 0.18))) *
                          env(i, n, 0.02, 1.6)), 0.5)


def sfx_die():
    return render(0.5, lambda t, i, n: (math.sin(tone(t, 330, 45, 0.5) + 3 * math.sin(2 * math.pi * 19 * t)) *
                                        0.8 + noise() * 0.25) * env(i, n, 0.02, 1.2))


def sfx_ouch():
    return render(0.25, lambda t, i, n: (saw(tone(t, 170, 95, 0.25)) * 0.6 +
                                         math.sin(tone(t, 340, 190, 0.25)) * 0.5) * env(i, n, 0.05, 1.0))


def sfx_pickup():
    notes = (660, 880, 1320)
    return render(0.24, lambda t, i, n: square(2 * math.pi * notes[min(2, int(t / 0.08))] * t) *
                  0.5 * (1 - (t % 0.08) / 0.11))


def sfx_door():
    return lowpass(render(0.4, lambda t, i, n: (square(tone(t, 55, 75, 0.4)) * 0.5 + noise() * 0.5) *
                          env(i, n, 0.15, 0.8)), 0.25)


def sfx_cast():
    return render(0.3, lambda t, i, n: math.sin(tone(t, 200, 1400, 0.3) + 2 * math.sin(2 * math.pi * 31 * t)) *
                  env(i, n, 0.3, 1.0) * 0.8)


def sfx_nope():
    return render(0.26, lambda t, i, n: square(2 * math.pi * 82 * t) * 0.6 * (0 if 0.1 < t < 0.15 else 1))


SFX = [sfx_cane, sfx_bow, sfx_boom, sfx_splat, sfx_die, sfx_ouch, sfx_pickup,
       sfx_door, sfx_cast, sfx_nope]


def drum_kick():
    return render(0.12, lambda t, i, n: math.sin(tone(t, 160, 40, 0.12)) * env(i, n, 0.01, 1.2))


def drum_snare():
    return render(0.12, lambda t, i, n: (noise() * 0.8 + math.sin(tone(t, 220, 150, 0.12)) * 0.4) *
                  env(i, n, 0.01, 2.0))


def drum_hat():
    s = render(0.04, lambda t, i, n: noise() * env(i, n, 0.01, 2.0) * 0.6)
    return [clip(a - b) for a, b in zip(s, [0] + s[:-1])]


# ---- the two instruments: one cycle each, looped by Paula
BASS_LEN, LEAD_LEN = 32, 16
WAVE_BASS = [clip(127 * (0.55 * saw(2 * math.pi * i / 32) + 0.45 * square(2 * math.pi * i / 32)))
             for i in range(32)]
WAVE_LEAD = [clip(90 * (math.sin(2 * math.pi * i / 16) + 0.5 * math.sin(4 * math.pi * i / 16) +
                        0.35 * math.sin(6 * math.pi * i / 16))) for i in range(16)]

NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def note(tok):
    """'D2' -> semitones above C1, plus one.  '-' nothing, '=' note off."""
    if tok == "-":
        return 0
    if tok == "=":
        return 255
    n = NAMES[tok[0]]
    rest = tok[1:]
    if rest[0] == "#":
        n, rest = n + 1, rest[1:]
    elif rest[0] == "b":
        n, rest = n - 1, rest[1:]
    return (int(rest) - 1) * 12 + n + 1


def period(n, cycle):
    f = 32.7032 * 2 ** ((n - 1) / 12)
    return max(124, min(65535, int(round(PAL / (f * cycle)))))


def gallop(*roots):
    """A bar of eight rows for each root: dum, da-da-dum, da-da."""
    out = []
    for r in roots:
        hi = r[:-1] + str(int(r[-1]) + 1)
        out += [r, "-", r, r, hi, "-", r, r]
    return out


def lead(text):
    rows = text.split()
    assert len(rows) == 32, len(rows)
    return rows


def drums(fill=False):
    d = ["-"] * 32
    for i in range(0, 32, 8):
        d[i] = "k"
        d[i + 4] = "s"
        d[i + 2] = d[i + 6] = "h"
    d[14] = "k"
    if fill:
        d[26] = d[29] = d[30] = d[31] = "s"
    return d


NONE = ["-"] * 32
PATTERNS = [
    # 0: the gate creaks open
    (gallop("D2", "D2", "D2", "C2"), NONE, ["k" if i % 8 == 0 else "-" for i in range(32)]),
    # 1
    (gallop("D2", "D2", "C2", "D2"),
     lead("D4 - - - F4 - G4 - A4 - - - G4 - F4 - E4 - - - C4 - E4 - D4 - - - - - = -"), drums()),
    # 2
    (gallop("Bb1", "C2", "D2", "D2"),
     lead("F4 - - - A4 - Bb4 - A4 - G4 - F4 - G4 - A4 - - - - - D5 - A4 - - - - - = -"), drums()),
    # 3
    (gallop("F2", "C2", "D2", "A1"),
     lead("A4 - C5 - A4 - F4 - G4 - E4 - C4 - E4 - F4 - E4 - D4 - - - C#4 - E4 - A4 - - -"), drums(True)),
    # 4: the riff an octave up, busier
    (gallop("D2", "D2", "C2", "D2"),
     lead("D5 - A4 D5 F5 - E5 D5 C5 - G4 C5 E5 - D5 C5 D5 - A4 - F4 - A4 - D5 - - - - - = -"), drums()),
]
ORDER = [0, 1, 1, 2, 3, 4, 4, 2, 3]
DRUM = {"-": 0, "k": 1, "s": 2, "h": 3}


def main():
    os.makedirs(OUT, exist_ok=True)
    pool = [0, 0, 0, 0]                           # a little silence to loop on
    def add(s):
        s = list(s) + [0] * (len(s) & 1)
        off = len(pool)
        pool.extend(s)
        return off, len(s) // 2
    bass = add(WAVE_BASS)
    lead_ = add(WAVE_LEAD)
    drum = [add(f()) for f in (drum_kick, drum_snare, drum_hat)]
    sfx = [add(f()) for f in SFX]
    assert len(pool) < 65536

    with open(os.path.join(OUT, "sound.h"), "w") as h:
        h.write("""/* generated by tools/gen_music.py */
#ifndef SOUND_H
#define SOUND_H
typedef struct { unsigned short offset, words; } Sample;
#define SFX_PERIOD %d
#define SONG_LEN %d
extern const signed char sample_pool[%d];
extern const Sample smp_bass, smp_lead, smp_drum[3], smp_sfx[%d];
extern const unsigned short note_period[2][64];
extern const unsigned char song_order[SONG_LEN];
extern const unsigned char song_pat[%d][32][3];   /* bass, lead, drum */
#endif
""" % (PAL // RATE, len(ORDER), len(pool), len(sfx), len(PATTERNS)))

    with open(os.path.join(OUT, "sound.c"), "w") as f:
        f.write('/* generated by tools/gen_music.py */\n#include "sound.h"\n')
        f.write("const signed char sample_pool[%d] __attribute__((aligned(2))) = {\n" % len(pool))
        for i in range(0, len(pool), 24):
            f.write(",".join(map(str, pool[i:i + 24])) + ",\n")
        f.write("};\n")
        f.write("const Sample smp_bass = {%d,%d}, smp_lead = {%d,%d};\n" % (bass + lead_))
        f.write("const Sample smp_drum[3] = {%s};\n" % ",".join("{%d,%d}" % d for d in drum))
        f.write("const Sample smp_sfx[%d] = {%s};\n" % (len(sfx), ",".join("{%d,%d}" % d for d in sfx)))
        f.write("const unsigned short note_period[2][64] = {\n")
        for cycle in (BASS_LEN, LEAD_LEN):
            f.write("{0," + ",".join(str(period(n, cycle)) for n in range(1, 64)) + "},\n")
        f.write("};\n")
        f.write("const unsigned char song_order[SONG_LEN] = {%s};\n" % ",".join(map(str, ORDER)))
        f.write("const unsigned char song_pat[%d][32][3] = {\n" % len(PATTERNS))
        for b, l, d in PATTERNS:
            assert len(b) == len(l) == len(d) == 32
            f.write("{" + ",".join("{%d,%d,%d}" % (note(x), note(y), DRUM[z])
                                   for x, y, z in zip(b, l, d)) + "},\n")
        f.write("};\n")
    print("sound: %d bytes of samples, %d patterns" % (len(pool), len(PATTERNS)))


if __name__ == "__main__":
    main()
