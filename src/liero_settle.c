/* The game once settled: where each worm is put, at random (LIERO.EXE 0x48f4), the hole the game cuts round it,
   the worm and its aim, and the viewports on it. The random draws are the original's, in its order: a draw a frame for
   the bonuses (a bonus is made once in 1700 frames: 0x2237), then the places, the cameras walking to the worms (four
   cells a frame), a draw for the hole's texture when each has arrived, and from then, each frame it is drawn, the draws
   of a weapon's sight. A worm moves a frame at a time (liero_walk.c). */

#include <stdlib.h>
#include <string.h>

#include "liero_game.h"

#define W LIERO_LEVEL_W
#define H LIERO_LEVEL_H
#define DS_WALK_SPRITES 0x1c /* four words: the first of the seven worm sprites of each phase of its walk, the first standing */
#define AIM_RING 43          /* the aim's ring, a small picture of LIERO.CHR */
#define SIGHT_COLOUR 0x53    /* the first of the two reds of a weapon's sight */
#define PLACE_FRAMES 150 /* frames before the worms are put (the counter at +0x4c starts at 150) */
#define BONUS_ODDS 1700
#define ABOVE_GROUND 12     /* a dirt colour, for the vectors' bytes that read as dirt (see memory) */
#define IMAGE_SEGMENT 0x1a1  /* where DOS loads LIERO.EXE's image: chosen, not derived (see memory) */
#define BONUS_GRAVITY 1500   /* added to a bonus's speed each frame it is over open air, in 65536ths of a cell (0x72bf) */
#define BONUS_BLINKS 220     /* a bonus with no more frames than this left blinks */
#define DS_BONUS_TIME 0x1360        /* for each kind of bonus, words: the frames it stays, */
#define DS_BONUS_TIME_SPREAD 0x1364 /* and a draw of this more */
#define SMALL_PICTURES 28174 /* where LIERO.CHR's 7 x 7 pictures start, worked back, not read from the loader: the box is
                                found at 33074, and LIERO.EXE's table gives it number 100 */
#define SMALL_LETTERS 34548  /* where its 4 x 4 letters start (LIERO.EXE's loader, 0xf41b: 0x1c0 bytes at 0x86f4) */
#define DS_BONUS_PICTURE 0x135d  /* in LIERO.EXE's data segment, a byte for each kind of bonus: its small picture */
#define APPEARING 8              /* the kind of animated object made where a bonus appears (0x233e) */
#define DS_OBJECT_DELAY 0x13ad   /* for each kind of animated object: the frames a picture stays, less one, */
#define DS_OBJECT_PICTURE 0x13bb /* its first 16 x 16 sprite, */
#define DS_OBJECT_LAST 0x13c9    /* and how many follow it */
/* Texts of LIERO.EXE's code segment (0x7ce3, 0xeea9, 0xeeca), a length and then the letters. */
#define CS_PRESS_FIRE 0x5e20
#define CS_SUICIDE 0xcf9c /* after the dead worm's name */
#define CS_KILLED 0xcfaf  /* before it */
#define TOLD_COLOUR 0x32
#define ROW_MINUS_3 64124   /* the level's cell whose four bytes are row -3's far pointer */

static unsigned rnd(struct liero_game *g, unsigned n)
{
    g->seed = g->seed * 0x08088405u + 1u;
    return (unsigned)(((uint64_t)g->seed * n) >> 32);
}

static unsigned word_at(const unsigned char *p)
{
    return (unsigned)(p[0] | p[1] << 8);
}

/* Which bytes of LIERO.EXE's image DOS changes as it loads it (its segment words), a bit each, so that memory below
   looks through the list of them for those alone. */
void liero_mark_moved(struct liero_game *g)
{
    const unsigned char *exe = g->exe.data;
    long relocations = word_at(exe + 6), table = word_at(exe + 0x18), i, k;
    for (i = 0; i < relocations && table + 4 * i + 4 <= (long)g->exe.size; i++) {
        long r = (long)word_at(exe + table + 4 * i + 2) * 16 + word_at(exe + table + 4 * i);
        for (k = r; k <= r + 1 && k < LIERO_IMAGE_MAX; k++)
            g->moved[k >> 3] |= (unsigned char)(1 << (k & 7));
    }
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
    if (at < LIERO_IMAGE_MAX && !(g->moved[at >> 3] >> (at & 7) & 1))
        return byte;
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

/* A cell as the original reads it: rows one after the other, and outside the level 0, but for the rows above its top and
   those below its bottom. Liero finds a row through a table of far pointers (allocated just before the rows:
   LIERO.EXE 0x10190), and neither its shading (0x4ab1) nor its test of a bonus's place (0x20d1) checks the row, so
   above row 0 the words before the table are taken for pointers. What follows is inferred, from rows -2 and -1 reading alike at every clock: the
   table starts 8 bytes into its paragraph, so those two rows take the end of the block allocated before it, zeros, and
   read memory from address 0; row -3 then wraps round the segment, 65,524 bytes past the table's start, which is a
   cell of the level itself (row 127, column 116), and reads wherever those four cells point.
   A column left of the level (an explosion's debris reads them, 0x14906, and no test stops it) is read the same way, as
   an offset from the row's own pointer: the level starts right after the table, 1,408 bytes into the paragraph, so a
   row's pointer is at offset 0 for an even row and 8 for an odd one (504 bytes a row), and the offset is 16 bits: a cell
   left of an odd row is the end of the row before (as flat), and a cell left of an even row wraps round the segment, 65,536
   cells on, to the level's cell there or, past its end, to memory that reads 0. (The rifle's explosions at the level's
   left edge, clock-change-5, show it: their debris draws on those cells, and nothing else fits every step.)
   A row below the level is read the same way: the table has 350 pointers and no more (0x101fa), and the level's first
   row follows it at once, so row 350's pointer is the level's own first four cells, row 351's the next four, and so on.
   An explosion near the bottom looks for dirt there (0x14934, no test of the row), a draw for each cell that reads as
   dirt. */
static int through_cells(const struct liero_game *g, long at, long x)
{
    const unsigned char *p = g->level + at;
    return memory(g, (word_at(p + 2) * 16L + ((word_at(p) + x) & 0xffff)) & 0xfffffL);
}

static int cell(const struct liero_game *g, long x, long y)
{
    long i = y * W + x;
    if (x < 0 && y >= 0 && !(y & 1))
        i += 65536;
    if (y == -1 || y == -2)
        return memory(g, x & 0xffff);
    if (y <= -3 && y > -H) /* row -4's pointer is the four cells before row -3's, and so on up */
        return through_cells(g, ROW_MINUS_3 + 4 * (y + 3), x);
    if (y >= H && y < H + W / 4) /* the pointers the level's first row makes; further down is taken as 0 */
        return through_cells(g, 4 * (y - H), x);
    return i < 0 || i >= LIERO_LEVEL_CELLS ? 0 : g->level[i];
}

int liero_cell(const struct liero_game *g, long x, long y)
{
    return cell(g, x, y);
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

int liero_bonus_places(const struct liero_game *g)
{
    return g->settings.max_bonuses < LIERO_BONUSES ? g->settings.max_bonuses : LIERO_BONUSES;
}

/* 0x2237: a bonus is made, in the first free place of the list, if there is one. Its draws: the kind, its time, for the
   first kind the weapon (again while that one is not allowed), and a place (0x20d1: the 5 x 5 cells round it hold neither
   dirt nor rock) until one is found. */
static void make_bonus(struct liero_game *g, int at)
{
    struct liero_bonus *b;
    int slot = 0, x, y, i, j, bad;
    while (slot < liero_bonus_places(g) && g->settled.bonus[slot].kind > 0)
        slot++;
    if (slot >= liero_bonus_places(g))
        return;
    b = &g->settled.bonus[slot];
    b->kind = (int)rnd(g, 2) + 1;
    b->time = (int)rnd(g, word_at(g->ds + DS_BONUS_TIME_SPREAD + 2 * b->kind));
    b->time += (int)word_at(g->ds + DS_BONUS_TIME + 2 * b->kind);
    if (b->kind == 1)
        do
            b->weapon = (int)rnd(g, 40) + 1;
        while (g->settings.weapon_state[b->weapon] == 2);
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
    b->x = x;
    b->y = y * 65536L + b->y % 65536; /* the original writes the high word alone */
    b->vy = 0;
    b->at = at;
    if (at >= LIERO_SETTLES_AT) /* 0x233e; before, settle_bonuses makes it */
        liero_make_sobj(g, APPEARING, x, y);
}

/* The bonuses made while the bars loaded, brought to the settled game's first frame: they have fallen since, over a level
   nothing changed, and what shows where each appeared is so many frames older. None runs out of time so early. */
static void settle_bonuses(struct liero_game *g)
{
    int i, t;
    for (i = 0; i < liero_bonus_places(g); i++) {
        struct liero_bonus *b = &g->settled.bonus[i];
        struct liero_sobj *o = g->settled.fire.sobj;
        int stays = g->ds[DS_OBJECT_DELAY + APPEARING] + 1;
        if (b->kind == 0)
            continue;
        t = LIERO_SETTLES_AT - b->at;
        if (t < stays * (g->ds[DS_OBJECT_LAST + APPEARING] + 1)) {
            while (o->type != 0)
                o++;
            liero_make_sobj(g, APPEARING, b->x, (int)(b->y / 65536));
            o->frame = t / stays;
            o->delay = stays - 1 - t % stays;
        }
        while (t-- > 0)
            liero_move_bonus(g, b);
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

/* 0x490a..0x49a6: a place for a worm that was at (ox, oy), drawn until one will do: moved down to what it can stand on, far
   from there and from the other worm's place. */
static void find_place(struct liero_game *g, int ox, int oy, int tx, int ty, int *px, int *py)
{
    int tries = 0;
    do {
        *px = (int)rnd(g, 494) + 5;
        *py = (int)rnd(g, 340) + 5;
        while (in_set(g, LIERO_SET_SOLID, cell(g, *px, *py + 4)))
            ++*py;
    } while (!place_ok(g, *px, *py, ox, oy, tx, ty) && ++tries < 100000);
}

void liero_settle(struct liero_game *g)
{
    struct liero_settled *s = &g->settled;
    int worm, frame;
    memset(s, 0, sizeof(*s));
    memset(g->keys_past, 0, sizeof(g->keys_past));
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        /* over 50 the worm aims left (angle 32), else right (96): 0xf227 */
        s->worm[worm].right = g->faces_right[worm];
        s->worm[worm].aim = (s->worm[worm].right ? 96L : 32L) * 65536L;
    }
    for (frame = 1; frame <= PLACE_FRAMES; frame++)
        if (rnd(g, BONUS_ODDS) == 0)
            make_bonus(g, frame - 1);
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        int x, y;
        find_place(g, 0, 0, s->x[worm ^ 1], s->y[worm ^ 1], &x, &y);
        s->worm[worm].lives = g->settings.lives;
        s->x[worm] = x;
        s->y[worm] = y;
        s->worm[worm].x = x * 65536L;
        s->worm[worm].y = y * 65536L;
    }
    memcpy(s->base, g->level, LIERO_LEVEL_CELLS);
    for (worm = 0; worm < LIERO_WORMS; worm++)
        s->shown[worm] = LIERO_NOT_YET;
    s->ready = 1;
    liero_fire_init(g);
}

/* 0x48ac..0x4c6d: a frame of a dead worm. Fire, pressed anew (the press is taken), makes it ready to come back; 150 frames
   after its death it is put in a new place, the part of a cell it was at kept; and once its viewport, as the frame before
   left it, has come within five cells of that place, a hole is cut there and a ready worm is back, still and in full
   health. */
static void come_back(struct liero_game *g, int worm, const unsigned char keys[LIERO_KEYS])
{
    struct liero_settled *s = &g->settled;
    struct liero_worm *w = &s->worm[worm], *other = &s->worm[worm ^ 1];
    int x, y, j;
    if (liero_fire_seen(g, worm, keys)) {
        w->back_ready = 1;
        w->fire_taken = 1;
    }
    if (w->away > 0)
        w->away--;
    if (w->away == 0) {
        find_place(g, (int)(w->x / 65536), (int)(w->y / 65536), (int)(other->x / 65536), (int)(other->y / 65536), &x, &y);
        w->x = x * 65536L + w->x % 65536;
        w->y = y * 65536L + w->y % 65536;
        w->away--;
    }
    x = (int)(w->x / 65536);
    y = (int)(w->y / 65536);
    if (w->away >= 0 || !w->back_ready || abs(clamp(x - 80, 346) - s->fire.view_x[worm]) >= 5 ||
        abs(clamp(y - 80, 192) - s->fire.view_y[worm]) >= 5)
        return;
    liero_cut_hole(g, x - 7, y - 7, rnd(g, 2));
    if (g->settings.shadows)
        shade_round(g, x, y);
    for (j = y - 10; j <= y + 10; j++) /* the level without the first holes has this one */
        if (j >= 0 && j < H) {
            int from = x < 10 ? 0 : x - 10, to = x + 10 >= W ? W - 1 : x + 10;
            memcpy(s->base + (long)j * W + from, g->level + (long)j * W + from, (size_t)(to - from + 1));
        }
    w->back_ready = 0;
    w->alive = 1;
    w->vx = w->vy = 0;
    w->health = g->settings.health[worm];
}

/* A frame of the settled game (the first is 1), before it is drawn: the bonus chance (the first frame's is drawn above),
   then each worm in turn: on the frame after its viewport got to it, its hole is cut and it is there (0x4a57..0x4c41);
   from the next it moves under its keys, those of the step after when what came before took long, and dies when it has no
   health left; a dead one waits, and one without lives stays so (0x28c1). Until it is there a worm takes the fire key. */
void liero_settled_frame(struct liero_game *g, unsigned long frame, const unsigned char keys[LIERO_KEYS],
                         const unsigned char next[LIERO_KEYS])
{
    struct liero_settled *s = &g->settled;
    int worm, f = (int)frame;
    if (!s->ready)
        return;
    s->fire.work = 0;
    if (f == 1)
        settle_bonuses(g);
    if (f > 1 && g->settings.max_bonuses && rnd(g, BONUS_ODDS) == 0)
        make_bonus(g, LIERO_SETTLES_AT + f - 1);
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        const unsigned char *seen = s->fire.palette_work + s->fire.work >= LIERO_WORK_KEYS ? next : keys;
        if (f <= s->shown[worm] && liero_fire_seen(g, worm, seen))
            s->worm[worm].fire_taken = 1;
        if (f == s->shown[worm]) {
            liero_cut_hole(g, s->x[worm] - 7, s->y[worm] - 7, rnd(g, 2));
            if (g->settings.shadows)
                shade_round(g, s->x[worm], s->y[worm]);
            s->worm[worm].alive = 1;
        } else if (f > s->shown[worm] && s->worm[worm].lives > 0) {
            if (s->worm[worm].alive) {
                liero_walk(g, worm, seen);
                if (s->worm[worm].health < 1)
                    liero_die(g, worm);
            } else {
                come_back(g, worm, seen);
            }
        }
    }
    liero_ropes(g);
    for (worm = 0; worm < LIERO_WORMS; worm++) /* the bullets move after the level is drawn: as the drawing finds the keys */
        s->fire.up[worm] = liero_up(g, worm, next);
    liero_fire_objects(g, f);
}

static void put(unsigned char *pixels, int worm, int x, int y, unsigned char colour)
{
    if (x >= 0 && x < 158 && y >= 0 && y < 158)
        pixels[y * LIERO_WIDTH + 160 * worm + x] = colour;
}

/* 0x725f: a bonus moves by its speed; if the cell under it is one a worm passes through, it gains the bonuses' gravity; and
   if the cell it would move into is dirt or rock, or it would pass row 348, its speed turns back, 40 hundredths of it, and
   under 100 it stops. The level is read as it is on that frame: a bonus whose ground is dug falls again. */
int liero_move_bonus(const struct liero_game *g, struct liero_bonus *b)
{
    long next;
    b->y += b->vy;
    if (in_set(g, LIERO_SET_SOLID, cell(g, b->x, b->y / 65536 + 1)))
        b->vy += BONUS_GRAVITY;
    next = (b->y + b->vy) / 65536;
    if (in_set(g, LIERO_SET_DIGGABLE, cell(g, b->x, next)) || next >= H - 1) {
        b->vy = -(b->vy * 40 / 100);
        if (b->vy > -100 && b->vy < 100)
            b->vy = 0;
    }
    return --b->time < 1;
}

/* A bonus in a viewport that starts at (vx, vy), as 0x875d draws it: its kind's picture, one of LIERO.CHR's small ones,
   7 x 7, a column after the other, then the shadow, two left and three down of it, on dark cells alone. Not drawn: the
   weapon's name an option (LIERO.DAT's byte 17) writes over a box. */
static void draw_bonus(const struct liero_game *g, unsigned char *pixels, int view, const struct liero_bonus *b, int vx,
                       int vy)
{
    int left = b->x - 3 - vx, top = (int)(b->y / 65536) - 3 - vy, x, y;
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
   0xa0..0xa7, or a colour under 7 (0x11398). It is drawn after the bonuses, so a box stands in front of it. This is for
   the steps while the bars load; in the settled game it is one of the animated objects of liero_fire.c. */
static void draw_appearing(const struct liero_game *g, unsigned char *pixels, int view, const struct liero_bonus *b, int t,
                           int vx, int vy)
{
    int stays = g->ds[DS_OBJECT_DELAY + APPEARING] + 1, last = g->ds[DS_OBJECT_LAST + APPEARING];
    int sprite, left = b->x - 8 - vx, top = (int)(b->y / 65536) - 8 - vy, x, y;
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
    int view, i, x, y, t, places = liero_bonus_places(g);
    if (!s->ready)
        return;
    for (view = 0; view < LIERO_WORMS; view++) {
        for (i = 0; i < places; i++) {
            const struct liero_bonus *b = &s->bonus[i];
            if (b->kind == 0 || (int)gs < b->at)
                continue;
            for (y = (int)(b->y / 65536) - 8; y < 158; y++) /* the whole strip under it, wherever it has been */
                for (x = b->x - 8; x <= b->x + 7; x++)
                    if (x >= 0 && x < W && y >= 0)
                        put(pixels, view, x, y, s->base[(long)y * W + x]);
        }
        for (i = 0; i < places; i++)
            if (s->bonus[i].kind > 0 && (int)gs >= s->bonus[i].at) {
                struct liero_bonus b = s->bonus[i]; /* as it was made: it is moved for good at the first settled frame */
                for (t = b.at; t < (int)gs; t++)
                    liero_move_bonus(g, &b);
                draw_bonus(g, pixels, view, &b, 0, 0);
            }
        for (i = 0; i < places; i++)
            if (s->bonus[i].kind > 0)
                draw_appearing(g, pixels, view, &s->bonus[i], (int)gs - s->bonus[i].at, 0, 0);
    }
}

/* A cell of the level as it is at `frame`: a worm's hole is in it from the frame the hole shows. A column past the
   level's right edge is the next row's (the map's last column is), and it is that cell a hole must be near. */
static int level_at(const struct liero_game *g, int frame, int x, int y)
{
    const struct liero_settled *s = &g->settled;
    long i = (long)y * W + x;
    int worm;
    if (i < 0 || i >= LIERO_LEVEL_CELLS)
        return 0;
    x = (int)(i % W);
    y = (int)(i / W);
    for (worm = 0; worm < LIERO_WORMS; worm++)
        if (frame >= s->shown[worm] && abs(x - s->x[worm]) <= 10 && abs(y - s->y[worm]) <= 10)
            return g->level[i];
    return s->base[i];
}

int liero_level_shown(const struct liero_game *g, int frame, int x, int y)
{
    return level_at(g, frame, x, y);
}

/* A worm in a viewport (`view`) that starts at (vx, vy), on the game's frame `count` (0x94d2): its shadow, then it.
   The sprite is one of seven by the angle it aims at, from the standing set, or while it walks from the set of the
   walk's phase, eight frames each. Facing left it is the same sprite turned over, a cell further left. */
static void draw_worm(struct liero_game *g, unsigned char *pixels, int view, int worm, int vx, int vy, int count)
{
    struct liero_worm *w = &g->settled.worm[worm];
    int angle = (int)(w->aim / 65536), pose = (angle - 12 - (w->right ? 49 : 0)) / 8;
    int phase = w->walking ? (count & 31) >> 3 : 0, sprite, x, y;
    int left = (int)(w->x / 65536) - vx - (w->right ? 7 : 8), top = (int)(w->y / 65536) - vy - 5;
    pose = clamp(pose, 6);
    if (w->right)
        pose = 6 - pose;
    sprite = (int)word_at(g->ds + DS_WALK_SPRITES + 2 * phase) + pose;
    w->sprite = sprite;
    if (sprite >= LIERO_SPRITES)
        return;
    if (g->settings.shadows) /* the worm's shadow: a dark colour three down and to the left of a pixel of it is shaded */
        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++) {
                int tx = left + x - 3, ty = top + y + 3;
                if (g->sprites[sprite * 256 + y * 16 + (w->right ? x : 15 - x)] && tx >= 0 && tx < 158 && ty >= 0 &&
                    ty < 158) {
                    unsigned char *p = &pixels[ty * LIERO_WIDTH + 160 * view + tx];
                    if (*p >= 0xa0 && *p <= 0xa3)
                        *p = (unsigned char)(*p + 4);
                }
            }
    for (y = 0; y < 16; y++)
        for (x = 0; x < 16; x++) {
            unsigned char v = g->sprites[sprite * 256 + y * 16 + (w->right ? x : 15 - x)];
            if (!v)
                continue;
            put(pixels, view, left + x, top + y, (unsigned char)(worm && v >= 0x1e && v <= 0x26 ? v + 9 : v));
        }
}

/* The line of a sight (0x10c25) or of a beam (0x10e9d) in a viewport: from the cell the sight ends on towards the worm, a
   cell up, that first cell left out. A beam's cells all get its colour. For a sight (`colour` -1) one cell in five, at
   random, gets one of two reds, at random too: the numbers are drawn for every cell, seen or not, and again for the other
   viewport. Returns how many cells. */
static int sight_line(struct liero_game *g, unsigned char *pixels, int view, int worm, int vx, int vy, int colour)
{
    const struct liero_worm *w = &g->settled.worm[worm];
    int x = (int)w->sight_x - vx, y = (int)w->sight_y - vy;
    int to_x = (int)(w->x / 65536) - vx, to_y = (int)(w->y / 65536) - 1 - vy;
    int dx = abs(to_x - x), dy = abs(to_y - y);
    int sx = to_x > x ? 1 : to_x < x ? -1 : 0, sy = to_y > y ? 1 : to_y < y ? -1 : 0;
    int steps = dx > dy ? dx : dy, over = -(steps / 2), i;
    for (i = 0; i < steps; i++) {
        over += dx > dy ? dy : dx;
        if (dx > dy)
            x += sx;
        else
            y += sy;
        if (over > 0) {
            if (dx > dy)
                y += sy;
            else
                x += sx;
            over -= steps;
        }
        if (colour >= 0)
            put(pixels, view, x, y, (unsigned char)colour);
        else if (rnd(g, 5) == 0)
            put(pixels, view, x, y, (unsigned char)(rnd(g, 2) + SIGHT_COLOUR));
    }
    return steps;
}

/* What the weapon a worm holds shows of where it points, in a viewport (0x958b..0x966a, and 0x9b60..0x9c47 for the other
   one), unless it is loading: its sight, and for the LASER its beam, as long as the drawing finds the fire key down,
   whether or not a shot goes on this frame, in the colour the table gives its bullets. */
static void draw_sight(struct liero_game *g, unsigned char *pixels, int view, int worm, int vx, int vy,
                       const unsigned char keys[LIERO_KEYS])
{
    const struct liero_arm *a = &g->settled.fire.arm[worm];
    int type = a->gun[a->held].type;
    if (!a->gun[a->held].loaded)
        return;
    if (g->ds[LIERO_DS_WEAPON_SIGHT + type] == 1)
        g->settled.fire.work += (long)LIERO_WORK_SIGHT * sight_line(g, pixels, view, worm, vx, vy, -1);
    if (type == LIERO_LASER && liero_fire_seen(g, worm, keys))
        g->settled.fire.work +=
            (long)LIERO_WORK_BEAM * sight_line(g, pixels, view, worm, vx, vy, g->ds[LIERO_DS_WEAPON_COLOUR + type]);
}

/* The aim's ring, which shows to its own worm alone: a small picture whose ring is its first 3 x 3. The next picture
   takes its place while the worm's sight is on the other (0x9953). */
static void draw_aim(const struct liero_game *g, unsigned char *pixels, int worm, int vx, int vy)
{
    int ring = AIM_RING + (g->settled.worm[worm].sight_hit != 0);
    const unsigned char *picture = g->chr.data + SMALL_PICTURES + ring * 49;
    long ax, ay;
    int x, y;
    if (g->chr.size < (size_t)SMALL_PICTURES + (ring + 1) * 49)
        return;
    liero_aim_at(g, &g->settled.worm[worm], &ax, &ay);
    for (y = 0; y < 7; y++)
        for (x = 0; x < 7; x++)
            if (picture[x * 7 + y])
                put(pixels, worm, (int)ax - vx + x, (int)ay - vy + y, picture[x * 7 + y]);
}

/* 0x99ac..0x9a7d: while a worm's change key is down (as the drawing finds the keys), the name of the weapon it holds,
   above it in its own viewport: letters of 4 x 4 pixels from LIERO.CHR (A first, a column after the other), a space left empty, centred by the name's
   length and clipped to the viewport. */
static void draw_name(const struct liero_game *g, unsigned char *pixels, int worm, int vx, int vy)
{
    const struct liero_worm *w = &g->settled.worm[worm];
    const struct liero_arm *a = &g->settled.fire.arm[worm];
    const unsigned char *name = g->ds + LIERO_DS_WEAPON_NAMES + 14 * a->gun[a->held].type;
    int length = name[0] > 13 ? 13 : name[0], i, x, y;
    int left = (int)(w->x / 65536) - vx + 1 - 2 * length, top = (int)(w->y / 65536) - vy - 10;
    for (i = 0; i < length; i++) {
        int c = name[i + 1];
        const unsigned char *letter;
        if (c < 'A' || c > 'Z' || g->chr.size < (size_t)SMALL_LETTERS + (c - 'A' + 1) * 16)
            continue;
        letter = g->chr.data + SMALL_LETTERS + (c - 'A') * 16;
        for (y = 0; y < 4; y++)
            for (x = 0; x < 4; x++)
                if (letter[x * 4 + y])
                    put(pixels, worm, left + 4 * i + x, top + y, letter[x * 4 + y]);
    }
}

/* The two viewports at `frame` frames after the worms were put (the first is 1). Until its worm is there, each walks four
   cells a frame to where the worm will be (80 up and to the left of it, but inside the level); once the worm is there
   (its hole shows too) the viewport is on it, wherever it goes (0x763c), or on the MISSILE it steers. A worm shows in either viewport it is in. Once a
   worm has died its viewport stays where it died, and when it has a new place goes there from where the frame before left
   the viewport, shaking included, four cells a frame (0x7780). Called once a frame. */
void liero_camera(struct liero_game *g, int f, int vx[LIERO_WORMS], int vy[LIERO_WORMS])
{
    struct liero_settled *s = &g->settled;
    int worm;
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        int ff, tx = clamp((int)(s->worm[worm].x / 65536) - 80, 346), ty = clamp((int)(s->worm[worm].y / 65536) - 80, 192);
        vx[worm] = vy[worm] = 0;
        if (s->worm[worm].died && !s->worm[worm].alive && s->worm[worm].away <= 0) {
            vx[worm] = s->fire.view_x[worm] + clamp(tx - s->fire.view_x[worm] + 4, 8) - 4;
            vy[worm] = s->fire.view_y[worm] + clamp(ty - s->fire.view_y[worm] + 4, 8) - 4;
            continue;
        }
        if (f >= s->shown[worm]) {
            if (s->worm[worm].alive && liero_steered_view(g, worm, &tx, &ty)) {
                tx = clamp(tx, 346);
                ty = clamp(ty, 192);
            }
            vx[worm] = tx;
            vy[worm] = ty;
            continue;
        }
        for (ff = 1; ff <= 4 * f; ff++) {
            vx[worm] += vx[worm] < tx ? 1 : vx[worm] > tx ? -1 : 0;
            vy[worm] += vy[worm] < ty ? 1 : vy[worm] > ty ? -1 : 0;
        }
        /* within five cells of its place: the worm is there from the next frame */
        if (s->shown[worm] == LIERO_NOT_YET && abs(tx - vx[worm]) < 5 && abs(ty - vy[worm]) < 5)
            s->shown[worm] = f + 1;
    }
}

/* A text of LIERO.EXE's code segment, where `at` is a length and then the letters; the image follows the header. */
static void code_text(const struct liero_game *g, unsigned at, char out[40])
{
    size_t start = word_at(g->exe.data + 8) * 16 + (size_t)at, n = 0;
    if (start < g->exe.size)
        n = g->exe.data[start];
    if (n > 39 || start + 1 + n > g->exe.size)
        n = 0;
    memcpy(out, g->exe.data + start + 1, n);
    out[n] = 0;
}

/* Over the level and under everything that moves: a dead worm that has a new place is asked for fire (0x7cbd), and its death
   is told in the other viewport (0x8533..0x8748), by the text the menu made as the game began (0xee94): its name and what it
   did, or how the other put it and its name, cut at 40 letters. The text comes down from above the screen a row every other
   frame, and goes back up in the last frames before the new place. */
static void draw_dead(struct liero_game *g, unsigned char *pixels, int count)
{
    char text[40 + LIERO_NAME_MAX + 40];
    int worm, i, n;
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        const struct liero_worm *w = &g->settled.worm[worm];
        if (w->died && !w->alive && w->away <= 0 && !w->back_ready) {
            code_text(g, CS_PRESS_FIRE, text);
            g->settled.fire.work += liero_text(g, pixels, text, 160 * worm + 50, 76, TOLD_COLOUR);
        }
    }
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        struct liero_worm *w = &g->settled.worm[worm];
        if (!w->died || w->alive)
            continue;
        text[0] = 0;
        if (w->by_other)
            code_text(g, CS_KILLED, text);
        n = (int)strlen(text);
        for (i = 0; i < LIERO_NAME_MAX && g->names[worm][i]; i++)
            text[n++] = (char)g->names[worm][i];
        text[n] = 0;
        if (!w->by_other)
            code_text(g, CS_SUICIDE, text + n);
        text[40] = 0;
        g->settled.fire.work += liero_text(g, pixels, text, 160 * (worm ^ 1) + 2, w->message, TOLD_COLOUR);
        if (!(count & 1)) {
            if (w->away > 16)
                w->message += w->message < 2;
            else
                w->message -= w->message > -8;
        }
    }
}

void liero_draw_settled(struct liero_game *g, unsigned char pixels[LIERO_PIXELS], unsigned long frame,
                        const unsigned char keys[LIERO_KEYS])
{
    struct liero_settled *s = &g->settled;
    int worm, view, x, y, i, j, f = (int)frame;
    const int *vx = s->fire.view_x, *vy = s->fire.view_y; /* the viewports, shaken by explosions (0x78bb) */
    if (!s->ready)
        return;
    for (view = 0; view < LIERO_WORMS; view++) {
        for (y = 0; y < 158; y++) {
            for (x = 0; x < 158; x++)
                pixels[y * LIERO_WIDTH + 160 * view + x] = (unsigned char)level_at(g, f, vx[view] + x, vy[view] + y);
            pixels[y * LIERO_WIDTH + 160 * view + 158] = pixels[y * LIERO_WIDTH + 160 * view + 159] = 0;
        }
        liero_fire_unchanged(g, pixels, view, vx[view], vy[view]);
    }
    draw_dead(g, pixels, LIERO_SETTLES_AT + f);
    for (view = 0; view < LIERO_WORMS; view++) {
        for (i = 0; i < liero_bonus_places(g); i++) { /* 0x87b0: near its end a bonus blinks, two frames of four */
            const struct liero_bonus *b = &s->bonus_drawn[i];
            if (b->kind > 0 && (b->time > BONUS_BLINKS || ((LIERO_SETTLES_AT + f) & 3) > 1))
                draw_bonus(g, pixels, view, b, vx[view], vy[view]);
        }
        liero_fire_draw(g, pixels, view, vx[view], vy[view]);
        for (worm = LIERO_WORMS - 1; worm >= 0; worm--) /* the second worm first (0x94aa), each after its sight */
            if (s->worm[worm].alive) {
                draw_sight(g, pixels, view, worm, vx[view], vy[view], keys);
                liero_rope_draw(g, pixels, view, worm, vx[view], vy[view]);
                liero_fire_cone(g, pixels, view, worm, vx[view], vy[view]);
                draw_worm(g, pixels, view, worm, vx[view], vy[view], LIERO_SETTLES_AT + f);
            }
        if (s->worm[view].alive) {
            draw_aim(g, pixels, view, vx[view], vy[view]);
            if (liero_changing(g, view, keys))
                draw_name(g, pixels, view, vx[view], vy[view]);
        }
    }
    liero_fire_specks(g, pixels, vx, vy);
    liero_fire_status(g, pixels);
    for (worm = 0; worm < LIERO_WORMS; worm++)
        if (s->worm[0].died || s->worm[1].died)
            liero_draw_score(g, pixels, worm);
    for (j = 0; j < 35; j++) /* the map, from the level as it is now */
        for (i = 0; i < 51; i++)
            pixels[(162 + j) * LIERO_WIDTH + 134 + i] = (unsigned char)level_at(g, f, 5 + 10 * i, 5 + 10 * j);
    for (worm = 0; worm < LIERO_WORMS; worm++) /* and a dot for each worm once it shows, in its first colour */
        if (s->worm[worm].alive) {
            int wx = clamp((int)(s->worm[worm].x / 65536), W - 1), wy = clamp((int)(s->worm[worm].y / 65536), H - 1);
            pixels[(162 + wy / 10) * LIERO_WIDTH + 134 + wx / 10] = (unsigned char)(worm ? 0x85 : 0x81);
        }
}
