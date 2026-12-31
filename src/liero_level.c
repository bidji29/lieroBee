/* The random level behind the menu. The original makes it from the PC's clock: Pascal's Randomize puts the time of day
   (hours, minutes, seconds, hundredths) in the generator's seed, twice before the level is there: once when LIERO.CHR is
   loaded (LIERO.EXE at file offset 0xf30c: it draws the 16 x 16 textures that tunnels are filled with) and once when the
   level is made (0x12940, which calls 0x125f0). This file is those routines, ported from their disassembly. */

#include <stdint.h>
#include <string.h>

#include "liero_game.h"

#define W LIERO_LEVEL_W
#define H LIERO_LEVEL_H
#define EV(g, event) ((g)->events[event]++)

/* Turbo Pascal's Random(n): the seed becomes seed * 0x08088405 + 1, and the result is the seed's share of n. */
static unsigned rnd(struct liero_game *g, unsigned n)
{
    g->seed = g->seed * 0x08088405u + 1u;
    return (unsigned)(((uint64_t)g->seed * n) >> 32);
}

/* The seed Randomize makes `ticks` clock ticks after DOS started. The PC's clock is the BIOS's tick counter: DOS starts
   it at the time of day times 1193182 / 65536 (the timer's rate, 18.2065 ticks a second), and counts it up every
   65536 / 1193182 s of the machine's life. A program reads the time of day by INT 21h, which turns the tick count back into
   hours, minutes, seconds and hundredths by 65536 / 1193180 s a tick (a slightly longer tick: the time read is later than
   the time set, by 1 s in a million). The charter's start_time is the clock when DOS started. Randomize keeps hours and
   minutes in the seed's low word, seconds and hundredths in its high word. All found on the sixteen public clocks and the
   four older ones: the seeds of both Randomize calls of every script follow from it (their level and textures match). */
static uint64_t start_tick(long long start_time)
{
    uint64_t second_of_day = (uint64_t)(((start_time % 86400) + 86400) % 86400);
    return second_of_day * 1193182u / 65536u;
}

static uint32_t clock_seed(long long start_time, unsigned ticks)
{
    uint64_t tick = start_tick(start_time) + ticks;
    uint64_t centis = tick * 6553600u / 1193180u;
    uint32_t hour = (uint32_t)(centis / 360000 % 24), minute = (uint32_t)(centis / 6000 % 60);
    uint32_t second = (uint32_t)(centis / 100 % 60), hundredths = (uint32_t)(centis % 100);
    return (hour << 8 | minute) | (second << 8 | hundredths) << 16;
}

/* The DOS machine runs 40000 instructions a millisecond and draws a step (a frame) every 14.268 ms, 570,720
   instructions; a tick lasts 65536/1193182 s. LIERO.CHR is loaded in the first tick. The level routine starts a little
   before the first frame the program shows (the 237th of the machine's life: a script's step 1): its Randomize is then 60
   ticks and LEVEL_PHASE of a tick in, and the tick count it reads is that of the 60th. The phase is measured, not worked
   out: the level's end is a Randomize too (see shake_views), so what the original draws at random after it, the shake of
   the viewports and then the worms' places, tells the tick each level ended on. Two levels end close to a tick's start
   and bound the phase from below: clock-game-4's places are those of the 76th tick, which needs 0.3633 at least, and
   clock-death-5's too (of the 40 ticks on each side no other gives both its worms' places), which needs 0.3738. From
   above the public scripts allow up to 0.439 (menu-keys, still on the 73rd). An earlier estimate from the black screen's
   time (BLACK_AFTER) put the start no later than 0.372: clock-death-5 passes it by 0.002 of a tick, 0.1 ms, which is
   not explained (the timer's interrupts, IRQ_INSTRUCTIONS, make 0.0002 of it). So the value is taken a little above the
   lower bound, as near that estimate as the clocks let it be. */
#define INSTRUCTIONS_A_MS 40000.0
#define STEP_INSTRUCTIONS 570720.0
#define STEP_MS (STEP_INSTRUCTIONS / INSTRUCTIONS_A_MS)
#define TICK_MS (65536000.0 / 1193182.0)
#define TICKS_AT_LOAD 0
#define LEVEL_PHASE 0.376
#define LEVEL_BEGINS_MS ((60.0 + LEVEL_PHASE) * TICK_MS)
#define TICKS_AT_LEVEL ((unsigned)(LEVEL_BEGINS_MS / TICK_MS))

/* The sprites: LIERO.CHR holds them column by column, the original turns each around when it loads them. */
#define CHR_SPRITES_AT 10
#define SPRITE_DIRT_TEXTURE_A 73 /* two textures that the original draws at random: 0xa0 + Random(4), dark dirt */
#define SPRITE_DIRT_TEXTURE_B 74

/* A worm that LIERO.DAT gives no name takes a line of NAMES.DAT: line number Random(the number of lines), the first
   line being number 0, cut to 20 letters. */
static void pick_names(struct liero_game *g)
{
    const unsigned char *d = g->names_file.data;
    size_t size = g->names_file.size, i;
    unsigned lines = 0;
    int w;
    for (i = 0; i < size; i++)
        if (d[i] == '\n')
            lines++;
    if (size && d[size - 1] != '\n')
        lines++;
    for (w = 0; w < LIERO_WORMS; w++) {
        unsigned n;
        memset(g->names[w], 0, sizeof(g->names[w]));
        if (g->settings.name[w][0]) {
            memcpy(g->names[w], g->settings.name[w] + 1, g->settings.name[w][0]);
            continue;
        }
        if (!lines)
            continue;
        n = rnd(g, lines);
        for (i = 0; i < size && n; i++)
            if (d[i] == '\n')
                n--;
        for (n = 0; i < size && d[i] != '\r' && d[i] != '\n' && n < 20; i++, n++)
            g->names[w][n] = d[i];
    }
}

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
    /* The first two draws after this Randomize are the worms' names (LIERO.EXE 0xbf86, called at 0xf3d3 for a worm
       whose name LIERO.DAT leaves empty). After them the original draws six numbers a pixel of the two dark textures,
       of which the first two are used. */
    pick_names(g);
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
    EV(g, LIERO_EV_PS_CALL);
    for (row = 0; row < 16; row++) {
        int yy = y + row;
        if (yy > H - 1) {
            EV(g, LIERO_EV_PS_EXIT);
            return;
        }
        if (yy < 0) {
            EV(g, LIERO_EV_PS_ROWSKIP);
            continue;
        }
        EV(g, LIERO_EV_PS_ROW);
        for (col = 0; col < 16; col++) {
            int xx = x + col;
            if (xx < 0)
                EV(g, LIERO_EV_PS_XLO);
            else if (xx >= W)
                EV(g, LIERO_EV_PS_XHI);
            else if (!sprite[row * 16 + col])
                EV(g, LIERO_EV_PS_ZERO);
            else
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
        if (yy >= H - 1) {
            EV(g, LIERO_EV_CT_EXIT);
            return;
        }
        if (yy < 0) {
            EV(g, LIERO_EV_CT_ROWSKIP);
            continue;
        }
        EV(g, LIERO_EV_CT_ROW);
        for (col = 0; col < 16; col++) {
            int xx = x + col;
            unsigned char *cell;
            if (xx < 0) {
                EV(g, LIERO_EV_CT_XLO);
                continue;
            }
            if (xx >= W) {
                EV(g, LIERO_EV_CT_XHI);
                continue;
            }
            cell = &g->level[yy * W + xx];
            if (mask[row * 16 + col] == 6) {
                if (in_set(g, LIERO_SET_ANY_DIRT, *cell)) {
                    EV(g, LIERO_EV_CT_6HIT);
                    *cell = texture[(yy & 15) * 16 + (xx & 15)];
                } else {
                    EV(g, LIERO_EV_CT_6MISS);
                }
            } else if (mask[row * 16 + col] == 1) {
                if (in_set(g, LIERO_SET_DIRT, *cell)) {
                    EV(g, LIERO_EV_CT_1A);
                    *cell = 1;
                }
                if (in_set(g, LIERO_SET_DIRT2, *cell)) {
                    EV(g, LIERO_EV_CT_1B);
                    *cell = 2;
                }
            } else {
                EV(g, LIERO_EV_CT_M0);
            }
        }
    }
}

/* The hole the game cuts for a worm (LIERO.EXE 0x4a62): the tunnel sprite at (x, y) with the tunnel texture `texture`. */
void liero_cut_hole(struct liero_game *g, int x, int y, unsigned texture)
{
    const struct liero_tables *t = &g->tables;
    cut_tunnel(g, x, y, g->sprites + t->tunnel_mask * 256, g->sprites + (t->tunnel_texture + texture % t->tunnel_textures) * 256);
}

/* What the search below reads at (x, y). The original finds a row through its table of far pointers, one a row, and adds
   the column to the pointer's offset, which is small. So a column past the right side is the next row's, but one further
   left than the offset goes round the 64 KiB segment and is read 65,536 cells on, not on the row before: clock-arms-1's
   step 60 shows it. The offsets, 0 or 8, are inferred (rows one after the other from a paragraph's start, as ROW_MINUS_3
   in liero_settle.c has it): no frame tells them from other small ones. For a row above or below the level the words
   round the table are taken for its pointer, as in the game's own reads (liero_cell): the rows below take the level's
   first cells, so they mostly land in LIERO.EXE's code, where one byte in some tens reads as rock. Such a rock stops
   nothing, but it takes instructions: 120 to 2,600 in all by clock. What lies past the level's end is taken to hold no
   rock. */
static int searched(const struct liero_game *g, int x, int y)
{
    long at = (long)y * W + x;
    if (y < 0 || y >= H)
        return liero_cell(g, x, y);
    if (x + (int)((long)y * W & 15) < 0)
        at += 65536;
    return cell_at(g, at, 0);
}

/* LIERO.EXE 0x124a4: whether a square of the level, `size` cells wide from (x, y) and one more, holds no rock. A rock
   read outside the level is passed over, but it takes instructions. */
static int free_of_rock(struct liero_game *g, int x, int y, int size)
{
    int i, j;
    EV(g, LIERO_EV_FR_CALL);
    for (i = x; i <= x + size; i++) {
        EV(g, LIERO_EV_FR_COL);
        for (j = y; j <= y + size; j++) {
            EV(g, LIERO_EV_FR_CELL);
            if (!in_set(g, LIERO_SET_ROCK, searched(g, i, j)))
                continue;
            EV(g, LIERO_EV_FR_IN);
            if (j <= -1)
                EV(g, LIERO_EV_FR_JLO);
            else if (j >= H)
                EV(g, LIERO_EV_FR_JHI);
            else if (i <= -1)
                EV(g, LIERO_EV_FR_ILO);
            else if (i >= W)
                EV(g, LIERO_EV_FR_IHI);
            else {
                EV(g, LIERO_EV_FR_FAIL);
                return 0;
            }
        }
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
        EV(g, LIERO_EV_A_STAMP);
        for (a = 0; a < 16; a++)
            for (b = 0; b < 16; b++) {
                int xx = x + a, yy = y + b;
                unsigned char v = s[b * 16 + a];
                if (v == 0) {
                    EV(g, LIERO_EV_A_Z);
                } else if (xx < 0) {
                    EV(g, LIERO_EV_A_XLO);
                } else if (xx >= W) {
                    EV(g, LIERO_EV_A_XHI);
                } else if (yy < 0) {
                    EV(g, LIERO_EV_A_YLO);
                } else if (yy >= H) {
                    EV(g, LIERO_EV_A_YHI);
                } else {
                    unsigned char c = lv[yy * W + xx];
                    if (c >= 0xb0 && c <= 0xb4) {
                        EV(g, LIERO_EV_A_MIX);
                        lv[yy * W + xx] = (unsigned char)((v + c) >> 1);
                    } else {
                        lv[yy * W + xx] = v;
                    }
                }
            }
    }
    n = (int)rnd(g, 15);
    for (k = 1; k <= n; k++) { /* stones: sprites 56..59 */
        int x = (int)rnd(g, W) - 8, y = (int)rnd(g, H) - 8;
        EV(g, LIERO_EV_STONE);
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
            if (g->settings.shadows && in_set(g, LIERO_SET_DARK, *c)) {
                if (in_set(g, LIERO_SET_DIGGABLE, cell_at(g, x + 3, y - 3))) {
                    EV(g, LIERO_EV_SH_DDIG);
                    *c = (unsigned char)(*c + 4);
                } else {
                    EV(g, LIERO_EV_SH_DNODIG);
                }
            }
            if (*c > 0x12) {
                EV(g, LIERO_EV_SH_HIGH);
            } else if (*c >= 0xc) {
                if (in_set(g, LIERO_SET_ROCK, cell_at(g, x + 3, y - 3))) {
                    *c = (unsigned char)(*c - 2);
                    if (*c < 0xc) {
                        EV(g, LIERO_EV_SH_CLAMP);
                        *c = 0xc;
                    } else {
                        EV(g, LIERO_EV_SH_MIDIN);
                    }
                } else {
                    EV(g, LIERO_EV_SH_MIDNOT);
                }
            }
        }
}

/* How long the original takes to make the level, in instructions (LIERO.EXE 0x12940 and what it calls). The routines
   were run in an interpreter outside this program, counting how often each instruction runs, and each such count is a
   whole sum of the events above (the counts in g->events): so the total is one too, each event with its price in
   instructions (a price may be negative or take another event's share, since the events nest). Two loops the original
   may skip altogether (the patches and the stones, when none is drawn) are added apart. The total is the interpreter's
   own on the 36 clocks first compared, the levels the same too, with zeros wherever the search for a rock-free place
   reads outside the level. With the machine's memory laid out there as liero_cell has it (see searched), an interpreter
   run on all 68 scripts makes every level the same; its total is then this one less 19 on every clock where both find
   as many such rocks. Interrupts of the timer are not counted. */
static const int event_cost[LIERO_EV_COUNT] = {
    17347, -50, -46, -42, -38, -34, 20,                             /* patches */
    65, 573, 11, 8, -27, -25, -15,                                  /* sprites put on the level */
    67, -121, 124, 39, 0, 0, 124, 39, 0,                            /* stones, rock blocks, single rocks */
    193, 125, 73, 1260, 12, 7, -68, -66, -55, -29, -11, 8, 8,       /* tunnels */
    0, 11, 32, 8, -6, -4, -2, 0, 0,                                 /* the search for rock-free places */
    31, 39, 1, 32, 49, 57};                                         /* shading */

static double level_work(const struct liero_game *g)
{
    long work = 21216268;
    unsigned long patches = g->events[LIERO_EV_A_STAMP], stones = g->events[LIERO_EV_STONE];
    int i;
    for (i = 0; i < LIERO_EV_COUNT; i++)
        work += (long)event_cost[i] * (long)g->events[i];
    work += patches ? 2 * (long)patches : 1;
    work += stones ? (long)stones + 1 : 0;
    return (double)work;
}

/* A number of steps rounded up, one at least. */
static unsigned long ceil_steps(double steps)
{
    unsigned long whole;
    if (steps < 1.0)
        return 1;
    whole = (unsigned long)steps;
    return (double)whole < steps ? whole + 1 : whole;
}

/* When the screen shows what, as the level takes `work` instructions (w steps). The screen stays as it was until the
   level is done: then the worms are made and the menu begins by writing the palette black (LIERO.EXE 0xe741 calls the
   fade 0x1147a with brightness 0), one colour after the other, colour 0 first. A pass of its loop is 67 instructions, of
   which four write a port; the DOS machine of the references charges a port write 29 instructions more (40000 / 1365,
   known from DOSBox 0.74 itself, not from this project's files), so a colour takes COLOUR_INSTRUCTIONS and all 256 take
   0.082 of a step. The write begins w less BLACK_AFTER steps after step 1; the first frame it reaches is the one after
   that many steps rounded up, and it shows black the colours written by then: nearly always all of them, now and then
   the first ones only, the rest still those of the first screen (clock-idle-9's step 65: 213 colours).
   BLACK_AFTER is measured on the references, not worked out from LIERO.EXE. The public scripts with a whole black palette
   allow it within [4.658, 4.718), and the half-written frames fix it to less than one colour (0.00032 of a step). With
   the timer's interrupts, below, and the rocks the search reads above and below the level counted in the work, five of
   the six known agree on [4.70760, 4.70764): clock-idle-9's step 65 (213 colours), clock-arms-1's step 60 (33),
   clock-chaingun-1's step 58 (243), clock-chaingun-2's step 52 (4) and clock-death-3's step 61 (166). The sixth,
   clock-rockets-4's step 62 (95 colours), asks 4.70768 at least and is drawn one colour short, so on another clock the
   number of colours may be off by one too. (Not counted, and a guess at the reason: the wait for the retrace before the
   level is made, 0x11755, looks at the port once in some 42 instructions, so the level may start that much later on one
   clock than on another.) */
#define BLACK_AFTER 4.70762
#define COLOUR_INSTRUCTIONS (67.0 + 4.0 * 29.0)

/* When the first picture comes (the viewports, the palette still black), counted from the black palette's write and not
   from the level, so that the two move together. LIERO.EXE writes the palette, draws the whole menu in its buffer, waits
   for the vertical retrace (0xedbf) and only then copies the picture to the screen, so it is seen in the frame after the
   one whose retrace it waited for. From the write's begin to that wait an interpreter run on all 68 public clocks counts
   173,253 instructions, 8 more or fewer: neither the level nor the names change it. The palette a frame shows is the one
   there when its last line has been drawn, line 400 of the 449 of this mode; the retrace starts at line 412 (the VGA's
   own numbers for mode 13h, not from this project's files), which leaves the drawing RETRACE_AFTER of a step more.
   Together the picture comes 1.27684 steps after the write begins, rounded up. That is derived, not fitted, and the
   references agree: all the public clocks allow [1.27453, 1.27741], below by clock-cycle-4, above by clock-rockets-5. So
   the black screen stays one step or two by where the write begins within a step. */
#define PICTURE_INSTRUCTIONS 173253.0
#define RETRACE_AFTER (12.0 / 449.0)
#define PICTURE_AFTER_BLACK (1.0 + PICTURE_INSTRUCTIONS / STEP_INSTRUCTIONS - RETRACE_AFTER)

/* The timer's interrupts, which the level's work above leaves out: DOS's clock interrupts the level 18.2 times a second
   (TICK_MS), and each takes the machine some instructions of its own (the BIOS's handler, the end-of-interrupt written to
   a port at 29, the return), so the black palette's write begins that much later for every tick the level lasted, which
   is 13 to 16 of them on the references. That cost is DOS's, not LIERO.EXE's, so the references' frames bound it: the
   five half-written frames named above agree for IRQ_INSTRUCTIONS from 0 to about 40 (BLACK_AFTER then from 4.7071 to
   4.7081, rising with it), and the middle of that is taken, 20 (BLACK_AFTER 4.70762 goes with it). */
#define IRQ_INSTRUCTIONS 20.0

/* The level routine ends with a Randomize of its own (LIERO.EXE 0x12d76), so what the game draws at random next
   (a worm's direction, then the shake of each worm's view, 0x75d6) depends on the clock when the level is done: the
   tick count of DOS's start, plus the ticks of the machine's life by then (LEVEL_BEGINS_MS and what the level takes). The
   tick it falls on is told by every script's viewports and, once the game begins, by its worms' places: LEVEL_PHASE above
   is within what they all allow. */

/* A view starts at the worm's own place less 80 in the original, which moves it by four cells at most towards it: it is
   still where it started, but the shake of a new game (a worm's `shake` is 2 before the first one) moved it by
   Random(4) - 2 cells in y then in x, a view never being left of the level (0x75d6). */
static void shake_views(struct liero_game *g, double work)
{
    unsigned ticks = (unsigned)((LEVEL_BEGINS_MS + work / INSTRUCTIONS_A_MS) / TICK_MS);
    int worm;
    g->seed = clock_seed(g->start_time, ticks);
    rnd(g, 100); /* the worms' directions */
    rnd(g, 100);
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        int y = (int)rnd(g, 4) - 2, x = (int)rnd(g, 4) - 2;
        g->view[worm][0] = x < 0 ? 0 : x;
        g->view[worm][1] = y < 0 ? 0 : y;
    }
}

/* The game's first pass over the level when NEW GAME is chosen (LIERO.EXE 0xb6cd), shading again, takes the screen's time
   before the weapon screen: 5,391,765 instructions and 31 more for each of the cells (x 0..500, y 3..349) of the dark
   colours, which it looks at twice. (Found by running it in an interpreter on six clocks: all six totals are that.)
   The palette goes black ZERO_AFTER steps before it is done, rounded up, counted from the end of the menu's fade-out:
   measured on the references (the clocks allow ZERO_AFTER within [0.7545, 0.7922)).

   The weapon screen's picture is what the original then draws (0xbdd9, 0xaa0a), and it is seen a step later than a palette
   written at the same moment: a frame's pixels are read while it is scanned out, before its palette is taken. So the
   picture comes at the black palette's time, plus the drawing, plus a step, rounded up. The drawing, counted by hand from
   LIERO.EXE in instructions, to about 5,000: the weapons chosen (2,100); the game's own frame drawn into the buffer
   (0x75d6, 82,000: the buffer cleared 16,000, the two views copied 27,200, the two worms' status 18,000, the walk over
   700 and twice 600 objects, none live, 19,000); the views copied to the screen (12,500); the title and "Level: Random"
   with the title's bar (16,500); and each worm's name (name_cost: random, so it differs by clock). With ZERO_AFTER the
   references allow 116,000 to 128,000 for the drawing. */
#define SHADE_PASS_BASE 5391765.0
#define SHADE_PASS_DARK 31.0
#define ZERO_AFTER 0.757
#define WEAPONS_DRAW 113100.0

/* What a worm's name costs the weapon screen, in instructions, as a line of its lists does (liero_weapons.c): its width
   taken (0x120a3), the bar behind it (0x11118) and each letter drawn (0x11779). */
static double name_cost(const struct liero_game *g, const unsigned char *name)
{
    long cost = 29 + 36 + 29 + 7 * 3; /* the three calls, the width being 3 more than the letters' */
    int i, p;
    for (i = 0; i < LIERO_NAME_MAX && name[i]; i++) {
        const unsigned char *letter = g->ds + LIERO_DS_FONT + 64 * ((name[i] - 2) & 255);
        cost += 19 + 444 + 7 * letter[63];
        for (p = 0; p < 7 * 8; p++)
            cost += letter[p] != 0;
    }
    return (double)cost;
}

static void weapons_timing(struct liero_game *g)
{
    double pass = SHADE_PASS_BASE, black, draw = WEAPONS_DRAW;
    int x, y, worm;
    for (y = 3; y < H; y++)
        for (x = 0; x <= 500; x++)
            if (in_set(g, LIERO_SET_DARK, g->level[y * W + x]))
                pass += SHADE_PASS_DARK;
    for (worm = 0; worm < LIERO_WORMS; worm++)
        draw += name_cost(g, g->names[worm]);
    black = pass / STEP_INSTRUCTIONS - ZERO_AFTER;
    g->weapons_zero = ceil_steps(black);
    g->weapons_picture = ceil_steps(black + draw / STEP_INSTRUCTIONS) + 1;
}

static void level_timing(struct liero_game *g)
{
    double work = level_work(g), steps = work / STEP_INSTRUCTIONS, written;
    unsigned long picture;
    weapons_timing(g);
    double begins = steps - BLACK_AFTER; /* the write begins this many steps after the level, the interrupts not counted */
    long ticks = (long)((LEVEL_BEGINS_MS + begins * STEP_MS) / TICK_MS) - (long)TICKS_AT_LEVEL;
    begins += (double)ticks * IRQ_INSTRUCTIONS / STEP_INSTRUCTIONS;
    g->black_steps = ceil_steps(begins);
    written = ((double)g->black_steps - begins) * STEP_INSTRUCTIONS / COLOUR_INSTRUCTIONS + 1.0;
    g->black_written = written < 256.0 ? (unsigned)written : 256u;
    picture = ceil_steps(begins + PICTURE_AFTER_BLACK);
    /* the menu's picture and fade come this many steps after the black palette's first one */
    g->menu_lag = picture > g->black_steps + 1 ? picture - g->black_steps - 1 : 0;
    shake_views(g, work);
}

/* LIERO.EXE 0x12940: the level. */
void liero_make_level(struct liero_game *g)
{
    const struct liero_tables *t = &g->tables;
    int k, n;
    memset(g->level, 0, sizeof(g->level));
    memset(g->events, 0, sizeof(g->events));
    if (!load_sprites(g))
        return;
    g->seed = clock_seed(g->start_time, TICKS_AT_LEVEL);
    make_ground(g);
    n = (int)rnd(g, 50) + 5;
    for (k = 1; k <= n; k++) { /* tunnels: short chains of tunnel sprites along a random direction */
        int x = (int)rnd(g, W) - 8, y = (int)rnd(g, H) - 8;
        int dx = (int)rnd(g, 11) - 5, dy = (int)rnd(g, 5) - 2;
        int reps = (int)rnd(g, 12), a;
        EV(g, LIERO_EV_TUN_OUTER);
        for (a = 0; a <= reps; a++) {
            int links = (int)rnd(g, 5), m;
            EV(g, LIERO_EV_TUN_REP);
            for (m = 0; m <= links; m++) {
                int which;
                EV(g, LIERO_EV_TUN_LINK);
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
        EV(g, LIERO_EV_BLK_OUTER);
        do {
            EV(g, LIERO_EV_BLK_ATT);
            x = (int)rnd(g, W) - 16;
            y = (int)rnd(g, H) - 16;
            if (rnd(g, 4) == 0) {
                EV(g, LIERO_EV_BLK_ATTY);
                y = H - 1 - (int)rnd(g, 20);
            }
        } while (!free_of_rock(g, x, y, 0x20));
        EV(g, LIERO_EV_BLK_PLACE);
        which = (int)rnd(g, 3);
        put_sprite(g, x, y, g->sprites + t->blocks[which][0] * 256);
        put_sprite(g, x + 16, y, g->sprites + t->blocks[which][1] * 256);
        put_sprite(g, x, y + 16, g->sprites + t->blocks[which][2] * 256);
        put_sprite(g, x + 16, y + 16, g->sprites + t->blocks[which][3] * 256);
    }
    n = (int)rnd(g, 25) + 5;
    for (k = 1; k <= n; k++) { /* single rocks: sprites 3..8 */
        int x, y;
        EV(g, LIERO_EV_ROCK_OUTER);
        do {
            EV(g, LIERO_EV_ROCK_ATT);
            x = (int)rnd(g, W) - 8;
            y = (int)rnd(g, H) - 8;
            if (rnd(g, 5) == 0) {
                EV(g, LIERO_EV_ROCK_ATTY);
                y = H - 1 - (int)rnd(g, 13);
            }
        } while (!free_of_rock(g, x, y, 15));
        EV(g, LIERO_EV_ROCK_PLACE);
        put_sprite(g, x, y, g->sprites + (rnd(g, 6) + 3) * 256);
    }
    shade_edges(g);
    level_timing(g);
}
