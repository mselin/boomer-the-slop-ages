# BOOMER: THE SLOP AGES

A small first-person shooter for the **Amiga 500**, in the spirit of the
"boomer shooters" of the early nineties and with a title that is a pun on a
well-known one. Everything else is its own: the hero, the monsters, the
weapons, the three levels, the art and the tune are original and generated
from the source in this repository.

![The title screen](docs/title.png) ![The first level](docs/level1.png)

The year is 1992. Or 992. Who counts. The prompt wizards have opened a gate
and the kingdom is knee deep in slop: wobbly, confident and wrong. Only one
man is old enough and grumpy enough to remember how things were made before.
By hand. Uphill. They call him the Boomer.

- **The Boomer** carries a walking cane, a crossbow and, once found, a
  blunderbuss.
- **Slop blobs** wobble up and bite. **Prompt wizards** throw balls of slop
  from a distance. The **Slop King** waits in the last level and has to be
  unplugged.
- Three levels: *The Gunk Gate*, *Hall of Hallucinations*, *Throne of Slop*,
  with doors, a locked door and its key, coffee for health, bolts, shot and
  gold.
- To find the way: an automap, a compass in the status bar, rooms with
  walls of their own (stone, wood, brick, blue stone), and boards with an
  arrow beside the doors that lead to the key, the exit and the king, and
  more of them along the way there.

## Play

Boot `build/boomer.adf` on an A500 (512 KB chip memory is enough, PAL) or in an
emulator. It takes over the machine from its own boot block; no Workbench.

| | joystick (port 2) | keyboard |
|---|---|---|
| walk, turn | stick | cursor keys, or W S and Q E |
| strafe | | A D, or Alt with left/right |
| fire | button | space, Ctrl or Return |
| weapon | | 1 cane, 2 crossbow, 3 blunderbuss, Tab next |
| map | | Z: the automap of what you have seen, north up; monsters red, key and gold yellow, other pickups green |
| pause, music | | P, M |

## Build

Requirements: the GNU m68k cross compiler, Python 3 and `make`. No Amiga SDK,
no C library and no Kickstart ROM image is needed.

```sh
sudo apt-get install gcc-m68k-linux-gnu binutils-m68k-linux-gnu
make            # build/boomer.adf, an 880 KB boot disk
make host       # build/host/host: the same game logic on the PC, frames as .ppm
make test       # boot the disk in FS-UAE without a screen and check what it shows
```

`make test` also needs `fs-uae xvfb xdotool x11-apps imagemagick`. FS-UAE
boots the disk with its built-in ROM replacement.

## The web page

`make site` puts a page, the disk and the screenshots in `build/site`. The
page has a download link and a *Play in the browser* button, which opens the
[vAmigaWeb](https://github.com/vAmigaWeb/vAmigaWeb) emulator from its own site
in a frame, with the AROS ROM, and hands it the disk. To try it locally:
`python3 -m http.server -d build/site` and open the address it prints.

The `pages` job in `.github/workflows/build.yml` publishes that folder with
GitHub Pages on every push to `main`, at
<https://mselin.github.io/boomer-the-slop-ages/>. The repository's Pages
source has to be "GitHub Actions".

## How it works

- **The view** is a raycaster: 80 columns of 48 pixels, one ray per column
  through a 32x32 map, textured walls in three shades, sliding doors, and
  sorted, depth-tested billboards for everything that moves. Positions are 8.8
  fixed point, angles 1024 to the circle; the 68000 does one divide per ray
  for the wall height and takes the texture step from a table.
- **On screen** every one of those pixels is 4x4 Amiga pixels. Horizontally
  the chunky-to-planar routine writes each pixel as a nibble in four
  bitplanes, two neighbours at a time through one table lookup per plane.
  Vertically the copper list does the work: it sets the bitplane modulo to -40
  on three of every four lines, so each 40-byte row is shown four times. The
  same list changes colour 0 on each row, which makes ceiling and floor a
  gradient that costs no drawing at all (walls just leave those pixels at 0).
  Two view buffers are swapped in the vertical blank; the status bar below is
  a normal 320x48 piece of bitmap.
- **Sound** is Paula with two looping voices for bass and lead, one for
  drums and one for effects, all played from the vertical blank interrupt. The
  samples are synthesised by `tools/gen_music.py`.
- **The disk** has no file system. `tools/mkadf.py` takes the linked ELF, keeps
  its code and the list of addresses to relocate, and writes them behind a boot
  block (`src/boot.S`) that asks Exec for chip memory, reads the tracks with
  trackdisk.device, relocates and jumps.
- **The art**: palette, textures, monsters, weapons, the face, the title and
  the levels all come from `tools/gen_assets.py`; levels are drawn there as
  text maps.

A stock A500 manages about 10 frames a second; the game logic runs at a fixed
25 ticks a second whatever the frame rate.

| file | what |
|---|---|
| `src/amiga.c`, `src/fast.S` | hardware: copper, input, sound, interrupts, inner loops |
| `src/render.c` | walls, sprites, weapon |
| `src/game.c` | player, monsters, doors, pickups, levels |
| `src/gfx.c`, `src/main.c` | text, status bar, title, story, the main loop |
| `src/lib.c`, `src/crt.S`, `src/link.ld` | what a C program needs when there is no C library |
| `tools/host.c` | the platform layer for the PC, driven by a script of key presses |

Not checked: the smoke test looks at the picture only, so the sound has been
tested by the emulator not crashing rather than by ear, and nothing has run on
a physical Amiga yet.

## Licence

Copyright (C) 2026 mselin. This program is free software: you can
redistribute it and/or modify it under the terms of the GNU General Public
License, version 3, as published by the Free Software Foundation. It comes
without any warranty. See [LICENSE](LICENSE).
