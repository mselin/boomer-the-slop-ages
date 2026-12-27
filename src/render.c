/* The 3D view: one ray per screen column through the map grid, then the
   things, far to near, then the weapon. */
#include "game.h"

u16 zbuf[VIEW_W];

#ifdef __mc68000__
static inline u16 divu(u32 a, u16 b)
{
    __asm__("divu.w %1,%0" : "+d"(a) : "dm"(b));
    return (u16)a;
}
static inline s16 divs(s32 a, s16 b)
{
    __asm__("divs.w %1,%0" : "+d"(a) : "dm"(b));
    return (s16)a;
}
static inline s32 muls(s16 a, s16 b)
{
    s32 r = a;
    __asm__("muls.w %1,%0" : "+d"(r) : "dm"(b));
    return r;
}
static inline u32 mulu(u16 a, u16 b)
{
    u32 r = a;
    __asm__("mulu.w %1,%0" : "+d"(r) : "dm"(b));
    return r;
}
#else
static inline u16 divu(u32 a, u16 b) { return (u16)(a / b); }
static inline s16 divs(s32 a, s16 b) { return (s16)(a / b); }
static inline s32 muls(s16 a, s16 b) { return (s32)a * b; }
static inline u32 mulu(u16 a, u16 b) { return (u32)a * b; }
#endif

static void walls(void)
{
    s16 ca = sintab[pl.angle + 256], sa = sintab[pl.angle];
    s16 plx = -(s16)(muls(sa, 169) >> 8);      /* camera plane, 0.66 long */
    s16 ply = (s16)(muls(ca, 169) >> 8);
    /* ray = dir + plane * (2x - 79) / 80, stepped in 16.16 */
    s32 rx = ((s32)ca << 16) - ((s32)plx << 16) + muls(plx, 819);
    s32 ry = ((s32)sa << 16) - ((s32)ply << 16) + muls(ply, 819);
    s32 rxs = muls(plx, 1638), rys = muls(ply, 1638);
    u16 fx = pl.x & 255, fy = pl.y & 255;
    u8 *dst = chunky;
    int x;

    for (x = 0; x < VIEW_W; x++, rx += rxs, ry += rys, dst++) {
        s16 rdx = rx >> 16, rdy = ry >> 16;
        u16 adx = rdx < 0 ? -rdx : rdx, ady = rdy < 0 ? -rdy : rdy;
        u16 ddx, ddy, tx, h;
        u32 sdx, sdy, perp;
        s16 stepx, stepy;
        u16 cell = (pl.y >> 8) * MAP_W + (pl.x >> 8);
        u8 side, wall, shade, flip;

        if (adx < 128) adx = 128;
        if (ady < 128) ady = 128;
        ddx = divu(4194304UL, adx);            /* distance between two x grid lines */
        ddy = divu(4194304UL, ady);
        if (rdx < 0) { stepx = -1; sdx = mulu(fx, ddx) >> 8; }
        else         { stepx = 1;  sdx = mulu(256 - fx, ddx) >> 8; }
        if (rdy < 0) { stepy = -MAP_W; sdy = mulu(fy, ddy) >> 8; }
        else         { stepy = MAP_W;  sdy = mulu(256 - fy, ddy) >> 8; }

        for (;;) {
            if (sdx < sdy) { perp = sdx; sdx += ddx; cell += stepx; side = 0; }
            else           { perp = sdy; sdy += ddy; cell += stepy; side = 1; }
            wall = map[cell];
            seen[cell] = 1;
            if (!wall)
                continue;
            if (perp > 0x7fff) perp = 0x7fff;
            /* where along the wall, 0-31 */
            if (side == 0) {
                tx = (u16)(pl.y + (s16)(muls((s16)perp, rdy) >> 14)) >> 3 & 31;
                flip = rdx < 0;
            } else {
                tx = (u16)(pl.x + (s16)(muls((s16)perp, rdx) >> 14)) >> 3 & 31;
                flip = rdy > 0;
            }
            /* a wall is drawn the same way round from either side */
            if (flip) tx = 31 - tx;
            if (dooramt[cell]) {               /* a door slides aside */
                if (tx < dooramt[cell])
                    continue;
                tx -= dooramt[cell];
            }
            break;
        }
        if (perp < 40) perp = 40;
        zbuf[x] = (u16)perp;
        h = divu(FOCAL, (u16)perp);
        shade = (perp >= 0x280) + (perp >= 0x580) + side;
        if (shade > 2) shade = 2;
        /* A sign's number says what it shows, which faces show it and which
           way its arrow points on the map (see tools/gen_assets.py).  Seen
           from the far side, it is the other picture of the pair that
           points that way. */
        if (wall >= W_SIGN_KEY_L) {
            static const u8 pic[18] = { 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, 2, 2, 4, 4, 4, 4, 4, 4 };
            static const u8 faces[18] = { 0, 0, 1, 1, 2, 2, 0, 0, 1, 1, 2, 2, 0, 0, 1, 1, 2, 2 };
            u8 n = wall - W_SIGN_KEY_L, f = faces[n];
            u8 low = flip == side;             /* looking from the north or west */
            if ((f == 1 && !low) || (f == 2 && low))
                wall = W_STONE;
            else
                wall = W_SIGN_KEY_L + pic[n] + ((n & 1) ^ flip);
        }
        draw_wall_col(dst, tex_data[(wall - 1) * 3 + shade] + tx * TEX, h);
    }
}

/* which picture a thing shows right now */
static const u8 *thing_sprite(const Thing *t)
{
    static const u8 base[] = { 0, S_BLOB_A, S_MAGE_A, S_KING_A, S_COFFEE, S_BOLTS, S_SHOT,
                               S_KEY, S_GUN, S_GOLD, S_BARREL, S_CANDLES, S_BONES };
    u8 s;
    if (t->type == T_BALL) s = S_BALL;
    else if (t->type == T_SPLAT) s = S_SPLAT_A + t->frame;
    else {
        s = base[t->type];
        if (t->type <= T_KING) {
            if (t->state == ST_DEAD) s += t->type == T_MAGE ? 4 : 3;
            else if (t->state == ST_HURT) s += t->type == T_MAGE ? 3 : 2;
            else if (t->state == ST_ATTACK && t->type == T_MAGE) s += 2;
            else s += t->frame;
        }
    }
    return spr_data[s];
}

static void sprites(void)
{
    static u8 order[MAX_THINGS];
    static s16 depth[MAX_THINGS], lat[MAX_THINGS];
    s16 ca = sintab[pl.angle + 256], sa = sintab[pl.angle];
    int n = 0, i, j;

    for (i = 0; i < MAX_THINGS; i++) {
        const Thing *t = &things[i];
        s16 dx, dy, d, l;
        if (!t->type)
            continue;
        dx = t->x - pl.x;
        dy = t->y - pl.y;
        d = (muls(dx, ca) + muls(dy, sa)) >> 14;
        if (d < 48)
            continue;
        l = (muls(dy, ca) - muls(dx, sa)) >> 14;
        if (l > d + 256 || -l > d + 256)       /* well outside the view */
            continue;
        depth[i] = d;
        lat[i] = l;
        for (j = n++; j > 0 && depth[order[j - 1]] < d; j--)
            order[j] = order[j - 1];
        order[j] = i;
    }
    for (i = 0; i < n; i++) {
        const Thing *t = &things[order[i]];
        const u8 *spr = thing_sprite(t);
        u16 d = depth[order[i]];
        s16 size = divu(FOCAL, d);
        s16 cx = VIEW_W / 2 + divs(muls(lat[order[i]], 61), d);
        s16 x0 = cx - (size >> 1), x1, y0, y1, x;
        u32 step, u, v0 = 0;
        if (size > 500) size = 500;
        if (size < 2) continue;
        step = steptab[size];
        x1 = x0 + size;
        y0 = VIEW_H / 2 - (size >> 1);
        y1 = y0 + size;
        u = 0;
        if (x0 < 0) { u = step * (u32)-x0; x0 = 0; }
        if (x1 > VIEW_W) x1 = VIEW_W;
        if (y0 < 0) { v0 = step * (u32)-y0; y0 = 0; }
        if (y1 > VIEW_H) y1 = VIEW_H;
        for (x = x0; x < x1; x++, u += step)
            if (d < zbuf[x])
                draw_spr_col(chunky + y0 * VIEW_W + x, spr + ((u >> 16) & 31) * TEX,
                             v0, step, y1 - y0);
    }
}

static void weapon(void)
{
    static const s8 bobx[8] = { 0, 1, 2, 1, 0, -1, -2, -1 };
    static const s8 boby[8] = { 0, 1, 2, 1, 0, 1, 2, 1 };
    const u8 *w = wpn_data[pl.weapon * 2 + (pl.wframe != 0)];
    int ph = pl.bob >> 2 & 7, x;
    int x0 = (VIEW_W - WPN_W) / 2 + 6 + bobx[ph];
    int y0 = VIEW_H - WPN_H + 2 + boby[ph];
    if (game_state == GS_DEAD) {
        y0 += state_timer;
        if (y0 >= VIEW_H) return;
    }
    for (x = 0; x < WPN_W; x++)
        draw_spr_col(chunky + y0 * VIEW_W + x0 + x, w + x * WPN_H, 0, 0x10000, VIEW_H - y0);
}

void render_view(void)
{
    walls();
    sprites();
    weapon();
}

/* The automap, in place of the 3D view: two pixels to the map cell, north
   up, in the middle of the view, showing what the rays have reached so far
   and the monsters, the key and the other pickups that are there.
   The view holds 40 by 24 cells; the levels are smaller than that. */
void render_map(void)
{
    static const s8 nose[8][2] = { {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1} };
    /* floor, then the walls in the order of the W_ numbers; a sign takes
       the colour of what it points out */
    static const u8 wallcol[] = { 2, 4, 6, 10, 10, 13, 4, 10, 8, 4, 7, 12, 3 };
    static const u8 signcol[] = { 14, 8, 12 };
    int rows = map_rows > VIEW_H / 2 ? VIEW_H / 2 : map_rows;
    int ox = (VIEW_W - 2 * map_cols) >> 1, oy = (VIEW_H - 2 * rows) >> 1;
    int r, c, px, py;
    u8 *d = chunky;

    for (r = 0; r < VIEW_W * VIEW_H; r++)
        d[r] = 1;
    for (r = 0; r < rows; r++) {
        const u8 *m = map + r * MAP_W, *s = seen + r * MAP_W;
        d = chunky + (oy + r * 2) * VIEW_W + ox;
        for (c = 0; c < map_cols; c++, d += 2)
            if (s[c]) {
                /* an open door shows as floor */
                u8 col = m[c] >= W_SIGN_KEY_L ? signcol[(m[c] - W_SIGN_KEY_L) / 6]
                       : dooramt[r * MAP_W + c] > 16 ? 2 : wallcol[m[c]];
                d[0] = d[1] = d[VIEW_W] = d[VIEW_W + 1] = col;
            }
    }
    /* monsters and things to pick up, where the map is already drawn */
    for (r = 0; r < MAX_THINGS; r++) {
        const Thing *t = &things[r];
        u8 col;
        if (!t->type || t->type > T_GOLD || t->state == ST_DEAD)
            continue;
        if (!seen[(t->y >> 8) * MAP_W + (t->x >> 8)] || (t->y >> 8) >= rows)
            continue;
        col = t->type <= T_KING ? 13 : t->type == T_KEY || t->type == T_GOLD ? 14 : 8;
        px = ox + (t->x >> 7);
        py = oy + (t->y >> 7);
        chunky[py * VIEW_W + px] = col;
        if (t->type == T_KING)                 /* the king is a bigger blot */
            chunky[py * VIEW_W + px + 1] = chunky[(py + 1) * VIEW_W + px] =
                chunky[(py + 1) * VIEW_W + px + 1] = col;
    }
    px = ox + (pl.x >> 7);
    py = oy + (pl.y >> 7);
    if (py < VIEW_H - 1) {
        /* white, with a blue dot ahead: blue is used for nothing else here */
        chunky[py * VIEW_W + px] = 5;
        chunky[(py + nose[pl.heading][1]) * VIEW_W + px + nose[pl.heading][0]] = 15;
    }
}
