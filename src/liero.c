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

/* The keys of the menu that matter here: the arrows choose an item, Enter takes it; NEW GAME is the first. */
#define KEY_ENTER 28
#define KEY_UP 200
#define KEY_DOWN 208
/* After Enter on NEW GAME, the menu fades out (this many steps) and the weapon screen's first black step comes. */
#define MENU_LEAVES 34
/* ... and fades out from the second step after Enter. */
#define MENU_FADES 2

struct liero_game *liero_new(const struct liero_data *data)
{
    struct liero_game *game = calloc(1, sizeof(*game));
    if (!game)
        return NULL;
    game->phase = LIERO_PHASE_START;
    game->start_time = data->start_time;
    game->exe = data->exe;
    game->chr = data->chr;
    game->names_file = data->names;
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

/* How many steps the menu has been drawn at a step, its picture and fade lagging the black ones by menu_lag. */
static unsigned long menu_step(const struct liero_game *game, unsigned long frame)
{
    unsigned long since = frame - game->black_steps - 1;
    return since > game->menu_lag ? since - game->menu_lag : 0;
}

static int pressed(const unsigned char keys[LIERO_KEYS], const unsigned char before[LIERO_KEYS], int key)
{
    return (keys[key >> 3] >> (key & 7) & 1) && !(before[key >> 3] >> (key & 7) & 1);
}

/* The menu reads its keys once the picture is there: the arrows move the selected item, Enter on NEW GAME leaves. */
static void menu_keys(struct liero_game *game, const unsigned char keys[LIERO_KEYS])
{
    if (pressed(keys, game->keys_before, KEY_DOWN))
        game->menu_row = (unsigned char)((game->menu_row + 1) % LIERO_MENU_ITEMS);
    if (pressed(keys, game->keys_before, KEY_UP))
        game->menu_row = (unsigned char)((game->menu_row + LIERO_MENU_ITEMS - 1) % LIERO_MENU_ITEMS);
    if (pressed(keys, game->keys_before, KEY_ENTER) && game->menu_row == 0) {
        game->phase = LIERO_PHASE_WEAPONS;
        game->enter_frame = game->frame;
        liero_weapons_begin(game);
    }
}

int liero_step(struct liero_game *game, const unsigned char keys[LIERO_KEYS], unsigned char pixels[LIERO_PIXELS],
               unsigned char palette[LIERO_PALETTE])
{
    if (!game)
        return 0;
    game->frame++;
    switch (game->phase) {
    case LIERO_PHASE_START:
        start_graphics(game, pixels);
        game->phase = LIERO_PHASE_MAKE_LEVEL;
        if (game->settings.random_level) {
            game->black_steps = ~0ul; /* until the level is made */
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
    case LIERO_PHASE_WEAPONS:
    case LIERO_PHASE_GAME:
        break;
    }
    if (game->phase == LIERO_PHASE_MENU && menu_step(game, game->frame) >= PICTURE_AT)
        menu_keys(game, keys);
    /* What a key did shows two steps later: the screen is drawn a loop behind the keys' reading. */
    game->menu_rows[2] = game->menu_rows[1];
    game->menu_rows[1] = game->menu_rows[0];
    game->menu_rows[0] = game->menu_row;
    if (game->phase == LIERO_PHASE_GAME) {
        unsigned long gs = game->frame - game->game_frame;
        int length = liero_loading_length(gs);
        if (gs == 0) {
            liero_draw_game(game, pixels);
            game->loading_drawn = 0;
            liero_settle(game);
        }
        /* The keys of LIERO_KEY_LAG steps ago are the ones this step's screen shows. */
        if (game->waits > 0) { /* the frame made on an earlier step is not shown yet: the original is still at it */
            game->late++;
            if (--game->waits == 0)
                memcpy(pixels, game->made, LIERO_PIXELS);
        } else if (gs >= LIERO_SETTLES_AT) {
            unsigned long frame = gs - game->late - LIERO_SETTLES_AT + 1;
            /* The worms read the keys just before those of the next step come in: a frame that starts late, after an
               explosion's flash wrote the palette, finds these. (Measured on clock-cycle-1's step 916 alone, where the
               flash ends and the palette is written twice; that one writing is enough is supposed.) */
            unsigned long lag = game->settled.fire.palette_work > 0 ? LIERO_KEY_LAG - 1 : LIERO_KEY_LAG;
            memcpy(game->made, pixels, LIERO_PIXELS);
            liero_settled_frame(game, frame, game->keys_past[(gs + LIERO_KEY_LAG - lag) % LIERO_KEY_LAG]);
            /* The drawing reads the table of keys again (0x999b), later in the frame than the worms' moves, and finds
               there the keys of the step after theirs: measured on the references, as LIERO_KEY_LAG is. */
            liero_draw_settled(game, game->made, frame, game->keys_past[(gs + LIERO_KEY_LAG - 1) % LIERO_KEY_LAG]);
            game->waits = (unsigned long)((LIERO_WORK_FRAME + game->settled.fire.work) / LIERO_WORK_STEP);
            if (game->waits == 0)
                memcpy(pixels, game->made, LIERO_PIXELS);
        } else
            liero_draw_early_bonuses(game, pixels, gs);
        memcpy(game->keys_past[gs % LIERO_KEY_LAG], keys, LIERO_KEYS);
        if (length != game->loading_drawn) {
            liero_draw_loading(game, pixels, length);
            game->loading_drawn = length;
        }
        if (gs >= LIERO_SETTLES_AT && game->waits == 0)
            liero_game_flash(game, gs - game->late);
        liero_game_palette(game, gs - game->late - (game->waits > 0), palette); /* turned as the frame is shown */
    } else if (game->phase == LIERO_PHASE_WEAPONS && game->frame > game->enter_frame) {
        unsigned long since = game->frame - game->enter_frame;
        if (since >= MENU_LEAVES) {
            since -= MENU_LEAVES;
            struct liero_choice shown;
            int over = 0;
            if (since >= game->weapons_picture) /* the loop that reads the keys begins with the picture */
                liero_weapons_keys(game, keys);
            if (since == game->weapons_picture)
                liero_draw_weapons(game, &game->choice[0], pixels, 0);
            else if (since > game->weapons_picture) {
                over = !liero_weapons_shown(game, &shown);
                liero_draw_weapons(game, &shown, pixels, 1);
            }
            if (over) {
                memcpy(palette, game->palette, LIERO_PALETTE); /* every worm is done: the palette is reset */
                game->phase = LIERO_PHASE_GAME;               /* and the game's first screen comes next */
                game->game_frame = game->frame + 1;
            } else
                liero_weapons_palette(game, since, palette);
        } else if (since >= MENU_FADES) {
            /* The menu fades out from the second step after NEW GAME: its palette, the swing back to its first place, by
               32nds less and less (31 on the third step). */
            unsigned long left = MENU_LEAVES - since;
            int i;
            for (i = 0; i < LIERO_PALETTE; i++)
                palette[i] = (unsigned char)(game->palette[i] * left / FADE_STEPS);
        } else {
            menu_palette(game, menu_step(game, game->frame), palette);
        }
    } else if (game->phase == LIERO_PHASE_MENU || game->phase == LIERO_PHASE_WEAPONS) {
        unsigned long step = menu_step(game, game->frame);
        if (step == PICTURE_AT)
            memcpy(pixels, game->screen, LIERO_PIXELS);
        else if (step == PICTURE_AT - 1 && game->frame - game->black_steps - 1 >= game->menu_lag)
            memcpy(pixels, game->views_base, LIERO_PIXELS); /* drawn in two goes: viewports and status, then the menu */
        else if (step > PICTURE_AT && game->menu_rows[2] != game->menu_shown) {
            game->menu_shown = game->menu_rows[2];
            liero_draw_menu_items(game, pixels, game->menu_shown);
        }
        menu_palette(game, step, palette);
        /* The first black frame may catch the palette half written: the colours not yet reached are the first screen's. */
        if (game->frame == game->black_steps + 1 && game->black_written < LIERO_PALETTE / 3)
            memcpy(palette + 3 * game->black_written, game->vga.dac + 3 * game->black_written,
                   LIERO_PALETTE - 3 * (size_t)game->black_written);
    } else {
        memcpy(palette, game->vga.dac, LIERO_PALETTE);
    }
    memcpy(game->keys_before, keys, LIERO_KEYS);
    return 1;
}

void liero_free(struct liero_game *game)
{
    free(game);
}
