/* Liero 1.33 rebuilt: the interface of include/liero.h, and the step loop. One call of liero_step is one frame of
   the VGA; the program goes on from the phase the game is in. */

#include <stdlib.h>
#include <string.h>

#include "liero_game.h"

/* After the level is made the menu fades in: the palette goes from black to its own in 32 steps (and stays black for
   the first two), then seven of its entries swing round, one place a step. */
#define FADE_STEPS 32
#define FADE_WAIT 1
#define SWING_FIRST 168
#define SWING_ENTRIES 7
/* The menu's picture goes on screen this many steps after it starts to fade in. */
#define PICTURE_AT 2

/* The original draws nothing while it makes the level, which takes it 48 to 65 steps on the references (it depends on
   the level: its work is not counted here yet). The program waits 67: no step the original leaves black is drawn on,
   and 67 is the first wait of 65 or more after which the palette's seven-step swing is in step with menu-idle's. */
#define LEVEL_STEPS 67

struct liero_game *liero_new(const struct liero_data *data)
{
    struct liero_game *game = calloc(1, sizeof(*game));
    if (!game)
        return NULL;
    game->phase = LIERO_PHASE_START;
    game->start_time = data->start_time;
    game->exe = data->exe;
    game->chr = data->chr;
    game->ds = liero_data_segment(&data->exe);
    if (!game->ds || !liero_read_settings(&game->settings, &data->settings) ||
        !liero_read_tables(&game->tables, &data->exe)) {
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

/* The menu's palette `step` steps after the level was made: faded in by 32nds, then with its swinging entries turned. */
static void menu_palette(const struct liero_game *game, unsigned long step, unsigned char palette[LIERO_PALETTE])
{
    unsigned long fade = step < FADE_WAIT ? 0 : step - FADE_WAIT;
    int i;
    if (fade < FADE_STEPS) {
        for (i = 0; i < LIERO_PALETTE; i++)
            palette[i] = (unsigned char)(game->palette[i] * fade / FADE_STEPS);
        return;
    }
    memcpy(palette, game->palette, LIERO_PALETTE);
    for (i = 0; i < SWING_ENTRIES; i++) {
        unsigned long turned = (i + SWING_ENTRIES - (step - FADE_WAIT - FADE_STEPS) % SWING_ENTRIES) % SWING_ENTRIES;
        memcpy(palette + 3 * (SWING_FIRST + i), game->palette + 3 * (SWING_FIRST + turned), 3);
    }
}

int liero_step(struct liero_game *game, const unsigned char keys[LIERO_KEYS], unsigned char pixels[LIERO_PIXELS],
               unsigned char palette[LIERO_PALETTE])
{
    (void)keys; /* the original reads no key before its menu is there */
    if (!game)
        return 0;
    game->frame++;
    switch (game->phase) {
    case LIERO_PHASE_START:
        start_graphics(game, pixels);
        game->phase = LIERO_PHASE_MAKE_LEVEL;
        if (game->settings.random_level) {
            game->black_steps = LEVEL_STEPS;
            liero_make_level(game);
            liero_draw_menu(game);
        } else {
            game->black_steps = ~0ul; /* a level read from a file is not rebuilt yet */
        }
        break;
    case LIERO_PHASE_MAKE_LEVEL:
        /* The original is making the random level and draws nothing meanwhile. */
        if (game->frame > game->black_steps)
            game->phase = LIERO_PHASE_MENU;
        break;
    case LIERO_PHASE_MENU:
        break;
    }
    if (game->phase == LIERO_PHASE_MENU && game->frame - game->black_steps - 1 == PICTURE_AT)
        memcpy(pixels, game->screen, LIERO_PIXELS);
    if (game->phase == LIERO_PHASE_MENU)
        menu_palette(game, game->frame - game->black_steps - 1, palette);
    else
        memcpy(palette, game->vga.dac, LIERO_PALETTE);
    return 1;
}

void liero_free(struct liero_game *game)
{
    free(game);
}
