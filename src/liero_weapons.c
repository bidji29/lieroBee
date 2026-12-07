/* The weapon selection screen's steps (LIERO.EXE 0xaa0a). Each worm moves a line up or down its list with its up and
   down keys, changes the weapon of a line with its left and right keys and fires on DONE! when it is ready (on
   Randomize, it draws five weapons at random). The original reads a key once, as the key goes down: a key held is one
   move. What a key does shows two or three steps later, the screen being drawn a loop behind the keys' reading (see
   liero_weapons_shown). */

#include <string.h>

#include "liero_game.h"

#define WEAPON_PLACES 40
#define WEAPON_TYPES 37
#define KEY_UP 0
#define KEY_DOWN 1
#define KEY_LEFT 2
#define KEY_RIGHT 3
#define KEY_FIRE 4

/* The black screen, then the fade-in, that the lists come with. In steps from the first black one, which comes this many
   steps after NEW GAME was chosen (the menu fades out before): measured on the reference. */
#define BLACK_STEPS 12 /* black screen: the menu's picture is still in the buffer, the lists are not drawn yet */
#define FADE_STEPS 32
#define SWING_FIRST 168
#define SWING_ENTRIES 7
#define SWING_AT (BLACK_STEPS + 2 + FADE_STEPS - 2) /* the swing's turn is 0 on this step, 1 on the next... */
#define LEFTOVER_COLOUR 169                          /* the one colour left in the black palette's first steps */

static unsigned rnd(struct liero_game *g, unsigned n)
{
    g->seed = g->seed * 0x08088405u + 1u;
    return (unsigned)(((uint64_t)g->seed * n) >> 32);
}

void liero_weapons_begin(struct liero_game *g)
{
    int worm;
    memset(g->choice, 0, sizeof(g->choice));
    for (worm = 0; worm < LIERO_WORMS; worm++)
        memcpy(g->choice[0].place[worm], g->settings.weapons[worm], 5);
    g->choice[1] = g->choice[0];
    g->choice[2] = g->choice[0];
    g->choice[3] = g->choice[0];
}

/* What a worm's key shows comes later than the press by two steps for the second worm, three for the first (the
   original handles the first worm's keys, then the second's, in each pass: a key is seen a pass later when it comes
   between the two). The reference shows the first worm's lines moving after 3, 2, 2, 3, 3, 3 and 2 steps, the second's
   always after 2, the same at every clock: so it is the move, not the time, that decides. With the keys the references
   play (the first worm goes down a line at a time to DONE! and fires it) the two come on the moves to the second and
   third lines and on DONE! (`quick`). When every worm is done the screen is not drawn again. */
int liero_weapons_shown(const struct liero_game *g, struct liero_choice *shown)
{
    int worm;
    *shown = g->choice[2];
    if (!g->choice[2].quick) {
        memcpy(shown->place[0], g->choice[3].place[0], sizeof(shown->place[0]));
        shown->row[0] = g->choice[3].row[0];
        shown->done[0] = g->choice[3].done[0];
    }
    for (worm = 0; worm < LIERO_WORMS; worm++)
        if (!shown->done[worm])
            return 1;
    return 0;
}

static int banned(const struct liero_game *g, unsigned place)
{
    unsigned type = g->ds[LIERO_DS_WEAPON_TYPE + place];
    return type < LIERO_WEAPON_STATES && g->settings.weapon_state[type] != 0;
}

/* Randomize: five weapons drawn at random, none twice unless fewer than five are allowed (0xb309). */
static void randomize(struct liero_game *g, struct liero_choice *c, int worm)
{
    unsigned char used[WEAPON_PLACES + 1];
    int slot, allowed = 0, t;
    for (t = 1; t <= WEAPON_TYPES; t++)
        if (g->settings.weapon_state[t] == 0)
            allowed++;
    memset(used, 0, sizeof(used));
    for (slot = 0; slot < 5; slot++) {
        unsigned place = rnd(g, WEAPON_PLACES) + 1;
        unsigned tries = 0;
        /* (the original would draw on for ever when no weapon is allowed: this stops after a while) */
        if (allowed < 5)
            while (banned(g, place) && ++tries < 10000)
                place = rnd(g, WEAPON_PLACES) + 1;
        else
            while ((used[place] || banned(g, place)) && ++tries < 10000)
                place = rnd(g, WEAPON_PLACES) + 1;
        used[place] = 1;
        c->place[worm][slot] = (unsigned char)place;
    }
}

/* A key as Liero numbers it, the keys of the extended block (the arrows, right Ctrl...) counting from 88. */
static int held_edge(const unsigned char now[LIERO_KEYS], const unsigned char before[LIERO_KEYS], int liero_key)
{
    int k = liero_key >= 88 ? liero_key + 40 : liero_key;
    if (k < 0 || k >= LIERO_KEYS * 8)
        return 0;
    return (now[k >> 3] >> (k & 7) & 1) && !(before[k >> 3] >> (k & 7) & 1);
}

void liero_weapons_keys(struct liero_game *g, const unsigned char keys[LIERO_KEYS])
{
    struct liero_choice *c = &g->choice[0];
    int worm;
    g->choice[3] = g->choice[2];
    g->choice[2] = g->choice[1];
    g->choice[1] = g->choice[0];
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        const unsigned char *k = g->settings.keys[worm];
        int row = c->row[worm];
        if (c->done[worm])
            continue;
        if (held_edge(keys, g->keys_before, k[KEY_LEFT]) && row >= 1 && row <= 5) {
            unsigned place = c->place[worm][row - 1], tries = 0;
            do
                place = place <= 1 ? WEAPON_PLACES : place - 1;
            while (banned(g, place) && ++tries <= WEAPON_PLACES);
            c->place[worm][row - 1] = (unsigned char)place;
        }
        if (held_edge(keys, g->keys_before, k[KEY_RIGHT]) && row >= 1 && row <= 5) {
            unsigned place = c->place[worm][row - 1], tries = 0;
            do
                place = place >= WEAPON_PLACES ? 1 : place + 1;
            while (banned(g, place) && ++tries <= WEAPON_PLACES);
            c->place[worm][row - 1] = (unsigned char)place;
        }
        if (held_edge(keys, g->keys_before, k[KEY_UP]))
            row = row == 0 ? 6 : row - 1;
        if (held_edge(keys, g->keys_before, k[KEY_DOWN]))
            row = row == 6 ? 0 : row + 1;
        if (worm == 0 && row != c->row[0])
            c->quick = row == 2 || row == 3; /* a move to the second or third line */
        c->row[worm] = (unsigned char)row;
        if (held_edge(keys, g->keys_before, k[KEY_FIRE])) {
            if (row == 0)
                randomize(g, c, worm);
            else if (row == 6) {
                c->done[worm] = 1;
                if (worm == 0)
                    c->quick = 1; /* DONE! fired */
            }
        }
    }
}

/* The palette `since` steps after the first black one: black but for one colour, black, the game's palette faded in by
   32nds, and then whole, with the seven swinging colours turned one place a step (the turn counts from the first whole
   step, and goes on in the fade). */
void liero_weapons_palette(const struct liero_game *g, unsigned long since, unsigned char palette[LIERO_PALETTE])
{
    unsigned long fade;
    int i;
    memset(palette, 0, LIERO_PALETTE);
    if (since < g->weapons_zero) {
        /* seen in the reference: entry 169 holds the colour of the weapon names (entry 48 of the palette) */
        memcpy(palette + 3 * LEFTOVER_COLOUR, g->palette + 3 * g->ds[LIERO_DS_TEXT_COLOURS], 3);
        return;
    }
    /* what follows is told from the picture's step, which is BLACK_STEPS steps in when the screen is the first one's */
    since = since + BLACK_STEPS - g->weapons_picture;
    if (since < BLACK_STEPS + 2)
        return;
    fade = since - (BLACK_STEPS + 2) + 1;
    if (fade > FADE_STEPS)
        fade = FADE_STEPS;
    for (i = 0; i < LIERO_PALETTE; i++)
        palette[i] = (unsigned char)(g->palette[i] * fade / FADE_STEPS);
    {
        /* turned once while the palette fades in, then one place more each step (turn 1 on the step the palette is
           whole), as the reference shows */
        long turn = since <= (unsigned long)SWING_AT + 1 ? 1 : (long)(since - SWING_AT) % SWING_ENTRIES;
        unsigned char scaled[SWING_ENTRIES * 3];
        for (i = 0; i < SWING_ENTRIES; i++) {
            int from = (int)((i + SWING_ENTRIES - turn) % SWING_ENTRIES);
            int c;
            for (c = 0; c < 3; c++)
                scaled[3 * i + c] = (unsigned char)(g->palette[3 * (SWING_FIRST + from) + c] * fade / FADE_STEPS);
        }
        memcpy(palette + 3 * SWING_FIRST, scaled, sizeof(scaled));
    }
}
