/* A PC stand-in for the Amiga, to look at frames without an emulator:
     host OUTDIR "f5 .5 f5 .5 u40 r12 f3"        the whole game, from the title
     host OUTDIR SCRIPT LEVEL [X Y ANGLE]        straight into a level
   The script is keys and a number of 1/50 s frames: u d l r turn and walk,
   a s strafe, f fire, 1 2 3 weapon, n next weapon, p pause, . nothing.
   Every shown frame is written as OUTDIR/NNNN.ppm. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"

static u8 screen[4 * PLANE_SIZE];
u8 *scr = screen;
u8 chunky[VIEW_W * VIEW_H];
void game_main(void);

static const char *script, *outdir;
static u32 ticks, script_end;
static int mode3d, nframe, every = 1;
static u16 grad[VIEW_H];

void draw_wall_col(u8 *dst, const u8 *tex, u16 h)
{
    u32 step, v = 0;
    int y = 0, y0, n;
    if (h > 511) h = 511;
    step = steptab[h];
    y0 = (VIEW_H - h) >> 1;
    n = h;
    if (h > VIEW_H) {
        v = (16u << 16) - step * (VIEW_H / 2);
        y0 = 0;
        n = VIEW_H;
    }
    for (; y < y0; y++, dst += VIEW_W) *dst = 0;
    for (; n > 0; n--, y++, v += step, dst += VIEW_W) *dst = tex[v >> 16];
    for (; y < VIEW_H; y++, dst += VIEW_W) *dst = 0;
}

void draw_spr_col(u8 *dst, const u8 *spr, u32 v, u32 step, u16 count)
{
    for (; count; count--, dst += VIEW_W, v += step) {
        u8 c = spr[v >> 16];
        if (c) *dst = c;
    }
}

u16 plat_input(void)
{
    const char *s = script;
    u32 t = 0;
    while (*s) {
        u16 bits = 0;
        u32 n;
        while (*s == ' ') s++;
        for (; *s && (*s < '0' || *s > '9' || bits == 0) && *s != ' '; s++) {
            switch (*s) {
            case 'u': bits |= IN_UP; break;
            case 'd': bits |= IN_DOWN; break;
            case 'l': bits |= IN_LEFT; break;
            case 'r': bits |= IN_RIGHT; break;
            case 'a': bits |= IN_SLEFT; break;
            case 's': bits |= IN_SRIGHT; break;
            case 'f': bits |= IN_FIRE; break;
            case '1': bits |= IN_W1; break;
            case '2': bits |= IN_W2; break;
            case '3': bits |= IN_W3; break;
            case 'n': bits |= IN_NEXT; break;
            case 'p': bits |= IN_PAUSE; break;
            case 'm': bits |= IN_MAP; break;
            default: bits |= 0x8000; break;
            }
        }
        n = strtoul(s, (char **)&s, 10);
        t += n;
        if (ticks < t)
            return bits & 0x7fff;
    }
    script_end = 1;
    return 0;
}

static void rgb(FILE *f, u16 c)
{
    fputc((c >> 8 & 15) * 17, f);
    fputc((c >> 4 & 15) * 17, f);
    fputc((c & 15) * 17, f);
}

static void dump(void)
{
    char name[512];
    FILE *f;
    int x, y, p;
    if (nframe++ % every)
        return;
    snprintf(name, sizeof name, "%s/%04d.ppm", outdir, nframe - 1);
    f = fopen(name, "wb");
    if (!f) { perror(name); exit(1); }
    fprintf(f, "P6 320 240 255\n");
    for (y = 0; y < SCR_H; y++)
        for (x = 0; x < SCR_W; x++) {
            int c = 0;
            if (mode3d && y < HUD_Y) {
                c = chunky[(y >> 2) * VIEW_W + (x >> 2)];
                rgb(f, c ? palette[c] : grad[y >> 2]);
                continue;
            }
            for (p = 0; p < 4; p++)
                c |= (screen[p * PLANE_SIZE + y * SCR_BPR + (x >> 3)] >> (7 - (x & 7)) & 1) << p;
            rgb(f, palette[c]);
        }
    fclose(f);
}

static void step(int n)
{
    ticks += n;
    if (script_end) {
        fprintf(stderr, "%d frames, %u ticks\n", nframe, (unsigned)ticks);
        exit(0);
    }
}

void plat_mode(int view3d) { mode3d = view3d; }
void plat_gradient(const u16 *rows, u16 tint)
{
    int i;
    for (i = 0; i < VIEW_H; i++) {
        u16 c = rows[i], r = (c >> 8) + (tint >> 8), g = (c >> 4 & 15) + (tint >> 4 & 15);
        grad[i] = (r > 15 ? 15 : r) << 8 | (g > 15 ? 15 : g) << 4 | (c & 15);
    }
}
void plat_present(void) { dump(); step(4); }
void plat_vsync(void)
{
    static int n;
    if (!mode3d && n++ % 25 == 0) dump();
    step(1);
}
u32 plat_ticks(void) { return ticks; }
void plat_sfx(int n) { (void)n; }
void plat_music(int on) { (void)on; }

int main(int argc, char **argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: host OUTDIR SCRIPT [LEVEL [X Y ANGLE]]\n");
        return 1;
    }
    outdir = argv[1];
    script = argv[2];
    if (getenv("EVERY")) every = atoi(getenv("EVERY"));
    if (argc > 3) {
        game_new();
        pl.has_gun = 1; pl.shot = 20;
        level_load(atoi(argv[3]));
        if (argc > 6) {
            pl.x = atof(argv[4]) * 256;
            pl.y = atof(argv[5]) * 256;
            pl.angle = atoi(argv[6]);
        }
        g_clear();
        hud_init();
        plat_gradient(level_grad[level], 0);
        mode3d = 1;
        for (;;) {
            u16 in = plat_input();
            game_tick(in);
            game_tick(in);
            render_view();
            hud_update();
            plat_present();
        }
    }
    game_main();
    return 0;
}
