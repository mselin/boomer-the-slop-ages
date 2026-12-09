/* What the game needs from the machine it runs on.  amiga.c is the real
   thing; tools/host.c draws the same frames into picture files on a PC. */
#ifndef PLAT_H
#define PLAT_H

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef short s16;
#ifdef __mc68000__
typedef unsigned long u32;
typedef long s32;
#else
typedef unsigned int u32;
typedef int s32;
#endif

#define SCR_W 320
#define SCR_H 240                 /* 192 lines of view or text, 48 of status bar */
#define SCR_BPR 40
#define PLANE_SIZE (SCR_BPR * SCR_H)
#define HUD_Y 192

/* input bits */
#define IN_UP     0x001
#define IN_DOWN   0x002
#define IN_LEFT   0x004
#define IN_RIGHT  0x008
#define IN_FIRE   0x010
#define IN_SLEFT  0x020           /* strafe */
#define IN_SRIGHT 0x040
#define IN_W1     0x080
#define IN_W2     0x100
#define IN_W3     0x200
#define IN_NEXT   0x400           /* next weapon */
#define IN_PAUSE  0x800
#define IN_MAP    0x1000          /* the automap on and off */

enum { SFX_CANE, SFX_BOW, SFX_BOOM, SFX_SPLAT, SFX_DIE, SFX_OUCH, SFX_PICKUP,
       SFX_DOOR, SFX_CAST, SFX_NOPE, NSFX };

extern u8 *scr;                   /* four bitplanes of 320x240, one after the other */
extern u8 chunky[];               /* the 3D view: 48 rows of 80 pixels */

void plat_mode(int view3d);       /* 1: view on top of the status bar, 0: all bitmap */
void plat_gradient(const u16 *rows, u16 tint);
void plat_present(void);          /* show what is in chunky[] */
void plat_vsync(void);
u32 plat_ticks(void);             /* frames since start, 50 a second */
u16 plat_input(void);
void plat_sfx(int n);
void plat_music(int on);

/* the three inner loops; 68000 assembly on the Amiga */
void draw_wall_col(u8 *dst, const u8 *texcol, u16 height);
void draw_spr_col(u8 *dst, const u8 *sprcol, u32 v, u32 step, u16 count);

#endif
