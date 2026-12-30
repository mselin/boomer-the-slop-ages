/* The rules: the Boomer, the slop, the doors and who hits whom.
   One call of game_tick() is 1/25 of a second. */
#include "game.h"

Player pl;
Thing things[MAX_THINGS];
u8 map[MAP_W * MAP_W];
u8 dooramt[MAP_W * MAP_W];
u8 seen[MAP_W * MAP_W];
u8 map_cols, map_rows;
u8 level, game_state;
u16 kills, monsters, level_time, state_timer;
const char *message;
u8 message_time, hud_dirty;

typedef struct { u16 cell; u8 want, timer; } Door;
static Door doors[48];
static u8 ndoors;
static u16 block_cell;
static u16 last_in;

static u16 seed = 0xACE1;
u16 rnd(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return seed;
}

#ifdef __mc68000__
static inline s16 divs(s32 a, s16 b)
{
    __asm__("divs.w %1,%0" : "+d"(a) : "dm"(b));
    return (s16)a;
}
#else
static inline s16 divs(s32 a, s16 b) { return (s16)(a / b); }
#endif
#ifdef __m68k__
static inline s32 MULS(s16 a, s16 b)
{
    s32 r = a;
    __asm__("muls.w %1,%0" : "+d"(r) : "dm"(b));
    return r;
}
#else
#define MULS(a, b) ((s32)(s16)(a) * (s16)(b))
#endif

static void say(const char *s)
{
    message = s;
    message_time = 70;
    hud_dirty = 1;
}

static void quip(void)
{
    static const char *const q[8] = {
        "GET OFF MY LAWN!",
        "IN MY DAY SLOP STAYED IN THE TROUGH.",
        "NOBODY PROOFREADS ANYMORE.",
        "THAT ONE HAD SIX FINGERS.",
        "WE DREW OUR OWN PIXELS, BY HAND!",
        "CITE YOUR SOURCES, GOO!",
        "AS A LARGE PUDDLE, YOU CANNOT...",
        "TURN IT OFF AND LEAVE IT OFF.",
    };
    say(q[rnd() & 7]);
}

static s16 adist(s16 dx, s16 dy)
{
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    return dx > dy ? dx + (dy >> 1) - (dy >> 3) : dy + (dx >> 1) - (dx >> 3);
}

static int solid(u16 cell)
{
    u8 v = map[cell];
    if (!v)
        return 0;
    if ((v == W_DOOR || v == W_LOCKED) && dooramt[cell] >= 28)
        return 0;
    block_cell = cell;
    return 1;
}

#define CELL(x, y) ((u16)(((y) >> 8) * MAP_W + ((x) >> 8)))

static int blocked(s16 x, s16 y, s16 r)
{
    return solid(CELL(x - r, y - r)) || solid(CELL(x + r, y - r)) ||
           solid(CELL(x - r, y + r)) || solid(CELL(x + r, y + r));
}

static int los(s16 x0, s16 y0, s16 x1, s16 y1)
{
    s16 dx = x1 - x0, dy = y1 - y0;
    s16 n = (adist(dx, dy) >> 6) + 1;
    s16 sx = divs(dx, n), sy = divs(dy, n);
    while (--n > 0) {
        x0 += sx;
        y0 += sy;
        if (solid(CELL(x0, y0)))
            return 0;
    }
    return 1;
}

static void door_request(u16 cell)
{
    int i;
    for (i = 0; i < ndoors; i++)
        if (doors[i].cell == cell)
            doors[i].want = 1;
}

static void doors_tick(void)
{
    int i;
    u16 pcell = CELL(pl.x, pl.y);
    for (i = 0; i < ndoors; i++) {
        Door *d = &doors[i];
        u16 c = d->cell;
        s16 dx = (s16)((c & (MAP_W - 1)) << 8 | 128) - pl.x;
        s16 dy = (s16)((c / MAP_W) << 8 | 128) - pl.y;
        if (dx < 0) dx = -dx;
        if (dy < 0) dy = -dy;
        if (dx < 352 && dy < 352) {
            if (map[c] == W_LOCKED && !pl.has_key) {
                if (!message_time) {
                    say("LOCKED. A REAL KEY, NOT A PASSWORD.");
                    plat_sfx(SFX_NOPE);
                }
            } else
                d->want = 1;
        }
        if (d->want || c == pcell) {
            d->want = 0;
            d->timer = 70;
            if (dooramt[c] < 32) {
                if (!dooramt[c])
                    plat_sfx(SFX_DOOR);
                dooramt[c] += 4;
            }
        } else if (d->timer)
            d->timer--;
        else if (dooramt[c])
            dooramt[c] -= 4;
    }
}

static void hurt_player(int dmg)
{
    if (game_state != GS_PLAY)
        return;
    pl.health -= dmg;
    pl.hurt = 6;
    hud_dirty = 1;
    plat_sfx(SFX_OUCH);
    if (pl.health <= 0) {
        pl.health = 0;
        game_state = GS_DEAD;
        state_timer = 0;
        say("OH, MY BACK...");
    }
}

static Thing *spawn(u8 type, s16 x, s16 y)
{
    int i;
    for (i = 0; i < MAX_THINGS; i++)
        if (!things[i].type) {
            Thing *t = &things[i];
            t->type = type;
            t->state = t->timer = t->frame = t->cool = 0;
            t->x = x;
            t->y = y;
            t->vx = t->vy = 0;
            t->hp = 0;
            return t;
        }
    return 0;
}

/* The king: he does not flinch, he burps up two blobs when he is down to
   two thirds and to one third, and below half he is quicker and throws five
   balls instead of three. */
#define KING_HP 90
#define KING_ANGRY(t) ((t)->hp <= KING_HP / 2)
static u8 king_burps;

static void king_hurt(Thing *t)
{
    static const s16 beside[4][2] = { {256, 0}, {-256, 0}, {0, 256}, {0, -256} };
    int i, n = 0;
    if (t->state == ST_IDLE)
        t->state = ST_CHASE;
    if (t->hp > KING_HP - (king_burps + 1) * (KING_HP / 3) || king_burps >= 2)
        return;
    king_burps++;
    for (i = 0; i < 4 && n < 2; i++) {
        s16 x = t->x + beside[i][0], y = t->y + beside[i][1];
        Thing *b;
        if (blocked(x, y, 70) || !(b = spawn(T_BLOB, x, y)))
            continue;
        b->hp = 3;
        b->state = ST_CHASE;
        monsters++;
        n++;
    }
    say(king_burps == 1 ? "THE KING BURPS UP MORE SLOP." : "HE IS HALLUCINATING HARDER!");
    hud_dirty = 1;
}

static void hurt_thing(Thing *t, int dmg)
{
    t->hp -= dmg;
    if (t->hp <= 0) {
        t->state = ST_DEAD;
        kills++;
        hud_dirty = 1;
        plat_sfx(SFX_DIE);
        pl.moodtime = 20;
        if (t->type == T_KING) {
            game_state = GS_WON;
            state_timer = 0;
            say("AND STAY OUT OF MY TIMELINE!");
        } else if ((rnd() & 3) == 0 || kills == 1)
            quip();
    } else if (t->type == T_KING) {
        king_hurt(t);
        plat_sfx(SFX_SPLAT);
    } else {
        t->state = ST_HURT;
        t->timer = 5;
        plat_sfx(SFX_SPLAT);
    }
}

/* cane, crossbow, blunderbuss */
static void fire(void)
{
    s16 ca = sintab[pl.angle + 256], sa = sintab[pl.angle];
    Thing *best = 0;
    s16 bestd = 0x7fff;
    int i;

    if (pl.weapon == 1) {
        if (!pl.bolts) {
            say("OUT OF BOLTS. CANE IT IS.");
            pl.weapon = 0;
            return;
        }
        pl.bolts--;
        pl.cooldown = 11;
        plat_sfx(SFX_BOW);
    } else if (pl.weapon == 2) {
        if (!pl.shot) {
            say("NO SHOT LEFT. KIDS THESE DAYS.");
            pl.weapon = pl.bolts ? 1 : 0;
            return;
        }
        pl.shot--;
        pl.cooldown = 22;
        plat_sfx(SFX_BOOM);
        pl.glow = 3;
    } else {
        pl.cooldown = 9;
        plat_sfx(SFX_CANE);
    }
    pl.wframe = pl.weapon == 2 ? 5 : 4;
    hud_dirty = 1;

    for (i = 0; i < MAX_THINGS; i++) {
        Thing *t = &things[i];
        s16 dx, dy, d, l;
        if (!t->type || t->type > T_KING || t->state == ST_DEAD)
            continue;
        dx = t->x - pl.x;
        dy = t->y - pl.y;
        d = (MULS(dx, ca) + MULS(dy, sa)) >> 14;
        if (d < 16)
            continue;
        l = (MULS(dy, ca) - MULS(dx, sa)) >> 14;
        if (l < 0) l = -l;
        if (t->type == T_KING) l -= 40;
        if (pl.weapon == 0) {
            if (d > 460 || l > 170)
                continue;
        } else if (pl.weapon == 1) {
            /* the bolt is helped towards what the player is roughly
               facing: the allowed miss grows with the distance */
            if (l > 100 + (d >> 3))
                continue;
        } else {
            if (d > 1800 || l > (d >> 2) + 90)
                continue;
        }
        if (pl.weapon && !los(pl.x, pl.y, t->x, t->y))
            continue;
        if (pl.weapon == 2)
            hurt_thing(t, d < 500 ? 7 : d < 1000 ? 4 : 2);
        else if (pl.weapon == 0) {
            if (d < bestd) {
                bestd = d;
                best = t;
            }
        } else {
            /* of several in the cone, the one nearest the middle of the view */
            s16 off = (s16)(((s32)l << 8) / d);
            if (off < bestd) {
                bestd = off;
                best = t;
            }
        }
    }
    if (best)
        hurt_thing(best, pl.weapon ? 3 : 2);
}

static void player_tick(u16 in)
{
    s16 ca, sa, dx, dy, f = 0, s = 0;
    u16 press = in & ~last_in;
    int i;
    last_in = in;

    /* Turning starts slowly and speeds up while the key is held: a tap is a
       fine correction of about two degrees, a held key a quick turn. */
    {
        static const u8 turn_speed[] = { 5, 5, 6, 8, 10, 13, 16, 19, 22 };
        static u8 turn_held;
        static u16 turn_dir;
        u16 dir = in & (IN_LEFT | IN_RIGHT);
        if (!dir || dir != turn_dir)
            turn_held = 0;
        else if (turn_held < sizeof turn_speed - 1)
            turn_held++;
        turn_dir = dir;
        if (dir == IN_LEFT) pl.angle = (pl.angle - turn_speed[turn_held]) & 1023;
        if (dir == IN_RIGHT) pl.angle = (pl.angle + turn_speed[turn_held]) & 1023;
    }
    if (in & IN_UP) f = 30;
    if (in & IN_DOWN) f = -22;
    if (in & IN_SLEFT) s = -24;
    if (in & IN_SRIGHT) s = 24;
    if (f || s) {
        ca = sintab[pl.angle + 256];
        sa = sintab[pl.angle];
        dx = (MULS(ca, f) - MULS(sa, s)) >> 14;
        dy = (MULS(sa, f) + MULS(ca, s)) >> 14;
        /* barrels and living slop are in the way */
        for (i = 0; i < MAX_THINGS; i++) {
            Thing *t = &things[i];
            s16 a, b;
            if (!t->type || (t->type > T_KING && t->type != T_BARREL) || t->state == ST_DEAD)
                continue;
            a = adist(t->x - pl.x, t->y - pl.y);
            if (a > 300)
                continue;
            b = adist(t->x - pl.x - dx, t->y - pl.y - dy);
            if (b < (t->type == T_BARREL ? 110 : 190) && b < a)
                dx = dy = 0;
        }
        block_cell = 0;
        if (!blocked(pl.x + dx, pl.y, 88)) pl.x += dx;
        if (!blocked(pl.x, pl.y + dy, 88)) pl.y += dy;
        if (block_cell && map[block_cell] == W_EXIT && level < NLEVELS - 1) {
            game_state = GS_EXIT;
            state_timer = 0;
        }
        pl.bob += 3;
    }

    i = (pl.angle + 64) >> 7 & 7;
    if (i != pl.heading) {
        pl.heading = i;
        hud_dirty = 1;
    }

    if (press & IN_W1) pl.weapon = 0;
    if (press & IN_W2) pl.weapon = 1;
    if ((press & IN_W3) && pl.has_gun) pl.weapon = 2;
    if (press & IN_NEXT) {
        pl.weapon++;
        if (pl.weapon > (pl.has_gun ? 2 : 1)) pl.weapon = 0;
    }
    if (press & (IN_W1 | IN_W2 | IN_W3 | IN_NEXT)) {
        hud_dirty = 1;
        pl.wframe = 0;
    }
    if (pl.wframe) pl.wframe--;
    if (pl.glow) pl.glow--;
    if (pl.hurt) pl.hurt--;
    if (pl.moodtime) pl.moodtime--;
    if (pl.cooldown) pl.cooldown--;
    else if (in & IN_FIRE) fire();
}

static void pickup(Thing *t)
{
    switch (t->type) {
    case T_COFFEE:
        if (pl.health >= 100) return;
        pl.health += 25;
        if (pl.health > 100) pl.health = 100;
        say("COFFEE. BLACK. LIKE THE DARK AGES.");
        break;
    case T_BOLTS:
        if (pl.bolts >= 99) return;
        pl.bolts += 8;
        if (pl.bolts > 99) pl.bolts = 99;
        say("BOLTS. HAND MADE, NOT GENERATED.");
        break;
    case T_SHOT:
        if (pl.shot >= 50) return;
        pl.shot += 4;
        if (pl.shot > 50) pl.shot = 50;
        say("A POUCH OF RUSTY NAILS. LOVELY.");
        break;
    case T_KEY:
        pl.has_key = 1;
        say("A REAL KEY. NO TWO-FACTOR NONSENSE.");
        break;
    case T_GUN:
        pl.has_gun = 1;
        pl.weapon = 2;
        pl.shot += 6;
        say("GRANDPA'S BLUNDERBUSS! PRESS 3.");
        break;
    default:
        pl.gold++;
        say("GOLD. FOR THE PENSION.");
        break;
    }
    t->type = 0;
    pl.moodtime = 15;
    pl.glow = 2;
    hud_dirty = 1;
    plat_sfx(SFX_PICKUP);
}

static void throw_ball(Thing *t, s16 dx, s16 dy, s16 d, s16 k)
{
    Thing *b = spawn(T_BALL, t->x, t->y);
    s16 vx, vy;
    if (!b)
        return;
    vx = divs(MULS(dx, 46), d);
    vy = divs(MULS(dy, 46), d);
    b->vx = vx - (vy * k >> 3);
    b->vy = vy + (vx * k >> 3);
    b->hp = t->type == T_KING ? 12 : 9;
}

static void monster_tick(Thing *t, int i)
{
    s16 dx = pl.x - t->x, dy = pl.y - t->y;
    s16 d = adist(dx, dy), speed, vx, vy;
    u8 slot = ((i ^ level_time) & 3) == 0;

    if (t->cool) t->cool--;
    switch (t->state) {
    case ST_IDLE:
        if (slot && d < 2600 && los(t->x, t->y, pl.x, pl.y))
            t->state = ST_CHASE;
        return;
    case ST_HURT:
        if (!--t->timer) t->state = ST_CHASE;
        return;
    case ST_ATTACK:
        if (--t->timer == 4) {
            if (t->type == T_BLOB) {
                if (d < 400) hurt_player(7);
            } else if (t->type == T_MAGE) {
                throw_ball(t, dx, dy, d, 0);
                plat_sfx(SFX_CAST);
            } else if (d < 520)
                hurt_player(18);
            else {
                throw_ball(t, dx, dy, d, -2);
                throw_ball(t, dx, dy, d, 0);
                throw_ball(t, dx, dy, d, 2);
                if (KING_ANGRY(t)) {
                    throw_ball(t, dx, dy, d, -4);
                    throw_ball(t, dx, dy, d, 4);
                }
                plat_sfx(SFX_CAST);
            }
        }
        if (!t->timer) t->state = ST_CHASE;
        return;
    }
    /* chasing */
    t->frame = ((level_time >> 2) + i) >> 1 & 1;
    if (t->type == T_BLOB) {
        if (d < 320) {
            if (!t->cool) { t->state = ST_ATTACK; t->timer = 8; t->cool = 20; }
            return;
        }
        speed = 17;
    } else if (t->type == T_MAGE) {
        if (!t->cool && slot && d < 2300 && los(t->x, t->y, pl.x, pl.y)) {
            t->state = ST_ATTACK;
            t->timer = 10;
            t->cool = 50 + (rnd() & 31);
            return;
        }
        if (d < 700)
            return;
        speed = 10;
    } else {
        if (!t->cool && (d < 440 || (slot && los(t->x, t->y, pl.x, pl.y)))) {
            t->state = ST_ATTACK;
            t->timer = 9;
            t->cool = KING_ANGRY(t) ? 16 + (rnd() & 7) : 28 + (rnd() & 15);
            return;
        }
        if (d < 420)
            return;
        speed = KING_ANGRY(t) ? 19 : 13;
    }
    vx = divs(MULS(dx, speed), d);
    vy = divs(MULS(dy, speed), d);
    block_cell = 0;
    if (!blocked(t->x + vx, t->y, 70)) t->x += vx;
    if (!blocked(t->x, t->y + vy, 70)) t->y += vy;
    if (block_cell && map[block_cell] == W_DOOR)
        door_request(block_cell);
    if (map[CELL(t->x, t->y)])
        door_request(CELL(t->x, t->y));
}

static void things_tick(void)
{
    int i;
    for (i = 0; i < MAX_THINGS; i++) {
        Thing *t = &things[i];
        if (!t->type)
            continue;
        if (t->type <= T_KING) {
            if (t->state != ST_DEAD)
                monster_tick(t, i);
        } else if (t->type == T_BALL) {
            t->x += t->vx;
            t->y += t->vy;
            if (adist(t->x - pl.x, t->y - pl.y) < 90) {
                hurt_player(t->hp);
                t->type = T_SPLAT;
                t->timer = 5;
            } else if (solid(CELL(t->x, t->y))) {
                t->x -= t->vx;
                t->y -= t->vy;
                t->type = T_SPLAT;
                t->timer = 5;
            }
        } else if (t->type == T_SPLAT) {
            t->frame = t->timer < 3;
            if (!--t->timer) t->type = 0;
        } else if (t->type <= T_GOLD) {
            s16 dx = t->x - pl.x, dy = t->y - pl.y;
            if (dx > -150 && dx < 150 && dy > -150 && dy < 150)
                pickup(t);
        }
    }
}

void game_tick(u16 in)
{
    if (message_time && !--message_time) {
        message = 0;
        hud_dirty = 1;
    }
    if (game_state != GS_PLAY) {
        state_timer++;
        if (pl.hurt) pl.hurt--;
        return;
    }
    level_time++;
    player_tick(in);
    doors_tick();
    things_tick();
}

void level_load(int n)
{
    int i;
    level = n;
    ndoors = 0;
    map_cols = map_rows = 1;
    for (i = 0; i < MAP_W * MAP_W; i++) {
        u8 v = level_map[n][i];
        map[i] = v;
        dooramt[i] = 0;
        seen[i] = 0;
        if (v) {
            if ((i & (MAP_W - 1)) >= map_cols) map_cols = (i & (MAP_W - 1)) + 1;
            if (i / MAP_W >= map_rows) map_rows = i / MAP_W + 1;
        }
        if ((v == W_DOOR || v == W_LOCKED) && ndoors < 48) {
            doors[ndoors].cell = i;
            doors[ndoors].want = doors[ndoors].timer = 0;
            ndoors++;
        }
    }
    monsters = kills = 0;
    king_burps = 0;
    for (i = 0; i < MAX_THINGS; i++)
        things[i].type = 0;
    for (i = 0; i < 64 && level_things[n][i][0]; i++) {
        Thing *t = spawn(level_things[n][i][0], level_things[n][i][1] << 8 | 128,
                         level_things[n][i][2] << 8 | 128);
        if (t->type <= T_KING) {
            t->hp = t->type == T_BLOB ? 3 : t->type == T_MAGE ? 5 : KING_HP;
            monsters++;
        }
    }
    pl.x = level_start[n][0] << 8 | 128;
    pl.y = level_start[n][1] << 8 | 128;
    pl.angle = level_start[n][2];
    pl.has_key = 0;
    pl.cooldown = pl.wframe = pl.hurt = pl.glow = pl.moodtime = 0;
    level_time = state_timer = 0;
    game_state = GS_PLAY;
    last_in = 0xffff;
    message = level_name[n];
    message_time = 80;
    hud_dirty = 1;
}

void game_new(void)
{
    pl.health = 100;
    pl.bolts = 12;
    pl.shot = 0;
    pl.weapon = 1;
    pl.has_gun = 0;
    pl.gold = 0;
}
