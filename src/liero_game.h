/* The program's own types, shared by its files. Liero 1.33 rebuilt: struct liero_game holds the whole state of one
   run (nothing is kept in static variables). */

#ifndef LIERO_GAME_H
#define LIERO_GAME_H

#include "liero.h"

#define LIERO_WORMS 2
#define LIERO_COLOURS 256

/* The VGA's colour registers (the DAC): what the program shows as the palette. */
struct liero_vga {
    unsigned char dac[LIERO_PALETTE];
};

/* What the program reads of LIERO.DAT, the settings it starts with (more fields come as they are found). */
struct liero_settings {
    unsigned char worm_colour[LIERO_WORMS][3]; /* each worm's own colour: red, green, blue, 0..63 */
};

/* The constant tables of LIERO.EXE's data segment (more come as they are found). */
struct liero_tables {
    unsigned char colour_base[LIERO_WORMS];  /* the palette entry that holds a worm's own colour */
    unsigned char colour_dark[2];            /* how much of it stays in the two darker shades, in 64ths */
    unsigned char colour_light[2];           /* how far the two lighter shades go to white, in 64ths */
    unsigned char colour_cycle[LIERO_WORMS]; /* where six entries repeat the three middle shades */
    unsigned char colour_swing[LIERO_WORMS]; /* where four entries swing through the upper shades */
    unsigned char colour_swing_shade[4];     /* which shade each of those four takes, from the worm's own up */
};

/* What the program is doing; one call of liero_step goes on with it by one frame. */
enum liero_phase {
    LIERO_PHASE_START,      /* just started from DOS: the graphics mode is not set yet */
    LIERO_PHASE_MAKE_LEVEL, /* the random level behind the menu is being made; the screen stays blank */
};

struct liero_game {
    enum liero_phase phase;
    unsigned long frame;  /* frames shown since step 1 */
    long long start_time; /* the PC's clock when DOS started */
    struct liero_settings settings;
    struct liero_tables tables;
    struct liero_vga vga;
};

/* liero_files.c: 0 when a file is not what the program expects. */
int liero_read_settings(struct liero_settings *settings, const struct liero_file *file);
int liero_read_tables(struct liero_tables *tables, const struct liero_file *exe);

/* liero_vga.c */
void liero_vga_set_mode_13h(struct liero_vga *vga, unsigned char pixels[LIERO_PIXELS]);
void liero_vga_set_colour(struct liero_vga *vga, unsigned entry, const unsigned char rgb[3]);

/* liero_colours.c */
void liero_set_worm_colours(struct liero_game *game, int worm);

#endif
