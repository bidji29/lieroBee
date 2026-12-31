/* The main menu as the original draws it once the level is made: the two viewports on the level (both from its top left
   corner, 158 x 158 pixels), the menu's texts over them, a status area under them with the level's map. The texts are
   drawn with the font of LIERO.EXE's data segment: 64 bytes a character (7 rows of 8 pixels, then the width), a
   shadow one pixel down and right first, as the original's text routine (LIERO.EXE 0x11779) is called.
   Then the weapon selection screen that NEW GAME leads to (LIERO.EXE 0xaa0a): the same viewports, a title, each worm's
   name over its viewport, a list of weapons by each worm. */

#include <string.h>

#include "liero_game.h"

#define SCREEN_W LIERO_WIDTH
#define VIEW_SIZE 158
#define FONT_GLYPHS 157 /* the font table's size, 0x2740 bytes */

/* The font's colours in the menu. */
#define COLOUR_SELECTED 168
#define COLOUR_NEW 10
#define COLOUR_OPTIONS 48
#define COLOUR_QUIT 6
#define COLOUR_CURRENT 147
#define COLOUR_SAVE 10
#define COLOUR_PANEL 7
#define COLOUR_VERSION 19
#define COLOUR_KILLS 10
#define COLOUR_LIVES 6
#define COLOUR_HEALTH 255
#define COLOUR_LOADING 234

static const unsigned char *glyph_of(const struct liero_game *g, int c)
{
    if (c < 2 || c - 2 >= FONT_GLYPHS)
        return NULL;
    return g->ds + LIERO_DS_FONT + ((c - 2) << 6);
}

static int text_width(const struct liero_game *g, const char *s)
{
    int w = 0;
    for (; *s; s++) {
        const unsigned char *glyph = glyph_of(g, (unsigned char)*s);
        if (glyph)
            w += glyph[63];
    }
    return w;
}

/* 0x11779: a letter that would pass the screen's right edge goes to the next line, under the text's start; the font's last
   byte is how far down that is. */
static void draw_plain(const struct liero_game *g, unsigned char *screen, const char *s, int x, int y, int colour)
{
    int start = x;
    for (; *s; s++) {
        const unsigned char *glyph = glyph_of(g, (unsigned char)*s);
        int row, col;
        if (!glyph)
            continue;
        if (x > SCREEN_W - 1 - glyph[63]) {
            x = start;
            y += g->ds[LIERO_DS_FONT + (FONT_GLYPHS << 6) - 1];
        }
        for (row = 0; row < 7; row++)
            for (col = 0; col < 8; col++) {
                int px = x + col, py = y + row;
                if (glyph[row * 8 + col] && px >= 0 && px < SCREEN_W && py >= 0 && py < LIERO_HEIGHT)
                    screen[py * SCREEN_W + px] = (unsigned char)colour;
            }
        x += glyph[63];
    }
}

static void draw_text(const struct liero_game *g, unsigned char *screen, const char *s, int x, int y, int colour)
{
    draw_plain(g, screen, s, x + 1, y + 1, 0);
    draw_plain(g, screen, s, x, y, colour);
}

/* What a letter costs the original (0x11676), counted on its code: the plain way, and the one of a letter that is partly off
   the screen, which looks at every pixel. */
#define T_LETTER 465
#define T_LETTER_CUT 970

long liero_text(const struct liero_game *g, unsigned char *pixels, const char *text, int x, int y, int colour)
{
    draw_text(g, pixels, text, x, y, colour);
    return (long)strlen(text) * ((y + 1 < 0 ? T_LETTER_CUT : T_LETTER) + (y < 0 ? T_LETTER_CUT : T_LETTER));
}

/* A number as text, with a trailing percent sign if asked. */
static void number_text(char out[8], unsigned value, int percent)
{
    char digits[4];
    int n = 0, i = 0;
    do {
        digits[n++] = (char)('0' + value % 10);
        value /= 10;
    } while (value && n < 3);
    while (n)
        out[i++] = digits[--n];
    if (percent)
        out[i++] = '%';
    out[i] = 0;
}

static const char *on_off(int on)
{
    return on ? "ON" : "OFF";
}

static void draw_panel(struct liero_game *g)
{
    static const char *const labels[15] = {"GAME MODE", "LIVES", "LOADING TIMES", "MAX BONUSES", "NAMES ON BONUSES", "MAP",
                                           "AMOUNT OF BLOOD", "LEVEL", "REGENERATE LEVEL", "SHADOWS", "SCREEN SYNC.",
                                           "LOAD+CHANGE", "PLAYER 1 OPTIONS", "PLAYER 2 OPTIONS", "WEAPON OPTIONS"};
    const struct liero_settings *s = &g->settings;
    char numbers[4][8];
    const char *values[12];
    int i;
    number_text(numbers[0], s->lives, 0);
    number_text(numbers[1], s->loading_times, 1);
    number_text(numbers[2], s->max_bonuses, 0);
    number_text(numbers[3], s->blood, 1);
    values[0] = "Kill'em All";
    values[1] = numbers[0];
    values[2] = numbers[1];
    values[3] = numbers[2];
    values[4] = on_off(s->names_on_bonuses);
    values[5] = on_off(s->map);
    values[6] = numbers[3];
    values[7] = "Random";
    values[8] = on_off(s->regenerate_level);
    values[9] = on_off(s->shadows);
    values[10] = on_off(s->screen_sync);
    values[11] = on_off(s->load_change);
    for (i = 0; i < 15; i++)
        draw_text(g, g->screen, labels[i], 180, 21 + 8 * i, COLOUR_PANEL);
    for (i = 0; i < 12; i++) /* the values stand round a centre, 279 */
        draw_text(g, g->screen, values[i], 279 - (text_width(g, values[i]) + 1) / 2, 21 + 8 * i, COLOUR_PANEL);
}

/* A black rectangle, both corners included. */
static void fill(unsigned char *screen, int x0, int y0, int x1, int y1)
{
    int x, y;
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 >= SCREEN_W)
        x1 = SCREEN_W - 1;
    if (y1 >= LIERO_HEIGHT)
        y1 = LIERO_HEIGHT - 1;
    for (y = y0; y <= y1; y++)
        for (x = x0; x <= x1; x++)
            screen[y * SCREEN_W + x] = 0;
}

/* Puts back the level's cell under a pixel of the left viewport (a pixel that was filled black). */
static void restore_cell(struct liero_game *g, unsigned char *s, int x, int y)
{
    if (x >= 0 && x < VIEW_SIZE && y >= 0 && y < VIEW_SIZE)
        s[y * SCREEN_W + x] = g->level[(y + g->view[0][1]) * LIERO_LEVEL_W + x + g->view[0][0]];
}

/* The three items of the menu over the left viewport, the one at `row` selected: on a black bar, corners cut, in the
   selected colour and with no shadow; the others in their own colours (the table of the data segment at 0x20a: a colour
   before each name) with a black shadow. A bar is the text's width and 3 more, 7 high, from (53, y - 1). */
static void draw_items(struct liero_game *g, unsigned char *s, int row)
{
    static const char *const names[LIERO_MENU_ITEMS] = {"NEW GAME", "OPTIONS", "QUIT TO OS"};
    static const int colours[LIERO_MENU_ITEMS] = {COLOUR_NEW, COLOUR_OPTIONS, COLOUR_QUIT};
    int i;
    for (i = 0; i < LIERO_MENU_ITEMS; i++) {
        int y = 21 + 8 * i;
        if (i == row) {
            int x1 = 55 + text_width(g, names[i]);
            fill(s, 53, y - 1, x1, y + 5);
            restore_cell(g, s, 53, y - 1);
            restore_cell(g, s, 53, y + 5);
            restore_cell(g, s, x1, y - 1);
            restore_cell(g, s, x1, y + 5);
            draw_plain(g, s, names[i], 55, y, COLOUR_SELECTED);
        } else {
            draw_text(g, s, names[i], 55, y, colours[i]);
        }
    }
}

/* The items again, over the viewport as the menu first drew it. */
void liero_draw_menu_items(struct liero_game *g, unsigned char pixels[LIERO_PIXELS], int row)
{
    int x, y;
    for (y = 20; y < 44; y++)
        for (x = 53; x < 101; x++)
            restore_cell(g, pixels, x, y);
    draw_items(g, pixels, row);
}

static void draw_texts(struct liero_game *g)
{
    char current[40];
    int i = 0, n;
    draw_items(g, g->screen, 0);
    memcpy(current, "Current Options: ", 17);
    i = 17;
    for (n = 0; g->settings.options_name[n] && n < 8; n++)
        current[i++] = (char)g->settings.options_name[n];
    current[i] = 0;
    draw_text(g, g->screen, current, 35, 65, COLOUR_CURRENT);
    draw_text(g, g->screen, "S - Save Options", 35, 73, COLOUR_SAVE);
    draw_text(g, g->screen, "L - Load Options", 35, 80, COLOUR_SAVE);
}

/* The palette once the menu has faded in: the game's own, with the worms' colours made over it. */
static void make_palette(struct liero_game *g)
{
    unsigned char first[LIERO_PALETTE];
    int worm;
    memcpy(first, g->vga.dac, LIERO_PALETTE);
    memcpy(g->vga.dac, g->ds + LIERO_DS_PALETTE, LIERO_PALETTE);
    for (worm = 0; worm < LIERO_WORMS; worm++)
        liero_set_worm_colours(g, worm);
    memcpy(g->palette, g->vga.dac, LIERO_PALETTE);
    memcpy(g->vga.dac, first, LIERO_PALETTE);
}

/* The menu's picture a step before its texts, and the picture the weapon screen starts from: the two viewports of the level
   (rows 0..157), then the menu's status area as it is. The menu's viewports are shaken (see liero_level.c), the weapon
   screen's are not: the game has set them back by then. */
static void base_picture(struct liero_game *g, unsigned char *s, int shaken)
{
    int x, y;
    memcpy(s, g->screen, LIERO_PIXELS);
    for (y = 0; y < VIEW_SIZE; y++)
        for (x = 0; x < SCREEN_W; x++) {
            if (x == 158 || x == 159 || x >= 318) {
                s[y * SCREEN_W + x] = 0;
            } else {
                int worm = x < 158 ? 0 : 1;
                int vx = shaken ? g->view[worm][0] : 0, vy = shaken ? g->view[worm][1] : 0;
                s[y * SCREEN_W + x] = g->level[(y + vy) * LIERO_LEVEL_W + (x - 160 * worm) + vx];
            }
        }
}

/* The original's black bar behind a text: `width` is the text's, the bar is 3 wider, 7 high, its four corners cut (the
   picture under them stays). */
static void bar(const struct liero_game *g, unsigned char *s, int x, int y, int width)
{
    int x1 = x + width + 2, y1 = y + 6, i;
    int corner[4][2];
    corner[0][0] = x, corner[0][1] = y;
    corner[1][0] = x1, corner[1][1] = y;
    corner[2][0] = x, corner[2][1] = y1;
    corner[3][0] = x1, corner[3][1] = y1;
    fill(s, x, y, x1, y1);
    for (i = 0; i < 4; i++)
        if (corner[i][0] >= 0 && corner[i][0] < SCREEN_W && corner[i][1] >= 0 && corner[i][1] < LIERO_HEIGHT)
            s[corner[i][1] * SCREEN_W + corner[i][0]] = g->weapons_base[corner[i][1] * SCREEN_W + corner[i][0]];
}

/* The two viewports on the level, on a black screen. */
void liero_draw_views(const struct liero_game *g, unsigned char pixels[LIERO_PIXELS])
{
    int x, y, worm;
    memset(pixels, 0, LIERO_PIXELS);
    for (worm = 0; worm < LIERO_WORMS; worm++)
        for (y = 0; y < VIEW_SIZE; y++)
            for (x = 0; x < VIEW_SIZE; x++)
                pixels[y * SCREEN_W + 160 * worm + x] =
                    g->level[(y + g->view[worm][1]) * LIERO_LEVEL_W + x + g->view[worm][0]];
}

void liero_draw_menu(struct liero_game *g)
{
    int i, j;
    liero_draw_views(g, g->screen);
    draw_panel(g);
    draw_texts(g);
    fill(g->screen, 0, 151, 159, 157); /* the version, on a black bar over the left viewport's last rows */
    draw_plain(g, g->screen, "Liero v1.33 (c) Mets\204nEl\204imet 1998,1999", 2, 152, COLOUR_VERSION);
    for (i = 0; i < 2; i++) { /* each worm's score, under its viewport */
        draw_text(g, g->screen, "Kills: 0", 218 * i, 171, COLOUR_KILLS);
        draw_text(g, g->screen, "Lives: 0", 218 * i, 178, COLOUR_LIVES);
    }
    for (j = 0; j < 35; j++) /* the map: every tenth cell of every tenth row of the level */
        for (i = 0; i < 51; i++)
            g->screen[(162 + j) * SCREEN_W + 134 + i] = g->level[(5 + 10 * j) * LIERO_LEVEL_W + 5 + 10 * i];
    make_palette(g);
    /* Ahead of NEW GAME: the weapon screen's picture without its lists is the viewports as they are in the game. */
    base_picture(g, g->views_base, 1);
    base_picture(g, g->weapons_base, 0);
}

/* ---- the game's first screen ---- */

/* The first screen of the game (the one after the weapon selection): the two viewports on the level as they were on
   the weapon screen (nothing of the worms is drawn yet: they come once the loading bar is full), and under them the
   status area as the menu had it (each worm's kills, lives, and the level's map in the middle), with the lives the game
   starts with and, over a line each, a worm's health, 100 cells wide, in the colour 255 (the loading bar over it:
   liero_draw_loading). */
void liero_draw_game(struct liero_game *g, unsigned char pixels[LIERO_PIXELS])
{
    char lives[16] = "Lives: ";
    int worm, x;
    memcpy(pixels, g->weapons_base, LIERO_PIXELS);
    memcpy(pixels + VIEW_SIZE * SCREEN_W, g->screen + VIEW_SIZE * SCREEN_W, LIERO_PIXELS - VIEW_SIZE * SCREEN_W);
    number_text(lives + 7, g->settings.lives, 0);
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        fill(pixels, 218 * worm, 178, 218 * worm + 59, 184); /* "Lives: 0" of the menu */
        draw_text(g, pixels, lives, 218 * worm, 178, COLOUR_LIVES);
        for (x = 0; x < 100; x++) {
            pixels[166 * SCREEN_W + 218 * worm + x] = COLOUR_HEALTH;
            pixels[167 * SCREEN_W + 218 * worm + x] = COLOUR_HEALTH;
        }
    }
}

/* 0x7d20..0x7dbc: the two lines under a worm's viewport, once its counts have changed. */
void liero_draw_score(const struct liero_game *g, unsigned char *pixels, int worm)
{
    const struct liero_worm *w = &g->settled.worm[worm];
    char text[16] = "Kills: ";
    fill(pixels, 218 * worm, 171, 218 * worm + 99, 185);
    number_text(text + 7, (unsigned)w->kills, 0);
    draw_text(g, pixels, text, 218 * worm, 171, COLOUR_KILLS);
    memcpy(text, "Lives: ", 7);
    number_text(text + 7, (unsigned)w->lives, 0);
    draw_text(g, pixels, text, 218 * worm, 178, COLOUR_LIVES);
}

/* The loading bar of each worm, `length` cells long, two lines high over the health: its colour goes from 234 to 244 as
   it fills, a colour a tenth. */
void liero_draw_loading(struct liero_game *g, unsigned char pixels[LIERO_PIXELS], int length)
{
    int worm, x;
    (void)g;
    for (worm = 0; worm < LIERO_WORMS; worm++)
        for (x = 0; x < 100; x++) {
            unsigned char c = x < length ? (unsigned char)(COLOUR_LOADING + length / 10) : 0;
            pixels[161 * SCREEN_W + 218 * worm + x] = c;
            pixels[162 * SCREEN_W + 218 * worm + x] = c;
        }
}

/* ---- the weapon selection screen ---- */

static unsigned ds_word(const struct liero_game *g, unsigned at)
{
    return (unsigned)(g->ds[at] | g->ds[at + 1] << 8);
}

/* A Pascal string of the data segment as a text. */
static void pascal_text(const unsigned char *p, char out[16])
{
    unsigned n = p[0];
    if (n > 14)
        n = 14;
    memcpy(out, p + 1, n);
    out[n] = 0;
}

/* One worm's list: Randomize, five weapons and DONE!, the selected line on a black bar and without a shadow, the others
   with one. Lines are 8 pixels apart from y 29; a worm that is done has no list. */
static void draw_list(struct liero_game *g, unsigned char *s, const struct liero_choice *c, int worm)
{
    int x = (int)ds_word(g, LIERO_DS_VIEW_X + 2 * worm), slot, w, sel = c->row[worm];
    char text[16];
    if (c->done[worm])
        return;
    for (slot = 1; slot <= 5; slot++) {
        unsigned place = c->place[worm][slot - 1], type = g->ds[LIERO_DS_WEAPON_TYPE + place];
        pascal_text(g->ds + LIERO_DS_WEAPON_NAMES + 14 * type, text);
        w = text_width(g, text);
        if (sel == slot)
            bar(g, s, x - 2, 28 + 8 * slot, w);
        else
            draw_plain(g, s, text, x + 1, 30 + 8 * slot, 0);
        draw_plain(g, s, text, x, 29 + 8 * slot, g->ds[LIERO_DS_TEXT_COLOURS + (sel == slot)]);
    }
    w = text_width(g, "DONE!");
    if (sel == 6)
        bar(g, s, x - 2, 76, w);
    else
        draw_plain(g, s, "DONE!", x + 1, 78, 0);
    draw_plain(g, s, "DONE!", x, 77, g->ds[LIERO_DS_TEXT_COLOURS + 2 + (sel == 6)]);
    w = text_width(g, "Randomize");
    if (sel == 0)
        bar(g, s, x - 2, 28, w);
    else
        draw_plain(g, s, "Randomize", x + 1, 30, 0);
    /* The unselected line's text starts with the colour 57 ('9') in the original: an escape in its string, which
       the reference shows (the selected line is the colour 168). */
    draw_plain(g, s, "Randomize", x, 29, sel == 0 ? 168 : 57);
}

void liero_draw_weapons(struct liero_game *g, const struct liero_choice *c, unsigned char pixels[LIERO_PIXELS], int lists)
{
    static const char title[] = "Select your weapons:";
    int worm;
    memcpy(pixels, g->weapons_base, LIERO_PIXELS);
    bar(g, pixels, 114, 2, text_width(g, title));
    draw_plain(g, pixels, title, 116, 3, 50);
    for (worm = 0; worm < LIERO_WORMS; worm++) {
        int x = (int)ds_word(g, LIERO_DS_VIEW_X + 2 * worm), w = text_width(g, (const char *)g->names[worm]);
        int half = (w + 3) / 2; /* the original's text width is 3 more than the letters' */
        bar(g, pixels, x + 29 - half, 17, w);
        draw_plain(g, pixels, (const char *)g->names[worm], x + 31 - half, 18, g->ds[0x68 + worm] + 2);
    }
    draw_plain(g, pixels, "Level: Random", 0, 162, 50);
    if (lists)
        for (worm = 0; worm < LIERO_WORMS; worm++)
            draw_list(g, pixels, c, worm);
}
