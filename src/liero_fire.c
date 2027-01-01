/* A worm firing the weapon it holds, as LIERO.EXE does it (the worm routine at 0x285c, its block at 0x348c; the bullet
   made at 0x132f0 and moved at 0x60d4), and what a shot leaves: the fire cone, the shell (a light object, 0x54a9), the
   puff and the debris of a bullet that hits the ground (0x135b4), and the dent in the ground. Each kind of weapon and of
   object has its numbers in LIERO.EXE's data segment, one table for each, a byte or a word for each kind. A worm carries
   five weapons, each with its own shots, delay and loading, and holds one (the change key and left or right: 0x3e01).
   Bullets are drawn as a pixel or as a small picture. Those rebuilt are of the plain kind (it flies on, falls, bounces or
   stops on dirt or on a worm), of the kind whose picture is turned the way it was shot (the LARPA's), of the kind that
   gathers speed that way as it flies (the MINI ROCKETS'), of the fast kind (the rifle's: the plain one, several times
   a frame), and of the kind its player steers (the MISSILE's: liero_steer), with the trail and the splinters they leave.

   The frame's order (0xbed8): the worms (this file's liero_fire_worm, from liero_walk), then the objects, in the loops of
   0x75d6: the bonuses, the puffs, the bullets, the light objects, each drawn where it is and then moved, in the order of its slots. */

#include <string.h>

#include "liero_game.h"

#define CELL 65536L
#define W LIERO_LEVEL_W
#define H LIERO_LEVEL_H
#define SMALL_PICTURES 28174 /* where LIERO.CHR's 7 x 7 pictures start */

/* The weapons' tables, by kind. */
#define DS_SHELL_ODDS 0xe85  /* byte: the shell drops once in this many shots (0: never) */
#define DS_SHELL_TIME 0xead  /* byte: frames from the shot to the shell */
#define DS_DISTANCE 0xa25    /* byte: cells from the worm (less five) where the bullet starts */
#define DS_AFFECTED 0xa4d    /* byte: 1 when the worm's own speed goes into the bullet's */
#define DS_BLOW 0xa75        /* byte: how much of its speed a bullet gives the worm it hits, in hundredths */
#define DS_GRAVITY 0xac4     /* word: added to a bullet's speed down each frame it flies */
#define DS_SHADOWED 0xb15    /* byte: 1 when a bullet casts a shadow */
#define DS_SPEED 0xbdc       /* word: the bullet's speed, in hundredths of a cell a frame */
#define DS_THRUST 0xc2c      /* word: what a bullet of the kind 3 gains each frame, the way it was shot, in the same; for the
                                kind 2, what its player's up key adds to the speed it goes towards */
#define DS_SPREAD 0xc7c      /* word: the bullet's speed varies by this much each way, in 65536ths */
#define DS_PARTS 0xccd       /* byte: bullets to a shot */
#define DS_RECOIL 0xcf5      /* byte: how hard a shot pushes the worm back, in hundredths */
#define DS_DELAY 0xd6c       /* word: frames between shots, less one */
#define DS_LOADING 0xdbc     /* word: the time to reload, in frames at 100 percent */
#define DS_AMMO 0xe0d        /* byte: shots to a load */
#define DS_EXPLOSION 0xe35   /* byte: the puff a bullet that goes off makes (0: none) */
#define DS_STICKS 0xf25      /* byte: 1 when a bullet that hits the ground goes off */
#define DS_HIT_ODDS 0xf4d    /* byte: when a worm is hit, a bullet goes once in this many hits */
#define DS_HIT_EXPLODES 0xefd /* byte: 1 when it goes with an explosion */
#define DS_BOUNCE 0xfed      /* byte: how much a bullet bounces off the ground (0: it does not) */
#define DS_FIRE_CONE 0xf75   /* byte: frames of the fire cone */
#define DS_LIFE 0x1014       /* word: frames a bullet lives (0: for ever) */
#define DS_LIFE_SPREAD 0x1064 /* word: and less a draw of this */
#define DS_DAMAGE 0x10b5     /* byte: what a hit takes from a worm's health */
#define DS_BLOOD 0x10dd      /* byte: the specks of blood a hit draws, at 100 percent blood */
#define DS_COLOUR 0x11cd     /* byte: a pixel bullet's colour (less a draw of 2) */
#define DS_FRAME 0x1104      /* word: the first picture of a bullet drawn as a sprite (-1: a pixel) */
#define DS_PATH 0x11a5       /* byte: how a bullet goes; 1: its picture is turned the way it is shot; 2: its player turns it
                                as it flies; 3: as 1, and it gathers speed that way; 4: up to eight moves a frame (type
                                29: until it stops) */
#define STEERED 2
#define DS_PUSHED 0xfc5      /* byte: 1 when an explosion pushes the bullet */
#define DS_FRAMES 0x1155     /* byte: the last picture's number from the first, for one that turns as it flies */
#define DS_TURNS_BOTH 0x117d /* byte: 0: always on to the next; otherwise the way it flies, from a picture drawn at random */
#define DS_DRAG 0xd1c        /* word: percent of its speed a bullet keeps each frame */
#define DS_TRAIL_PUFF 0x1295 /* byte: the puff a bullet leaves behind as it flies (0: none), */
#define DS_TRAIL_PUFF_PERIOD 0x12bd /* byte: one every this many frames */
#define DS_TRAIL 0x130d      /* byte: the light object it leaves behind (0: none), */
#define DS_TRAIL_PERIOD 0x1335 /* byte: one every this many frames, */
#define DS_TRAIL_PLAIN 0x12e5  /* byte: 1: with a third of its speed; otherwise along an angle of its own too */
#define DS_SPLINTERS 0x11f5  /* byte: light objects thrown by a bullet that goes off */
#define DS_SPLINTER 0x1245   /* byte: their kind */
#define DS_SPLINTER_COLOUR 0x121d /* byte: their colour (less a draw of 2) */
#define DS_SPLINTER_PLAIN 0x126d  /* byte: 1: they start with the bullet's speed, not along an angle of their own */

/* The light objects' (0x54a9). */
#define N_GRAVITY 0x4dc      /* word: added to the speed down each frame the object is free */
#define N_SPEED 0x50c        /* word */
#define N_SPEED_SPREAD 0x53c /* word */
#define N_JITTER 0x56c       /* word: each speed varies by this much each way */
#define N_BOUNCE 0x5b5       /* byte: percent of its speed an object keeps bouncing (0: it does not) */
#define N_STOP_REMOVES 0x5fd /* byte: 1: the object is gone when the ground stops it */
#define N_SPRITE 0x645       /* byte: the first 7 x 7 picture (0: the object is a pixel) */
#define N_FRAMES 0x65d       /* byte: the last picture's number from it */
#define N_ON_LEVEL 0x675     /* byte: bit 0: the picture is drawn into the ground when it stops */
#define N_COLOUR 0x68d       /* byte: the colour of a pixel object made with none */
#define N_TRAIL 0x735        /* byte: 1: the object leaves specks */
#define N_TRAIL_PERIOD 0x74d /* byte: one every this many frames */
#define N_TIMER 0x794        /* word */
#define N_TIMER_SPREAD 0x7c4 /* word */
#define N_HARM 0x5cd         /* byte: what the object takes from the health of a worm it is on (0: it passes) */
#define N_BLOW 0x59d         /* byte: how much of its speed it gives that worm, in hundredths */
#define N_HIT_EXPLODES 0x5e5 /* byte: 1: it goes off on the worm */
#define N_HIT_GOES 0x615     /* byte: 1: otherwise it is gone */
#define N_BLOOD 0x62d        /* byte: the specks of blood a hit draws, at 100 percent blood */
#define N_DISTANCE 0x4c5     /* byte: how near the worm it counts as on it */
#define N_EXPLOSION 0x6a5    /* byte: the puff an object that goes off makes (0: none), */
#define N_DENT 0x6d5         /* byte: the dent it leaves (0: none), */
#define N_SPLINTERS 0x6ed    /* byte: the light objects it throws, */
#define N_SPLINTER_COLOUR 0x705 /* byte: their colour (less a draw of 2) */
#define N_SPLINTER 0x71d     /* byte: and their kind */
#define N_PUSHED 0x6bd       /* byte: 1 when an explosion pushes the object */
#define N_TRAIL_PUFF 0x765   /* byte: the puff it leaves behind as it flies free (0: none), */
#define N_TRAIL_PUFF_PERIOD 0x77d /* byte: one every this many frames */

/* The puffs' (0x135b4). */
#define S_DELAY 0x13ad       /* byte: frames a picture stays, less one */
#define S_SPRITE 0x13bb      /* byte: the first 16 x 16 picture */
#define S_LAST 0x13c9        /* byte: the number of the last */
#define S_RANGE 0x13d7       /* byte: how far an explosion reaches */
#define S_DAMAGE 0x13e5      /* byte: its force (0: it is only a picture) */
#define S_NO_SHADOW 0x1427   /* byte */
#define S_BLOW 0x13f0        /* dword: how hard an explosion pushes, for each cell nearer */
#define S_SHAKE 0x1435      /* byte: how far an explosion shakes the viewports it is in */
#define S_FLASH 0x1443       /* byte: how white it makes the palette, in 32nds, one less each frame (0xa33b) */
#define S_DENT 0x1451       /* byte: the dent it makes in the ground (0: none) */
#define D_MASK 0x1369        /* the dents': byte, the 16 x 16 picture that says where */
#define D_FILL 0x1373        /* the first of the pictures that fill it */
#define D_FILLS 0x137d       /* and how many */
#define D_MODE 0x1387        /* bit 0: the second way of filling */
#define DIG_DENT 8           /* a worm that digs: the kind whose mask (0x1371) and number of pictures (0x1385) it takes, */
#define DIG_FILL 3           /* and the kind whose first picture (0x1376) */

/* The bonuses'. */
#define DS_BONUS_PUFF 0x135f /* byte, for each kind of bonus: the puff it goes with when its time is out */
#define BONUS_BLOWS_UP 1     /* the puff of a bonus that blows up */

/* How long the original's frame takes, in instructions (the DOS machine of the references runs 40000 a millisecond, see
   liero_level.c): what its loops do for each thing below, counted on their disassembly along the way they most often go
   (a call and what it calls included). What every frame does whatever happens in it is LIERO_WORK_FRAME (liero_game.h). */
#define T_DRAW 33            /* 0x1ab94: a random number */
#define T_SLOT 9             /* 0x13096, 0x12eef, 0x135bd: a slot found taken, looking for a free one */
#define T_NOBJ 240           /* 0x12ee6: a light object made */
#define T_NOBJ_ANGLE 260     /* 0x1308d: and along an angle */
#define T_NOBJ_MOVE 165      /* 0x54a9: moved, */
#define T_NOBJ_BOUNCE 85     /* its bounces looked for, */
#define T_NOBJ_HARM 180      /* and the worms it may hurt */
#define T_NOBJ_PIXEL 90      /* 0x9133: drawn as a pixel, or a picture, its pixels apart */
#define T_NOBJ_PICTURE 180
#define T_PIXEL 24           /* 0x11158, 0x111da: a pixel written in a viewport */
#define T_BULLET 420         /* 0x60d4: a bullet moved once */
#define T_BULLET_THRUST 250  /* 0x6363: gathering speed, its draws apart */
#define T_BULLET_STEERED 300 /* 0x613a: going the way its player turned it, */
#define T_BULLET_UP 140      /* 0x61e1, 0x6282: with the up key held */
#define T_STEER_SLOT 20      /* 0x2ec0: a slot looked at for a bullet the worm steers, */
#define T_STEER 45           /* and one it does */
#define T_VIEW_SLOT 20       /* 0x769f: and looked at again for where the viewport goes, */
#define T_VIEW 32            /* and one it follows */
#define T_BULLET_DRAWN 100   /* 0x8cb6 */
#define T_BULLET_PICTURE 80  /* and as a picture, its pixels apart */
#define T_CONE 8000          /* 0x10716: the fire cone, in the two viewports */
#define T_SPECK 220          /* 0xa0b3, 0x73a6 */
#define T_SPECK_MADE 60      /* 0x2351 */
#define T_PUFF_DRAWN 190     /* 0x8aa0: a puff's picture, its pixels apart */
#define T_PUFF 150           /* 0x135b4: a puff made */
#define T_REACH 25           /* 0x137c2: a worm looked for within reach, */
#define T_HURT 300           /* and found */
#define T_BLOOD 60           /* 0x13aef: a speck of its blood, the object apart */
#define T_SCAN 13            /* 0x13fb9, 0x14659: a slot looked at for an object the explosion pushes, */
#define T_SCAN_TAKEN 11      /* one that is taken, */
#define T_PUSHED 150         /* and one it does push */
#define T_COLUMN 20          /* 0x148fc: a column of the cells that may throw debris, */
#define T_CELL 38            /* a cell of it, */
#define T_DIRT 4             /* one of dirt, */
#define T_THROWN 22          /* and one thrown */
#define T_SHADE_COLUMN 36    /* 0x14a64: a column shaded again, */
#define T_SHADE_CELL 53      /* a cell of it, */
#define T_SHADE_DARK 35      /* a dark one, */
#define T_SHADE_SHADED 38    /* a shaded one */
#define T_DENT_CELL 23       /* 0x11ac4: a cell of a dent, */
#define T_DENT_FILLED 46     /* one that may be filled, */
#define T_DENT_EDGE 60       /* one of its edge */
#define T_DIG 135            /* 0x4058: a worm digs, what follows apart: */
#define T_DIG_COLUMN 13      /* a column of the cells that may throw dirt, */
#define T_DIG_CELL 39        /* a cell of it */

static void spend(struct liero_game *g, long instructions)
{
    g->settled.fire.work += instructions;
}

/* A picture `w` wide and `h` high put in the two viewports at (x, y) of the level (0x11398, 0x112d4, 0x1121f): nothing but
   the test when it is off the viewport, else a turn of the loop for each pixel, a longer one for one that is not 0 and in
   view. `down`: its pixels go down first. */
static void spend_picture(struct liero_game *g, const unsigned char *p, int w, int h, int down, long x, long y)
{
    int view, i, j;
    for (view = 0; view < LIERO_WORMS; view++) {
        long left = x - g->settled.fire.view_x[view], top = y - g->settled.fire.view_y[view], n = 14;
        if (left <= 157 && top <= 157 && left + w >= 0 && top + h >= 0) {
            n = 45;
            for (j = 0; j < h && top + j <= 157; j++) {
                if (top + j < 0) {
                    n += 8;
                    continue;
                }
                n += 10;
                for (i = 0; i < w; i++) {
                    if (left + i > 157) {
                        n += 8;
                        break;
                    }
                    n += left + i < 0 ? 7 : p[down ? i * h + j : j * w + i] ? 19 : 12;
                }
            }
        }
        spend(g, n);
    }
}

static unsigned rnd(struct liero_game *g, unsigned n)
{
    spend(g, T_DRAW);
    g->seed = g->seed * 0x08088405u + 1u;
    return (unsigned)(((uint64_t)g->seed * n) >> 32);
}

static int tbyte(const struct liero_game *g, unsigned base, int type)
{
    return g->ds[base + type];
}

static int tword(const struct liero_game *g, unsigned base, int type)
{
    const unsigned char *p = g->ds + base + 2 * type;
    return (int16_t)(p[0] | p[1] << 8);
}

static long tlong(const struct liero_game *g, unsigned base, int type)
{
    const unsigned char *p = g->ds + base + 4 * type;
    return (long)(int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24);
}

static long magnitude(long v)
{
    return v < 0 ? -v : v;
}

static long wrap(long v)
{
    return (long)(int32_t)(uint32_t)v;
}

/* The cell a 16.16 number is in: its high word. */
static long hi(long v)
{
    return (long)((int32_t)v >> 16);
}

/* The 16.16 number with this high word and its own low word. */
static long with_hi(long v, long h)
{
    return (long)(int32_t)((uint32_t)(v & 0xffff) | (uint32_t)(uint16_t)h << 16);
}

/* A product of 32-bit numbers over a hundred, as the original's long arithmetic: cut towards zero. */
static long hundredths(long a, long b)
{
    return (long)((int32_t)((int64_t)a * b) / 100);
}

static int in_set(const struct liero_game *g, int set, int colour)
{
    return g->tables.sets[set][colour & 255];
}

static int in_ground(const struct liero_game *g, long x, long y)
{
    return in_set(g, LIERO_SET_DIGGABLE, liero_cell(g, x, y));
}

/* The frames a weapon type takes to load (the original's table at ds:0x6478, made as the game starts: 0xbe5e). */
static long loading_time(const struct liero_game *g, int type)
{
    long t = (long)tword(g, DS_LOADING, type) * g->settings.loading_times / 100;
    return t ? t : 1;
}

void liero_fire_init(struct liero_game *g)
{
    int worm, i;
    struct liero_fire *f = &g->settled.fire;
    memset(f, 0, sizeof(*f));
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        struct liero_arm *a = &f->arm[worm];
        for (i = 0; i < LIERO_GUNS; i++) {
            struct liero_gun *gun = &a->gun[i];
            gun->type = g->ds[LIERO_DS_WEAPON_TYPE + g->choice[0].place[worm][i]];
            gun->ammo = tbyte(g, DS_AMMO, gun->type);
            gun->loaded = 1;
        }
        a->cone = -1;
        g->settled.worm[worm].health = g->settings.health[worm];
    }
    memset(f->pending, 0xff, sizeof(f->pending));
}

/* ---- the ground ---- */

/* A cell of the ground changes. What the screen shows of it this frame stays what it was (the screen was drawn from the
   ground before the objects moved). */
static void set_cell(struct liero_game *g, int x, int y, int value)
{
    struct liero_fire *f = &g->settled.fire;
    long i = (long)y * W + x;
    if (x < 0 || x >= W || y < 0 || y >= H)
        return;
    if (f->pending[i] < 0 && f->dirtied < LIERO_DIRTY) {
        f->pending[i] = (short)liero_level_shown(g, f->frame, x, y);
        f->dirty[f->dirtied++] = (int)i;
    }
    g->level[i] = (unsigned char)value;
    g->settled.base[i] = (unsigned char)value;
}

/* 0x5838: the cells round an explosion, or a shell come to rest, are shaded again (the same as after a worm's hole). */
static void shade(struct liero_game *g, int px, int py, int radius)
{
    int x, y;
    if (!g->settings.shadows)
        return;
    for (x = px - radius; x <= px + radius; x++) {
        spend(g, T_SHADE_COLUMN);
        if (x < 0 || x >= W)
            continue;
        for (y = py - radius; y <= py + radius; y++) {
            int c, n;
            if (y < 0 || y >= H)
                continue;
            c = g->level[y * W + x];
            n = liero_cell(g, x + 3, y - 3);
            spend(g, T_SHADE_CELL + (in_set(g, LIERO_SET_DARK, c) ? T_SHADE_DARK : c >= 0xa4 && c <= 0xa7 ? T_SHADE_SHADED : 0));
            if (in_set(g, LIERO_SET_DARK, c) && in_set(g, LIERO_SET_DIGGABLE, n))
                set_cell(g, x, y, c + 4);
            else if (c >= 0xa4 && c <= 0xa7 && in_set(g, LIERO_SET_DIGGABLE, ~n))
                set_cell(g, x, y, c - 4);
        }
    }
}

/* 0x11a8a: a dent, a 16 x 16 picture's cells say what to do where it is: 6, the ground there is filled from the other
   picture (which repeats every 16 cells across the level); 1, dirt becomes the colour 1 and the second dirt 2. (The
   second way, with the flag clear, is not rebuilt.) */
static void dent(struct liero_game *g, int x0, int y0, int mask, int fill)
{
    int dx, dy;
    for (dy = 0; dy < 16; dy++) {
        int y = y0 + dy;
        if (y >= 349)
            return;
        if (y < 0)
            continue;
        for (dx = 0; dx < 16; dx++) {
            int x = x0 + dx, m = g->sprites[mask * 256 + dy * 16 + dx], c;
            if (x < 0 || x >= W)
                continue;
            c = g->level[y * W + x];
            spend(g, T_DENT_CELL + (m == 6 ? T_DENT_FILLED : m == 1 ? T_DENT_EDGE : 0));
            if (m == 6) {
                if (in_set(g, LIERO_SET_ANY_DIRT, c))
                    set_cell(g, x, y, g->sprites[fill * 256 + (y & 15) * 16 + (x & 15)]);
            } else if (m == 1) {
                if (in_set(g, LIERO_SET_DIRT, c))
                    set_cell(g, x, y, 1);
                if (in_set(g, LIERO_SET_DIRT2, g->level[y * W + x]))
                    set_cell(g, x, y, 2);
            }
        }
    }
}

/* The dent of a kind (its tables: D_MASK) that what goes off at (x, y) leaves: filled from a picture drawn at random, and
   the cells round it shaded again. */
static void make_dent(struct liero_game *g, int kind, int x, int y)
{
    int fill = tbyte(g, D_FILL, kind) + (int)rnd(g, (unsigned)tbyte(g, D_FILLS, kind));
    if (tbyte(g, D_MODE, kind) & 1)
        dent(g, x - 7, y - 7, tbyte(g, D_MASK, kind), fill);
    shade(g, x, y, 10);
}

/* ---- light objects ---- */

/* 0x12ee6 and 0x1308d: a light object is made, in the first free slot (the last one if none is). Its draws, in order: the
   two speeds' jitter, its first picture if it has pictures, its time. `angle` >= 0 is the second kind (0x1308d), which
   begins with a speed along that angle, drawn first, and moves once at once. */
static void make_nobj(struct liero_game *g, int type, int colour, long x, long y, long vx, long vy, int angle)
{
    struct liero_fire *f = &g->settled.fire;
    struct liero_nobj *o;
    int t = type & 0x7f, i = 0, jitter = tword(g, N_JITTER, t);
    while (i < LIERO_NOBJECTS - 1 && f->nobj[i].type != 0)
        i++;
    spend(g, (long)T_SLOT * i + (angle >= 0 ? T_NOBJ_ANGLE : T_NOBJ));
    o = &f->nobj[i];
    o->type = type;
    o->x = with_hi(o->x, x);
    o->y = with_hi(o->y, y);
    if (angle >= 0) {
        long speed = (int16_t)(tword(g, N_SPEED, t) - (long)rnd(g, (unsigned)tword(g, N_SPEED_SPREAD, t) & 0xffff));
        o->vx = hundredths(speed, liero_aim_part(g, angle, 0)) + vx - jitter + (long)rnd(g, (unsigned)(2 * jitter) & 0xffff);
        o->vy = hundredths(speed, liero_aim_part(g, angle, 1)) + vy - jitter + (long)rnd(g, (unsigned)(2 * jitter) & 0xffff);
        o->x = wrap(o->x + o->vx);
        o->y = wrap(o->y + o->vy);
    } else {
        o->vx = vx - jitter + (long)rnd(g, (unsigned)(2 * jitter) & 0xffff);
        o->vy = vy - jitter + (long)rnd(g, (unsigned)(2 * jitter) & 0xffff);
    }
    if (tbyte(g, N_SPRITE, t) > 0)
        o->cur = (int)rnd(g, (unsigned)tbyte(g, N_FRAMES, t) + 1);
    else if (colour > 0)
        o->cur = colour & 255;
    else
        o->cur = tbyte(g, N_COLOUR, t);
    o->timer = tword(g, N_TIMER, t) - (long)rnd(g, (unsigned)tword(g, N_TIMER_SPREAD, t) & 0xffff);
}

void liero_throw_dirt(struct liero_game *g, int colour, long x, long y)
{
    int angle = (int)rnd(g, 0x80);
    make_nobj(g, 3, colour, x, y, 0, 0, angle);
}

/* The bit that marks what a worm fired, and all that comes of it (0x80 for one of the two worms). */
#define DS_OWNER 0x6c        /* byte, for each worm */
#define DS_DEATH_BLOOD 0x6e  /* word: the drops of blood a worm that dies throws, at 100 percent blood */

static int owner_bit(const struct liero_game *g, int worm)
{
    return g->ds[DS_OWNER + worm] & 0x80;
}

/* 0x5c78, 0x6d2e, 0x13a81: a worm just hurt that has no health left keeps whose the thing was (`type` has its owner's bit;
   what is nobody's, a bonus that blows up, has none and counts as the worm's whose bit is 0). */
static void credit(const struct liero_game *g, struct liero_worm *w, int worm, int type)
{
    if (w->health <= 0)
        w->by_other = (type & 0x80) != owner_bit(g, worm);
}

/* 0x4637..0x48a4: a worm without health dies: its shell, its fire cone, its rope and the other's sight on it are gone, it
   loses a life, the other gains a kill if the thing was its own, blood and eight pieces of the worm (light objects of a kind
   of its own) are thrown with a third of its speed, the pieces round it one to each eighth of a turn, and its aim is drawn
   for when it is back. The fire key is taken out of the table of keys. (The flag it may carry and the count of who died
   last are those of other game modes: not rebuilt.) */
void liero_die(struct liero_game *g, int worm)
{
    struct liero_worm *w = &g->settled.worm[worm], *other = &g->settled.worm[worm ^ 1];
    struct liero_arm *a = &g->settled.fire.arm[worm];
    int k, n = (int16_t)((unsigned)tword(g, DS_DEATH_BLOOD, 0) * g->settings.blood) / 100;
    a->shell = 0;
    a->shooting = 0;
    other->sight_hit = 0;
    w->message = -8;
    w->rope.out = 0;
    w->lives--;
    if (w->by_other)
        other->kills++;
    w->alive = 0;
    w->died = 1;
    w->away = 150;
    for (k = 1; k <= n; k++) {
        int angle = (int)rnd(g, 0x80);
        spend(g, T_BLOOD);
        make_nobj(g, 7, 0, hi(w->x), hi(w->y), w->vx / 3, w->vy / 3, angle);
    }
    for (k = 0; k < 8; k++) {
        int angle = 14 * k + 7 + (int)rnd(g, 14);
        spend(g, T_BLOOD);
        make_nobj(g, worm + 1, 0, hi(w->x), hi(w->y), w->vx / 3, w->vy / 3, angle);
    }
    w->aim = with_hi(w->aim, rnd(g, 100) > 50 ? 0x20 : 0x60);
    w->right = hi(w->aim) > 0x20;
    w->fire_taken = 1;
}

static void put(unsigned char *pixels, int view, long x, long y, int colour);
static void shadow_pixel(unsigned char *pixels, int view, long x, long y);

/* 0x2351: a speck is made, in the first free slot; its colour is one of two reds. */
static void make_speck(struct liero_game *g, long x, long y, long vx, long vy)
{
    struct liero_fire *f = &g->settled.fire;
    struct liero_part *p;
    int i = 0;
    while (i < LIERO_PARTS - 1 && f->part[i].colour > 0)
        i++;
    spend(g, (long)T_SLOT * i + T_SPECK_MADE);
    p = &f->part[i];
    p->colour = 0x50 + (int)rnd(g, 2);
    p->x = with_hi(p->x, x);
    p->y = with_hi(p->y, y);
    p->vx = vx;
    p->vy = vy;
}

/* 0x73a6: a speck moves; a speck that leaves the level is gone, one in the air falls (a cell that a worm passes through),
   and one that comes to a cell of blood or the hollow, of dirt or of rock stains it and is gone. */
static void move_speck(struct liero_game *g, struct liero_part *p)
{
    long x, y;
    int c;
    p->x = wrap(p->x + p->vx);
    p->y = wrap(p->y + p->vy);
    x = hi(p->x);
    y = hi(p->y);
    if (x < 0 || x > 0x1f7 || y < 0 || y > 0x15d) {
        p->colour = 0;
        return;
    }
    if (in_set(g, LIERO_SET_SOLID, liero_cell(g, x, y)))
        p->vy = wrap(p->vy + 1000);
    c = liero_cell(g, x, y) & 255;
    if (c >= 1 && (c <= 2 || (c >= 0x4d && c <= 0x4f))) {
        set_cell(g, (int)x, (int)y, 0x4d + (int)rnd(g, 3));
        p->colour = 0;
    } else if (in_set(g, LIERO_SET_ANY_DIRT, c)) {
        set_cell(g, (int)x, (int)y, 0x52 + (int)rnd(g, 3));
        p->colour = 0;
    } else if (in_set(g, LIERO_SET_ROCK, c)) {
        set_cell(g, (int)x, (int)y, 0x55 + (int)rnd(g, 3));
        p->colour = 0;
    }
}

void liero_fire_specks(struct liero_game *g, unsigned char *pixels, const int vx[LIERO_WORMS], const int vy[LIERO_WORMS])
{
    struct liero_fire *f = &g->settled.fire;
    int i, view;
    for (i = 0; i < LIERO_PARTS; i++) {
        struct liero_part *p = &f->part[i];
        if (p->colour <= 0)
            continue;
        spend(g, T_SPECK);
        for (view = 0; view < LIERO_WORMS; view++) {
            long x = hi(p->x) - vx[view], y = hi(p->y) - vy[view];
            put(pixels, view, x, y, p->colour);
            if (g->settings.shadows)
                shadow_pixel(pixels, view, x - 3, y + 3);
        }
        move_speck(g, p);
    }
}

/* 0x4d5: a light object's 7 x 7 picture is drawn into the ground, a colour not already solid 3 brighter. */
static void picture_to_ground(struct liero_game *g, int x0, int y0, int picture)
{
    const unsigned char *p = g->chr.data + SMALL_PICTURES + (size_t)picture * 49;
    int i, j;
    if (g->chr.size < SMALL_PICTURES + (size_t)(picture + 1) * 49)
        return;
    for (j = 0; j < 7; j++) {
        int y = y0 + j;
        if (y > 0x15d)
            return;
        if (y < 0)
            continue;
        for (i = 0; i < 7; i++) {
            int x = x0 + i, s = p[i * 7 + j], c;
            if (x < 0 || x > 0x1f7 || !s)
                continue;
            c = g->level[y * W + x];
            set_cell(g, x, y, in_set(g, LIERO_SET_DIRT, c) || in_set(g, LIERO_SET_DIRT2, c) || in_set(g, LIERO_SET_SOLID, c)
                                  ? s : s + 3);
        }
    }
}

static void make_sobj(struct liero_game *g, int type, int x, int y);

/* 0x5ac7: an object that harms (the rifle's splinters), on a worm: the worm is pushed, hurt and bleeds. Returns 1 when
   that is the end of the object without a puff; *off is set when it goes off. */
static int hit_by_nobj(struct liero_game *g, const struct liero_nobj *o, int *off)
{
    int t = o->type & 0x7f, w;
    for (w = 0; w < LIERO_WORMS; w++) {
        struct liero_worm *hit = &g->settled.worm[w];
        int k, n;
        if (!liero_on_worm(g, w, tbyte(g, N_DISTANCE, t), hi(o->x), hi(o->y)))
            continue;
        hit->vx += hundredths(tbyte(g, N_BLOW, t), o->vx);
        hit->vy += hundredths(tbyte(g, N_BLOW, t), o->vy);
        hit->health -= tbyte(g, N_HARM, t);
        credit(g, hit, w, o->type);
        n = tbyte(g, N_BLOOD, t) * g->settings.blood / 100;
        for (k = 1; k <= n; k++) {
            int angle = (int)rnd(g, 0x80);
            make_nobj(g, 7, 0, hi(o->x), hi(o->y), o->vx / 3, o->vy / 3, angle);
        }
        *off = tbyte(g, N_HIT_EXPLODES, t) == 1;
        if (tbyte(g, N_HIT_GOES, t) == 1 && !*off)
            return 1;
    }
    return 0;
}

/* 0x54a9: a light object moves: by its speed, bouncing if it bounces, falling if the ground is not in the way ahead of
   it, stopped (and gone, for most) if it is. One that goes (stopped, or its time run out) may go off: a puff or an
   explosion, a dent, and objects of another kind thrown (the GRASSHOPPER's go off one out of the other). */
static void move_nobj(struct liero_game *g, struct liero_nobj *o)
{
    int t = o->type & 0x7f, remove = 0, bounced = 0, frames;
    long nx, ny, bounce = tbyte(g, N_BOUNCE, t);
    int count = LIERO_SETTLES_AT + g->settled.fire.frame;
    spend(g, T_NOBJ_MOVE + (bounce > 0 ? T_NOBJ_BOUNCE : 0) + (tbyte(g, N_HARM, t) > 0 ? T_NOBJ_HARM : 0));
    o->x = wrap(o->x + o->vx);
    o->y = wrap(o->y + o->vy);
    if (bounce > 0) {
        nx = hi(o->x + o->vx);
        ny = hi(o->y + o->vy);
        if (in_ground(g, nx, hi(o->y)) || nx < 0 || nx > 0x1f7) {
            o->vx = -(bounce * o->vx / 100);
            o->vy = o->vy * 4 / 5;
            bounced = 1;
        }
        if (in_ground(g, hi(o->x), ny) || ny > 0x15c || ny < 0) {
            o->vy = -(bounce * o->vy / 100);
            o->vx = o->vx * 4 / 5;
            bounced = 1;
        }
    }
    if (tbyte(g, N_TRAIL, t) == 1 && tbyte(g, N_TRAIL_PERIOD, t) > 0 && (count & 0xffff) % tbyte(g, N_TRAIL_PERIOD, t) == 0)
        make_speck(g, hi(o->x), hi(o->y), o->vx / 4, o->vy / 4);
    nx = hi(o->x + o->vx);
    ny = hi(o->y + o->vy);
    if (nx < 0)
        o->x = with_hi(o->x, 0);
    if (ny < 0)
        o->y = with_hi(o->y, 0);
    if (nx > 0x1f7)
        o->x = with_hi(o->x, 0x1f7);
    if (ny > 0x15d)
        o->y = with_hi(o->y, 0x15d);
    if (nx < 0 || nx > 0x1f7 || ny < 0 || ny >= 0x15d || in_ground(g, nx, ny)) {
        o->vx = o->vy = 0;
        if (tbyte(g, N_STOP_REMOVES, t) == 1) {
            if (tbyte(g, N_ON_LEVEL, t) & 1) {
                picture_to_ground(g, (int)hi(o->x) - 3, (int)hi(o->y) - 3, o->cur + tbyte(g, N_SPRITE, t));
                shade(g, (int)hi(o->x), (int)hi(o->y), 8);
            }
            remove = 1;
        }
    } else {
        int puff = tbyte(g, N_TRAIL_PUFF, t), period = tbyte(g, N_TRAIL_PUFF_PERIOD, t);
        if (!bounced && puff > 0 && period > 0 && (count & 0xffff) % period == 0)
            make_sobj(g, puff | (o->type & 0x80), (int)hi(o->x), (int)hi(o->y));
        o->vy = wrap(o->vy + tword(g, N_GRAVITY, t));
    }
    frames = tbyte(g, N_FRAMES, t); /* the last picture's number: it turns round to the other end */
    if (frames > 0 && (count & 7) == 0) {
        if (o->vx > 0) {
            if (++o->cur > frames)
                o->cur = 0;
        } else if (o->vx < 0) {
            if (--o->cur < 0)
                o->cur = frames;
        }
    }
    if (tword(g, N_TIMER, t) > 0) {
        o->timer--;
        if (o->timer < 0)
            remove = 1;
    }
    if (!remove && tbyte(g, N_HARM, t) > 0 && hit_by_nobj(g, o, &remove)) {
        o->type = 0;
        return;
    }
    if (remove) { /* 0x5e19..0x60cb: its slot is still taken while it goes off */
        int k, owner = o->type & 0x80;
        if (tbyte(g, N_EXPLOSION, t) > 0)
            make_sobj(g, tbyte(g, N_EXPLOSION, t) | owner, (int)hi(o->x), (int)hi(o->y));
        if (tbyte(g, N_DENT, t) > 0)
            make_dent(g, tbyte(g, N_DENT, t), (int)hi(o->x), (int)hi(o->y));
        for (k = 0; k < tbyte(g, N_SPLINTERS, t); k++) {
            int colour = tbyte(g, N_SPLINTER_COLOUR, t) - (int)rnd(g, 2), angle = (int)rnd(g, 0x80);
            make_nobj(g, tbyte(g, N_SPLINTER, t) | owner, colour, hi(o->x), hi(o->y), 0, 0, angle);
        }
        o->type = 0;
    }
}

/* ---- puffs ---- */

/* 0x140af, 0x1474f: an explosion at (x, y) pushes what is at (ox, oy), if that is within its range, away from it, harder the
   nearer, across and down apart. (A bullet of the kind 35 also goes off, 0x14236: not rebuilt.) */
static void push_object(struct liero_game *g, long blow, int range, int x, int y, long ox, long oy, long *vx, long *vy)
{
    long dx = ox - x, dy = oy - y;
    if (magnitude(dx) >= range || magnitude(dy) >= range)
        return;
    spend(g, T_PUSHED);
    *vx = wrap(*vx + (dx > 0 ? blow : dx < 0 ? -blow : 0) * (range - magnitude(dx)));
    *vy = wrap(*vy + (dy > 0 ? blow : dy < 0 ? -blow : 0) * (range - magnitude(dy)));
}

/* 0x135b4: a puff, and what an explosion does: to a worm in reach, to the objects it pushes, the debris (a draw for every
   cell of dirt in the middle, one in eight throws a pixel of it) and the dent. */
static void make_sobj(struct liero_game *g, int type, int x, int y)
{
    struct liero_fire *f = &g->settled.fire;
    struct liero_sobj *s;
    int t = type & 0x7f, i = 0, range, force;
    while (i < LIERO_SOBJECTS - 1 && f->sobj[i].type > 0)
        i++;
    s = &f->sobj[i];
    spend(g, (long)T_SLOT * i + T_PUFF);
    /* (With the sound on a puff draws once more here, and a worm it hurts twice more. The sound's setup, LIERO.EXE 0x1960..
       0x1a12, writes 0 to ds:0x4b8 when it finds no sound card or driver; the references' machine has none, which the
       four public UZI clocks agree with: a draw here shifts every later frame.) */
    for (i = 0; i < LIERO_WORMS; i++) /* an explosion in view shakes the viewport: the shake only goes up */
        if (x > f->view_x[i] && f->view_x[i] + 0x9e > x && y > f->view_y[i] && f->view_y[i] + 0x9e > y &&
            tbyte(g, S_SHAKE, t) > hi(f->shake[i]))
            f->shake[i] = with_hi(f->shake[i], tbyte(g, S_SHAKE, t));
    if (tbyte(g, S_FLASH, t) > f->flash) /* 0x1373c: and, in view or not, the palette's flash, which only goes up too */
        f->flash = tbyte(g, S_FLASH, t);
    s->type = type;
    s->x = x - 8;
    s->y = y - 8;
    s->frame = 0;
    s->delay = tbyte(g, S_DELAY, t);
    range = tbyte(g, S_RANGE, t);
    force = tbyte(g, S_DAMAGE, t) > 0; /* 0x13769: a puff without force leaves the worms and the objects alone, no more */
    if (force)
        spend(g, (long)T_SCAN * (LIERO_BULLETS + LIERO_NOBJECTS)); /* 0x13fb9, 0x14659: every slot is looked at */
    for (i = 0; force && i < LIERO_NOBJECTS; i++)
        if (f->nobj[i].type != 0)
            spend(g, T_SCAN_TAKEN);
    for (i = 0; force && i < LIERO_BULLETS; i++)
        if (f->bullet[i].type != 0)
            spend(g, T_SCAN_TAKEN);
    for (i = 0; force && i < LIERO_WORMS; i++) { /* a worm within reach is pushed, hurt, and bleeds */
        struct liero_worm *w = &g->settled.worm[i];
        long wx = hi(w->x), wy = hi(w->y);
        spend(g, T_REACH);
        if (w->alive && wx < x + range && wx > x - range && wy < y + range && wy > y - range) {
            long blow = tlong(g, S_BLOW, t), tx = range - magnitude(wx - x), ty = range - magnitude(wy - y), strength, k, n;
            if (magnitude(w->vx) < 0x20000)
                w->vx += wx > x ? blow * tx : wx < x ? -blow * tx : 0;
            if (magnitude(w->vy) < 0x20000)
                w->vy += wy > y ? blow * ty : wy < y ? -blow * ty : 0;
            strength = (long)((uint32_t)(tx + ty) >> 1);
            spend(g, T_HURT);
            if (w->health > 0) {
                w->health -= (int)(tbyte(g, S_DAMAGE, t) * strength / range);
                credit(g, w, i, type);
                n = g->settings.blood * strength / 100;
                for (k = 1; k <= n; k++) {
                    int angle = (int)rnd(g, 0x80);
                    spend(g, T_BLOOD);
                    make_nobj(g, 7, 0, wx, wy, w->vx / 3, w->vy / 3, angle);
                }
            }
        }
    }
    if (force) {
        long blow = tlong(g, S_BLOW, t) / 3;
        for (i = 0; i < LIERO_BULLETS; i++) {
            struct liero_bullet *b = &f->bullet[i];
            if (b->type != 0 && tbyte(g, DS_PUSHED, b->type) == 1)
                push_object(g, blow, range, x, y, hi(b->x), hi(b->y), &b->vx, &b->vy);
        }
        for (i = 0; i < LIERO_NOBJECTS; i++) {
            struct liero_nobj *o = &f->nobj[i];
            if (o->type != 0 && tbyte(g, N_PUSHED, o->type & 0x7f) == 1)
                push_object(g, blow, range, x, y, hi(o->x), hi(o->y), &o->vx, &o->vy);
        }
    }
    {
        int h = range >> 1, dx, dy, dent_kind = tbyte(g, S_DENT, t);
        for (dx = -h; dx <= h; dx++) {
            spend(g, T_COLUMN + (2L * h + 1) * T_CELL);
            for (dy = -h; dy <= h; dy++) {
                int c = liero_cell(g, x + dx, y + dy);
                if (!in_set(g, LIERO_SET_ANY_DIRT, c))
                    continue;
                spend(g, T_DIRT);
                if (rnd(g, 8) == 0) {
                    int angle = (int)rnd(g, 0x80);
                    spend(g, T_THROWN);
                    make_nobj(g, 3, c, x + dx, y + dy, 0, 0, angle);
                }
            }
        }
        if (dent_kind > 0)
            make_dent(g, dent_kind, x, y);
    }
    for (i = 0; i < liero_bonus_places(g); i++) { /* 0x14c16: a bonus within reach blows up in its turn */
        struct liero_bonus *b = &g->settled.bonus[i];
        long by = hi(b->y);
        if (b->kind > 0 && b->x > x - range && b->x < x + range && by > y - range && by < y + range) {
            b->kind = 0;
            make_sobj(g, BONUS_BLOWS_UP, b->x, (int)by);
        }
    }
}

void liero_make_sobj(struct liero_game *g, int type, int x, int y)
{
    make_sobj(g, type, x, y);
}

/* ---- the worm ---- */

/* 0x2c5d..0x2ea0: a worm takes each bonus it is on. Health is left where it is by a worm that lacks none; it gives 10 to 60
   hundredths of the full health, and no more than that in all. A box blows up twice in ten; otherwise its weapon takes
   the place of the one held, with all its shots, loaded, and the fire cone goes out. (The place's delay is kept.) */
void liero_take_bonuses(struct liero_game *g, int worm)
{
    struct liero_worm *w = &g->settled.worm[worm];
    struct liero_arm *a = &g->settled.fire.arm[worm];
    struct liero_gun *gun = &a->gun[a->held];
    long wx = hi(w->x), wy = hi(w->y);
    int i, full = g->settings.health[worm];
    for (i = 0; i < liero_bonus_places(g); i++) {
        struct liero_bonus *b = &g->settled.bonus[i];
        long by = hi(b->y);
        if (b->kind == 0 || b->x <= wx - 5 || b->x >= wx + 5 || by <= wy - 5 || by >= wy + 7)
            continue;
        if (b->kind == 2) {
            if (w->health >= full)
                continue;
            b->kind = 0;
            w->health += (int)(((rnd(g, 51) + 10) * (unsigned)full & 0xffff) / 100);
            if (w->health > full)
                w->health = full;
        } else if (rnd(g, 10) > 1) {
            b->kind = 0;
            a->shooting = 0;
            a->cone = -1;
            gun->type = b->weapon;
            gun->ammo = tbyte(g, DS_AMMO, gun->type);
            gun->loaded = 1;
            gun->reload = 0;
        } else {
            b->kind = 0;
            make_sobj(g, BONUS_BLOWS_UP, b->x, (int)by);
        }
    }
}

/* 0x4092..0x4552: a worm digs, with left and right both held, once for each time they are: two bites are taken from the
   ground, at twice its aim from its place and at twice that. Before the first, one in three of the cells of dirt round it
   throws a light object of its own colour, column by column. Each bite is a dent whose mask is that of the dents' kind 8 and
   whose fill is drawn from as many pictures as the kind 8 has, from the first one of the kind 3; then the cells round it are
   shaded again (the original has that code twice more here, the same as shade's). This comes before the frame is drawn,
   so it shows at once. */
void liero_dig(struct liero_game *g, int worm)
{
    const struct liero_worm *w = &g->settled.worm[worm];
    int angle = (int)(w->aim / CELL), bite, dx, dy;
    spend(g, T_DIG);
    for (bite = 1; bite <= 2; bite++) {
        int x = (int)hi(w->x + 2 * bite * liero_aim_part(g, angle, 0));
        int y = (int)hi(w->y + 2 * bite * liero_aim_part(g, angle, 1));
        int fill;
        for (dx = -4; bite == 1 && dx <= 4; dx++) {
            spend(g, T_DIG_COLUMN + 9 * T_DIG_CELL);
            for (dy = -4; dy <= 4; dy++) {
                int c = liero_cell(g, x + dx, y + dy);
                if (!in_set(g, LIERO_SET_ANY_DIRT, c))
                    continue;
                spend(g, T_DIRT);
                if (rnd(g, 3) == 0) {
                    int angle_thrown = (int)rnd(g, 0x80);
                    spend(g, T_THROWN);
                    make_nobj(g, 3, c, x + dx, y + dy, 0, 0, angle_thrown);
                }
            }
        }
        fill = tbyte(g, D_FILL, DIG_FILL) + (int)rnd(g, (unsigned)tbyte(g, D_FILLS, DIG_DENT));
        dent(g, x - 7, y - 7, tbyte(g, D_MASK, DIG_DENT), fill);
        shade(g, x, y, 10);
    }
}

/* 0x458c..0x4632: a worm with less than a quarter of its full health bleeds, whatever its keys: once in its health and six
   more draws, so the more often the worse it is, a drop leaves its own cell with its own speed. (With the sound on, two
   more draws may choose a cry: see make_sobj.) */
void liero_bleed(struct liero_game *g, int worm)
{
    const struct liero_worm *w = &g->settled.worm[worm];
    if (w->health < g->settings.health[worm] >> 2 && rnd(g, (unsigned)(w->health + 6) & 0xffff) == 0)
        make_nobj(g, 7, 0, hi(w->x), hi(w->y), w->vx, w->vy, -1);
}

/* Whether a type of bullet is drawn as a picture. */
static int has_picture(const struct liero_game *g, int type)
{
    return tword(g, DS_FRAME, type) >= 0;
}

/* The type of the bullets a worm steers: that of the weapon it holds, if its player steers them (0x2eaf, 0x768e), else 0. */
static int steered_type(const struct liero_game *g, int worm)
{
    const struct liero_arm *a = &g->settled.fire.arm[worm];
    int type = a->gun[a->held].type;
    return tbyte(g, DS_PATH, type) == STEERED ? type : 0;
}

/* 0x2ea0..0x2fb1: while a worm holds the MISSILE, left and right turn each one it has in flight, by one angle on a frame and
   two on the next, and the worm itself does not walk, turn round or dig (`steering`, the original's +0xa0 turned over,
   0x3f4b). It goes on not doing so when they are gone, until up, left and right are all let go. */
void liero_steer(struct liero_game *g, int worm, int up, int left, int right)
{
    struct liero_fire *f = &g->settled.fire;
    struct liero_worm *w = &g->settled.worm[worm];
    int type = steered_type(g, worm), i;
    int by = ((LIERO_SETTLES_AT + f->frame + 1) & 1) + 1; /* f->frame is still the frame before */
    if (type) {
        spend(g, (long)T_STEER_SLOT * LIERO_BULLETS);
        for (i = 0; i < LIERO_BULLETS; i++) {
            struct liero_bullet *b = &f->bullet[i];
            if (b->type != type || b->owner != worm)
                continue;
            spend(g, T_STEER);
            b->colour = (b->colour + (right ? by : 0) - (left ? by : 0)) & 127;
            w->steering = 1;
        }
    }
    if (!up && !left && !right)
        w->steering = 0;
}

/* 0x7698..0x777d: the viewport of a worm that holds the MISSILE goes with those it has in flight, to the middle of them:
   0 when it has none. */
int liero_steered_view(struct liero_game *g, int worm, int *x, int *y)
{
    struct liero_fire *f = &g->settled.fire;
    int type = steered_type(g, worm), i;
    long n = 0, sum_x = 0, sum_y = 0;
    if (!type)
        return 0;
    spend(g, (long)T_VIEW_SLOT * LIERO_BULLETS);
    for (i = 0; i < LIERO_BULLETS; i++) {
        const struct liero_bullet *b = &f->bullet[i];
        if (b->type != type || b->owner != worm)
            continue;
        spend(g, T_VIEW);
        n++;
        sum_x += hi(b->x) - 80;
        sum_y += hi(b->y) - 80;
    }
    if (n == 0)
        return 0;
    *x = (int)(sum_x / n);
    *y = (int)(sum_y / n);
    return 1;
}

/* Which of its thirteen pictures shows a bullet turned the way of an angle: each is for eight of the 128 angles. */
static int turned_picture(int angle)
{
    angle = (angle - (angle > 0x40) - 12) / 8;
    return angle < 0 ? 0 : angle > 12 ? 12 : angle;
}

/* 0x13448..0x13576: the picture, from its type's first, that a bullet starts with, or a pixel's colour; for one that
   gathers speed or is steered the angle itself, which its moves need. */
static int first_picture(struct liero_game *g, int type, int angle)
{
    int frames = tbyte(g, DS_FRAMES, type);
    if (!has_picture(g, type))
        return tbyte(g, DS_COLOUR, type) - (int)rnd(g, 2);
    if (tbyte(g, DS_PATH, type) == 1)
        return turned_picture(angle);
    if (tbyte(g, DS_PATH, type) == 3 || tbyte(g, DS_PATH, type) == STEERED)
        return angle;
    if (tbyte(g, DS_PATH, type) == 0 && tbyte(g, DS_TURNS_BOTH, type) == 1)
        return (int)rnd(g, frames > 0 ? (unsigned)frames + 1 : 2);
    return 0;
}

/* The 7 x 7 picture a bullet is drawn with, NULL for a pixel. */
static const unsigned char *bullet_picture(const struct liero_game *g, const struct liero_bullet *b)
{
    size_t at;
    int path = tbyte(g, DS_PATH, b->type);
    int picture = path == 3 ? turned_picture(b->colour) : b->colour; /* 0x8d47 */
    if (path == STEERED) /* 0x8d20: one of sixteen, all round */
        picture = ((b->colour + 4) / 8) & 15;
    if (!has_picture(g, b->type))
        return NULL;
    at = SMALL_PICTURES + (size_t)(tword(g, DS_FRAME, b->type) + picture) * 49;
    return g->chr.size >= at + 49 ? g->chr.data + at : NULL;
}

void liero_fire_worm(struct liero_game *g, int worm, int fire, int change)
{
    struct liero_worm *w = &g->settled.worm[worm];
    struct liero_arm *a = &g->settled.fire.arm[worm];
    struct liero_gun *gun = &a->gun[a->held];
    int type = gun->type, angle = (int)(w->aim / CELL) & 255, n;
    for (n = 0; n < LIERO_GUNS; n++) /* 0x3340: every weapon's delay runs down, held or not */
        if (a->gun[n].delay >= 0)
            a->gun[n].delay--;
    if (gun->ammo < 1) { /* 0x3370: out of shots, the weapon loads again; only the one held goes on loading */
        gun->loaded = 0;
        gun->reload = loading_time(g, type);
        gun->ammo = tbyte(g, DS_AMMO, type);
    }
    if (gun->reload > 0) {
        gun->reload--;
        if (gun->reload < 1)
            gun->loaded = 1;
    }
    if (a->cone >= 0) {
        a->cone--;
        if (a->cone == 0)
            a->shooting = 0;
    }
    if (fire && !change && gun->loaded && gun->delay < 0) {
        long dist = tbyte(g, DS_DISTANCE, type) + 5, x, y;
        int parts = tbyte(g, DS_PARTS, type), i;
        gun->ammo--;
        gun->delay = tword(g, DS_DELAY, type);
        a->shooting = 1;
        a->cone = tbyte(g, DS_FIRE_CONE, type);
        x = w->x + dist * liero_aim_part(g, angle, 0);
        y = w->y + dist * liero_aim_part(g, angle, 1) - CELL;
        if (tbyte(g, DS_SHELL_ODDS, type) > 0 && rnd(g, (unsigned)tbyte(g, DS_SHELL_ODDS, type)) == 0)
            a->shell = tbyte(g, DS_SHELL_TIME, type);
        for (i = 1; i <= parts; i++) {
            long speed = tword(g, DS_SPEED, type), ex = 0, ey = 0;
            struct liero_fire *f = &g->settled.fire;
            if (tbyte(g, DS_AFFECTED, type) == 1) {
                long top = speed < 100 ? 100 : speed;
                ex = w->vx * 100 / top;
                ey = w->vy * 100 / top;
            }
            {
                int slot = 0, spread = tword(g, DS_SPREAD, type);
                struct liero_bullet *b;
                while (slot < LIERO_BULLETS - 1 && f->bullet[slot].type != 0)
                    slot++;
                b = &f->bullet[slot];
                b->type = type;
                b->owner = worm;
                b->x = x;
                b->y = y;
                b->vx = hundredths(speed, liero_aim_part(g, angle, 0)) + ex - spread +
                        (long)rnd(g, (unsigned)(2 * spread) & 0xffff);
                b->vy = hundredths(speed, liero_aim_part(g, angle, 1)) + ey - spread +
                        (long)rnd(g, (unsigned)(2 * spread) & 0xffff);
                b->colour = first_picture(g, type, angle);
                b->life = tword(g, DS_LIFE, type) - (long)rnd(g, (unsigned)tword(g, DS_LIFE_SPREAD, type) & 0xffff);
            }
        }
        w->vx -= (long)tbyte(g, DS_RECOIL, type) * liero_aim_part(g, angle, 0) / 100;
        w->vy -= (long)tbyte(g, DS_RECOIL, type) * liero_aim_part(g, angle, 1) / 100;
    }
    if (a->shell > 0) { /* 0x3957: the shell drops, from the worm's own cell */
        a->shell--;
        if (a->shell == 0) {
            long vx = (long)rnd(g, 16000) - 8000;
            long vy = -20000 - (long)rnd(g, 20000);
            make_nobj(g, 8, 0, w->x >> 16, w->y >> 16, vx, vy, -1);
        }
    }
}

/* 0x3e01..0x3f3d: while the change key is down, left and right go to the weapon before and the next, round from one end
   to the other, one weapon for each press: the original takes the key out of its table of keys as it reads it (and, on
   the first frame of the change, a direction already held, whatever follows). With LOAD+CHANGE off it reads neither
   while the weapon held loads. A change also puts the fire cone out and, on the weapon it comes to, the sight's end on
   the worm's own cell. (It also zeroes a word of the worm, +0x52, 0x3ec5, that nothing here uses.) A taken key is not
   seen again until it is let go (the keyboard's own repeat of a key held long is
   not rebuilt, as on the weapon screen). */
void liero_fire_change(struct liero_game *g, int worm, int change, int *left, int *right)
{
    struct liero_worm *w = &g->settled.worm[worm];
    struct liero_arm *a = &g->settled.fire.arm[worm];
    int down = (*left ? 1 : 0) | (*right ? 2 : 0), by = 0;
    a->taken &= down;
    if (change && !a->changing)
        a->taken = down;
    a->changing = change;
    *left = *left && !(a->taken & 1);
    *right = *right && !(a->taken & 2);
    if (!change)
        return;
    a->shooting = 0;
    if (!a->gun[a->held].loaded && !g->settings.load_change)
        return;
    if (*left) {
        a->held = (a->held + LIERO_GUNS - 1) % LIERO_GUNS;
        a->taken |= 1;
        by++;
    }
    if (*right) {
        a->held = (a->held + 1) % LIERO_GUNS;
        a->taken |= 2;
        by++;
    }
    if (by) {
        w->sight_x = hi(w->x);
        w->sight_y = hi(w->y);
    }
}

/* ---- bullets ---- */

/* 0x6bb0..0x6c34: every eighth frame a bullet that flies on shows its next picture, or the one before if it goes left. */
static void turn_bullet(const struct liero_game *g, struct liero_bullet *b)
{
    int frames = tbyte(g, DS_FRAMES, b->type);
    if (frames == 0 || ((LIERO_SETTLES_AT + g->settled.fire.frame) & 7) != 0 || !has_picture(g, b->type))
        return;
    if (tbyte(g, DS_TURNS_BOTH, b->type) == 0 || b->vx > 0) {
        if (++b->colour > frames)
            b->colour = 0;
    } else if (b->vx < 0) {
        if (--b->colour < 0)
            b->colour = frames;
    }
}

/* 0x6479..0x6800: what a bullet does once it has moved, before the ground may stop it: it bounces off the ground or the
   level's edge if it bounces, slows down if it does, and leaves its trail. */
static void bounce_and_trail(struct liero_game *g, struct liero_bullet *b)
{
    int type = b->type, owner = owner_bit(g, b->owner), bounce = tbyte(g, DS_BOUNCE, type), drag = tword(g, DS_DRAG, type);
    int count = (LIERO_SETTLES_AT + g->settled.fire.frame) & 0xffff;
    int puff = tbyte(g, DS_TRAIL_PUFF, type), puff_period = tbyte(g, DS_TRAIL_PUFF_PERIOD, type);
    int object = tbyte(g, DS_TRAIL, type), period = tbyte(g, DS_TRAIL_PERIOD, type);
    if (bounce > 0) {
        long nx = hi(b->x + b->vx), ny = hi(b->y + b->vy);
        if (in_ground(g, nx, hi(b->y)) || nx < 0 || nx > 0x1f7) {
            b->vx = -hundredths(bounce, b->vx);
            if (bounce != 100)
                b->vy = b->vy * 4 / 5;
        }
        if (in_ground(g, hi(b->x), ny) || ny > 0x15c || ny < 0) {
            b->vy = -hundredths(bounce, b->vy);
            if (bounce != 100)
                b->vx = b->vx * 4 / 5;
        }
    }
    if (drag != 100) {
        b->vx = hundredths(drag, b->vx);
        b->vy = hundredths(drag, b->vy);
    }
    if (puff > 0 && puff_period > 0 && count % puff_period == 0)
        make_sobj(g, puff | owner, (int)hi(b->x), (int)hi(b->y));
    if (object > 0 && period > 0 && count % period == 0) {
        int angle = tbyte(g, DS_TRAIL_PLAIN, type) == 1 ? -1 : (int)rnd(g, 0x80);
        make_nobj(g, object | owner, 0, hi(b->x), hi(b->y), b->vx / 3, b->vy / 3, angle);
    }
}

/* 0x6363..0x6475: a bullet of the kind 3 gathers speed the way it was shot (its `colour` is that angle) and sways: a draw
   across, then one down. */
static void gather_speed(struct liero_game *g, struct liero_bullet *b)
{
    long thrust = tword(g, DS_THRUST, b->type), sway = tword(g, DS_SPREAD, b->type);
    spend(g, T_BULLET_THRUST);
    b->vx += hundredths(thrust, liero_aim_part(g, b->colour, 0)) - sway + (long)rnd(g, (unsigned)(2 * sway) & 0xffff);
    b->vy += hundredths(thrust, liero_aim_part(g, b->colour, 1)) - sway + (long)rnd(g, (unsigned)(2 * sway) & 0xffff);
}

/* 0x613a..0x6359: a bullet its player steers goes a ninth of the way, each frame, from the speed it has to the full one the
   way it is turned (its `colour` is that angle), more with its player's up key held, if its worm is alive, whatever it
   holds. */
static void go_as_steered(struct liero_game *g, struct liero_bullet *b)
{
    long speed = tword(g, DS_SPEED, b->type), thrust = tword(g, DS_THRUST, b->type);
    long x = hundredths(speed, liero_aim_part(g, b->colour, 0)), y = hundredths(speed, liero_aim_part(g, b->colour, 1));
    spend(g, T_BULLET_STEERED);
    if (g->settled.worm[b->owner].alive && g->settled.fire.up[b->owner]) {
        spend(g, T_BULLET_UP);
        x += hundredths(thrust, liero_aim_part(g, b->colour, 0));
        y += hundredths(thrust, liero_aim_part(g, b->colour, 1));
    }
    b->vx = wrap(b->vx * 8 + x) / 9;
    b->vy = wrap(b->vy * 8 + y) / 9;
}

/* 0x60d4: a bullet moves. It is drawn where it is before it moves (the frame's drawing does that, see
   liero_fire_objects), then it moves by its speed; the cell it would move into next is looked at: a bullet that would
   enter the ground, or leave the level, stops (and goes off, for most), otherwise it falls a little. Then a worm it is on
   is hit. Returns 0 when it is gone. */
static int move_bullet(struct liero_game *g, struct liero_bullet *b)
{
    int type = b->type, explode = 0, w;
    long nx, ny, ox, oy;
    spend(g, T_BULLET);
    b->x = wrap(b->x + b->vx);
    b->y = wrap(b->y + b->vy);
    if (tbyte(g, DS_PATH, type) == 3)
        gather_speed(g, b);
    else if (tbyte(g, DS_PATH, type) == STEERED)
        go_as_steered(g, b);
    bounce_and_trail(g, b);
    nx = hi(b->x + b->vx);
    ny = hi(b->y + b->vy);
    if (nx < 0)
        b->x = with_hi(b->x, 0);
    if (ny < 0)
        b->y = with_hi(b->y, 0);
    if (nx > 0x1f7)
        b->x = with_hi(b->x, 0x1f7);
    if (ny > 0x15d)
        b->y = with_hi(b->y, 0x15d);
    if (nx < 0 || nx > 0x1f7 || ny < 0 || ny >= 0x15d || in_ground(g, nx, ny)) {
        if (tbyte(g, DS_BOUNCE, type) == 0) {
            if (tbyte(g, DS_STICKS, type) == 1)
                explode = 1;
            else
                b->vx = b->vy = 0;
        }
    } else {
        b->vy = wrap(b->vy + tword(g, DS_GRAVITY, type));
        turn_bullet(g, b);
    }
    if (tword(g, DS_LIFE, type) > 0) {
        b->life--;
        if (b->life < 0)
            explode = 1;
    }
    ox = hi(b->x);
    oy = hi(b->y);
    for (w = 0; w < LIERO_WORMS; w++) {
        if (liero_on_worm(g, w, tbyte(g, DS_DISTANCE, type), ox, oy)) {
            struct liero_worm *hit = &g->settled.worm[w];
            hit->vx += hundredths(tbyte(g, DS_BLOW, type), b->vx);
            hit->vy += hundredths(tbyte(g, DS_BLOW, type), b->vy);
            hit->health -= tbyte(g, DS_DAMAGE, type);
            credit(g, hit, w, owner_bit(g, b->owner));
            {
                int k, n = tbyte(g, DS_BLOOD, type) * g->settings.blood / 100;
                for (k = 1; k <= n; k++) {
                    int angle = (int)rnd(g, 0x80);
                    make_nobj(g, 7, 0, ox, oy, b->vx / 3, b->vy / 3, angle);
                }
            }
            if (tbyte(g, DS_HIT_ODDS, type) > 0 && rnd(g, (unsigned)tbyte(g, DS_HIT_ODDS, type)) == 0) {
                explode = tbyte(g, DS_HIT_EXPLODES, type) == 1;
                if (!explode)
                    return 0;
            }
        }
    }
    if (explode) {
        int k, owner = owner_bit(g, b->owner);
        if (tbyte(g, DS_EXPLOSION, type) > 0)
            make_sobj(g, tbyte(g, DS_EXPLOSION, type) | owner, (int)ox, (int)oy);
        for (k = 0; k < tbyte(g, DS_SPLINTERS, type); k++) { /* 0x6f56 */
            int kind = tbyte(g, DS_SPLINTER, type) | owner;
            int colour = tbyte(g, DS_SPLINTER_COLOUR, type) - (int)rnd(g, 2);
            if (tbyte(g, DS_SPLINTER_PLAIN, type) == 0) {
                int angle = (int)rnd(g, 0x80);
                make_nobj(g, kind, colour, ox, oy, 0, 0, angle);
            } else {
                make_nobj(g, kind, colour, ox, oy, b->vx, b->vy, -1);
            }
        }
        return 0;
    }
    return 1;
}

/* What the frame does to the objects, after the worms: each kind is drawn where it is (the drawing is done later, from
   what is kept here) and then moves, kind after kind in the order of 0x75d6: the puffs, the bullets, the light objects. */
void liero_fire_objects(struct liero_game *g, int frame)
{
    struct liero_fire *f = &g->settled.fire;
    int i;
    for (i = 0; i < f->dirtied; i++)
        f->pending[f->dirty[i]] = -1;
    f->dirtied = 0;
    f->frame = frame;
    spend(g, f->palette_work);
    for (i = 0; i < LIERO_WORMS; i++)
        f->health_shown[i] = g->settled.worm[i].health;
    {
        /* 0x78bb: a viewport that is shaking is moved by two draws, up or down first, then left or right */
        int vx[LIERO_WORMS], vy[LIERO_WORMS], w;
        liero_camera(g, frame, vx, vy);
        for (w = 0; w < LIERO_WORMS; w++) {
            long sh = hi(f->shake[w]);
            f->shake_dx[w] = f->shake_dy[w] = 0;
            if (sh > 0) {
                f->shake_dy[w] = (int)((long)rnd(g, (unsigned)(2 * sh)) - sh);
                f->shake_dx[w] = (int)((long)rnd(g, (unsigned)(2 * sh)) - sh);
            }
            f->view_x[w] = vx[w] + f->shake_dx[w];
            f->view_y[w] = vy[w] + f->shake_dy[w];
            f->view_x[w] = f->view_x[w] < 0 ? 0 : f->view_x[w] > 346 ? 346 : f->view_x[w];
            f->view_y[w] = f->view_y[w] < 0 ? 0 : f->view_y[w] > 192 ? 192 : f->view_y[w];
        }
    }
    for (i = 0; i < LIERO_WORMS; i++)
        if (g->settled.worm[i].alive && f->arm[i].shooting && tbyte(g, DS_FIRE_CONE, f->arm[i].gun[f->arm[i].held].type) > 0)
            spend(g, T_CONE);
    /* the bonuses (0x875d), each drawn, then moved; one whose time is out goes with a puff, which may blow up the next */
    for (i = 0; i < liero_bonus_places(g); i++) {
        struct liero_bonus *b = &g->settled.bonus[i];
        g->settled.bonus_drawn[i] = *b;
        if (b->kind > 0 && liero_move_bonus(g, b)) {
            make_sobj(g, tbyte(g, DS_BONUS_PUFF, b->kind), b->x, (int)hi(b->y));
            b->kind = 0;
        }
    }
    /* the puffs: drawn, then a frame older */
    memcpy(f->sdrawn, f->sobj, sizeof(f->sobj));
    for (i = 0; i < LIERO_SOBJECTS; i++) {
        struct liero_sobj *s = &f->sobj[i];
        int t = s->type & 0x7f;
        if (s->type == 0)
            continue;
        spend(g, T_PUFF_DRAWN);
        if (s->frame + tbyte(g, S_SPRITE, t) < LIERO_SPRITES) {
            const unsigned char *p = g->sprites + (s->frame + tbyte(g, S_SPRITE, t)) * 256;
            spend_picture(g, p, 16, 16, 0, s->x, s->y);
            if (g->settings.shadows && tbyte(g, S_NO_SHADOW, t) == 0)
                spend_picture(g, p, 16, 16, 0, s->x - 3, s->y + 3);
        }
        if (--s->delay < 0) {
            s->delay = tbyte(g, S_DELAY, t);
            if (++s->frame > tbyte(g, S_LAST, t))
                s->type = 0;
        }
    }
    /* the bullets, in the order of their slots */
    memcpy(f->bdrawn, f->bullet, sizeof(f->bullet));
    for (i = 0; i < LIERO_BULLETS; i++) {
        struct liero_bullet *b = &f->bullet[i];
        const unsigned char *p = b->type != 0 ? bullet_picture(g, b) : NULL;
        int moves = 0;
        if (b->type != 0)
            spend(g, T_BULLET_DRAWN);
        if (p) {
            spend(g, T_BULLET_PICTURE);
            spend_picture(g, p, 7, 7, 1, hi(b->x) - 3, hi(b->y) - 3);
            if (g->settings.shadows && tbyte(g, DS_SHADOWED, b->type) == 1)
                spend_picture(g, p, 7, 7, 1, hi(b->x) - 6, hi(b->y));
        }
        while (b->type != 0) { /* 0x723f: a bullet of the fast kind goes through its move again */
            if (!move_bullet(g, b))
                b->type = 0;
            else if (tbyte(g, DS_PATH, b->type) != 4 || (++moves >= 8 && b->type != 29))
                break;
        }
    }
    /* the light objects (some were made by the bullets just moved); one made by the object before it, in a later slot,
       is drawn and moved in the same frame */
    for (i = 0; i < LIERO_NOBJECTS; i++) {
        f->ndrawn[i] = f->nobj[i];
        if (f->nobj[i].type != 0) {
            const struct liero_nobj *o = &f->nobj[i];
            int t = o->type & 0x7f, picture = o->cur + tbyte(g, N_SPRITE, t);
            if (tbyte(g, N_SPRITE, t) == 0)
                spend(g, T_NOBJ_PIXEL + 2 * T_PIXEL);
            else if (g->chr.size >= SMALL_PICTURES + (size_t)(picture + 1) * 49) {
                const unsigned char *p = g->chr.data + SMALL_PICTURES + (size_t)picture * 49;
                spend(g, T_NOBJ_PICTURE);
                spend_picture(g, p, 7, 7, 1, hi(o->x) - 3, hi(o->y) - 3);
                if (g->settings.shadows)
                    spend_picture(g, p, 7, 7, 1, hi(o->x) - 6, hi(o->y));
            }
            move_nobj(g, &f->nobj[i]);
        }
    }
    for (i = 0; i < LIERO_WORMS; i++) /* 0xbf09: a shake dies down by 4000 a frame (in 65536ths) */
        if (hi(f->shake[i]) > 0)
            f->shake[i] = wrap(f->shake[i] - 4000);
}

/* ---- drawing ---- */

/* 0x11158: a pixel of a viewport, clipped to it; colour 0 is not written. */
static void put(unsigned char *pixels, int view, long x, long y, int colour)
{
    if ((colour & 255) && x >= 0 && x < 158 && y >= 0 && y < 158)
        pixels[y * LIERO_WIDTH + 160 * view + x] = (unsigned char)colour;
}

/* 0x111da: a dark cell goes darker (the shadow of a pixel, three left and three down of it). */
static void shadow_pixel(unsigned char *pixels, int view, long x, long y)
{
    if (x >= 0 && x < 158 && y >= 0 && y < 158) {
        unsigned char *p = &pixels[y * LIERO_WIDTH + 160 * view + x];
        if (*p >= 0xa0 && *p <= 0xa3)
            *p = (unsigned char)(*p + 4);
    }
}

/* A 7 x 7 picture round (cx, cy) of a viewport: first its shadow, if it has one, three left and three down of it. */
static void put_picture(unsigned char *pixels, int view, const unsigned char *p, long cx, long cy, int shadow)
{
    int x, y;
    for (y = 0; shadow && y < 7; y++)
        for (x = 0; x < 7; x++)
            if (p[x * 7 + y])
                shadow_pixel(pixels, view, cx - 3 - 3 + x, cy + y);
    for (y = 0; y < 7; y++)
        for (x = 0; x < 7; x++)
            put(pixels, view, cx - 3 + x, cy - 3 + y, p[x * 7 + y]);
}

void liero_fire_draw(const struct liero_game *g, unsigned char *pixels, int view, int vx, int vy)
{
    const struct liero_fire *f = &g->settled.fire;
    int i, x, y;
    for (i = 0; i < LIERO_SOBJECTS; i++) { /* 0x8a82: a puff's picture goes on dark cells and the background alone */
        const struct liero_sobj *s = &f->sdrawn[i];
        int t = s->type & 0x7f, sprite = s->frame + tbyte(g, S_SPRITE, t);
        if (s->type == 0 || sprite < 0 || sprite >= LIERO_SPRITES)
            continue;
        for (y = 0; y < 16; y++)
            for (x = 0; x < 16; x++) {
                int v = g->sprites[sprite * 256 + y * 16 + x], px = s->x - vx + x, py = s->y - vy + y;
                if (v && px >= 0 && px < 158 && py >= 0 && py < 158) {
                    unsigned char under = pixels[py * LIERO_WIDTH + 160 * view + px];
                    if (under < 7 || (under >= 0xa0 && under <= 0xa7))
                        pixels[py * LIERO_WIDTH + 160 * view + px] = (unsigned char)v;
                }
            }
        if (g->settings.shadows && tbyte(g, S_NO_SHADOW, t) == 0)
            for (y = 0; y < 16; y++)
                for (x = 0; x < 16; x++)
                    if (g->sprites[sprite * 256 + y * 16 + x])
                        shadow_pixel(pixels, view, s->x - vx + x - 3, s->y - vy + y + 3);
    }
    for (i = 0; i < LIERO_BULLETS; i++) {
        const struct liero_bullet *b = &f->bdrawn[i];
        long bx = hi(b->x) - vx, by = hi(b->y) - vy;
        const unsigned char *p;
        if (b->type == 0)
            continue;
        p = bullet_picture(g, b);
        if (p) { /* 0x8d03 */
            put_picture(pixels, view, p, bx, by, g->settings.shadows && tbyte(g, DS_SHADOWED, b->type) == 1);
            continue;
        }
        put(pixels, view, bx, by, b->colour);
        if (g->settings.shadows && tbyte(g, DS_SHADOWED, b->type) == 1)
            shadow_pixel(pixels, view, bx - 3, by + 3);
    }
    for (i = 0; i < LIERO_NOBJECTS; i++) { /* 0x9115: a light object, a picture or a pixel */
        const struct liero_nobj *o = &f->ndrawn[i];
        int t = o->type & 0x7f;
        long ox = hi(o->x) - vx, oy = hi(o->y) - vy;
        if (o->type == 0)
            continue;
        if (tbyte(g, N_SPRITE, t) > 0) {
            int picture = o->cur + tbyte(g, N_SPRITE, t);
            const unsigned char *p = g->chr.data + SMALL_PICTURES + (size_t)picture * 49;
            if (g->chr.size < SMALL_PICTURES + (size_t)(picture + 1) * 49)
                continue;
            put_picture(pixels, view, p, ox, oy, g->settings.shadows);
        } else if (o->cur > 1) {
            put(pixels, view, ox, oy, o->cur);
            if (g->settings.shadows)
                shadow_pixel(pixels, view, ox - 3, oy + 3);
        }
    }
}

void liero_fire_unchanged(const struct liero_game *g, unsigned char *pixels, int view, int vx, int vy)
{
    const struct liero_fire *f = &g->settled.fire;
    int i;
    for (i = 0; i < f->dirtied; i++) {
        int x = f->dirty[i] % W - vx, y = f->dirty[i] / W - vy;
        if (x >= 0 && x < 158 && y >= 0 && y < 158)
            pixels[y * LIERO_WIDTH + 160 * view + x] = (unsigned char)f->pending[f->dirty[i]];
    }
}

#define DS_CONE_OFFSETS 0x1ea /* for each facing, seven signed bytes of x and seven of y: where the cone is drawn from */

/* 0x10716: the fire cone, drawn from the sprite of the aim's frame plus nine: the middle 12 columns, brighter colours
   alone as the cone's frames go (counts 0 to 2), a colour 0 left out. */
void liero_fire_cone(const struct liero_game *g, unsigned char *pixels, int view, int worm, int vx, int vy)
{
    const struct liero_worm *w = &g->settled.worm[worm];
    const struct liero_arm *a = &g->settled.fire.arm[worm];
    int k, face = w->right, count, r, c, left, top, sprite;
    if (!w->alive || !a->shooting || tbyte(g, DS_FIRE_CONE, a->gun[a->held].type) <= 0)
        return;
    k = (int)(w->aim / CELL) - 12 - (face ? 0x31 : 0);
    k /= 8;
    k = k < 0 ? 0 : k > 6 ? 6 : k;
    if (face)
        k = 6 - k;
    left = (int)(w->x / CELL) - vx - 7 + (signed char)g->ds[DS_CONE_OFFSETS + 14 * face + k];
    top = (int)(w->y / CELL) - vy - 5 + (signed char)g->ds[DS_CONE_OFFSETS + 7 + 14 * face + k];
    count = a->cone / 2;
    sprite = k + 9;
    for (r = 0; r < 16; r++)
        for (c = 2; c <= 13; c++) {
            int p = g->sprites[sprite * 256 + r * 16 + c], x = face ? left + c : left + 14 - c;
            if (count == 0)
                p = p > 0x74 ? p - 5 : 0;
            else if (count == 1)
                p = p > 0x72 ? p - 3 : 0;
            else if (count == 2)
                p = p > 0x70 ? p - 1 : 0;
            put(pixels, view, x, top + r, p);
        }
}

#define DS_BAR_X 0x18 /* two words: where each worm's bars start */

static void bar(unsigned char *pixels, int x, int y, int len, int colour)
{
    int row;
    for (row = 0; row < 2; row++) {
        memset(pixels + (y + row) * LIERO_WIDTH + x, 0, 100);
        if (len > 0)
            memset(pixels + (y + row) * LIERO_WIDTH + x, colour, (size_t)len);
    }
}

/* 0x7987: the bars under a worm's viewport: its health (rows 161 and 162, colours 0xea up as it fills) and, under that,
   its weapon: the ammunition left, or while it loads how far it has got (rows 166 and 167, colours from 0xf5). */
/* The text "Reloading..." (0x11779, drawn once, no shadow) in the font of the data segment: 7 rows of 8 pixels a glyph. */
static void reloading(const struct liero_game *g, unsigned char *pixels, int x, int y)
{
    static const char text[] = "Reloading...";
    const char *s;
    for (s = text; *s; s++) {
        int c = (unsigned char)*s, row, col;
        const unsigned char *glyph;
        if (c < 2 || c - 2 >= 157)
            continue;
        glyph = g->ds + LIERO_DS_FONT + ((c - 2) << 6);
        for (row = 0; row < 7; row++)
            for (col = 0; col < 8; col++)
                if (glyph[row * 8 + col] && x + col < LIERO_WIDTH)
                    pixels[(y + row) * LIERO_WIDTH + x + col] = 0x32;
        x += glyph[63];
    }
}

void liero_fire_status(struct liero_game *g, unsigned char *pixels)
{
    struct liero_fire *f = &g->settled.fire;
    int worm;
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        const struct liero_worm *w = &g->settled.worm[worm];
        const struct liero_gun *a = &f->arm[worm].gun[f->arm[worm].held];
        int x = g->ds[DS_BAR_X + 2 * worm] | g->ds[DS_BAR_X + 2 * worm + 1] << 8, len, blink, row;
        if (!w->alive && !w->died)
            continue;
        if (w->alive)
            len = g->settings.health[worm] ? f->health_shown[worm] * 100 / g->settings.health[worm] : 0;
        else { /* 0x7acc: a dead worm's fills again until it is put in a new place */
            len = 100 - 25 * w->away / 37;
            len = len < 0 ? 0 : len > 100 ? 100 : len;
        }
        bar(pixels, x, 161, len, 0xea + len / 10);
        if (a->loaded)
            len = a->ammo > 0 && tbyte(g, DS_AMMO, a->type) ? a->ammo * 100 / tbyte(g, DS_AMMO, a->type) : 0;
        else
            len = 100 - (int)(a->reload * 100 / loading_time(g, a->type));
        bar(pixels, x, 166, len, 0xf5 + len / 10);
        /* 0x7c7e: while it loads the weapon's name of the state blinks, eleven frames of twenty */
        blink = w->alive && !a->loaded && ((LIERO_SETTLES_AT + f->frame) & 0xffff) % 20 > 10;
        if (blink) {
            if (!f->text_on[worm])
                for (row = 0; row < 5; row++)
                    memcpy(f->text_under[worm] + row * 100,
                           pixels + (row < 2 ? 164 + row : 166 + row) * LIERO_WIDTH + x, 100);
            reloading(g, pixels, x, 164);
        } else if (f->text_on[worm]) {
            for (row = 0; row < 5; row++)
                memcpy(pixels + (row < 2 ? 164 + row : 166 + row) * LIERO_WIDTH + x, f->text_under[worm] + row * 100, 100);
        }
        f->text_on[worm] = blink;
    }
}
