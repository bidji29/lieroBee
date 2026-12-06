/* Liero 1.33 rebuilt: the interface of include/liero.h, and the step loop. One call of liero_step is one frame of
   the VGA; the program goes on from the phase the game is in. */

#include <stdlib.h>
#include <string.h>

#include "liero_game.h"

struct liero_game *liero_new(const struct liero_data *data)
{
    struct liero_game *game = calloc(1, sizeof(*game));
    if (!game)
        return NULL;
    game->phase = LIERO_PHASE_START;
    game->start_time = data->start_time;
    if (!liero_read_settings(&game->settings, &data->settings) || !liero_read_tables(&game->tables, &data->exe)) {
        free(game);
        return NULL;
    }
    return game;
}

/* What the original does before its first frame is over: the graphics mode, then the worms' colours over the BIOS's. */
static void start_graphics(struct liero_game *game, unsigned char pixels[LIERO_PIXELS])
{
    int worm;
    liero_vga_set_mode_13h(&game->vga, pixels);
    for (worm = 0; worm < LIERO_WORMS; worm++)
        liero_set_worm_colours(game, worm);
}

int liero_step(struct liero_game *game, const unsigned char keys[LIERO_KEYS], unsigned char pixels[LIERO_PIXELS],
               unsigned char palette[LIERO_PALETTE])
{
    (void)keys; /* the original reads no key before its menu is there */
    if (!game)
        return 0;
    switch (game->phase) {
    case LIERO_PHASE_START:
        start_graphics(game, pixels);
        game->phase = LIERO_PHASE_MAKE_LEVEL;
        break;
    case LIERO_PHASE_MAKE_LEVEL:
        /* The original is making the random level and draws nothing meanwhile. Making it, which ends this phase and
           brings the menu, is not rebuilt yet: until then the screen stays as the start left it. */
        break;
    }
    game->frame++;
    memcpy(palette, game->vga.dac, LIERO_PALETTE);
    return 1;
}

void liero_free(struct liero_game *game)
{
    free(game);
}
