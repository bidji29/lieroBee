/* The ninja rope, as LIERO.EXE does it: thrown, wound and let go by the keys in the worm's routine (0x3192..0x333f), moved
   once a frame after both worms and before the objects (0xa373, called at 0xbedb), and drawn in each viewport with its worm,
   after the weapon's sight and before the fire cone (0x9673, 0x9c50): a line from the hook to the worm, then the hook. */

#include <stdlib.h>

#include "liero_game.h"

#define CELL 65536L
#define ROPE_SHORTEST 170 /* a rope's length, in 16ths of a cell, once it is wound in or out, */
#define ROPE_LONGEST 4000 /* and as it is thrown */
#define ROPE_HOOKED 450   /* as it hooks */
#define ROPE_WINDS 24     /* what a frame of up or down changes it by */
#define ROPE_GRAVITY 1000 /* added to the hook's speed down each frame it flies */
#define ROPE_DIRT 11      /* cells of dirt thrown where it hooks */
#define HOOK_SPRITE 84    /* the hook is the first three rows of this 16 x 16 sprite (0x5400 into them) */
#define ROPE_COLOUR 0x3e  /* the line's cells take this colour and the next in turn, the next first */

/* What it costs the original, in instructions (see LIERO_WORK_FRAME), counted on its code. */
#define T_ROPE 450       /* a rope moved, */
#define T_ROPE_DRAWN 900 /* drawn in the two viewports, its line apart, */
#define T_ROPE_CELL 104  /* and a cell of the line, with its shadow, in one viewport */

static long hi(long v)
{
    return (long)((int32_t)v >> 16);
}

/* The 16.16 number with this high word and its own low word. */
static long with_hi(long v, long h)
{
    return (long)(int32_t)((uint32_t)(v & 0xffff) | (uint32_t)(uint16_t)h << 16);
}

/* 0x3192..0x333f, but for the jump: with the change key held, up and down wind the rope in and out, and jump throws it from
   the worm's cell (its place under a cell stays what it was: the original writes the high words alone); without it, jump
   lets it go. A throw takes the jump key out of the table of keys: it is not seen again until let go. Returns whether the
   jump key is seen. */
int liero_rope_keys(struct liero_game *g, int worm, int change, int up, int down, int jump)
{
    struct liero_worm *w = &g->settled.worm[worm];
    struct liero_rope *r = &w->rope;
    if (!jump)
        r->jump_taken = 0;
    jump = jump && !r->jump_taken;
    if (!change) {
        if (jump)
            r->out = r->hooked = 0;
        return jump;
    }
    if (r->out) {
        r->length += (down ? ROPE_WINDS : 0) - (up ? ROPE_WINDS : 0);
        if (r->length < ROPE_SHORTEST)
            r->length = ROPE_SHORTEST;
        if (r->length > ROPE_LONGEST)
            r->length = ROPE_LONGEST;
    }
    if (jump) {
        int angle = (int)(w->aim / CELL);
        r->out = 1;
        r->hooked = 0;
        r->x = with_hi(r->x, hi(w->x));
        r->y = with_hi(r->y, hi(w->y));
        r->vx = liero_aim_part(g, angle, 0) * 4;
        r->vy = liero_aim_part(g, angle, 1) * 4;
        r->length = ROPE_LONGEST;
        r->jump_taken = 1;
    }
    return jump;
}

/* 0x11a30, then 0xa4ba: how far two cells are apart, cut to a whole number, and one more, in 16ths of a cell. */
static long apart(long ax, long ay, long bx, long by)
{
    long square = (ax - bx) * (ax - bx) + (ay - by) * (ay - by), root = 0;
    while ((root + 1) * (root + 1) <= square)
        root++;
    return (root + 1) * 16;
}

/* What a stretched rope pulls with along one axis: four thirds of the way from `from` to `to`, over the length it has. */
static long pull(long to, long from, long length)
{
    return (to - from) * 4 / 3 / length;
}

/* The hook stays on the worm it caught, and goes as it goes. */
static void follow(struct liero_rope *r, const struct liero_worm *caught)
{
    r->vx = caught->vx;
    r->vy = caught->vy;
    r->x = with_hi(r->x, hi(caught->x));
    r->y = with_hi(r->y, hi(caught->y));
}

/* 0xa373: each rope that is out moves, hooks on dirt, rock, the level's edge or the other worm, or falls; one longer than
   its length pulls: its worm (and the worm it caught, the other way) when it is hooked, its own hook when it is not. */
void liero_ropes(struct liero_game *g)
{
    /* `other` is a local the original uses without setting it when the hook is in the ground and on a worm at once: it holds
       what the worm before left there, or first the code segment the call at 0xa379 pushed, which names no worm. The
       memory it then reads is not rebuilt: nothing is done. */
    int worm, i, other = LIERO_WORMS;
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        struct liero_worm *w = &g->settled.worm[worm];
        struct liero_rope *r = &w->rope;
        long x, y, length;
        int c, on_worm;
        if (!r->out)
            continue;
        g->settled.fire.work += T_ROPE;
        r->x += r->vx;
        r->y += r->vy;
        x = hi(r->x);
        y = hi(r->y);
        on_worm = liero_on_worm(g, worm ^ 1, 1, x, y);
        c = liero_cell(g, x, y) & 255;
        if (g->tables.sets[LIERO_SET_DIGGABLE][c] || x < 1 || x >= LIERO_LEVEL_W - 1 || y < 1 || y >= LIERO_LEVEL_H - 1) {
            if (!r->hooked) {
                r->length = ROPE_HOOKED;
                if (g->tables.sets[LIERO_SET_ANY_DIRT][c]) {
                    for (i = 0; i < ROPE_DIRT; i++)
                        liero_throw_dirt(g, c, x, y);
                    other = ROPE_DIRT - 1;
                }
            }
            r->hooked = 1;
            r->vx = r->vy = 0;
            length = apart(x, y, hi(w->x), hi(w->y));
            if (length > r->length) {
                w->vx += pull(r->x, w->x, length);
                w->vy += pull(r->y, w->y, length);
            }
            if (on_worm && other < LIERO_WORMS)
                follow(r, &g->settled.worm[other]);
        } else if (on_worm) {
            struct liero_worm *caught = &g->settled.worm[worm ^ 1];
            long px, py;
            other = worm ^ 1;
            length = apart(hi(caught->x), hi(caught->y), hi(w->x), hi(w->y));
            px = pull(caught->x, w->x, length);
            py = pull(caught->y, w->y, length);
            if (!r->hooked)
                r->length = ROPE_HOOKED;
            r->hooked = 1;
            if (length > r->length) {
                caught->vx -= px;
                caught->vy -= py;
                w->vx += px;
                w->vy += py;
            }
            follow(r, caught);
        } else {
            r->hooked = 0;
            r->vy += ROPE_GRAVITY;
            length = apart(x, y, hi(w->x), hi(w->y));
            if (length > r->length) {
                r->vx -= pull(r->x, w->x, length);
                r->vy -= pull(r->y, w->y, length);
            }
        }
    }
}

/* A cell of a viewport, as a colour or, for a shadow (`colour` 0), four darker if it is one of the dark ones. */
static void mark(unsigned char *pixels, int view, int x, int y, int colour)
{
    unsigned char *p;
    if (x < 0 || x >= 158 || y < 0 || y >= 158)
        return;
    p = &pixels[y * LIERO_WIDTH + 160 * view + x];
    if (colour)
        *p = (unsigned char)colour;
    else if (*p >= 0xa0 && *p <= 0xa3)
        *p = (unsigned char)(*p + 4);
}

/* 0x10fcb, and 0x10d77 for the shadow: a line from (x, y), that cell left out, to the last. Returns how many cells. */
static int line(unsigned char *pixels, int view, int x, int y, int to_x, int to_y, int shadow)
{
    int dx = abs(to_x - x), dy = abs(to_y - y), steps = dx > dy ? dx : dy, over = -(steps / 2), i;
    int sx = to_x > x ? 1 : to_x < x ? -1 : 0, sy = to_y > y ? 1 : to_y < y ? -1 : 0;
    for (i = 1; i <= steps; i++) {
        int turn;
        over += dx > dy ? dy : dx;
        turn = over > 0;
        if (turn)
            over -= steps;
        x += dx > dy || turn ? sx : 0;
        y += dx <= dy || turn ? sy : 0;
        mark(pixels, view, x, y, shadow ? 0 : ROPE_COLOUR + (i & 1));
    }
    return steps;
}

static void hook(const struct liero_game *g, unsigned char *pixels, int view, int left, int top, int shadow)
{
    int x, y;
    for (y = 0; y < 3; y++)
        for (x = 0; x < 16; x++) {
            int c = g->sprites[HOOK_SPRITE * 256 + y * 16 + x];
            if (c)
                mark(pixels, view, left + x, top + y, shadow ? 0 : c);
        }
}

/* A worm's rope in a viewport that starts at (vx, vy): the line, the hook, then the shadow of each, three left and three
   down (what is drawn by then under the shadows included). */
void liero_rope_draw(struct liero_game *g, unsigned char *pixels, int view, int worm, int vx, int vy)
{
    const struct liero_worm *w = &g->settled.worm[worm];
    int x = (int)hi(w->rope.x) - vx, y = (int)hi(w->rope.y) - vy, to_x = (int)hi(w->x) - vx, to_y = (int)hi(w->y) - 1 - vy;
    if (!w->rope.out)
        return;
    g->settled.fire.work += T_ROPE_DRAWN / 2 + (long)T_ROPE_CELL * line(pixels, view, x, y, to_x, to_y, 0);
    hook(g, pixels, view, x - 1, y - 1, 0);
    if (g->settings.shadows) {
        line(pixels, view, x - 3, y + 3, to_x - 3, to_y + 3, 1);
        hook(g, pixels, view, x - 4, y + 2, 1);
    }
}
