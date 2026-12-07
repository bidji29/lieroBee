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
#define WORM_GRAVITY 1500 /* added to a falling worm's speed each frame, in 65536ths of a cell */
#define FALL_FRAMES 200   /* by then a worm in its hole has long landed */
#define ABOVE_GROUND 12      /* a dirt colour, for the vectors' bytes that read as dirt (see memory) */
#define IMAGE_SEGMENT 0x1a1  /* where DOS loads LIERO.EXE's image: chosen, not derived (see memory) */
#define BONUS_GRAVITY 1500   /* added to a bonus's speed each frame it is over open air, in 65536ths of a cell (0x72bf) */
#define BONUS_FRAMES 600     /* by then a bonus lies still */
#define SMALL_PICTURES 28174 /* where LIERO.CHR's 7 x 7 pictures start, worked back, not read from the loader: the box is
                                found at 33074, and LIERO.EXE's table gives it number 100 */
#define DS_BONUS_PICTURE 0x135d  /* in LIERO.EXE's data segment, a byte for each kind of bonus: its small picture */
#define APPEARING 8              /* the kind of animated object made where a bonus appears (0x233e) */
#define DS_OBJECT_DELAY 0x13ad   /* for each kind of animated object: the frames a picture stays, less one, */
#define DS_OBJECT_PICTURE 0x13bb /* its first 16 x 16 sprite, */
#define DS_OBJECT_LAST 0x13c9    /* and how many follow it */
#define ROW_MINUS_3 64124    /* the level's cell whose four bytes are row -3's far pointer */

static unsigned rnd(struct liero_game *g, unsigned n)
{
    g->seed = g->seed * 0x08088405u + 1u;
    return (unsigned)(((uint64_t)g->seed * n) >> 32);
}

static unsigned word_at(const unsigned char *p)
{
    return (unsigned)(p[0] | p[1] << 8);
}

/* A byte of the machine's memory below the heap, where the rows above the level land. Only part of this is known:
   - the first kilobyte, the table of vectors: that its first two bytes of every four read as dirt is read off the
     references' shadows (three clocks). The 0 and 0xf0 given for the other two are an assumption (a vector into the
     BIOS's segment F000), which no reference tells apart from 0;
   - then LIERO.EXE as DOS loaded it, its segment words moved there. IMAGE_SEGMENT is NOT derived: it rests on one
     clock (clock-game-9, 21 cells, one of them shaded), which 26 of the 4244 segments tried fit; 0x1a1 is the one of
     them nearest where DOSBox usually loads a program;
   - anything else reads as 0, which is not known either. */
static int memory(const struct liero_game *g, long address)
{
    const unsigned char *exe = g->exe.data;
    long header, at, i, relocations, table;
    int byte;
    if (address < 0x400)
        return (address & 3) < 2 ? ABOVE_GROUND : (address & 3) == 3 ? 0xf0 : 0;
    header = (long)word_at(exe + 8) * 16;
    at = address - IMAGE_SEGMENT * 16L;
    if (at < 0 || header + at >= (long)g->exe.size)
        return 0;
    byte = exe[header + at];
    relocations = word_at(exe + 6);
    table = word_at(exe + 0x18);
    for (i = 0; i < relocations && table + 4 * i + 4 <= (long)g->exe.size; i++) {
        long r = (long)word_at(exe + table + 4 * i + 2) * 16 + word_at(exe + table + 4 * i);
        if ((at == r || at == r + 1) && header + r + 1 < (long)g->exe.size) {
            unsigned moved = word_at(exe + header + r) + IMAGE_SEGMENT;
            byte = at == r ? moved & 255 : (moved >> 8) & 255;
        }
    }
    return byte;
}

/* A cell as the original reads it: rows one after the other, and outside the level 0, but for the three rows above its
   top. Liero finds a row through a table of far pointers (allocated just before the rows: LIERO.EXE 0x10190), and
   neither its shading (0x4ab1) nor its test of a bonus's place (0x20d1) checks the row, so above row 0 the words before
   the table are taken for pointers. What follows is inferred, from rows -2 and -1 reading alike at every clock: the
   table starts 8 bytes into its paragraph, so those two rows take the end of the block allocated before it, zeros, and
   read memory from address 0; row -3 then wraps round the segment, 65,524 bytes past the table's start, which is a
   cell of the level itself (row 127, column 116), and reads wherever those four cells point. */
static int cell(const struct liero_game *g, long x, long y)
{
    long i = y * W + x;
    if (y == -1 || y == -2)
        return memory(g, x & 0xffff);
    if (y == -3) {
        const unsigned char *p = g->level + ROW_MINUS_3;
        return memory(g, (word_at(p + 2) * 16L + ((word_at(p) + x) & 0xffff)) & 0xfffffL);
    }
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
static void make_bonus(struct liero_game *g, unsigned char used[SLOTS], int at)
{
    struct liero_settled *s = &g->settled;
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
    if (s->bonuses < LIERO_BONUSES) {
        struct liero_bonus *b = &s->bonus[s->bonuses++];
        b->x = x;
        b->y = y;
        b->kind = type;
        b->at = at;
    }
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
            make_bonus(g, used, frame - 1);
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
            make_bonus(g, used, LIERO_SETTLES_AT + frame);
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

/* How far a worm has fallen `t` frames after its hole shows. Each frame the three cells under where it would be next
   (one left, middle and right, four below) are looked at: if one is ground, the worm stops dead; if none, it gains the
   worms' gravity, and it moves on by its speed. So on a flat floor four cells down it drops them 9, 13, 16 and 23
   frames in, and over a slope it stops where the first of the three cells meets ground. (The rule is the one that fits
   the references' frames, a flat floor and clock-game-11's slope; it is not read from LIERO.EXE.) */
static int fallen(const struct liero_game *g, int worm, int t)
{
    const struct liero_settled *s = &g->settled;
    long at = 0, speed = 0;
    int i;
    for (i = 0; i < t && i < FALL_FRAMES; i++) {
        long next = s->y[worm] + (at + speed) / 65536 + 4;
        int dx, ground = 0;
        for (dx = -1; dx <= 1; dx++)
            ground |= !in_set(g, LIERO_SET_SOLID, cell(g, s->x[worm] + dx, next));
        speed = ground ? 0 : speed + WORM_GRAVITY;
        at += speed;
    }
    return (int)(at / 65536);
}

/* Where a bonus is `t` frames after it shows (LIERO.EXE 0x725f): it moves by its speed; if the cell under it is one a
   worm passes through, it gains the bonuses' gravity; and if the cell it would move into is dirt or rock, or it would
   pass row 348, its speed turns back, 40 hundredths of it, and under 100 it stops. */
static int bonus_row(const struct liero_game *g, const struct liero_bonus *b, int t)
{
    long at = (long)b->y * 65536, speed = 0;
    int i;
    for (i = 0; i < t && i < BONUS_FRAMES; i++) {
        long next;
        at += speed;
        if (in_set(g, LIERO_SET_SOLID, cell(g, b->x, at / 65536 + 1)))
            speed += BONUS_GRAVITY;
        next = (at + speed) / 65536;
        if (in_set(g, LIERO_SET_DIGGABLE, cell(g, b->x, next)) || next >= H - 1) {
            speed = -(speed * 40 / 100);
            if (speed > -100 && speed < 100)
                speed = 0;
        }
    }
    return (int)(at / 65536);
}

/* A bonus in a viewport that starts at (vx, vy), as 0x875d draws it: its kind's picture, one of LIERO.CHR's small ones,
   7 x 7, a column after the other, then the shadow, two left and three down of it, on dark cells alone. Not drawn: the
   weapon's name an option writes over a box, and the blinking of a bonus near its end. */
static void draw_bonus(const struct liero_game *g, unsigned char *pixels, int view, const struct liero_bonus *b, int row,
                       int vx, int vy)
{
    int left = b->x - 3 - vx, top = row - 3 - vy, x, y;
    const unsigned char *picture;
    size_t at = SMALL_PICTURES + (size_t)g->ds[DS_BONUS_PICTURE + b->kind] * 49;
    if (g->chr.size < at + 49)
        return;
    picture = g->chr.data + at;
    for (y = 0; y < 7; y++)
        for (x = 0; x < 7; x++)
            if (picture[x * 7 + y])
                put(pixels, view, left + x, top + y, picture[x * 7 + y]);
    if (g->settings.shadows)
        for (y = 0; y < 7; y++)
            for (x = 0; x < 7; x++) {
                int tx = left + x - 2, ty = top + y + 3;
                if (picture[x * 7 + y] && tx >= 0 && tx < 158 && ty >= 0 && ty < 158) {
                    unsigned char *p = &pixels[ty * LIERO_WIDTH + 160 * view + tx];
                    if (*p >= 0xa0 && *p <= 0xa3)
                        *p = (unsigned char)(*p + 4);
                }
            }
}

/* What shows where a bonus appears, `t` frames after, in a viewport that starts at (vx, vy): an animated object (made at
   0x233e, drawn and stepped at 0x8a82), a few 16 x 16 sprites one after the other, each for a few frames, put where the
   bonus was made, not where it has fallen to. A pixel of it goes only over what is behind everything: the dark colours
   0xa0..0xa7, or a colour under 7 (0x11398). It is drawn after the bonuses, so a box stands in front of it. */
static void draw_appearing(const struct liero_game *g, unsigned char *pixels, int view, const struct liero_bonus *b, int t,
                           int vx, int vy)
{
    int stays = g->ds[DS_OBJECT_DELAY + APPEARING] + 1, last = g->ds[DS_OBJECT_LAST + APPEARING];
    int sprite, left = b->x - 8 - vx, top = b->y - 8 - vy, x, y;
    if (t < 0 || t >= stays * (last + 1))
        return;
    sprite = g->ds[DS_OBJECT_PICTURE + APPEARING] + t / stays;
    if (sprite >= LIERO_SPRITES)
        return;
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            unsigned char v = g->sprites[sprite * 256 + y * 16 + x];
            int tx = left + x, ty = top + y;
            if (v && tx >= 0 && tx < 158 && ty >= 0 && ty < 158) {
                unsigned char under = pixels[ty * LIERO_WIDTH + 160 * view + tx];
                if (under < 7 || (under >= 0xa0 && under <= 0xa7))
                    put(pixels, view, tx, ty, v);
            }
        }
}

/* While the bars load the viewports stand where the game's first screen put them, at the level's corner and not shaken:
   the cells round each bonus are drawn again from the level, then the bonuses, then what shows where they appeared. */
void liero_draw_early_bonuses(const struct liero_game *g, unsigned char pixels[LIERO_PIXELS], unsigned long gs)
{
    const struct liero_settled *s = &g->settled;
    int view, i, x, y;
    if (!s->ready)
        return;
    for (view = 0; view < LIERO_WORMS; view++) {
        for (i = 0; i < s->bonuses; i++) {
            const struct liero_bonus *b = &s->bonus[i];
            if ((int)gs < b->at)
                continue;
            for (y = b->y - 8; y < 158; y++) /* the whole strip under it, wherever it has been */
                for (x = b->x - 8; x <= b->x + 7; x++)
                    if (x >= 0 && x < W && y >= 0)
                        put(pixels, view, x, y, s->base[(long)y * W + x]);
        }
        for (i = 0; i < s->bonuses; i++)
            if ((int)gs >= s->bonus[i].at)
                draw_bonus(g, pixels, view, &s->bonus[i], bonus_row(g, &s->bonus[i], (int)gs - s->bonus[i].at), 0, 0);
        for (i = 0; i < s->bonuses; i++)
            draw_appearing(g, pixels, view, &s->bonus[i], (int)gs - s->bonus[i].at, 0, 0);
    }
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
                wy[worm] = s->y[worm] + fallen(g, worm, ff - s->shown[worm]);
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
        for (i = 0; i < s->bonuses; i++) {
            int t = LIERO_SETTLES_AT - 1 + f - s->bonus[i].at;
            if (t >= 0)
                draw_bonus(g, pixels, view, &s->bonus[i], bonus_row(g, &s->bonus[i], t), vx[view], vy[view]);
        }
        for (i = 0; i < s->bonuses; i++)
            draw_appearing(g, pixels, view, &s->bonus[i], LIERO_SETTLES_AT - 1 + f - s->bonus[i].at, vx[view], vy[view]);
        for (worm = 0; worm < LIERO_WORMS; worm++)
            if (f >= s->shown[worm])
                draw_worm(g, pixels, view, worm, vx[view], vy[view], wy[worm]);
    }
    for (j = 0; j < 35; j++) /* the map, from the level as it is now */
        for (i = 0; i < 51; i++)
            pixels[(162 + j) * LIERO_WIDTH + 134 + i] = (unsigned char)level_at(g, f, 5 + 10 * i, 5 + 10 * j);
    for (worm = 0; worm < LIERO_WORMS; worm++) /* and a dot for each worm once it shows, in its first colour */
        if (f >= s->shown[worm]) {
            int wy = s->y[worm] + fallen(g, worm, f - s->shown[worm]);
            pixels[(162 + wy / 10) * LIERO_WIDTH + 134 + s->x[worm] / 10] = (unsigned char)(worm ? 0x85 : 0x81);
        }
}
