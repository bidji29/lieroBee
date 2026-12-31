/* The weapon selection screen's steps (LIERO.EXE 0xaa0a). One pass of the original's loop is one frame: for each worm
   not done, its list is drawn and its keys read (left, right, up, down, fire, in that order); then the retrace is waited
   for and the picture copied to the screen. So the screen shows what the pass before it did.

   A key is taken out of the original's table of keys as it is read, so a held key is one move, but for fire anywhere
   but on DONE!: it is left there (0xb2e5..0xb4a7), and Randomize draws five weapons again on every pass while the key is
   down. The random numbers are the game's own.

   Which step's keys a pass reads depends on how long it has been drawing (see KEY_AT). */

#include <string.h>

#include "liero_game.h"

#define WEAPON_PLACES 40
#define WEAPON_TYPES 37
#define KEY_UP 0
#define KEY_DOWN 1
#define KEY_LEFT 2
#define KEY_RIGHT 3
#define KEY_FIRE 4

/* Time in the DOS machine of the references, in instructions (40000 a millisecond), from the retrace a pass waits for.
   KEY_AT: a key given at the next frame's start is in the table: the retrace begins 37 lines of 800 dots (25.175 MHz)
   before that frame (VGA mode 13h; the capture gives keys at a frame's start, tools/capture/), and the keyboard
   controller hands a byte over BYTE_WAIT (0.3 ms) later (DOSBox's keyboard.cpp). A key of the extended block (the
   arrows, right Ctrl...) is two bytes, so it is there another BYTE_WAIT later. LISTS_AT: the first list's drawing
   begins, the seven swinging colours turned (0x119a9, port waits included) and two copies of 20000 bytes done. After
   each of the first FADE_WAITS retraces the whole palette is written first (0xb4f0 calls 0x1147a), FADE_WRITE more. A
   key read before it is there is as it was the step before.
   What the pass spends is counted by running LIERO.EXE's own loop (0xb4eb to the keys' tests) in an interpreter, and
   nothing here is tuned to the references. It is tight: some passes of the public scripts come within about a hundred instructions of KEY_AT, and
   what the machine's other interrupts take is not counted. */
#define KEY_AT 59030L
#define BYTE_WAIT 12000L
#define LISTS_AT 12347L  /* with the four instructions before the first key's test, and four of the first line's own */
#define WORM_TESTED 38L  /* from a worm's first key test, no key down, to the next worm's list */
#define WORM_SKIPPED 10L /* a worm that is done */
#define FADE_WAITS 33
#define FADE_WRITE 47633L
#define SEEN_LATE 21L   /* the retrace is seen half a turn of the wait late on average */
#define COLOUR_CODE 12L /* "Randomize" is drawn from a text that begins with a code for its colour */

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

static int banned(const struct liero_game *g, unsigned place)
{
    unsigned type = g->ds[LIERO_DS_WEAPON_TYPE + place];
    return type < LIERO_WEAPON_STATES && g->settings.weapon_state[type] != 0;
}

/* Five weapons for a worm, none twice unless fewer than five are allowed. Randomize draws each at random (0xb309);
   as the screen begins, only a slot with no weapon, or one that cannot be kept, is drawn (0xaa5d). */
static void choose(struct liero_game *g, int worm, int again)
{
    unsigned char used[256];
    int slot, allowed = 0, t;
    for (t = 1; t <= WEAPON_TYPES; t++)
        if (g->settings.weapon_state[t] == 0)
            allowed++;
    memset(used, 0, sizeof(used));
    for (slot = 0; slot < 5; slot++) {
        unsigned place = g->places[5 * worm + slot];
        unsigned tries = 0;
        if (again || place == 0)
            place = rnd(g, WEAPON_PLACES) + 1;
        /* (the original would draw on for ever when no weapon is allowed: this stops after a while) */
        while ((banned(g, place) || (allowed >= 5 && used[place])) && ++tries < 10000)
            place = rnd(g, WEAPON_PLACES) + 1;
        used[place] = 1;
        g->places[5 * worm + slot] = (unsigned char)place;
        g->choice[0].place[worm][slot] = (unsigned char)place;
    }
}

void liero_weapons_begin(struct liero_game *g)
{
    int worm;
    memset(g->choice, 0, sizeof(g->choice));
    memset(g->keys_seen, 0, sizeof(g->keys_seen));
    g->weapons_waits = 0;
    /* NEW GAME first draws the way each worm faces (0xf222), then comes to this screen. */
    for (worm = 0; worm < LIERO_WORMS; worm++)
        g->faces_right[worm] = rnd(g, 100) <= 50;
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        memcpy(g->places + 5 * worm, g->settings.weapons[worm], 5);
        choose(g, worm, 0);
    }
    g->choice[1] = g->choice[0];
    g->choice[2] = g->choice[0];
}

/* The loop ends on the pass that reads the last DONE!: it copies its picture, drawn before the keys were read, and
   sets the palette back at once (0xb529..0xb5e3). */
int liero_weapons_shown(const struct liero_game *g, struct liero_choice *shown)
{
    int worm;
    *shown = g->choice[2];
    for (worm = 0; worm < LIERO_WORMS; worm++)
        if (!g->choice[1].done[worm])
            return 1;
    return 0;
}

/* What one line of a list costs the original, in instructions: the text's width taken (0x120a3), then the text drawn
   twice, its shadow first (0x11779, each letter 0x11676), or, on the selected line, a bar (0x11118) and the text once;
   and what the screen's own code does `around` those calls, more for a weapon's line than for Randomize and DONE!. */
static long line_cost(const struct liero_game *g, const unsigned char *s, int length, long around, int selected)
{
    long text = 27, width = 3;
    int i, p;
    for (i = 0; i < length; i++) {
        const unsigned char *letter = g->ds + LIERO_DS_FONT + 64 * ((s[i] - 2) & 255);
        text += 444;
        for (p = 0; p < 7 * 8; p++)
            text += letter[p] != 0;
        width += letter[63];
    }
    return around + 27 + 22 * length + (selected ? 36 + 7 * width + text : 2 * text);
}

static long list_cost(const struct liero_game *g, const struct liero_choice *c, int worm)
{
    int row = c->row[worm], slot;
    long cost = COLOUR_CODE + line_cost(g, (const unsigned char *)"Randomize", 9, row == 0 ? 46 : 49, row == 0) +
                line_cost(g, (const unsigned char *)"DONE!", 5, 51, row == 6);
    for (slot = 1; slot <= 5; slot++) {
        const unsigned char *name =
            g->ds + LIERO_DS_WEAPON_NAMES + 14 * g->ds[LIERO_DS_WEAPON_TYPE + c->place[worm][slot - 1]];
        cost += line_cost(g, name + 1, name[0] > 13 ? 13 : name[0], row == slot ? 78 : 83, row == slot);
    }
    return cost;
}

/* A key as Liero numbers it, the keys of the extended block (the arrows, right Ctrl...) counting from 88. */
static int held(const unsigned char keys[LIERO_KEYS], int liero_key)
{
    int k = liero_key >= 88 ? liero_key + 40 : liero_key;
    return k >= 0 && k < LIERO_KEYS * 8 && (keys[k >> 3] >> (k & 7) & 1);
}

/* Whether a pass that reads `liero_key` at `at` finds it down. */
static int down(const struct liero_game *g, const unsigned char keys[LIERO_KEYS], long at, int liero_key)
{
    long there = KEY_AT + (liero_key >= 88 ? BYTE_WAIT : 0);
    return held(at > there ? keys : g->keys_before, liero_key);
}

/* Left and right go to the next place in the list whose weapon is allowed (0xb07a, 0xb176). The original steps the byte
   at five times the worm plus the line whatever the line is: on Randomize that is the last weapon of the worm before, on
   DONE! the first of the worm after, which keeps its name on the screen. (The first worm's Randomize and the second's
   DONE! reach a byte that is no weapon: not rebuilt.) */
static void step_weapon(struct liero_game *g, int worm, int row, int by)
{
    int at = 5 * worm + row - 1;
    unsigned place, tries = 0;
    if (at < 0 || at >= 5 * LIERO_WORMS)
        return;
    place = g->places[at];
    do
        place = (place - 1 + WEAPON_PLACES + by) % WEAPON_PLACES + 1;
    while (banned(g, place) && ++tries <= WEAPON_PLACES);
    g->places[at] = (unsigned char)place;
    if (row >= 1 && row <= 5)
        g->choice[0].place[worm][row - 1] = (unsigned char)place;
}

void liero_weapons_keys(struct liero_game *g, const unsigned char keys[LIERO_KEYS])
{
    struct liero_choice *c = &g->choice[0];
    /* when each key is tested, after the first (left, right, up, down, fire is the order), none before it being down */
    static const unsigned char tested[] = {[KEY_LEFT] = 0, [KEY_RIGHT] = 7, [KEY_UP] = 13, [KEY_DOWN] = 20, [KEY_FIRE] = 26};
    long at = LISTS_AT + SEEN_LATE;
    int worm;
    if (g->weapons_waits > 0 && g->weapons_waits <= FADE_WAITS) /* the first pass waits for no retrace */
        at += FADE_WRITE;
    if (g->weapons_waits <= FADE_WAITS)
        g->weapons_waits++;
    g->choice[2] = g->choice[1];
    g->choice[1] = g->choice[0];
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        const unsigned char *k = g->settings.keys[worm];
        unsigned now = 0, pressed;
        int row = c->row[worm], key;
        if (c->done[worm]) {
            at += WORM_SKIPPED;
            continue;
        }
        at += list_cost(g, c, worm);
        for (key = KEY_UP; key <= KEY_FIRE; key++)
            now |= (unsigned)down(g, keys, at + tested[key], k[key]) << key;
        at += WORM_TESTED;
        pressed = now & ~(unsigned)g->keys_seen[worm];
        g->keys_seen[worm] = (unsigned char)now;
        if (pressed >> KEY_LEFT & 1)
            step_weapon(g, worm, row, -1);
        if (pressed >> KEY_RIGHT & 1)
            step_weapon(g, worm, row, 1);
        if (pressed >> KEY_UP & 1)
            row = row == 0 ? 6 : row - 1;
        if (pressed >> KEY_DOWN & 1)
            row = row == 6 ? 0 : row + 1;
        c->row[worm] = (unsigned char)row;
        if (now >> KEY_FIRE & 1) {
            if (row == 0)
                choose(g, worm, 1);
            else if (row == 6)
                c->done[worm] = 1;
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
