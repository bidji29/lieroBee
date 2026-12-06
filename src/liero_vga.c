/* The part of the PC's VGA that Liero relies on. Setting mode 13h (int 10h, AX = 0013h) is the BIOS's work, not
   Liero's: it clears the screen and loads the BIOS's standard 256 colours, which stay on screen wherever the program
   has not written its own. They are built here by the rule the BIOS's table follows. */

#include <string.h>

#include "liero_game.h"

void liero_vga_set_colour(struct liero_vga *vga, unsigned entry, const unsigned char rgb[3])
{
    int c;
    if (entry >= LIERO_COLOURS)
        return;
    for (c = 0; c < 3; c++)
        vga->dac[3 * entry + c] = rgb[c] & 63; /* the DAC holds six bits */
}

/* Entries 0..15: the colours of the EGA, one bit each for blue, green, red, and one that brightens all three; colour 6
   is brown instead of dark yellow. */
static void ega_colour(unsigned i, unsigned char rgb[3])
{
    int c;
    for (c = 0; c < 3; c++)
        rgb[c] = (unsigned char)(((i & (4u >> c)) ? 42 : 0) + ((i & 8) ? 21 : 0));
    if (i == 6)
        rgb[1] = 21;
}

/* One channel around a wheel of 24 hues, as a level 0..4: rising, held high, falling, held low. */
static unsigned wheel(unsigned at)
{
    at %= 24;
    if (at <= 4)
        return at;
    if (at <= 12)
        return 4;
    if (at <= 16)
        return 16 - at;
    return 0;
}

static void bios_colour(unsigned i, unsigned char rgb[3])
{
    /* entries 16..31 */
    static const unsigned char grey[16] = {0, 5, 8, 11, 14, 17, 20, 24, 28, 32, 36, 40, 45, 50, 56, 63};
    /* entries 32..247: three brightnesses, three saturations of each, five levels a channel takes */
    static const unsigned char level[9][5] = {
        {0, 16, 31, 47, 63},  {31, 39, 47, 55, 63}, {45, 49, 54, 58, 63}, /* bright */
        {0, 7, 14, 21, 28},   {14, 17, 21, 24, 28}, {20, 22, 24, 26, 28}, /* middle */
        {0, 4, 8, 12, 16},    {8, 10, 12, 14, 16},  {11, 12, 13, 15, 16}, /* dim */
    };
    if (i < 16) {
        ega_colour(i, rgb);
    } else if (i < 32) {
        rgb[0] = rgb[1] = rgb[2] = grey[i - 16];
    } else if (i < 248) {
        const unsigned char *l = level[(i - 32) / 24];
        unsigned hue = (i - 32) % 24; /* from blue, through red and green, back to blue */
        rgb[0] = l[wheel(hue)];
        rgb[1] = l[wheel(hue + 16)];
        rgb[2] = l[wheel(hue + 8)];
    } else {
        rgb[0] = rgb[1] = rgb[2] = 0;
    }
}

void liero_vga_set_mode_13h(struct liero_vga *vga, unsigned char pixels[LIERO_PIXELS])
{
    unsigned i;
    memset(pixels, 0, LIERO_PIXELS);
    for (i = 0; i < LIERO_COLOURS; i++) {
        unsigned char rgb[3];
        bios_colour(i, rgb);
        liero_vga_set_colour(vga, i, rgb);
    }
}
