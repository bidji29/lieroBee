/* The program's own types, shared by its files. Liero 1.33 rebuilt: struct liero_game holds the whole state of one
   run (nothing is kept in static variables). */

#ifndef LIERO_GAME_H
#define LIERO_GAME_H

#include <stdint.h>

#include "liero.h"

#define LIERO_WORMS 2
#define LIERO_COLOURS 256

/* The random level: 504 x 350 cells, one byte each, which is the palette index drawn for the cell. */
#define LIERO_LEVEL_W 504
#define LIERO_LEVEL_H 350
#define LIERO_LEVEL_CELLS (LIERO_LEVEL_W * LIERO_LEVEL_H)
#define LIERO_LEVEL_PAD 1024 /* the original reads a little beyond the last row; the program reads zeros there */
#define LIERO_SPRITES 108    /* the 16 x 16 sprites of LIERO.CHR */
#define LIERO_SETS 7
#define LIERO_WEAPON_STATES 41 /* by weapon type, 1..40 */
#define LIERO_NAME_MAX 21
#define LIERO_MENU_ITEMS 3 /* NEW GAME, OPTIONS, QUIT TO OS */
#define LIERO_IMAGE_MAX 131072 /* room for LIERO.EXE's image in memory: 129,856 bytes */

/* Places in LIERO.EXE's data segment that more than one file reads. */
#define LIERO_DS_FONT 0x19a6    /* the text font: 64 bytes a character (7 rows of 8 pixels, then the width at 63) */
#define LIERO_DS_PALETTE 0x5826 /* the palette of the game (256 x 3 bytes, 0..63) */
#define LIERO_DS_NEEDED (LIERO_DS_PALETTE + LIERO_PALETTE)
/* The weapon screen's tables in the data segment. */
#define LIERO_DS_VIEW_X 0x24      /* two words: where each worm's list stands, x */
#define LIERO_DS_TEXT_COLOURS 0x206 /* weapon name, selected weapon name, DONE!, selected DONE! (colours) */
#define LIERO_DS_WEAPON_NAMES 0x7e8 /* 14 bytes a weapon type: a length, then the letters */
#define LIERO_DS_WEAPON_TYPE 0xa9d  /* the weapon type of each place (1..40) of the weapon list */
#define LIERO_DS_WEAPON_SIGHT 0xb3d /* a byte for each weapon type: 1 when it has a sight */
#define LIERO_DS_WEAPON_COLOUR 0x11cd /* a byte for each weapon type: a pixel bullet's colour, and the LASER's beam's */
#define LIERO_LASER 29 /* the weapon type with a beam: the original tests for its number (0x3ccb, 0x95fe) */

/* The sets of colours the level routines test cells against: the first five are tables of LIERO.EXE, the last two are
   unions the original makes when it starts. */
#define LIERO_SET_DIRT 0   /* dirt, and the colour a tunnel's edge turns to */
#define LIERO_SET_DIRT2 1  /* the second kind of dirt */
#define LIERO_SET_ROCK 2   /* rock, which nothing may be put on */
#define LIERO_SET_SOLID 3  /* unused so far */
#define LIERO_SET_DARK 4   /* the dark texture's colours */
#define LIERO_SET_DIGGABLE 5 /* dirt, second dirt and rock */
#define LIERO_SET_ANY_DIRT 6 /* dirt and second dirt */

/* The VGA's colour registers (the DAC): what the program shows as the palette. */
struct liero_vga {
    unsigned char dac[LIERO_PALETTE];
};

/* What the program reads of LIERO.DAT, the settings it starts with (more fields come as they are found). */
struct liero_settings {
    unsigned char worm_colour[LIERO_WORMS][3]; /* each worm's own colour: red, green, blue, 0..63 */
    unsigned char max_bonuses;
    unsigned char loading_times; /* in percent */
    unsigned char lives;
    unsigned char names_on_bonuses;
    unsigned char map;
    unsigned char screen_sync;
    unsigned char load_change;
    unsigned char regenerate_level;
    unsigned char random_level; /* the level is made at random (otherwise it is read from a file) */
    unsigned char blood;        /* in percent */
    unsigned char shadows;
    unsigned char options_name[9]; /* the name of the options file, as a text */
    unsigned short health[LIERO_WORMS];          /* the health each worm starts with */
    unsigned char weapons[LIERO_WORMS][5];      /* each worm's five weapons, as places 1..40 of the weapon list */
    unsigned char weapon_state[LIERO_WEAPON_STATES]; /* by weapon type: 0 is allowed (anything else is not) */
    unsigned char keys[LIERO_WORMS][7];          /* each worm's keys: up, down, left, right, fire, change, jump */
    unsigned char name[LIERO_WORMS][21];         /* a worm's name given in the file: a length, then the letters */
};

/* The constant tables of LIERO.EXE's data segment (more come as they are found). */
struct liero_tables {
    unsigned char colour_base[LIERO_WORMS];  /* the palette entry that holds a worm's own colour */
    unsigned char colour_dark[2];            /* how much of it stays in the two darker shades, in 64ths */
    unsigned char colour_light[2];           /* how far the two lighter shades go to white, in 64ths */
    unsigned char colour_cycle[LIERO_WORMS]; /* where six entries repeat the three middle shades */
    unsigned char colour_swing[LIERO_WORMS]; /* where four entries swing through the upper shades */
    unsigned char colour_swing_shade[4];     /* which shade each of those four takes, from the worm's own up */
    unsigned char tunnel_mask;               /* the sprite that cuts tunnels */
    unsigned char tunnel_texture;            /* the first of the sprites that fill them */
    unsigned char tunnel_textures;           /* how many */
    unsigned char blocks[3][4];              /* the sprites of the three rock blocks, 2 x 2 */
    unsigned char sets[LIERO_SETS][LIERO_COLOURS]; /* sets of colours (1 for a member), see liero_level.c */
};

/* What the level routines do, counted, to tell how long the original takes to make the level (see liero_level.c). */
enum liero_event {
    LIERO_EV_A_STAMP, LIERO_EV_A_Z, LIERO_EV_A_XLO, LIERO_EV_A_XHI, LIERO_EV_A_YLO, LIERO_EV_A_YHI, LIERO_EV_A_MIX,
    LIERO_EV_PS_CALL, LIERO_EV_PS_ROW, LIERO_EV_PS_ROWSKIP, LIERO_EV_PS_EXIT, LIERO_EV_PS_XLO, LIERO_EV_PS_XHI,
    LIERO_EV_PS_ZERO,
    LIERO_EV_STONE, LIERO_EV_BLK_OUTER, LIERO_EV_BLK_ATT, LIERO_EV_BLK_ATTY, LIERO_EV_BLK_PLACE, LIERO_EV_ROCK_OUTER,
    LIERO_EV_ROCK_ATT, LIERO_EV_ROCK_ATTY, LIERO_EV_ROCK_PLACE,
    LIERO_EV_TUN_OUTER, LIERO_EV_TUN_REP, LIERO_EV_TUN_LINK, LIERO_EV_CT_ROW, LIERO_EV_CT_ROWSKIP, LIERO_EV_CT_EXIT,
    LIERO_EV_CT_XLO, LIERO_EV_CT_XHI, LIERO_EV_CT_M0, LIERO_EV_CT_6MISS, LIERO_EV_CT_6HIT, LIERO_EV_CT_1A,
    LIERO_EV_CT_1B,
    LIERO_EV_FR_CALL, LIERO_EV_FR_COL, LIERO_EV_FR_CELL, LIERO_EV_FR_IN, LIERO_EV_FR_JLO, LIERO_EV_FR_JHI,
    LIERO_EV_FR_ILO, LIERO_EV_FR_IHI, LIERO_EV_FR_FAIL,
    LIERO_EV_SH_DNODIG, LIERO_EV_SH_DDIG, LIERO_EV_SH_HIGH, LIERO_EV_SH_MIDNOT, LIERO_EV_SH_MIDIN, LIERO_EV_SH_CLAMP,
    LIERO_EV_COUNT
};

/* What the program is doing; one call of liero_step goes on with it by one frame. */
enum liero_phase {
    LIERO_PHASE_START,      /* just started from DOS: the graphics mode is not set yet */
    LIERO_PHASE_MAKE_LEVEL, /* the random level behind the menu is being made; the screen stays blank */
    LIERO_PHASE_MENU,       /* the menu is on screen */
    LIERO_PHASE_WEAPONS,    /* NEW GAME was chosen: the weapon selection screen (liero_weapons.c) */
    LIERO_PHASE_GAME        /* both worms chose DONE!: the game (liero_play.c) */
};

/* What each worm has chosen on the weapon screen. */
struct liero_choice {
    unsigned char row[LIERO_WORMS];  /* 0 Randomize, 1..5 a weapon, 6 DONE! */
    unsigned char done[LIERO_WORMS]; /* DONE! was fired: the worm's list goes */
    unsigned char place[LIERO_WORMS][5]; /* the places in the weapon list (1..40) whose names are shown */
};

/* The game once it has settled (liero_settle.c): where each worm is put, then how it moves (liero_walk.c). */
#define LIERO_SETTLES_AT 149 /* the game's step on which the worms are put (the counter of 150 runs out) */
#define LIERO_BONUSES 99 /* the places in the original's list of bonuses (0xef9e clears 99 of 14 bytes) */
#define LIERO_NOT_YET 0x7fffffff
#define LIERO_KEY_LAG 2 /* a step shows what the keys of this many steps before it did (measured on the references) */

/* The original draws a frame, waits for the screen's retrace (0xa2d9) and shows it: a frame whose work is longer than a
   step misses that retrace, and shows a step later, as everything after it. The keys go on with the steps.
   A frame where nothing is fired is counted roughly, in thousands: the buffer cleared (0x11763) 16 and copied to the
   screen (0x11740) 16, the level in the two viewports (0x10338) 27, the tables of objects gone through empty 26, the map
   (0xa1cf) 39, the worms and their shadows (0x1056f, 0x10ac4) 30, their moves 8, the texts and bars under the viewports 18,
   the rest a few. What a shot adds is counted as it happens (struct liero_fire's work; the T_ numbers of liero_fire.c).
   On the public clocks the longest frame shown in time comes to 545 thousand and the shortest late one to 609
   (clock-change-1's step 1150, clock-change-5's 1085: a SHOTGUN's pellets all going off at once), a step being 571. */
#define LIERO_WORK_STEP 570720L /* instructions in a step (liero_level.c) */
#define LIERO_WORK_FRAME 185000L /* those of a frame where nothing is fired */
#define LIERO_WORK_SIGHT 70      /* a cell of a weapon's sight drawn in a viewport (0x10c87), */
#define LIERO_WORK_LOOK 125      /* and one looked at for where it ends (0x3d38) */
#define LIERO_WORK_BEAM 48       /* a cell of the LASER's beam drawn in a viewport (0x10eff, 0x11158) */
/* The worms read the keys just before those of the next step come in: one whose turn comes this much later than most often
   finds these, after an explosion's flash wrote the palette (clock-cycle-1's step 916, where it is written twice; that one
   writing is enough is supposed) or after the worm before it dug (clock-rope-1's step 759). */
#define LIERO_WORK_KEYS 20000L

/* A worm's ninja rope (liero_rope.c). */
struct liero_rope {
    int out;    /* it is thrown (+0x9c) */
    int hooked; /* its hook holds (+0xc) */
    int jump_taken; /* the jump key threw it and has not been let go since */
    long x, y, vx, vy; /* the hook's place and speed, 65536ths of a cell */
    long length;       /* 16ths of a cell: a rope longer than this pulls */
};

/* A worm as it moves: its place and speed in 65536ths of a cell, its aim in 65536ths of a 128th of a turn. */
struct liero_worm {
    struct liero_rope rope;
    long x, y, vx, vy;
    long aim, aim_speed;
    int right;   /* it faces right */
    int walking; /* a direction is held */
    int steering; /* it steers a MISSILE, or has not let its keys go since: it does not walk (+0xa0, turned over) */
    int jump_ready; /* the jump key has been let go since the last jump */
    int dig_ready;  /* left or right has been let go since the last dig (+0x9e) */
    int alive;      /* its hole is cut: it is there */
    int sprite;     /* the 16 x 16 sprite it was last drawn with */
    long sight_x, sight_y; /* the cell its sight ends on, 0, 0 until it has looked */
    int sight_hit;         /* its sight is on the other worm */
    int health;
    int lives, kills;      /* as the lines under its viewport say (+0x38, +0x3c) */
    int by_other;          /* the last thing that brought its health to nothing was the other worm's (+0x96) */
    int died;              /* it has died once: from then its viewport and its return go by what follows */
    int away;              /* frames until a dead worm is put in a new place, -1 once it is (+0x4c) */
    int back_ready;        /* fire was pressed while it was dead (+0x9f) */
    int fire_taken;        /* the fire key was taken out of the table of keys: not seen again until it is let go */
    int message;           /* the row its death is told on, in the other viewport (0x652c) */
};

/* A place of the original's list of bonuses: its kind (0: the place is free, 1 a weapon's box, 2 health), where it is, the
   frames it has left, the weapon type in a box, and the game's step it first shows on. */
struct liero_bonus {
    int kind, x;
    long y, vy; /* 65536ths of a cell */
    int time, weapon, at;
};

/* Firing (liero_fire.c): what a worm's weapon is doing, and the bullets in flight. */
#define LIERO_BULLETS 601
#define LIERO_GUNS 5 /* the weapons a worm carries */
struct liero_gun {
    int type;     /* its weapon type */
    int ammo;     /* shots left */
    int delay;    /* frames until it may fire again (it fires when under 0) */
    int loaded;   /* not reloading */
    long reload;  /* frames of reloading left */
};
struct liero_arm {
    struct liero_gun gun[LIERO_GUNS]; /* in the order of the weapon screen's list */
    int held;     /* which of them is held (changed with the change key) */
    int changing; /* the change key was down on the worm's last frame: the weapon's name shows */
    int taken;    /* directions the change took (1 left, 2 right): not seen again until let go */
    int cone;     /* frames of the fire cone left (-1: none) */
    int shooting; /* the fire cone shows */
    int shell;    /* frames until the shell drops (0: none) */
};
struct liero_bullet {
    int type, owner;
    long x, y, vx, vy; /* 65536ths of a cell */
    int colour; /* of one drawn as a pixel; for one drawn as a picture, which one, from its kind's first */
    long life;
};
#define LIERO_NOBJECTS 601 /* light objects: the shell a shot leaves (type 8) is one */
#define LIERO_DIRTY 4096
struct liero_nobj {
    int type, cur; /* cur: the picture (from the kind's first), or a colour */
    long x, y, vx, vy, timer; /* 65536ths of a cell */
};
#define LIERO_SOBJECTS 701 /* animated objects: the puff of an explosion is one */
struct liero_sobj {
    int type, x, y, frame, delay; /* x, y: the picture's corner */
};
#define LIERO_PARTS 701 /* the specks (blood) a light object leaves, drawn over the worms */
struct liero_part {
    int colour; /* 0: the slot is free */
    long x, y, vx, vy;
};
struct liero_fire {
    struct liero_part part[LIERO_PARTS];
    struct liero_nobj nobj[LIERO_NOBJECTS];
    struct liero_sobj sobj[LIERO_SOBJECTS];
    struct liero_nobj ndrawn[LIERO_NOBJECTS]; /* the objects as the frame's drawing finds them: before they move */
    struct liero_sobj sdrawn[LIERO_SOBJECTS];
    short pending[LIERO_LEVEL_CELLS]; /* a cell the frame changed after the level was drawn: what the screen shows (-1: none) */
    int dirty[LIERO_DIRTY], dirtied;
    int up[LIERO_WORMS]; /* each worm's up key, as the bullets find it when they move */
    int frame; /* the settled game's frame */
    long work; /* what the frame has cost the original so far, in instructions, beyond LIERO_WORK_FRAME */
    int health_shown[LIERO_WORMS]; /* the health the frame's bars show: as it was before the objects moved */
    int text_on[LIERO_WORMS];      /* the blinking "Reloading..." is on the screen */
    unsigned char text_under[LIERO_WORMS][5 * 100]; /* the rows it covers outside the weapon's bar */
    long shake[LIERO_WORMS];        /* each viewport's shaking: a 32-bit number whose high word is how far, in cells */
    int shake_dx[LIERO_WORMS], shake_dy[LIERO_WORMS]; /* where this frame's draws put the viewport */
    int view_x[LIERO_WORMS], view_y[LIERO_WORMS];     /* the viewports as this frame draws them */
    int flash;           /* how white an explosion makes the palette on the next frame shown, in 32nds */
    int white;           /* how white the palette on the screen was made, */
    unsigned long white_turns; /* and how many turns its moving colours had made then: they start again from there */
    long palette_work;   /* what writing it cost, before the next frame's work began */
    struct liero_arm arm[LIERO_WORMS];
    struct liero_bullet bullet[LIERO_BULLETS]; /* a slot with type 0 is free: a shot takes the first free one */
    struct liero_bullet bdrawn[LIERO_BULLETS]; /* the bullets as the frame's drawing finds them: before they move */
};

struct liero_settled {
    struct liero_fire fire;
    int ready;
    struct liero_bonus bonus[LIERO_BONUSES];
    struct liero_bonus bonus_drawn[LIERO_BONUSES]; /* the bonuses as the frame's drawing finds them: before they move */
    int x[LIERO_WORMS], y[LIERO_WORMS]; /* where the worm is put, and its hole cut */
    struct liero_worm worm[LIERO_WORMS];
    int shown[LIERO_WORMS];             /* the frame its hole and it show on: one after the viewport got to it, or
                                           LIERO_NOT_YET */
    unsigned char base[LIERO_LEVEL_CELLS]; /* the level before the holes */
};

struct liero_game {
    enum liero_phase phase;
    unsigned long frame;  /* frames shown since step 1 */
    long long start_time; /* the PC's clock when DOS started */
    struct liero_file exe, chr;
    const unsigned char *ds; /* LIERO.EXE's data segment */
    unsigned char moved[LIERO_IMAGE_MAX / 8]; /* a bit for each byte of its image that DOS changes when it loads it */
    struct liero_settings settings;
    struct liero_tables tables;
    struct liero_vga vga;

    uint32_t seed; /* the Pascal random generator's state */
    unsigned char level[LIERO_LEVEL_CELLS + LIERO_LEVEL_PAD];
    unsigned char sprites[LIERO_SPRITES * 256];
    unsigned char screen[LIERO_PIXELS];     /* the menu as the original draws it */
    unsigned char palette[LIERO_PALETTE];   /* its palette when fully faded in */
    unsigned long black_steps;              /* steps the screen stays black while the level is made */
    unsigned black_written;                 /* palette values (red, green, blue in turn) already black on the frame after them */
    unsigned long menu_lag;                 /* steps the menu's picture and fade come later than the black ones end */
    unsigned long weapons_zero;             /* the weapon screen's black palette comes this many steps after the menu's fade ends */
    unsigned long weapons_picture;          /* and its picture, this many */
    unsigned long events[LIERO_EV_COUNT];   /* what the level took to make, counted */

    struct liero_file names_file;            /* NAMES.DAT */
    unsigned char names[LIERO_WORMS][LIERO_NAME_MAX]; /* the worms' names, as texts */
    unsigned char weapons_base[LIERO_PIXELS]; /* the weapon screen without its lists */
    unsigned char views_base[LIERO_PIXELS];   /* the menu's picture before its texts */
    struct liero_choice choice[3];            /* the choices after this step, and after the two steps before */
    unsigned char places[LIERO_WORMS * 5];    /* the places as the weapon screen keeps them, a worm's five after another's */
    unsigned char keys_seen[LIERO_WORMS];     /* the keys each worm found down the last time the weapon screen read them */
    unsigned char weapons_waits;              /* the retraces the weapon screen has waited for, counted while it fades in */
    unsigned char faces_right[LIERO_WORMS];   /* the way each worm faces, drawn as NEW GAME is chosen */
    unsigned char keys_before[LIERO_KEYS];    /* the keys of the step before */
    unsigned char menu_row;                   /* the menu's selected item */
    unsigned char menu_rows[3];               /* the selected item after this step, and after the two steps before */
    unsigned char menu_shown;                 /* the item the screen shows selected */
    unsigned long enter_frame;                /* the step NEW GAME was chosen on */
    unsigned long game_frame;                 /* the first step of the game */
    int loading_drawn;                        /* the length of the loading bar on the screen */
    int view[LIERO_WORMS][2];                 /* where each worm's viewport starts on the level: x, y */
    struct liero_settled settled;
    unsigned char keys_past[LIERO_KEY_LAG][LIERO_KEYS]; /* the keys of the last steps of the game, in turn */
    unsigned long late;                 /* steps the game's frames are behind, for those that took more than one */
    unsigned long waits;                /* steps until the frame made shows (0: it does) */
    unsigned char made[LIERO_PIXELS];   /* that frame */
};

/* liero_settle.c: a cell of the level as the original reads it, the rows above its top and below its bottom included. */
int liero_cell(const struct liero_game *game, long x, long y);
void liero_mark_moved(struct liero_game *game); /* once, before any liero_cell */

/* liero_walk.c: a frame of a worm under its player's keys, and where its aim's ring is drawn from. */
void liero_walk(struct liero_game *game, int worm, const unsigned char keys[LIERO_KEYS]);
/* liero_walk.c: whether these keys hold the worm's change key. */
int liero_changing(const struct liero_game *game, int worm, const unsigned char keys[LIERO_KEYS]);
void liero_aim_at(const struct liero_game *game, const struct liero_worm *worm, long *x, long *y);
long liero_aim_part(const struct liero_game *game, int angle, int part);
/* 0x24e0: whether the cell (x, y) is within `reach` cells each way (0: on it) of a pixel of the worm's sprite that a shot
   stops on. */
int liero_on_worm(const struct liero_game *game, int worm, int reach, long x, long y);
/* liero_fire.c: the weapon held, fired as the keys say (called from liero_walk), the bullets moved, and drawn. */
void liero_fire_init(struct liero_game *game);
void liero_fire_worm(struct liero_game *game, int worm, int fire, int change);
/* liero_fire.c: the change key (called from liero_walk, after the sight): the directions it takes are cleared. */
void liero_fire_change(struct liero_game *game, int worm, int change, int *left, int *right);
/* liero_fire.c: a worm's keys turn the bullets it steers (called from liero_walk, before its aim), and where they put its
   viewport (0 when it has none in flight). */
void liero_steer(struct liero_game *game, int worm, int up, int left, int right);
int liero_steered_view(struct liero_game *game, int worm, int *x, int *y);
/* liero_walk.c: whether these keys hold the worm's up key. */
int liero_up(const struct liero_game *game, int worm, const unsigned char keys[LIERO_KEYS]);
/* liero_fire.c: a worm takes two bites out of the ground where it aims (called from liero_walk). */
void liero_dig(struct liero_game *game, int worm);
/* liero_fire.c: a badly hurt worm loses a drop of blood now and then (called last from liero_walk). */
void liero_bleed(struct liero_game *game, int worm);
/* liero_fire.c: a worm with no health left dies (called after liero_walk). */
void liero_die(struct liero_game *game, int worm);
/* liero_walk.c: whether the fire key is seen: held, and not taken since it was last let go. */
int liero_fire_seen(struct liero_game *game, int worm, const unsigned char keys[LIERO_KEYS]);
/* liero_menu.c: a text of the game's font with its shadow (returns about what it costs the original, in instructions), and
   the lines of a worm's kills and lives written again. */
long liero_text(const struct liero_game *game, unsigned char *pixels, const char *text, int x, int y, int colour);
void liero_draw_score(const struct liero_game *game, unsigned char *pixels, int worm);
/* liero_fire.c: a cell of dirt of this colour thrown from (x, y), at an angle drawn at random. */
void liero_throw_dirt(struct liero_game *game, int colour, long x, long y);
/* liero_rope.c: the rope under its worm's keys (called from liero_walk; returns whether the jump key is seen), the two ropes
   moved, once both worms have, and a worm's drawn in a viewport that starts at (vx, vy). */
int liero_rope_keys(struct liero_game *game, int worm, int change, int up, int down, int jump);
void liero_ropes(struct liero_game *game);
void liero_rope_draw(struct liero_game *game, unsigned char *pixels, int view, int worm, int vx, int vy);
void liero_fire_objects(struct liero_game *game, int frame);
/* liero_fire.c: a worm takes the bonuses it is on (called from liero_walk), and an animated object is made at (x, y). */
void liero_take_bonuses(struct liero_game *game, int worm);
void liero_make_sobj(struct liero_game *game, int type, int x, int y);
/* liero_settle.c: how many places of the list the settings let be used, and a bonus moved by a frame: 1 when its time is out. */
int liero_bonus_places(const struct liero_game *game);
int liero_move_bonus(const struct liero_game *game, struct liero_bonus *bonus);
/* liero_settle.c: where the two viewports stand on the settled game's frame, shaking not counted. */
void liero_camera(struct liero_game *game, int frame, int vx[LIERO_WORMS], int vy[LIERO_WORMS]);
/* liero_settle.c: a cell of the level as the screen shows it on the settled game's frame (holes in). */
int liero_level_shown(const struct liero_game *game, int frame, int x, int y);
/* liero_fire.c: cells changed after the level was drawn show as they were: put back in a viewport. */
void liero_fire_unchanged(const struct liero_game *game, unsigned char *pixels, int view, int vx, int vy);
void liero_fire_draw(const struct liero_game *game, unsigned char *pixels, int view, int vx, int vy);
/* liero_fire.c: the specks, drawn over everything else in the viewports (which start at vx, vy) and then moved. */
void liero_fire_specks(struct liero_game *game, unsigned char *pixels, const int vx[LIERO_WORMS], const int vy[LIERO_WORMS]);
void liero_fire_cone(const struct liero_game *game, unsigned char *pixels, int view, int worm, int vx, int vy);
void liero_fire_status(struct liero_game *game, unsigned char *pixels);

/* liero_files.c: 0 when a file is not what the program expects. */
int liero_read_settings(struct liero_settings *settings, const struct liero_file *file);
int liero_read_tables(struct liero_tables *tables, const struct liero_file *exe);
const unsigned char *liero_data_segment(const struct liero_file *exe); /* NULL when LIERO.EXE is not as expected */

/* liero_vga.c */
void liero_vga_set_mode_13h(struct liero_vga *vga, unsigned char pixels[LIERO_PIXELS]);
void liero_vga_set_colour(struct liero_vga *vga, unsigned entry, const unsigned char rgb[3]);

/* liero_colours.c */
void liero_set_worm_colours(struct liero_game *game, int worm);

/* liero_level.c: the random level, made from the clock as the original makes it; the steps it takes. */
void liero_make_level(struct liero_game *game);

/* liero_menu.c: the menu's screen and palette, from the level. */
void liero_draw_menu(struct liero_game *game);
void liero_draw_views(const struct liero_game *game, unsigned char pixels[LIERO_PIXELS]);
/* The menu's three items drawn again with the one at `row` selected, over the first viewport of the screen. */
void liero_draw_menu_items(struct liero_game *game, unsigned char pixels[LIERO_PIXELS], int row);
/* liero_menu.c: the weapon screen (picture, with the lists of a choice), made once the menu is. */
void liero_draw_weapons(struct liero_game *game, const struct liero_choice *choice, unsigned char pixels[LIERO_PIXELS],
                        int lists);
/* liero_menu.c: the game's first screen, and its loading bars. */
void liero_draw_game(struct liero_game *game, unsigned char pixels[LIERO_PIXELS]);
void liero_draw_loading(struct liero_game *game, unsigned char pixels[LIERO_PIXELS], int length);
/* liero_play.c: the game's steps (gs counts from its first screen). */
int liero_loading_length(unsigned long gs);
void liero_game_palette(const struct liero_game *game, unsigned long gs, unsigned char palette[LIERO_PALETTE]);
void liero_game_flash(struct liero_game *game, unsigned long gs); /* a frame is shown: an explosion's flash goes on */
/* liero_level.c: a worm's hole, cut like a tunnel at (x, y) with one of the tunnel textures. */
void liero_cut_hole(struct liero_game *game, int x, int y, unsigned texture);
/* liero_settle.c: the worms put, the holes cut (at the game's start), a frame once settled, and its screen. */
void liero_settle(struct liero_game *game);
/* `next` are the keys of the step after `keys`: a worm finds them when its turn comes late (LIERO_WORK_KEYS). */
void liero_settled_frame(struct liero_game *game, unsigned long frame, const unsigned char keys[LIERO_KEYS],
                         const unsigned char next[LIERO_KEYS]);
/* `keys` are those in the original's table by the time it draws: a step newer than those the worms moved under. */
void liero_draw_settled(struct liero_game *game, unsigned char pixels[LIERO_PIXELS], unsigned long frame,
                        const unsigned char keys[LIERO_KEYS]);
/* The bonuses made while the bars load, over the game's first screen, at its step gs. */
void liero_draw_early_bonuses(const struct liero_game *game, unsigned char pixels[LIERO_PIXELS], unsigned long gs);
/* liero_weapons.c: the weapon screen's steps. */
void liero_weapons_begin(struct liero_game *game);
void liero_weapons_keys(struct liero_game *game, const unsigned char keys[LIERO_KEYS]);
/* The choices as the screen shows them at this step; 0 when the screen's loop ends with it (every worm is done). */
int liero_weapons_shown(const struct liero_game *game, struct liero_choice *shown);
void liero_weapons_palette(const struct liero_game *game, unsigned long since, unsigned char palette[LIERO_PALETTE]);

#endif
