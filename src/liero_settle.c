/* The game with no key, settled: where each worm is put, at random (LIERO.EXE 0x48f4), the hole the game cuts round it,
   the worm and its aim, and the viewports on it. The random draws are the original's, in its order: the worms'
   directions, then a draw a frame for the bonuses (a bonus is made once in 1700 frames: 0x2237), and then the places,
   the cameras walking to the worms (four cells a frame) and a draw for the hole's texture when each has arrived. */

#include <stdlib.h>
#include <string.h>

#include "liero_game.h"

#define W LIERO_LEVEL_W
#define H LIERO_LEVEL_H
#define SPRITE_WORM 18
#define PLACE_FRAMES 150 /* frames before the worms are put (the counter at +0x4c starts at 150) */
#define BONUS_ODDS 1700
#define SLOTS 8

static unsigned rnd(struct liero_game *g, unsigned n)
{
    g->seed = g->seed * 0x08088405u + 1u;
    return (unsigned)(((uint64_t)g->seed * n) >> 32);
}

/* A cell as the original reads it (rows one after the other; outside the level, 0). */
static int cell(const struct liero_game *g, long x, long y)
{
    long i = y * W + x;
    return i < 0 || i >= LIERO_LEVEL_CELLS ? 0 : g->level[i];
}

static int in_set(const struct liero_game *g, int set, int colour)
{
    return g->tables.sets[set][colour & 255];
}

/* 0x23ef: whether a worm may be put at (x, y): not within 160 of where it was, nor of the other's place, and no rock
   in the 7 x 9 cells round. */
static int place_ok(const struct liero_game *g, int x, int y, int ox, int oy, int tx, int ty)
{
    int i, j;
    if (abs(ox - x) <= 160 && abs(oy - y) <= 160)
        return 0;
    if (abs(tx - x) <= 160 && abs(ty - y) <= 160)
        return 0;
    for (i = x - 3; i <= x + 3; i++)
        for (j = y - 4; j <= y + 4; j++)
            if (in_set(g, LIERO_SET_ROCK, cell(g, i, j)))
                return 0;
    return 1;
}

/* 0x2237: a bonus is made. Its draws: the kind, its time, for the first kind the weapon (again while that one is not
   allowed), and a place (0x20d1: the 5 x 5 cells round it hold neither dirt nor rock) until one is found. */
static void make_bonus(struct liero_game *g, unsigned char used[SLOTS])
{
    int slot = 1, type, x, y, i, j, bad;
    while (slot <= (int)g->settings.max_bonuses && slot < SLOTS && used[slot])
        slot++;
    if (slot > (int)g->settings.max_bonuses || slot >= SLOTS)
        return;
    type = (int)rnd(g, 2) + 1;
    rnd(g, 2000);
    if (type == 1) {
        int weapon = (int)rnd(g, 40) + 1;
        while (g->settings.weapon_state[weapon] == 2)
            weapon = (int)rnd(g, 40) + 1;
    }
    do {
        x = (int)rnd(g, 504);
        y = (int)rnd(g, 350);
        bad = 0;
        for (i = x - 2; i <= x + 2 && !bad; i++)
            for (j = y - 2; j <= y + 2; j++)
                if (in_set(g, LIERO_SET_DIGGABLE, cell(g, i, j))) {
                    bad = 1;
                    break;
                }
    } while (bad);
    used[slot] = 1;
}

/* 0x4ab1: after a hole the cells round it are shaded again: a dark cell whose neighbour three up and to the right is
   solid gets four more, and a shaded one whose neighbour (its bits turned over, as the original reads it) is solid four
   less. */
static void shade_round(struct liero_game *g, int px, int py)
{
    int x, y;
    for (x = px - 10; x <= px + 10; x++) {
        if (x < 0 || x >= 504)
            continue;
        for (y = py - 10; y <= py + 10; y++) {
            int c, n;
            if (y < 0 || y >= H)
                continue;
            c = g->level[y * W + x];
            n = cell(g, x + 3, y - 3);
            if (in_set(g, LIERO_SET_DARK, c) && in_set(g, LIERO_SET_DIGGABLE, n))
                g->level[y * W + x] = (unsigned char)(c + 4);
            else if (c >= 0xa4 && c <= 0xa7 && in_set(g, LIERO_SET_DIGGABLE, ~n))
                g->level[y * W + x] = (unsigned char)(c - 4);
        }
    }
}

static int clamp(int v, int hi)
{
    return v < 0 ? 0 : v > hi ? hi : v;
}

void liero_settle(struct liero_game *g)
{
    struct liero_settled *s = &g->settled;
    unsigned char used[SLOTS];
    int worm, frame, view[LIERO_WORMS][2], arrived[LIERO_WORMS];
    int ox[LIERO_WORMS] = {0, 0}, oy[LIERO_WORMS] = {0, 0};
    memset(s, 0, sizeof(*s));
    memset(used, 0, sizeof(used));
    for (worm = 0; worm < LIERO_WORMS; worm++)
        s->left[worm] = rnd(g, 100) >= 50;
    for (frame = 1; frame <= PLACE_FRAMES; frame++)
        if (rnd(g, BONUS_ODDS) == 0)
            make_bonus(g, used);
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        int x, y, tries = 0;
        do {
            x = (int)rnd(g, 494) + 5;
            y = (int)rnd(g, 340) + 5;
            while (in_set(g, LIERO_SET_SOLID, cell(g, x, y + 4)))
                y++;
        } while (!place_ok(g, x, y, ox[worm], oy[worm], s->x[worm ^ 1], s->y[worm ^ 1]) && ++tries < 100000);
        s->x[worm] = x;
        s->y[worm] = y;
    }
    memcpy(s->base, g->level, LIERO_LEVEL_CELLS);
    memset(view, 0, sizeof(view));
    memset(arrived, 0, sizeof(arrived));
    for (frame = 1; frame < 1000 && !(arrived[0] && arrived[1]); frame++) {
        if (rnd(g, BONUS_ODDS) == 0)
            make_bonus(g, used);
        for (worm = 0; worm < LIERO_WORMS; worm++) {
            int tx = clamp(s->x[worm] - 80, 346), ty = clamp(s->y[worm] - 80, 192), k;
            if (arrived[worm])
                continue;
            for (k = 0; k < 4; k++) {
                view[worm][0] += view[worm][0] < tx ? 1 : view[worm][0] > tx ? -1 : 0;
                view[worm][1] += view[worm][1] < ty ? 1 : view[worm][1] > ty ? -1 : 0;
            }
            if (tx - 5 < view[worm][0] && view[worm][0] < tx + 5 && ty - 5 < view[worm][1] && view[worm][1] < ty + 5) {
                arrived[worm] = 1;
                s->shown[worm] = frame + 1;
                liero_cut_hole(g, s->x[worm] - 7, s->y[worm] - 7, rnd(g, 2));
                if (g->settings.shadows)
                    shade_round(g, s->x[worm], s->y[worm]);
            }
        }
    }
    s->ready = 1;
}

static void put(unsigned char *pixels, int worm, int x, int y, unsigned char colour)
{
    if (x >= 0 && x < 158 && y >= 0 && y < 158)
        pixels[y * LIERO_WIDTH + 160 * worm + x] = colour;
}

/* How far a worm has fallen `t` frames after its hole shows: it stands still for 9 frames, and then drops the four cells
   to the hole's floor, the cells coming 9, 13, 16 and 23 frames in (the same for every worm in the references). */
static int fallen(int t)
{
    return t < 9 ? 0 : t < 13 ? 1 : t < 16 ? 2 : t < 23 ? 3 : 4;
}

/* A cell of the level as it is at `frame`: a worm's hole is in it from the frame the hole shows. */
static int level_at(const struct liero_game *g, int frame, int x, int y)
{
    const struct liero_settled *s = &g->settled;
    long i = (long)y * W + x;
    int worm;
    if (i < 0 || i >= LIERO_LEVEL_CELLS)
        return 0;
    for (worm = 0; worm < LIERO_WORMS; worm++)
        if (frame >= s->shown[worm] && abs(x - s->x[worm]) <= 10 && abs(y - s->y[worm]) <= 10)
            return g->level[i];
    return s->base[i];
}

/* A worm in a viewport (`view`) that starts at (vx, vy): its shadow, then it, then its aim. */
static void draw_worm(const struct liero_game *g, unsigned char *pixels, int view, int worm, int vx, int vy, int wy)
{
    const struct liero_settled *s = &g->settled;
    int sx = s->x[worm] - vx, sy = wy - vy, x, y, i, j;
    int left = s->left[worm] ? sx - 8 : sx - 7, top = sy - 5, aim = s->left[worm] ? sx - 16 : sx + 16;
    if (g->settings.shadows) /* the worm's shadow: a dark colour three down and to the left of a pixel of it is shaded */
        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++) {
                int tx = left + x - 3, ty = top + y + 3;
                if (g->sprites[SPRITE_WORM * 256 + y * 16 + (s->left[worm] ? 15 - x : x)] && tx >= 0 && tx < 158 && ty >= 0 &&
                    ty < 158) {
                    unsigned char *p = &pixels[ty * LIERO_WIDTH + 160 * view + tx];
                    if (*p >= 0xa0 && *p <= 0xa3)
                        *p = (unsigned char)(*p + 4);
                }
            }
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            unsigned char v = g->sprites[SPRITE_WORM * 256 + y * 16 + (s->left[worm] ? 15 - x : x)];
            if (!v)
                continue;
            put(pixels, view, left + x, top + y, (unsigned char)(worm && v >= 0x1e && v <= 0x26 ? v + 9 : v));
        }
    for (j = -1; j <= 1; j++) /* the aim shows to its own worm alone */
        for (i = -1; i <= 1; i++)
            if ((i || j) && view == worm)
                put(pixels, view, aim + i, sy - 1 + j, 0x7e);
}

/* The two viewports at `frame` frames after the worms were put (the first is 1): each walks four cells a frame to the
   place its worm will be at (80 up and to the left of it, but inside the level); the worm and its hole show once it is
   there, and the worm, then falling a little, drags the viewport with it. A worm shows in either viewport it is in. */
void liero_draw_settled(struct liero_game *g, unsigned char pixels[LIERO_PIXELS], unsigned long frame)
{
    const struct liero_settled *s = &g->settled;
    int worm, view, x, y, i, j, f = (int)frame, vx[LIERO_WORMS], vy[LIERO_WORMS], wy[LIERO_WORMS];
    if (!s->ready)
        return;
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        int ff;
        vx[worm] = vy[worm] = 0;
        wy[worm] = s->y[worm];
        for (ff = 1; ff <= f; ff++) {
            int tx, ty, k;
            if (ff >= s->shown[worm])
                wy[worm] = s->y[worm] + fallen(ff - s->shown[worm]);
            tx = clamp(s->x[worm] - 80, 346);
            ty = clamp(wy[worm] - 80, 192);
            for (k = 0; k < 4; k++) {
                vx[worm] += vx[worm] < tx ? 1 : vx[worm] > tx ? -1 : 0;
                vy[worm] += vy[worm] < ty ? 1 : vy[worm] > ty ? -1 : 0;
            }
        }
    }
    for (view = 0; view < LIERO_WORMS; view++) {
        for (y = 0; y < 158; y++)
            for (x = 0; x < 158; x++)
                pixels[y * LIERO_WIDTH + 160 * view + x] = (unsigned char)level_at(g, f, vx[view] + x, vy[view] + y);
        for (worm = 0; worm < LIERO_WORMS; worm++)
            if (f >= s->shown[worm])
                draw_worm(g, pixels, view, worm, vx[view], vy[view], wy[worm]);
    }
    for (j = 0; j < 35; j++) /* the map, from the level as it is now */
        for (i = 0; i < 51; i++)
            pixels[(162 + j) * LIERO_WIDTH + 134 + i] = (unsigned char)level_at(g, f, 5 + 10 * i, 5 + 10 * j);
    for (worm = 0; worm < LIERO_WORMS; worm++) /* and a dot for each worm once it shows, in its first colour */
        if (f >= s->shown[worm]) {
            int wy = s->y[worm] + fallen(f - s->shown[worm]);
            pixels[(162 + wy / 10) * LIERO_WIDTH + 134 + s->x[worm] / 10] = (unsigned char)(worm ? 0x85 : 0x81);
        }
}
