/* The colours of a worm: from the one colour the settings give it, the original makes its shades and copies of them in
   other entries of the palette (the routine at file offset 0x1d5b of LIERO.EXE). */

#include <string.h>

#include "liero_game.h"

static void set_entry(struct liero_game *game, unsigned entry, const unsigned char rgb[3])
{
    liero_vga_set_colour(&game->vga, entry, rgb);
}

/* The colour now in an entry, copied out so that it can be written to another. */
static void copy_entry(struct liero_game *game, unsigned to, unsigned from)
{
    unsigned char rgb[3];
    memcpy(rgb, game->vga.dac + 3 * from, 3);
    set_entry(game, to, rgb);
}

void liero_set_worm_colours(struct liero_game *game, int worm)
{
    const struct liero_tables *t = &game->tables;
    const unsigned char *own = game->settings.worm_colour[worm];
    unsigned base = t->colour_base[worm];
    unsigned char rgb[3];
    unsigned i;
    int c;

    set_entry(game, base, own);
    for (i = 0; i < 2; i++) { /* two darker shades, below the worm's own entry */
        for (c = 0; c < 3; c++)
            rgb[c] = (unsigned char)((own[c] * t->colour_dark[i]) >> 6);
        set_entry(game, base - 2 + i, rgb);
    }
    for (i = 0; i < 2; i++) { /* two lighter shades, above it */
        for (c = 0; c < 3; c++)
            rgb[c] = (unsigned char)((own[c] * (63 - t->colour_light[i]) + t->colour_light[i] * 63) >> 6);
        set_entry(game, base + 1 + i, rgb);
    }
    for (i = 0; i < 6; i++)
        copy_entry(game, t->colour_cycle[worm] + i, base - 1 + i % 3);
    for (i = 0; i < 4; i++)
        copy_entry(game, t->colour_swing[worm] + i, base + t->colour_swing_shade[i]);
}
