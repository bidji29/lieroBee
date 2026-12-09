/* Reading Liero's own files, as given to liero_new. */

#include <string.h>

#include "liero_game.h"

/* LIERO.DAT: the two worms' colours, three bytes each. */
#define SETTINGS_WORM_COLOUR 60

/* LIERO.EXE is a DOS (MZ) program written in Turbo Pascal. Its data segment starts this many paragraphs into the load
   image (the value its start-up code puts in DS), and the load image starts after the header, whose size in paragraphs
   is the word at offset 8. Offsets below are within the data segment. */
#define EXE_DATA_SEGMENT 0x1971
#define DS_COLOUR_BASE 0x68
#define DS_COLOUR_DARK 0x1a2
#define DS_COLOUR_LIGHT 0x1a4
#define DS_COLOUR_CYCLE 0x1a6
#define DS_COLOUR_SWING 0x1a8
#define DS_COLOUR_SWING_SHADE 0x1aa
#define DS_TUNNEL_MASK 0x136a
#define DS_TUNNEL_TEXTURE 0x1374
#define DS_TUNNEL_TEXTURES 0x137e
#define DS_BLOCKS 0x4ba
#define DS_SETS 0x1460 /* five sets of colours, 32 bytes each: bit n of byte n >> 3 says whether colour n is in */
#define DS_NEEDED LIERO_DS_NEEDED

/* LIERO.DAT's other fields that the menu shows, and the name of the options file (a length, then the letters). Which byte
   is which was matched by the order of the menu's lines and the values of this file: the reference confirms the ON/OFF
   and numbers printed, not each byte's name. */
#define SETTINGS_MAX_BONUSES 0
#define SETTINGS_LOADING_TIMES 1
#define SETTINGS_LIVES 3
#define SETTINGS_NAMES_ON_BONUSES 8
#define SETTINGS_MAP 9
#define SETTINGS_SCREEN_SYNC 10
#define SETTINGS_LOAD_CHANGE 11
#define SETTINGS_REGENERATE_LEVEL 12
#define SETTINGS_RANDOM_LEVEL 13
#define SETTINGS_BLOOD 14
#define SETTINGS_SHADOWS 19
#define SETTINGS_OPTIONS_NAME 0x7b
/* The weapon screen's: LIERO.DAT is read to LIERO.EXE's data segment from offset 0x669c on, so these are the offsets of
   the variables that the weapon screen's code (LIERO.EXE 0xaa0a) reads: 0x66dd the weapons, 0x66af the weapon types'
   states, 0x6720 the keys, 0x66ec and 0x6701 the worms' names. */
#define SETTINGS_WEAPON_STATE 19
#define SETTINGS_WEAPONS 65 /* a worm's weapons are places 1..5 from here, five bytes a worm */
#define SETTINGS_HEALTH 76  /* two words: each worm's health */
#define SETTINGS_NAME 80   /* two names of 21 bytes: a length, then the letters */
#define SETTINGS_KEYS 132   /* seven keys a worm, as Liero numbers them */
#define SETTINGS_NEEDED (SETTINGS_KEYS + 14)

int liero_read_settings(struct liero_settings *settings, const struct liero_file *file)
{
    const unsigned char *d = file->data;
    unsigned len;
    if (file->size < SETTINGS_WORM_COLOUR + sizeof(settings->worm_colour) || file->size < SETTINGS_NEEDED)
        return 0;
    memcpy(settings->worm_colour, d + SETTINGS_WORM_COLOUR, sizeof(settings->worm_colour));
    settings->max_bonuses = d[SETTINGS_MAX_BONUSES];
    settings->loading_times = d[SETTINGS_LOADING_TIMES];
    settings->lives = d[SETTINGS_LIVES];
    settings->names_on_bonuses = d[SETTINGS_NAMES_ON_BONUSES];
    settings->map = d[SETTINGS_MAP];
    settings->screen_sync = d[SETTINGS_SCREEN_SYNC];
    settings->load_change = d[SETTINGS_LOAD_CHANGE];
    settings->regenerate_level = d[SETTINGS_REGENERATE_LEVEL];
    settings->random_level = d[SETTINGS_RANDOM_LEVEL];
    settings->blood = d[SETTINGS_BLOOD];
    settings->shadows = d[SETTINGS_SHADOWS];
    len = d[SETTINGS_OPTIONS_NAME];
    if (len > 8)
        len = 8;
    memset(settings->options_name, 0, sizeof(settings->options_name));
    memcpy(settings->options_name, d + SETTINGS_OPTIONS_NAME + 1, len);
    for (len = 0; len < LIERO_WORMS; len++) {
        memcpy(settings->weapons[len], d + SETTINGS_WEAPONS + 5 * len + 1, 5);
        memcpy(settings->keys[len], d + SETTINGS_KEYS + 7 * len, 7);
        memcpy(settings->name[len], d + SETTINGS_NAME + 21 * len, 21);
        if (settings->name[len][0] > 20)
            settings->name[len][0] = 0;
    }
    memcpy(settings->weapon_state, d + SETTINGS_WEAPON_STATE, LIERO_WEAPON_STATES);
    for (len = 0; len < LIERO_WORMS; len++) /* two words at 0x66e8: the health each worm starts with */
        settings->health[len] = (unsigned short)(d[SETTINGS_HEALTH + 2 * len] | d[SETTINGS_HEALTH + 2 * len + 1] << 8);
    return 1;
}

/* The routines that use these tables count on every entry they name being one of the 256. */
static int tables_fit(const struct liero_tables *t)
{
    int w, i;
    for (w = 0; w < LIERO_WORMS; w++) {
        if (t->colour_base[w] < 2 || t->colour_base[w] + 2 >= LIERO_COLOURS)
            return 0;
        if (t->colour_cycle[w] + 6 > LIERO_COLOURS || t->colour_swing[w] + 4 > LIERO_COLOURS)
            return 0;
        for (i = 0; i < 4; i++)
            if (t->colour_base[w] + t->colour_swing_shade[i] >= LIERO_COLOURS)
                return 0;
    }
    for (i = 0; i < 2; i++)
        if (t->colour_light[i] > 63)
            return 0;
    /* The level routines index the sprites with these. */
    if (t->tunnel_mask >= LIERO_SPRITES || t->tunnel_textures == 0 ||
        t->tunnel_texture + t->tunnel_textures > LIERO_SPRITES)
        return 0;
    for (w = 0; w < 3; w++)
        for (i = 0; i < 4; i++)
            if (t->blocks[w][i] >= LIERO_SPRITES)
                return 0;
    return 1;
}

const unsigned char *liero_data_segment(const struct liero_file *exe)
{
    size_t at;
    if (exe->size < 10 || exe->data[0] != 'M' || exe->data[1] != 'Z')
        return NULL;
    at = ((size_t)(exe->data[8] | exe->data[9] << 8) + EXE_DATA_SEGMENT) * 16;
    if (exe->size < at + DS_NEEDED)
        return NULL;
    return exe->data + at;
}

int liero_read_tables(struct liero_tables *tables, const struct liero_file *exe)
{
    const unsigned char *ds;
    size_t at;
    int i, c;
    if (exe->size < 10 || exe->data[0] != 'M' || exe->data[1] != 'Z')
        return 0;
    at = ((size_t)(exe->data[8] | exe->data[9] << 8) + EXE_DATA_SEGMENT) * 16;
    if (exe->size < at + DS_NEEDED)
        return 0;
    ds = exe->data + at;
    memcpy(tables->colour_base, ds + DS_COLOUR_BASE, sizeof(tables->colour_base));
    memcpy(tables->colour_dark, ds + DS_COLOUR_DARK, sizeof(tables->colour_dark));
    memcpy(tables->colour_light, ds + DS_COLOUR_LIGHT, sizeof(tables->colour_light));
    memcpy(tables->colour_cycle, ds + DS_COLOUR_CYCLE, sizeof(tables->colour_cycle));
    memcpy(tables->colour_swing, ds + DS_COLOUR_SWING, sizeof(tables->colour_swing));
    memcpy(tables->colour_swing_shade, ds + DS_COLOUR_SWING_SHADE, sizeof(tables->colour_swing_shade));
    tables->tunnel_mask = ds[DS_TUNNEL_MASK];
    tables->tunnel_texture = ds[DS_TUNNEL_TEXTURE];
    tables->tunnel_textures = ds[DS_TUNNEL_TEXTURES];
    memcpy(tables->blocks, ds + DS_BLOCKS, sizeof(tables->blocks));
    for (i = 0; i < 5; i++)
        for (c = 0; c < LIERO_COLOURS; c++)
            tables->sets[i][c] = (ds[DS_SETS + 32 * i + (c >> 3)] >> (c & 7)) & 1;
    for (c = 0; c < LIERO_COLOURS; c++) {
        tables->sets[LIERO_SET_DIGGABLE][c] = (unsigned char)(tables->sets[LIERO_SET_DIRT][c] | tables->sets[LIERO_SET_DIRT2][c] |
                                                              tables->sets[LIERO_SET_ROCK][c]);
        tables->sets[LIERO_SET_ANY_DIRT][c] = (unsigned char)(tables->sets[LIERO_SET_DIRT][c] | tables->sets[LIERO_SET_DIRT2][c]);
    }
    return tables_fit(tables);
}
