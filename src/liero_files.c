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
#define DS_NEEDED (DS_COLOUR_SWING_SHADE + 4)

int liero_read_settings(struct liero_settings *settings, const struct liero_file *file)
{
    if (file->size < SETTINGS_WORM_COLOUR + sizeof(settings->worm_colour))
        return 0;
    memcpy(settings->worm_colour, file->data + SETTINGS_WORM_COLOUR, sizeof(settings->worm_colour));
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
    return 1;
}

int liero_read_tables(struct liero_tables *tables, const struct liero_file *exe)
{
    const unsigned char *ds;
    size_t at;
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
    return tables_fit(tables);
}
