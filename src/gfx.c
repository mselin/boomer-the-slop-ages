/* Text, the status bar and the title picture, straight into the bitplanes. */
#include "game.h"

void g_clear(void)
{
    u32 *p = (u32 *)scr;
    int n = PLANE_SIZE;                       /* four planes of PLANE_SIZE bytes */
    while (n--)
        *p++ = 0;
}

static void g_fill(int cx, int y, int w, int h)   /* black out a box of byte columns */
{
    int p, r, i;
    for (p = 0; p < 4; p++)
        for (r = 0; r < h; r++) {
            u8 *d = scr + p * PLANE_SIZE + (y + r) * SCR_BPR + cx;
            for (i = 0; i < w; i++)
                d[i] = 0;
        }
}

void g_text(int cx, int y, const char *s, int col)
{
    for (; *s && cx < 40; s++, cx++) {
        const u8 *g = font8[(*s - 32) & 63];
        u8 *d = scr + y * SCR_BPR + cx;
        int p, r;
        for (p = 0; p < 4; p++, d += PLANE_SIZE)
            for (r = 0; r < 8; r++)
                d[r * SCR_BPR] = (col >> p & 1) ? g[r] : 0;
    }
}

static int len(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

void g_text_c(int y, const char *s, int col)
{
    g_text((40 - len(s)) >> 1, y, s, col);
}

/* double size */
void g_big(int cx, int y, const char *s, int col)
{
    static const u8 wide[16] = { 0x00, 0x03, 0x0c, 0x0f, 0x30, 0x33, 0x3c, 0x3f,
                                 0xc0, 0xc3, 0xcc, 0xcf, 0xf0, 0xf3, 0xfc, 0xff };
    for (; *s && cx < 39; s++, cx += 2) {
        const u8 *g = font8[(*s - 32) & 63];
        u8 *d = scr + y * SCR_BPR + cx;
        int p, r;
        for (p = 0; p < 4; p++, d += PLANE_SIZE)
            for (r = 0; r < 8; r++) {
                u8 a = 0, b = 0;
                if (col >> p & 1) {
                    a = wide[g[r] >> 4];
                    b = wide[g[r] & 15];
                }
                d[r * 2 * SCR_BPR] = d[r * 2 * SCR_BPR + SCR_BPR] = a;
                d[r * 2 * SCR_BPR + 1] = d[r * 2 * SCR_BPR + SCR_BPR + 1] = b;
            }
    }
}

void g_num(char *buf, u16 v, int digits)
{
    static const u16 pow10[5] = { 1, 10, 100, 1000, 10000 };
    int i, lead = 1;
    for (i = digits - 1; i >= 0; i--) {
        char c = '0';
        while (v >= pow10[i]) { v -= pow10[i]; c++; }
        if (c != '0' || i == 0) lead = 0;
        *buf++ = lead ? ' ' : c;
    }
    *buf = 0;
}

void g_title(void)
{
    const u8 *s = title_data;
    int p, i;
    g_clear();
    for (p = 0; p < 4; p++) {
        u8 *d = scr + p * PLANE_SIZE;
        for (i = 0; i < SCR_BPR * 192; i++)
            *d++ = *s++;
    }
}

/* ---- status bar ---- */
static void hline(int y, int col)
{
    int p, i;
    for (p = 0; p < 4; p++) {
        u8 *d = scr + p * PLANE_SIZE + y * SCR_BPR;
        for (i = 0; i < SCR_BPR; i++)
            d[i] = (col >> p & 1) ? 0xff : 0;
    }
}

static void face(int mood)
{
    const u8 *s = face_data[mood];
    int p, r;
    for (p = 0; p < 4; p++)
        for (r = 0; r < 32; r++) {
            u8 *d = scr + p * PLANE_SIZE + (HUD_Y + 4 + r) * SCR_BPR + 18;
            d[0] = *s++; d[1] = *s++; d[2] = *s++; d[3] = *s++;
        }
}

void hud_init(void)
{
    g_fill(0, HUD_Y, 40, 48);
    hline(HUD_Y, 10);
    hline(HUD_Y + 1, 9);
    g_text(1, HUD_Y + 5, "HEALTH", 3);
    g_text(9, HUD_Y + 5, "WEAPON", 3);
    g_text(24, HUD_Y + 5, "BOLTS", 3);
    g_text(31, HUD_Y + 5, "SHOT", 3);
    g_text(36, HUD_Y + 5, "KEY", 3);
    hud_dirty = 1;
}

void hud_update(void)
{
    static const char *const wname[3] = { "CANE    ", "CROSSBOW", "BLUNDER " };
    char buf[8];
    int mood;
    if (!hud_dirty)
        return;
    hud_dirty = 0;
    g_num(buf, pl.health, 3);
    g_big(1, HUD_Y + 16, buf, pl.health > 30 ? 5 : 13);
    g_text(9, HUD_Y + 16, wname[pl.weapon], 14);
    g_num(buf, kills, 2);
    buf[2] = '/';
    g_num(buf + 3, monsters, 2);
    g_text(9, HUD_Y + 26, buf, 7);
    g_num(buf, pl.bolts, 2);
    g_big(24, HUD_Y + 16, buf, pl.weapon == 1 ? 14 : 4);
    g_num(buf, pl.shot, 2);
    g_big(31, HUD_Y + 16, buf, pl.weapon == 2 ? 14 : 4);
    g_text(36, HUD_Y + 16, pl.has_key ? "YES" : " - ", pl.has_key ? 14 : 2);
    {
        static const char *const point[8] = { "E ", "SE", "S ", "SW", "W ", "NW", "N ", "NE" };
        g_text(36, HUD_Y + 27, point[pl.heading], 7);
    }
    mood = game_state == GS_DEAD ? 3 : pl.hurt ? 1 : pl.moodtime ? 2 : 0;
    face(mood);
    g_fill(0, HUD_Y + 38, 40, 8);
    if (message)
        g_text_c(HUD_Y + 38, message, 8);
}
