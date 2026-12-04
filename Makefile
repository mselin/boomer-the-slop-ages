# BOOMER: THE SLOP AGES - an Amiga 500 boot disk.
#   make        build/boomer.adf
#   make host   build/host/host, the PC harness that writes frames as pictures
#   make site   build/site, the page with the browser player, the disk and screenshots
#   make test   boot the disk in FS-UAE and check what is on the screen
CROSS  ?= m68k-linux-gnu-
CC      = $(CROSS)gcc
LD      = $(CROSS)ld
OBJCOPY = $(CROSS)objcopy
PYTHON ?= python3
CFLAGS  = -m68000 -O2 -ffreestanding -fno-pic -fno-pie -fomit-frame-pointer \
          -fno-builtin -fno-strict-aliasing -fno-tree-loop-distribute-patterns -Wall -Ibuild -Isrc
B       = build
OBJS    = $(B)/crt.o $(B)/fast.o $(B)/amiga.o $(B)/main.o $(B)/game.o $(B)/render.o \
          $(B)/gfx.o $(B)/lib.o $(B)/assets.o $(B)/sound.o

all: $(B)/boomer.adf

$(B):
	mkdir -p $(B)

$(B)/assets.c: tools/gen_assets.py tools/font.py | $(B)
	$(PYTHON) tools/gen_assets.py $(B)
$(B)/sound.c: tools/gen_music.py | $(B)
	$(PYTHON) tools/gen_music.py $(B)

$(B)/%.o: src/%.c $(B)/assets.c $(B)/sound.c src/game.h src/plat.h
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: $(B)/%.c
	$(CC) $(CFLAGS) -c -o $@ $<
$(B)/%.o: src/%.S | $(B)
	$(CC) -m68000 -c -o $@ $<

$(B)/boomer.elf: $(OBJS) src/link.ld
	$(LD) -q -T src/link.ld -o $@ $(OBJS)
$(B)/boot.bin: src/boot.S | $(B)
	$(CC) -m68000 -c -o $(B)/boot.o $<
	$(OBJCOPY) -O binary -j .text $(B)/boot.o $@
$(B)/boomer.adf: $(B)/boomer.elf $(B)/boot.bin tools/mkadf.py
	$(PYTHON) tools/mkadf.py $(B)/boomer.elf $(B)/boot.bin $@

host: $(B)/host/host
$(B)/host/host: tools/host.c src/game.c src/render.c src/gfx.c src/main.c $(B)/assets.c src/game.h src/plat.h
	@mkdir -p $(B)/host
	cc -O1 -g -Wall -Wextra -Ibuild -Isrc -o $@ tools/host.c src/game.c src/render.c src/gfx.c src/main.c $(B)/assets.c

site: $(B)/boomer.adf site/index.html docs/title.png docs/level1.png
	@mkdir -p $(B)/site
	cp site/index.html docs/title.png docs/level1.png $(B)/boomer.adf $(B)/site/

test: $(B)/boomer.adf
	sh tools/smoke_test.sh $(B)/boomer.adf

clean:
	rm -rf $(B)

.PHONY: all host site test clean
