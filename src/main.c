/* BOOMER: THE SLOP AGES - the screens around the game and the frame loop. */
#include "game.h"

static u16 wait_fire(u16 maxframes)
{
    u16 n = 0;
    while (plat_input() & IN_FIRE)
        plat_vsync();
    while (!(plat_input() & IN_FIRE)) {
        plat_vsync();
        if (maxframes && ++n >= maxframes)
            return 0;
    }
    return 1;
}

static void title(void)
{
    plat_mode(0);
    g_title();
    g_text_c(198, "A GRUMPY OLD KNIGHT AGAINST THE SLOP", 4);
    g_text_c(214, "PRESS FIRE", 14);
    g_text_c(228, "JOYSTICK OR CURSOR KEYS + SPACE", 3);
    wait_fire(0);
}

static void story(void)
{
    static const char *const text[] = {
        "THE YEAR IS 1992.  OR 992.  WHO COUNTS.",
        "",
        "THE PROMPT WIZARDS HAVE OPENED A GATE",
        "AND THE KINGDOM IS KNEE DEEP IN SLOP:",
        "WOBBLY, CONFIDENT AND WRONG.",
        "",
        "ONLY ONE MAN IS OLD ENOUGH AND GRUMPY",
        "ENOUGH TO REMEMBER HOW THINGS WERE",
        "MADE BEFORE.  BY HAND.  UPHILL.",
        "",
        "THEY CALL HIM THE BOOMER.",
        "",
        "TAKE THE CANE.  TAKE THE CROSSBOW.",
        "FIND THE SLOP KING.  UNPLUG HIM.",
    };
    int i;
    g_clear();
    g_big(8, 12, "THE SLOP AGES", 8);
    for (i = 0; i < 14; i++)
        g_text_c(48 + i * 10, text[i], i == 10 ? 14 : 5);
    g_text_c(204, "ARROWS OR WASD: MOVE   SPACE: FIRE", 3);
    g_text_c(214, "ALT OR A,D: STRAFE   1 2 3: WEAPON", 3);
    g_text_c(228, "PRESS FIRE", 14);
    wait_fire(0);
}

static void stats(const char *head, const char *foot)
{
    char buf[24];
    u16 secs = 0, t = level_time;
    plat_mode(0);
    g_clear();
    g_big((40 - 2 * 14) >> 1, 24, head, 8);
    g_text_c(60, level_name[level], 5);
    g_text(11, 92, "SLOP MOPPED UP", 4);
    g_num(buf, kills, 2);
    buf[2] = '/';
    g_num(buf + 3, monsters, 2);
    g_text(27, 92, buf, 14);
    g_text(11, 108, "GOLD POCKETED", 4);
    g_num(buf, pl.gold, 5);
    g_text(27, 108, buf, 14);
    while (t >= 25) { t -= 25; secs++; }
    g_text(11, 124, "SECONDS WASTED", 4);
    g_num(buf, secs, 5);
    g_text(27, 124, buf, 14);
    g_text_c(160, foot, 7);
    g_text_c(214, "PRESS FIRE", 14);
    wait_fire(0);
}

/* 0 died, 1 level done, 2 the king is gone */
static int play(void)
{
    u32 last;
    u16 tint = 0, pause = 0, showmap = 0, in, lastin = 0;

    g_clear();
    hud_init();
    hud_update();
    plat_gradient(level_grad[level], 0);
    render_view();
    plat_mode(1);
    plat_present();
    last = plat_ticks();
    for (;;) {
        u32 now = plat_ticks();
        u16 n = (u16)(now - last) >> 1, t;
        if (!n) {
            plat_vsync();
            continue;
        }
        last += n << 1;
        if (n > 5) n = 5;
        in = plat_input();
        if (in & ~lastin & IN_PAUSE) {
            pause ^= 1;
            message = pause ? "PAUSED. TEA BREAK." : 0;
            message_time = 0;
            hud_dirty = 1;
        }
        if (in & ~lastin & IN_MAP)
            showmap ^= 1;
        lastin = in;
        if (!pause)
            while (n--)
                game_tick(in);
        if (showmap && game_state == GS_PLAY)
            render_map();
        else
            render_view();
        t = pl.hurt ? 0x400 + (pl.hurt > 3 ? 0x300 : 0) : pl.glow ? 0x220 : 0;
        if (t != tint) {
            tint = t;
            plat_gradient(level_grad[level], tint);
        }
        plat_present();
        hud_update();
        if (game_state == GS_EXIT)
            return 1;
        if (game_state == GS_DEAD && state_timer > 60)
            return 0;
        if (game_state == GS_WON && state_timer > 90)
            return 2;
    }
}

void game_main(void)
{
    for (;;) {
        int n, r = 0;
        plat_music(1);
        title();
        story();
        game_new();
        for (n = 0; n < NLEVELS; n++) {
            level_load(n);
            r = play();
            if (r == 0) {
                stats("  GAME  OVER  ", "THE SLOP WINS.  IT ALWAYS HAS MORE.");
                break;
            }
            if (r == 2) {
                stats(" SLOP MOPPED! ", "THE KING IS A PUDDLE.  GO HAVE A NAP.");
                break;
            }
            stats("LEVEL  CLEARED", "DEEPER INTO THE SLOP...");
        }
    }
}
