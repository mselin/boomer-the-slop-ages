/* The Amiga under the game: the display is a copper list, the keyboard
   and the frame counter are two interrupts, the sound is Paula.
   The system is switched off for good; this is a boot disk. */
#include "game.h"
#include "sound.h"

#define REG(o) (*(volatile u16 *)(0xdff000 + (o)))
#define REGL(o) (*(volatile u32 *)(0xdff000 + (o)))
#define CIAA(o) (*(volatile u8 *)(0xbfe001 + (o)))
#define CIAB(o) (*(volatile u8 *)(0xbfd000 + (o)))

#define DMACONR 0x002
#define VHPOSR  0x006
#define JOY1DAT 0x00c
#define COP1LC  0x080
#define DMACON  0x096
#define INTENA  0x09a
#define INTREQ  0x09c
#define AUD(c, r) (0x0a0 + (c) * 16 + (r))      /* 0 pointer, 4 length, 6 period, 8 volume */

#define VIEW_BPR 40
#define VIEW_PLANE (VIEW_BPR * VIEW_H)
#define TOP 44                                   /* first display line */

void c2p(const u8 *src, u8 *planes, const u8 *table);
void irq_vbl(void);
void irq_kbd(void);
void game_main(void);

static u8 screen[4 * PLANE_SIZE] __attribute__((aligned(4)));
static u8 viewbuf[2][4 * VIEW_PLANE] __attribute__((aligned(4)));
static u8 c2pt[16 * 256];
u8 *scr = screen;
u8 chunky[VIEW_W * VIEW_H] __attribute__((aligned(2)));

static u16 cop_game[800], cop_text[80];
static u16 *cop_view, *cop_rows[VIEW_H];
static volatile u32 ticks;
static u8 *volatile pending;
static u8 back;
static volatile u8 keys[128];

/* ---- copper ---- */
static u16 *cmove(u16 *c, u16 reg, u16 v) { *c++ = reg; *c++ = v; return c; }
static u16 *cwait(u16 *c, u16 line, u16 h) { *c++ = (line & 255) << 8 | h | 1; *c++ = 0xfffe; return c; }

static u16 *cplanes(u16 *c, const u8 *p, u32 size)
{
    int i;
    for (i = 0; i < 4; i++, p += size) {
        c = cmove(c, 0xe0 + i * 4, (u32)p >> 16);
        c = cmove(c, 0xe2 + i * 4, (u32)p);
    }
    return c;
}

static u16 *chead(u16 *c)
{
    int i;
    c = cmove(c, 0x100, 0x4200);                 /* four bitplanes */
    c = cmove(c, 0x102, 0);
    c = cmove(c, 0x104, 0);
    c = cmove(c, 0x1fc, 0);
    c = cmove(c, 0x08e, 0x2c81);
    c = cmove(c, 0x090, 0x1cc1);                 /* 240 lines */
    c = cmove(c, 0x092, 0x0038);
    c = cmove(c, 0x094, 0x00d0);
    for (i = 0; i < 16; i++)
        c = cmove(c, 0x180 + i * 2, palette[i]);
    return c;
}

static void copper_init(void)
{
    u16 *c = chead(cop_text);
    int r;
    c = cmove(c, 0x108, 0);
    c = cmove(c, 0x10a, 0);
    c = cplanes(c, screen, PLANE_SIZE);
    c = cwait(c, 255, 0xfe);                       /* the end */
    c[-2] = 0xffff;

    /* the view: every row of 40 bytes is shown on four lines by stepping
       the bitplane pointers back after three of them */
    c = chead(cop_game);
    c = cwait(c, 20, 0);
    cop_view = c;
    c = cplanes(c, viewbuf[0], VIEW_PLANE);
    for (r = 0; r < VIEW_H; r++) {
        c = cwait(c, TOP + r * 4, 0);
        cop_rows[r] = c + 1;
        c = cmove(c, 0x180, 0);
        c = cmove(c, 0x108, -VIEW_BPR);
        c = cmove(c, 0x10a, -VIEW_BPR);
        c = cwait(c, TOP + r * 4 + 3, 0);
        c = cmove(c, 0x108, 0);
        c = cmove(c, 0x10a, 0);
    }
    /* then the status bar out of the big bitmap */
    c = cwait(c, TOP + HUD_Y - 1, 0xdc);
    c = cplanes(c, screen + HUD_Y * SCR_BPR, PLANE_SIZE);
    c = cmove(c, 0x180, 0);
    c = cwait(c, 255, 0xfe);
    c[-2] = 0xffff;
}

void plat_mode(int view3d)
{
    REGL(COP1LC) = (u32)(view3d ? cop_game : cop_text);
    plat_vsync();
}

void plat_gradient(const u16 *rows, u16 tint)
{
    u16 tr = tint >> 8, tg = tint >> 4 & 15;
    int i;
    for (i = 0; i < VIEW_H; i++) {
        u16 c = rows[i], r = (c >> 8) + tr, g = (c >> 4 & 15) + tg;
        if (r > 15) r = 15;
        if (g > 15) g = 15;
        *cop_rows[i] = r << 8 | g << 4 | (c & 15);
    }
}

void plat_present(void)
{
    u8 *b = viewbuf[back];
    while (pending)                              /* the last one must be on screen first */
        ;
    c2p(chunky, b, c2pt);
    pending = b;                                 /* shown from the next frame on */
    back ^= 1;
}

void plat_vsync(void)
{
    u32 t = ticks;
    while (ticks == t)
        ;
}

u32 plat_ticks(void) { return ticks; }

/* ---- input ---- */
u16 plat_input(void)
{
    u16 in = 0, joy = REG(JOY1DAT);
    u8 alt = keys[0x64] | keys[0x65];
    if (keys[0x4c] | keys[0x11]) in |= IN_UP;
    if (keys[0x4d] | keys[0x21]) in |= IN_DOWN;
    if (keys[0x4f]) in |= alt ? IN_SLEFT : IN_LEFT;
    if (keys[0x4e]) in |= alt ? IN_SRIGHT : IN_RIGHT;
    if (keys[0x20]) in |= IN_SLEFT;
    if (keys[0x22]) in |= IN_SRIGHT;
    if (keys[0x10]) in |= IN_LEFT;
    if (keys[0x12]) in |= IN_RIGHT;
    if (keys[0x40] | keys[0x63] | keys[0x44]) in |= IN_FIRE;
    if (keys[0x01]) in |= IN_W1;
    if (keys[0x02]) in |= IN_W2;
    if (keys[0x03]) in |= IN_W3;
    if (keys[0x42]) in |= IN_NEXT;
    if (keys[0x19]) in |= IN_PAUSE;
    if (keys[0x31]) in |= IN_MAP;                /* Z */
    if (joy & 2) in |= IN_RIGHT;
    if (joy & 0x200) in |= IN_LEFT;
    if ((joy ^ joy >> 1) & 1) in |= IN_DOWN;
    if ((joy ^ joy >> 1) & 0x100) in |= IN_UP;
    if (!(CIAA(0) & 0x80)) in |= IN_FIRE;
    return in;
}

/* ---- sound: bass, lead, drums and one channel of effects ---- */
static u8 music_on, song_row, song_pos, song_tick;
static s8 vol[2];
static u8 stage[4];
static volatile u8 sfx_want;

static void one_shot(int ch, const Sample *s, u16 per, u16 v)
{
    REG(DMACON) = 1 << ch;
    REGL(AUD(ch, 0)) = (u32)(sample_pool + s->offset);
    REG(AUD(ch, 4)) = s->words;
    REG(AUD(ch, 6)) = per;
    REG(AUD(ch, 8)) = v;
    stage[ch] = 1;
}

static void sound_tick(void)
{
    int ch;
    for (ch = 2; ch < 4; ch++) {
        if (stage[ch] == 1) {                    /* a frame after loading: go */
            REG(DMACON) = 0x8000 | 1 << ch;
            stage[ch] = 2;
        } else if (stage[ch] == 2) {             /* and when it ends, loop on silence */
            REGL(AUD(ch, 0)) = (u32)sample_pool;
            REG(AUD(ch, 4)) = 2;
            stage[ch] = 0;
        }
    }
    if (sfx_want) {
        one_shot(3, &smp_sfx[sfx_want - 1], SFX_PERIOD, 64);
        sfx_want = 0;
    }
    if (!music_on)
        return;
    if (vol[0] > 18) vol[0] -= 2;
    if (vol[1] > 10) vol[1]--;
    if (++song_tick >= 6) {
        const u8 *row = song_pat[song_order[song_pos]][song_row];
        song_tick = 0;
        for (ch = 0; ch < 2; ch++) {
            if (row[ch] == 255)
                vol[ch] = 0;
            else if (row[ch]) {
                REG(AUD(ch, 6)) = note_period[ch][row[ch]];
                vol[ch] = ch ? 34 : 44;
            }
        }
        if (row[2])
            one_shot(2, &smp_drum[row[2] - 1], SFX_PERIOD, row[2] == 3 ? 20 : 44);
        if (++song_row == 32) {
            song_row = 0;
            if (++song_pos == SONG_LEN)
                song_pos = 1;
        }
    }
    REG(AUD(0, 8)) = vol[0];
    REG(AUD(1, 8)) = vol[1];
}

void plat_sfx(int n) { sfx_want = n + 1; }

void plat_music(int on)
{
    if (on && !music_on)
        song_row = song_pos = song_tick = 0;
    music_on = on;
    if (!on) {
        vol[0] = vol[1] = 0;
        REG(AUD(0, 8)) = 0;
        REG(AUD(1, 8)) = 0;
    }
}

static void sound_init(void)
{
    int ch;
    for (ch = 0; ch < 4; ch++) {
        REGL(AUD(ch, 0)) = (u32)sample_pool;
        REG(AUD(ch, 4)) = 2;
        REG(AUD(ch, 6)) = SFX_PERIOD;
        REG(AUD(ch, 8)) = 0;
    }
    REGL(AUD(0, 0)) = (u32)(sample_pool + smp_bass.offset);
    REG(AUD(0, 4)) = smp_bass.words;
    REGL(AUD(1, 0)) = (u32)(sample_pool + smp_lead.offset);
    REG(AUD(1, 4)) = smp_lead.words;
    CIAA(0) |= 2;                                /* the muffling filter off */
}

/* ---- interrupts ---- */
void vbl_handler(void)
{
    ticks++;
    if (pending) {
        u16 *c = cop_view;
        const u8 *p = pending;
        int i;
        for (i = 0; i < 4; i++, p += VIEW_PLANE, c += 4) {
            c[1] = (u32)p >> 16;
            c[3] = (u32)p;
        }
        pending = 0;
    }
    sound_tick();
}

void kbd_handler(void)
{
    u8 icr = CIAA(0xd00), code, line;
    int n;
    if (!(icr & 8))
        return;
    code = ~CIAA(0xc00);
    code = code >> 1 | code << 7;
    if (code == 0x37 + 0x80)                     /* M let go: music on and off */
        plat_music(!music_on);
    keys[code & 127] = !(code & 128);
    CIAA(0xe00) |= 0x40;                         /* answer the keyboard: data line low */
    for (n = 0; n < 3; n++) {                    /* for a few raster lines */
        line = REG(VHPOSR) >> 8;
        while ((u8)(REG(VHPOSR) >> 8) == line)
            ;
    }
    CIAA(0xe00) &= ~0x40;
}

int main(void)
{
    int i, p;
    REG(INTENA) = 0x7fff;
    REG(INTREQ) = 0x7fff;
    REG(DMACON) = 0x7fff;
    CIAA(0xd00) = 0x7f;
    CIAB(0xd00) = 0x7f;
    CIAA(0xe00) &= ~0x40;
    (void)CIAA(0xd00);

    for (i = 0; i < 256; i++)
        for (p = 0; p < 4; p++)
            c2pt[(i & 0xf0) << 4 | p << 4 | (i & 15)] = c2ptab[i][p];
    copper_init();
    sound_init();
    REG(0x1dc) = 0x0020;                         /* PAL, where that can be chosen */
    REGL(COP1LC) = (u32)cop_text;
    *(volatile u32 *)0x68 = (u32)irq_kbd;
    *(volatile u32 *)0x6c = (u32)irq_vbl;
    CIAA(0xd00) = 0x88;                          /* keyboard interrupts only */
    REG(DMACON) = 0x838f;                        /* bitplanes, copper, four voices */
    REG(INTREQ) = 0x7fff;
    REG(INTENA) = 0xc028;                        /* vertical blank and CIA-A */
    game_main();
    return 0;
}
