/* The game itself, from its first screen. Steps are counted from the first screen of the game (gs is 0 there). The first
   150 steps or so show the two viewports as they are, the worms not there yet, and a bar in each status area that fills
   as they load; the palette's moving colours turn once in four steps. */

#include <string.h>

#include "liero_game.h"

/* The loading bar is 100 cells long and fills in LOADING_STEPS steps, from the step after the first. */
#define LOADING_STEPS 148

/* The palette's 256 colours written by the program, in instructions (see liero_game.h, LIERO_WORK_STEP). */
#define WHITER_WORK 20000L /* 0x11545: made whiter */
#define PLAIN_WORK 10000L  /* 0x118ee: as they are */

int liero_loading_length(unsigned long gs)
{
    unsigned long done = gs > 1 ? gs - 1 : 0, cells;
    cells = (done * 100 + LOADING_STEPS - 1) / LOADING_STEPS;
    return cells > 100 ? 100 : (int)cells;
}

/* The palette's colours that move in the game, each a group of entries turned one place to the right (the last takes
   the first's place) once in four steps, the third step after the first screen being the first of them: the blue
   worm's three lighter shades (the fourth entry of its swing does not move), the green worm's four, a red sweep of eight
   entries and a grey one of four. */
static const struct {
    unsigned first, size;
} turning[] = {{129, 3}, {133, 4}, {152, 8}, {168, 4}};

void liero_game_palette(const struct liero_game *g, unsigned long gs, unsigned char palette[LIERO_PALETTE])
{
    const struct liero_fire *f = &g->settled.fire;
    unsigned long turns = (gs + 1) / 4 - f->white_turns;
    unsigned char written[LIERO_PALETTE];
    unsigned i, e, c;
    for (i = 0; i < LIERO_PALETTE; i++) /* 0x11545: each colour goes towards white, 63, by so many 32nds */
        written[i] = (unsigned char)((g->palette[i] * (32 - f->white) + 63 * f->white) >> 5);
    memcpy(palette, written, LIERO_PALETTE);
    for (i = 0; i < sizeof(turning) / sizeof(turning[0]); i++) {
        unsigned size = turning[i].size, shift = (unsigned)(turns % size);
        for (e = 0; e < size; e++)
            for (c = 0; c < 3; c++)
                palette[3 * (turning[i].first + (e + shift) % size) + c] = written[3 * (turning[i].first + e) + c];
    }
}

/* 0xa33b: as a frame is shown, after the colours turned, while an explosion's flash lasts the whole palette is written
   again from the game's own, that much whiter, and the flash goes down by one; from 1 it is written once more as it is.
   What had turned is back in its place each time. This comes before the next frame's work, and holds it back. */
void liero_game_flash(struct liero_game *g, unsigned long gs)
{
    struct liero_fire *f = &g->settled.fire;
    f->palette_work = 0;
    if (f->flash <= 0)
        return;
    f->palette_work = WHITER_WORK + (f->flash > 1 ? 0 : PLAIN_WORK);
    f->white = f->flash > 1 ? f->flash : 0;
    f->white_turns = (gs + 1) / 4;
    f->flash--;
}
