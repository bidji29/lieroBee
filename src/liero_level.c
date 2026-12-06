/* The random level behind the menu. The original makes it from the PC's clock: Pascal's Randomize puts the time of day
   (hours, minutes, seconds, hundredths) in the generator's seed, twice before the level is there: once when LIERO.CHR is
   loaded (LIERO.EXE at file offset 0xf30c: it draws the 16 x 16 textures that tunnels are filled with) and once when the
   level is made (0x12940, which calls 0x125f0). This file is those routines, ported from their disassembly. */

#include <stdint.h>
#include <string.h>

#include "liero_game.h"

#define W LIERO_LEVEL_W
#define H LIERO_LEVEL_H

/* Turbo Pascal's Random(n): the seed becomes seed * 0x08088405 + 1, and the result is the seed's share of n. */
static unsigned rnd(struct liero_game *g, unsigned n)
{
    g->seed = g->seed * 0x08088405u + 1u;
    return (unsigned)(((uint64_t)g->seed * n) >> 32);
}

/* The seed Randomize makes `ticks` clock ticks after DOS started. DOS's clock is the BIOS's tick counter, 18.2065 ticks
   a second from midnight, and the time of day is that counter times 0.054925494 seconds (to the hundredth). The
   charter's start_time is the clock when DOS started. Randomize keeps hours and minutes in the seed's low word,
   seconds and hundredths in its high word. */
static uint32_t clock_seed(long long start_time, unsigned ticks)
{
    uint64_t second_of_day = (uint64_t)(((start_time % 86400) + 86400) % 86400);
    uint64_t tick = second_of_day * 182065u / 10000u + ticks;
    uint64_t nanoseconds = tick * 54925494u; /* of the clock since midnight, times 1e9 */
    uint64_t seconds = nanoseconds / 1000000000u;
    uint64_t hundredths = (nanoseconds % 1000000000u) / 10000000u;
    uint32_t hour = (uint32_t)(seconds / 3600 % 24), minute = (uint32_t)(seconds % 3600 / 60);
    uint32_t second = (uint32_t)(seconds % 60);
    return (hour << 8 | minute) | (second << 8 | (uint32_t)hundredths) << 16;
}

/* Ticks from DOS's start to the two Randomize calls that matter (measured on the reference). */
#define TICKS_AT_LOAD 1
#define TICKS_AT_LEVEL 61

/* The sprites: LIERO.CHR holds them column by column, the original turns each around when it loads them. */
#define CHR_SPRITES_AT 10
#define SPRITE_DIRT_TEXTURE_A 73 /* two textures that the original draws at random: 0xa0 + Random(4), dark dirt */
#define SPRITE_DIRT_TEXTURE_B 74

static int load_sprites(struct liero_game *g)
{
    const unsigned char *chr = g->chr.data + CHR_SPRITES_AT;
    int s, x, y, p;
    if (g->chr.size < CHR_SPRITES_AT + LIERO_SPRITES * 256)
        return 0;
    for (s = 0; s < LIERO_SPRITES; s++)
        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++)
                g->sprites[s * 256 + x * 16 + y] = chr[s * 256 + y * 16 + x];
    g->seed = clock_seed(g->start_time, TICKS_AT_LOAD);
    /* The original draws six textures a pixel. These two are the third and the fourth draw of each six, and the clock's
       tick for this Randomize is the first after DOS started: both found by fitting the textures seen in the reference
       frames (the code's listing reads as if they were the first and the second), not by reading the code. */
    rnd(g, 4);
    rnd(g, 4);
    for (p = 0; p < 256; p++) {
        g->sprites[SPRITE_DIRT_TEXTURE_A * 256 + p] = (unsigned char)(0xa0 + rnd(g, 4));
        g->sprites[SPRITE_DIRT_TEXTURE_B * 256 + p] = (unsigned char)(0xa0 + rnd(g, 4));
        rnd(g, 4);
        rnd(g, 4);
        rnd(g, 4);
        rnd(g, 4);
    }
    return 1;
}

static int in_set(const struct liero_game *g, int set, unsigned char colour)
{
    return g->tables.sets[set][colour];
}

/* A cell, read as the original does with the level's rows one after the other: a column past the row's end is the next
   row's first, and what is outside the level (which the original reads from its heap) is 0. */
static unsigned char cell_at(const struct liero_game *g, long x, long y)
{
    long i = y * W + x;
    if (i < 0 || i >= LIERO_LEVEL_CELLS)
        return 0;
    return g->level[i];
}

/* LIERO.EXE 0x11d5d with mode 0: a 16 x 16 sprite put on the level, its zero pixels see-through. The original stops at
   the first row below the level. */
static void put_sprite(struct liero_game *g, int x, int y, const unsigned char *sprite)
{
    int row, col;
    for (row = 0; row < 16; row++) {
        int yy = y + row;
        if (yy > H - 1)
            return;
        if (yy < 0)
            continue;
        for (col = 0; col < 16; col++) {
            int xx = x + col;
            if (xx >= 0 && xx < W && sprite[row * 16 + col])
                g->level[yy * W + xx] = sprite[row * 16 + col];
        }
    }
}

/* LIERO.EXE 0x11a8a with mode 1: a tunnel. Where the mask says 6, dirt takes the texture (by the cell's place in the
   level); where it says 1, dirt becomes colour 1, and the second dirt becomes colour 2. */
static void cut_tunnel(struct liero_game *g, int x, int y, const unsigned char *mask, const unsigned char *texture)
{
    int row, col;
    for (row = 0; row < 16; row++) {
        int yy = y + row;
        if (yy >= H - 1)
            return;
        if (yy < 0)
            continue;
        for (col = 0; col < 16; col++) {
            int xx = x + col;
            unsigned char *cell;
            if (xx < 0 || xx >= W)
                continue;
            cell = &g->level[yy * W + xx];
            if (mask[row * 16 + col] == 6) {
                if (in_set(g, LIERO_SET_ANY_DIRT, *cell))
                    *cell = texture[(yy & 15) * 16 + (xx & 15)];
            } else if (mask[row * 16 + col] == 1) {
                if (in_set(g, LIERO_SET_DIRT, *cell))
                    *cell = 1;
                if (in_set(g, LIERO_SET_DIRT2, *cell))
                    *cell = 2;
            }
        }
    }
}

/* LIERO.EXE 0x124a4: whether a square of the level, `size` cells wide from (x, y) and one more, holds no rock. */
static int free_of_rock(struct liero_game *g, int x, int y, int size)
{
    int i, j;
    for (i = x; i <= x + size; i++)
        for (j = y; j <= y + size; j++) {
            if (in_set(g, LIERO_SET_ROCK, cell_at(g, i, j)) && j > -1 && j < H && i > -1 && i < W)
                return 0;
        }
    return 1;
}

/* LIERO.EXE 0x125f0: the ground. A smooth random field of dirt colours (each cell the mean of its upper and left
   neighbours and a random one), then blotches. */
static void make_ground(struct liero_game *g)
{
    int i, j, n, k, a, b;
    unsigned char *lv = g->level;
    lv[0] = (unsigned char)(rnd(g, 7) + 12);
    for (i = 1; i < H; i++)
        lv[i * W] = (unsigned char)((lv[(i - 1) * W] + rnd(g, 7) + 12) >> 1);
    for (j = 1; j < W; j++)
        lv[j] = (unsigned char)((lv[j - 1] + rnd(g, 7) + 12) >> 1);
    for (i = 1; i < H; i++)
        for (j = 1; j < W; j++) {
            unsigned r = rnd(g, 8) + 12;
            lv[i * W + j] = (unsigned char)((r + lv[i * W + j - 1] + lv[(i - 1) * W + j]) / 3);
        }
    n = (int)rnd(g, 100);
    for (k = 1; k <= n; k++) { /* darker or lighter patches: sprites 69..72, mixed into the 0xb0..0xb4 colours */
        int x = (int)rnd(g, W) - 8, y = (int)rnd(g, H) - 8;
        const unsigned char *s = g->sprites + (rnd(g, 4) + 0x45) * 256;
        for (a = 0; a < 16; a++)
            for (b = 0; b < 16; b++) {
                int xx = x + a, yy = y + b;
                unsigned char v = s[b * 16 + a];
                if (v > 0 && xx >= 0 && xx < W && yy >= 0 && yy < H) {
                    unsigned char c = lv[yy * W + xx];
                    lv[yy * W + xx] = (c >= 0xb0 && c <= 0xb4) ? (unsigned char)((v + c) >> 1) : v;
                }
            }
    }
    n = (int)rnd(g, 15);
    for (k = 1; k <= n; k++) { /* stones: sprites 56..59 */
        int x = (int)rnd(g, W) - 8, y = (int)rnd(g, H) - 8;
        put_sprite(g, x, y, g->sprites + (rnd(g, 4) + 0x38) * 256);
    }
}

/* The shading the original gives the finished level (LIERO.EXE 0x12c38). */
static void shade_edges(struct liero_game *g)
{
    int x, y;
    for (x = 0; x <= 500; x++)
        for (y = 3; y <= H - 1; y++) {
            unsigned char *c = &g->level[y * W + x];
            if (g->settings.shadows && in_set(g, LIERO_SET_DARK, *c) &&
                in_set(g, LIERO_SET_DIGGABLE, cell_at(g, x + 3, y - 3)))
                *c = (unsigned char)(*c + 4);
            if (*c >= 0xc && *c <= 0x12 && in_set(g, LIERO_SET_ROCK, cell_at(g, x + 3, y - 3))) {
                *c = (unsigned char)(*c - 2);
                if (*c < 0xc)
                    *c = 0xc;
            }
        }
}

/* LIERO.EXE 0x12940: the level. */
void liero_make_level(struct liero_game *g)
{
    const struct liero_tables *t = &g->tables;
    int k, n;
    memset(g->level, 0, sizeof(g->level));
    if (!load_sprites(g))
        return;
    g->seed = clock_seed(g->start_time, TICKS_AT_LEVEL);
    make_ground(g);
    n = (int)rnd(g, 50) + 5;
    for (k = 1; k <= n; k++) { /* tunnels: short chains of tunnel sprites along a random direction */
        int x = (int)rnd(g, W) - 8, y = (int)rnd(g, H) - 8;
        int dx = (int)rnd(g, 11) - 5, dy = (int)rnd(g, 5) - 2;
        int reps = (int)rnd(g, 12), a;
        for (a = 0; a <= reps; a++) {
            int links = (int)rnd(g, 5), m;
            for (m = 0; m <= links; m++) {
                int which;
                x += dx;
                y += dy;
                which = (int)rnd(g, t->tunnel_textures);
                cut_tunnel(g, x, y, g->sprites + t->tunnel_mask * 256, g->sprites + (t->tunnel_texture + which) * 256);
            }
            x -= links * dx;
            y -= links * dy;
            x += (int)rnd(g, 7) - 3;
            y += (int)rnd(g, 15) - 7;
        }
    }
    n = (int)rnd(g, 15) + 5;
    for (k = 1; k <= n; k++) { /* rock blocks: four sprites, where there is no rock yet */
        int x, y, which;
        do {
            x = (int)rnd(g, W) - 16;
            y = (int)rnd(g, H) - 16;
            if (rnd(g, 4) == 0)
                y = H - 1 - (int)rnd(g, 20);
        } while (!free_of_rock(g, x, y, 0x20));
        which = (int)rnd(g, 3);
        put_sprite(g, x, y, g->sprites + t->blocks[which][0] * 256);
        put_sprite(g, x + 16, y, g->sprites + t->blocks[which][1] * 256);
        put_sprite(g, x, y + 16, g->sprites + t->blocks[which][2] * 256);
        put_sprite(g, x + 16, y + 16, g->sprites + t->blocks[which][3] * 256);
    }
    n = (int)rnd(g, 25) + 5;
    for (k = 1; k <= n; k++) { /* single rocks: sprites 3..8 */
        int x, y;
        do {
            x = (int)rnd(g, W) - 8;
            y = (int)rnd(g, H) - 8;
            if (rnd(g, 5) == 0)
                y = H - 1 - (int)rnd(g, 13);
        } while (!free_of_rock(g, x, y, 15));
        put_sprite(g, x, y, g->sprites + (rnd(g, 6) + 3) * 256);
    }
    shade_edges(g);
}
