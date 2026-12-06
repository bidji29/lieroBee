/* The game itself, from its first screen. Steps are counted from the first screen of the game (gs is 0 there). The first
   150 steps or so show the two viewports as they are, the worms not there yet, and a bar in each status area that fills
   as they load; the palette's moving colours turn once in four steps. */

#include <string.h>

#include "liero_game.h"

/* The loading bar is 100 cells long and fills in LOADING_STEPS steps, from the step after the first. */
#define LOADING_STEPS 148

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
    unsigned long turns = (gs + 1) / 4;
    unsigned i, e, c;
    memcpy(palette, g->palette, LIERO_PALETTE);
    for (i = 0; i < sizeof(turning) / sizeof(turning[0]); i++) {
        unsigned size = turning[i].size, shift = (unsigned)(turns % size);
        for (e = 0; e < size; e++)
            for (c = 0; c < 3; c++)
                palette[3 * (turning[i].first + (e + shift) % size) + c] = g->palette[3 * (turning[i].first + e) + c];
    }
}
