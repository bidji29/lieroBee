/* A worm under its player's keys, a frame at a time, as LIERO.EXE's worm routine (file offset 0x285c) does it and in its
   order, as far as walking and jumping go: the cells round the place it is moving to are counted, a wall of one cell is
   stepped up or down, the aim turns, the rope (liero_rope.c) and jump keys are read, then friction, walls, gravity and the move, the sight of the
   weapon held, and last the keys left and right, which walk, dig when both are held or, with the change key down, change
   the weapon held; a badly hurt worm then bleeds. So a jump moves the worm on its own frame, and a direction on the next one.
   Not done here: firing, changing weapon, a bonus picked up, the bites of a dig and the bleeding (liero_fire.c), damage. */

#include "liero_game.h"

#define DS_COUNTS 0x1ae  /* for each side (up, right, down, left): how many cells are looked at, less one, */
#define DS_CELLS 0x1b2   /* and where they are, seven pairs of signed bytes (x, y) a side */
#define DS_AIM 0x159e    /* for each of the 128 angles, the way it points: two 32-bit numbers, 65536ths of a cell */
#define DS_WORM_COLOURS 0x28 /* a set of colours, a bit each: those of a worm's sprite that a sight stops on */
#define UP 0
#define RIGHT 1
#define DOWN 2
#define LEFT 3
#define KEY_UP 0
#define KEY_DOWN 1
#define KEY_LEFT 2
#define KEY_RIGHT 3
#define KEY_FIRE 4
#define KEY_CHANGE 5
#define KEY_JUMP 6
#define CELL 65536L
#define JUMP 0xdb00L   /* taken from the speed down by a jump (0x3323) */
#define WALK 3000      /* added to the speed each frame a direction is held (0x3f93), */
#define WALK_LEFT_TOP (-29184)
#define WALK_RIGHT_TOP 29184 /* while the speed is short of this (0x3f7c, 0x4000) */
#define GRAVITY 1500   /* added to the speed down each frame nothing is under the worm (0x3bda) */
#define BOUNCE 0xd000L /* a speed over this turns back off a wall, a third of it; under, it stops (0x39f9) */
#define AIM_STEP 4000
#define AIM_TOP 70000L

/* The cell a 16.16 coordinate is in (the original takes the high word: it rounds down). */
static long whole(long v)
{
    return v >= 0 ? v / CELL : -((-v + CELL - 1) / CELL);
}

static int held(const unsigned char keys[LIERO_KEYS], int liero_key)
{
    int k = liero_key >= 88 ? liero_key + 40 : liero_key;
    return k >= 0 && k < LIERO_KEYS * 8 && (keys[k >> 3] >> (k & 7) & 1);
}

int liero_changing(const struct liero_game *g, int worm, const unsigned char keys[LIERO_KEYS])
{
    return held(keys, g->settings.keys[worm][KEY_CHANGE]);
}

int liero_up(const struct liero_game *g, int worm, const unsigned char keys[LIERO_KEYS])
{
    return held(keys, g->settings.keys[worm][KEY_UP]);
}

int liero_fire_seen(struct liero_game *g, int worm, const unsigned char keys[LIERO_KEYS])
{
    struct liero_worm *w = &g->settled.worm[worm];
    int down = held(keys, g->settings.keys[worm][KEY_FIRE]);
    if (!down)
        w->fire_taken = 0;
    return down && !w->fire_taken;
}

/* How many of a side's cells round (x, y) a worm cannot pass through. */
static int blocked(const struct liero_game *g, long x, long y, int side)
{
    int i, n = 0, last = g->ds[DS_COUNTS + side];
    for (i = 0; i <= last && i < 7; i++) {
        const unsigned char *p = g->ds + DS_CELLS + 14 * side + 2 * i;
        int c = liero_cell(g, x + (signed char)p[0], y + (signed char)p[1]);
        n += !g->tables.sets[LIERO_SET_SOLID][c & 255];
    }
    return n;
}

static long aim_part(const struct liero_game *g, int angle, int part)
{
    const unsigned char *p = g->ds + DS_AIM + 8 * (angle & 127) + 4 * part;
    return (long)(int32_t)((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24);
}

long liero_aim_part(const struct liero_game *g, int angle, int part)
{
    return aim_part(g, angle, part);
}

/* Where the aim's ring is drawn from (0x93d7..0x9481): 16 cells out along the angle from one left and two up. */
void liero_aim_at(const struct liero_game *g, const struct liero_worm *w, long *x, long *y)
{
    int angle = (int)(w->aim / CELL);
    *x = whole((whole(w->x) - 1) * CELL + aim_part(g, angle, 0) * 16);
    *y = whole((whole(w->y) - 2) * CELL + aim_part(g, angle, 1) * 16);
}

/* The aim goes to `angle`, the part under a degree kept (the original writes the high word alone). */
static void set_angle(struct liero_worm *w, long angle)
{
    w->aim = angle * CELL + w->aim % CELL;
}

/* A worm that turns round keeps how high it aims: the angle is mirrored about straight up, 64. */
static void face(struct liero_worm *w, int right)
{
    long angle = w->aim / CELL;
    if (w->right != right) {
        w->aim_speed = 0;
        if (right ? angle < 64 : angle > 64)
            set_angle(w, 128 - angle);
        w->right = right;
    }
    w->walking = 1;
}

static void turn_aim(struct liero_worm *w, int up, int down, int winding)
{
    long angle;
    if (w->aim_speed) {
        w->aim += w->aim_speed;
        if (!up && !down)
            w->aim_speed = w->aim_speed * 83 / 100;
        angle = w->aim / CELL;
        if (angle < (w->right ? 64 : 12) || angle > (w->right ? 116 : 64)) {
            w->aim_speed = 0;
            set_angle(w, angle < (w->right ? 64 : 12) ? (w->right ? 64 : 12) : (w->right ? 116 : 64));
        }
    }
    if (winding)
        return;
    /* up raises the aim: towards 64 from either side */
    if (up && (w->right ? w->aim_speed > -AIM_TOP : w->aim_speed < AIM_TOP))
        w->aim_speed += w->right ? -AIM_STEP : AIM_STEP;
    if (down && (w->right ? w->aim_speed < AIM_TOP : w->aim_speed > -AIM_TOP))
        w->aim_speed += w->right ? AIM_STEP : -AIM_STEP;
}

/* A speed along one axis against a wall on the side it goes to: `after` on the side of growing coordinates, `before` on
   the other. */
static long wall(long speed, int after, int before)
{
    if (speed > 0 && after)
        speed = speed > BOUNCE ? -speed / 3 : 0;
    if (speed < 0 && before)
        speed = speed < -BOUNCE ? -speed / 3 : 0;
    return speed;
}

/* 0x24e0: whether a cell is on a worm, or within `reach` cells of it each way: on a pixel of the sprite it was drawn with
   whose colour is in the set at ds:0x28, the sprite turned over when it faces left. */
int liero_on_worm(const struct liero_game *g, int worm, int reach, long x, long y)
{
    const struct liero_worm *w = &g->settled.worm[worm];
    long u0 = x - whole(w->x) + 7, v0 = y - whole(w->y) + 5, u, v;
    if (!w->right)
        u0 = 14 - u0;
    if (!w->alive || w->sprite < 0 || w->sprite >= LIERO_SPRITES)
        return 0;
    for (u = u0 - reach; u <= u0 + reach; u++)
        for (v = v0 - reach; v <= v0 + reach; v++)
            if (u > 0 && u < 14 && v >= 0 && v < 10) {
                int c = g->sprites[w->sprite * 256 + v * 16 + u];
                if (g->ds[DS_WORM_COLOURS + (c >> 3)] >> (c & 7) & 1)
                    return 1;
            }
    return 0;
}

/* Where the sight of the weapon held ends (0x3c97..0x3de6), for a weapon that has one (and for the LASER, whose
   beam is drawn from there): from the worm, a cell up, six steps of the aim out, then a step at a time while the cell
   is one a worm passes through, the other worm is not there and the level goes on. A weapon that is loading has none
   (0x3ca0). */
static void look(struct liero_game *g, int worm)
{
    struct liero_worm *w = &g->settled.worm[worm];
    const struct liero_arm *a = &g->settled.fire.arm[worm];
    int type = a->gun[a->held].type;
    int angle = (int)(w->aim / CELL);
    long dx = aim_part(g, angle, 0), dy = aim_part(g, angle, 1);
    long x = w->x + 6 * dx, y = w->y - CELL + 6 * dy, cx, cy;
    int steps = 0;
    w->sight_hit = 0;
    if (!a->gun[a->held].loaded || (g->ds[LIERO_DS_WEAPON_SIGHT + type] != 1 && type != LIERO_LASER))
        return;
    do {
        x += dx;
        y += dy;
        cx = whole(x);
        cy = whole(y);
        w->sight_hit = liero_on_worm(g, worm ^ 1, 0, cx, cy);
    } while (g->tables.sets[LIERO_SET_SOLID][liero_cell(g, cx, cy) & 255] && !w->sight_hit && cx >= 0 && cx < LIERO_LEVEL_W &&
             cy >= 0 && cy < LIERO_LEVEL_H && ++steps < 4096);
    w->sight_x = cx;
    w->sight_y = cy;
    g->settled.fire.work += (long)LIERO_WORK_LOOK * (steps + 1);
}

void liero_walk(struct liero_game *g, int worm, const unsigned char keys[LIERO_KEYS])
{
    struct liero_worm *w = &g->settled.worm[worm];
    const unsigned char *k = g->settings.keys[worm];
    long nx = whole(w->x + w->vx), ny = whole(w->y + w->vy);
    int count[4] = {0, 0, 0, 0}, side, step, left, right, jump;

    /* The edges of the level count as walls. The original adds them inside the loop over the sides, so a side's own
       count starts afresh after the sides before it added to it. */
    for (side = 0; side < 4; side++) {
        count[side] = blocked(g, nx, ny, side);
        count[LEFT] += nx < 4 ? 5 : 0;
        count[UP] += ny < 5 ? 5 : 0;
        count[RIGHT] += nx > 499 ? 5 : 0;
        count[DOWN] += ny > 344 ? 5 : 0;
    }
    /* On the ground against a wall with room over its head, the worm goes a cell up; the other way round, down. */
    for (step = -1; step <= 1; step += 2) {
        int from = step < 0 ? UP : DOWN, against = step < 0 ? DOWN : UP;
        if (count[from] < 2 && count[against] > 0 && (count[RIGHT] > 0 || count[LEFT] > 0)) {
            w->y += step * CELL;
            nx = whole(w->x + w->vx);
            ny = whole(w->y + w->vy);
            count[RIGHT] = blocked(g, nx, ny, RIGHT);
            count[LEFT] = blocked(g, nx, ny, LEFT);
        }
    }

    liero_take_bonuses(g, worm); /* 0x2c5d */

    /* a direction the change key took is not seen until it is let go (liero_fire_change) */
    liero_steer(g, worm, held(keys, k[KEY_UP]), held(keys, k[KEY_LEFT]) && !(g->settled.fire.arm[worm].taken & 1),
                held(keys, k[KEY_RIGHT]) && !(g->settled.fire.arm[worm].taken & 2));

    /* with the rope out and the change key held, up and down wind the rope, not the aim (0x3093), but for a worm that
       steers, whose aim they turn too */
    turn_aim(w, held(keys, k[KEY_UP]), held(keys, k[KEY_DOWN]),
             !w->steering && w->rope.out && held(keys, k[KEY_CHANGE]));
    jump = liero_rope_keys(g, worm, held(keys, k[KEY_CHANGE]), held(keys, k[KEY_UP]), held(keys, k[KEY_DOWN]),
                           held(keys, k[KEY_JUMP]));

    /* A jump (0x32f2): with something under the worm, the key gives it its speed up, once for each press. The counts
       above are those of before it, so on the frame it jumps the ground still rubs and no gravity is added. */
    if (!held(keys, k[KEY_CHANGE])) {
        if (!jump)
            w->jump_ready = 1;
        else if (count[DOWN] > 0 && w->jump_ready) {
            w->vy -= JUMP;
            w->jump_ready = 0;
        }
    }

    liero_fire_worm(g, worm, liero_fire_seen(g, worm, keys), held(keys, k[KEY_CHANGE]));

    if (count[DOWN] > 0)
        w->vx = w->vx * 89 / 100;
    w->vx = wall(w->vx, count[RIGHT] > 0, count[LEFT] > 0);
    w->vy = wall(w->vy, count[DOWN] > 0, count[UP] > 0);
    if (count[DOWN] == 0)
        w->vy += GRAVITY;
    if (count[w->vx > 0 ? RIGHT : LEFT] < 2)
        w->x += w->vx;
    if (count[w->vy > 0 ? DOWN : UP] < 2)
        w->y += w->vy;

    look(g, worm);

    left = held(keys, k[KEY_LEFT]);
    right = held(keys, k[KEY_RIGHT]);
    liero_fire_change(g, worm, held(keys, k[KEY_CHANGE]), &left, &right);
    if (held(keys, k[KEY_CHANGE])) {
        w->walking = 0;
        liero_bleed(g, worm);
        return;
    }
    if (w->steering) { /* 0x3f4b: its legs stay as they were */
        liero_bleed(g, worm);
        return;
    }
    if (left && !right) {
        if (w->vx > WALK_LEFT_TOP)
            w->vx -= WALK;
        face(w, 0);
    }
    if (right && !left) {
        if (w->vx < WALK_RIGHT_TOP)
            w->vx += WALK;
        face(w, 1);
    }
    if (left && right) { /* 0x4058: both dig, once for each time they are pressed together */
        if (w->dig_ready)
            liero_dig(g, worm);
        w->dig_ready = 0;
    } else {
        w->dig_ready = 1;
    }
    if (!left && !right)
        w->walking = 0;
    liero_bleed(g, worm);
}
