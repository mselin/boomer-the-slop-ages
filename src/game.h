#ifndef GAME_H
#define GAME_H
#include "plat.h"
#include "assets.h"

#define MAX_THINGS 96
#define FOCAL 15515               /* wall height in pixels * 256 at distance 1 */

/* things beyond the ones a map can hold */
#define T_BALL  20
#define T_SPLAT 21

enum { ST_IDLE, ST_CHASE, ST_ATTACK, ST_HURT, ST_DEAD };

typedef struct {
    u8 type, state, timer, frame;
    s16 x, y, vx, vy;
    s8 hp;
    u8 cool;
} Thing;

typedef struct {
    s16 x, y;                     /* 8.8 map cells */
    u16 angle;                    /* 0-1023, clockwise on the map */
    s16 health;
    u8 bolts, shot, weapon, has_gun, has_key;
    u8 cooldown, wframe, hurt, glow, mood, moodtime, bob;
    u8 heading;                   /* compass point, 0 = east, clockwise, 8 to the circle */
    u16 gold;
} Player;

enum { GS_PLAY, GS_DEAD, GS_EXIT, GS_WON };

extern Player pl;
extern Thing things[MAX_THINGS];
extern u8 map[MAP_W * MAP_W];
extern u8 dooramt[MAP_W * MAP_W];
extern u8 map_cols, map_rows;       /* the part of the grid the level uses */
extern u8 seen[MAP_W * MAP_W];     /* for the automap: what a ray has reached */
extern u8 level, game_state;
extern u16 kills, monsters, level_time, state_timer;
extern const char *message;
extern u8 message_time, hud_dirty;
extern u16 zbuf[VIEW_W];

void game_new(void);
void level_load(int n);
void game_tick(u16 in);

void render_view(void);
void render_map(void);

void g_clear(void);
void g_text(int cx, int y, const char *s, int col);
void g_text_c(int y, const char *s, int col);
void g_big(int cx, int y, const char *s, int col);
void g_num(char *buf, u16 v, int digits);
void g_title(void);
void hud_init(void);
void hud_update(void);

u16 rnd(void);
#endif
