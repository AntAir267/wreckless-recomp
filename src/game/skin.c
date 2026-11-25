/*
 * skin.c - the settings overlay in Wreckless's own look (xbox_OverlaySetSkin),
 * as Double-S.T.E.A.L 2's skin.c does for that game: the OPTIONS screen's
 * background and its OPTIONS heading, its value arrows, the colours of its
 * labels (green) and values (yellow), and the game's own font, Font18.xpr,
 * for the words.
 *
 * Everything comes from the player's copy of the game at start, nothing is
 * written, and nothing of it is in this repository:
 *   data/Screen/optionUS.xpr: the layout at +0x800 (options_row.c has its
 *     format), scr_main2 (512 x 512 DXT1) at +0xE00, option_moji (512 x 512
 *     DXT5) at +0x2B900 [verified: the file's XPR header].
 *   data/Fonts/Font18.xpr: a 256 x 512 DXT5 texture at +0x1800, and at
 *     +0x28 (its size at +0x24) the XDK font's header (version 4, height 31, the texture's size,
 *     the first and last characters 0x20 and 0xFF, 224 glyphs) and then a
 *     glyph each, 24 bytes: u0 v0 u1 v1 (floats, of the texture), offset,
 *     width, advance (shorts) [verified: the file; the game's CXBFont draws
 *     with it, pc_page.c].
 * Each is checked by an FNV-1a of its bytes (the US disc's); what does not
 * match is left out, and without the OPTIONS art there is no skin (the
 * overlay keeps its own look). The A / B prompts are drawn by the game's
 * code from art not in this screen, so the overlay's own prompts stay.
 */
#include "skin.h"
#include "options_row.h"                /* wr_dxt_to_rgba */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(XBOXRECOMP_HAVE_OVERLAY)
#include "xbox_settings.h"
#endif

#if defined(XBOX_OVERLAY_HAS_SKIN)

#define OPT_BG_AT      0xE00u           /* optionUS.xpr: scr_main2's blocks */
#define OPT_MOJI_AT    0x2B900u         /* option_moji's */
#define OPT_BG_HASH    0x88448ac926582f03ull
#define OPT_MOJI_HASH  0xb3bfb87b528090d0ull
#define FONT_TEX_AT    0x1800u
#define FONT_HDR_AT    0x28u
#define FONT_HDR_SIZE  0x151Cu
#define FONT_TEX_HASH  0xadf66381deec6075ull
#define FONT_HDR_HASH  0xaa4e43b7123cbb11ull
#define FONT_W         256
#define FONT_H         512
#define FONT_GLYPHS    224

static uint8_t *read_file(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *d = NULL;
    long len;

    if (!f)
        return NULL;
    if (fseek(f, 0, SEEK_END) == 0 && (len = ftell(f)) > 0 && len < (16L << 20) && fseek(f, 0, SEEK_SET) == 0
        && (d = malloc((size_t)len)) && fread(d, 1, (size_t)len, f) != (size_t)len) {
        free(d);
        d = NULL;
    }
    if (d)
        *n = (size_t)len;
    fclose(f);
    return d;
}

static uint64_t fnv(const uint8_t *p, size_t n)
{
    uint64_t h = 0xcbf29ce484222325ull;

    while (n--) {
        h ^= *p++;
        h *= 0x100000001b3ull;
    }
    return h;
}

typedef struct { uint8_t *rgba; int w, h; } pic;

/* [x0, x1) x [y0, y1) of a 512-wide picture, cut to what is drawn in it
 * (alpha), and where that is in the cell (*ox, *oy). */
static pic crop_drawn(const uint8_t *img, int x0, int y0, int x1, int y1, int *ox, int *oy)
{
    pic p = { NULL, 0, 0 };
    int x, y, a0 = x1, b0 = y1, a1 = x0, b1 = y0;

    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            if (img[((size_t)y * 512 + x) * 4 + 3]) {
                if (x < a0) a0 = x;
                if (x >= a1) a1 = x + 1;
                if (y < b0) b0 = y;
                if (y >= b1) b1 = y + 1;
            }
    if (a1 <= a0)
        return p;
    *ox = a0 - x0;
    *oy = b0 - y0;
    p.w = a1 - a0;
    p.h = b1 - b0;
    p.rgba = malloc((size_t)p.w * p.h * 4);
    if (p.rgba)
        for (y = b0; y < b1; y++)
            memcpy(p.rgba + (size_t)(y - b0) * p.w * 4, img + ((size_t)y * 512 + a0) * 4, (size_t)p.w * 4);
    return p;
}

/* The 512 x 512 background stretched to the 640 x 480 page, as the game
 * draws it (the layout's first picture), bilinear. */
static pic page_bg(const uint8_t *img)
{
    pic p = { malloc(640 * 480 * 4), 640, 480 };
    int x, y, k;

    if (!p.rgba)
        return p;
    for (y = 0; y < 480; y++)
        for (x = 0; x < 640; x++) {
            const float u = (x + 0.5f) * 512.0f / 640.0f - 0.5f, v = (y + 0.5f) * 512.0f / 480.0f - 0.5f;
            int x0 = (int)u, y0 = (int)v, x1, y1;
            float fx, fy;
            if (x0 < 0) x0 = 0;
            if (y0 < 0) y0 = 0;
            x1 = x0 < 511 ? x0 + 1 : 511;
            y1 = y0 < 511 ? y0 + 1 : 511;
            fx = u - x0 < 0 ? 0 : u - x0;
            fy = v - y0 < 0 ? 0 : v - y0;
            for (k = 0; k < 4; k++) {
                const float a = img[((size_t)y0 * 512 + x0) * 4 + k] * (1 - fx) + img[((size_t)y0 * 512 + x1) * 4 + k] * fx;
                const float b = img[((size_t)y1 * 512 + x0) * 4 + k] * (1 - fx) + img[((size_t)y1 * 512 + x1) * 4 + k] * fx;
                p.rgba[((size_t)y * 640 + x) * 4 + k] = (uint8_t)(a * (1 - fy) + b * fy + 0.5f);
            }
            p.rgba[((size_t)y * 640 + x) * 4 + 3] = 255;
        }
    return p;
}

static pic rows_of(pic src, int y0, int y1)
{
    pic p = { malloc((size_t)src.w * (y1 - y0) * 4), src.w, y1 - y0 };

    if (p.rgba && src.rgba)
        memcpy(p.rgba, src.rgba + (size_t)y0 * src.w * 4, (size_t)src.w * (y1 - y0) * 4);
    return p;
}

static void set_pic(xbox_overlay_picture *d, pic p, float x, float y)
{
    d->rgba = p.rgba;
    d->w = (uint32_t)p.w;
    d->h = (uint32_t)p.h;
    d->x = x;
    d->y = y;
}

static float le_f32(const uint8_t *p)
{
    float f;
    memcpy(&f, p, 4);
    return f;
}

/* Font18.xpr's glyphs into the overlay's font: the texture's alpha is the
 * coverage, a glyph's box is its rectangle there. */
static int game_font(const char *game_dir)
{
    char path[1200];
    size_t n = 0;
    uint8_t *f, *rgba = NULL, *cov = NULL;
    const uint8_t *h;
    xbox_overlay_atlas_glyph gl[FONT_GLYPHS];
    uint32_t i, ng = 0, cell = 0;
    int ok = 0;

    snprintf(path, sizeof path, "%s/data/Fonts/Font18.xpr", game_dir);
    f = read_file(path, &n);
    if (!f || n < FONT_TEX_AT + FONT_W * FONT_H || fnv(f + FONT_HDR_AT, FONT_HDR_SIZE) != FONT_HDR_HASH
        || fnv(f + FONT_TEX_AT, FONT_W * FONT_H) != FONT_TEX_HASH
        || !(rgba = wr_dxt_to_rgba(f + FONT_TEX_AT, FONT_W, FONT_H, 5)) || !(cov = malloc(FONT_W * FONT_H)))
        goto out;
    /* The letters are white with a dark edge and dark counters (the holes of
     * R, A, B), all under alpha: the white is the letter, the overlay draws
     * its own edge. */
    for (i = 0; i < FONT_W * FONT_H; i++)
        cov[i] = (uint8_t)(rgba[i * 4 + 3] * rgba[i * 4] / 255);
    h = f + FONT_HDR_AT + 28;           /* the glyphs, after the header */
    for (i = 0; i < FONT_GLYPHS; i++, h += 24) {
        const float u0 = le_f32(h), v0 = le_f32(h + 4), u1 = le_f32(h + 8), v1 = le_f32(h + 12);
        const int16_t off = (int16_t)(h[16] | h[17] << 8), wid = (int16_t)(h[18] | h[19] << 8),
                      adv = (int16_t)(h[20] | h[21] << 8);
        const int x = (int)(u0 * FONT_W + 0.5f), y = (int)(v0 * FONT_H + 0.5f);
        const int w = (int)(u1 * FONT_W + 0.5f) - x, ht = (int)(v1 * FONT_H + 0.5f) - y;
        if (x < 0 || y < 0 || w < 0 || ht <= 0 || x + w > FONT_W || y + ht > FONT_H || adv < 0)
            continue;
        (void)wid;
        gl[ng].code = 0x20 + i;
        gl[ng].x = (uint16_t)x;
        gl[ng].y = (uint16_t)y;
        gl[ng].w = (uint16_t)w;
        gl[ng].h = (uint16_t)ht;
        gl[ng].xo = off;
        gl[ng].yo = 0;
        gl[ng].adv = (uint16_t)adv;
        if ((uint32_t)ht > cell)
            cell = (uint32_t)ht;
        ng++;
    }
    /* Every glyph's box is the whole 32-texel line, the letters well inside
     * it, and the overlay sizes text by the cell: so the boxes are cut to the
     * band ASCII's letters use (the cap's top to the descenders' foot), which
     * becomes the cell, and the letters come out the overlay's size. */
    {
        int top = 999, bot = -1, x, y;
        uint32_t g;
        for (g = 0; g < ng; g++) {
            if (gl[g].code < 0x21 || gl[g].code > 0x7E)
                continue;
            for (y = 0; y < gl[g].h; y++)
                for (x = 0; x < gl[g].w; x++)
                    if (cov[(size_t)(gl[g].y + y) * FONT_W + gl[g].x + x] > 32) {
                        if (y < top) top = y;
                        if (y > bot) bot = y;
                    }
        }
        if (bot > top && (uint32_t)(bot + 1) <= cell) {
            for (g = 0; g < ng; g++) {
                gl[g].y = (uint16_t)(gl[g].y + top);
                gl[g].h = (uint16_t)(gl[g].h > (uint16_t)(bot + 1) ? bot + 1 - top : (gl[g].h > top ? gl[g].h - top : 0));
            }
            cell = (uint32_t)(bot + 1 - top);
        }
    }
    if (ng >= 90) {
        xbox_OverlaySetGameFontAtlas(cov, FONT_W, FONT_H, cell, gl, ng);
        ok = 1;
    }
out:
    if (!ok)
        fprintf(stderr, "[WR] the overlay keeps its own font (%s)\n", path);
    free(cov);
    free(rgba);
    free(f);
    return ok;
}

void wr_skin_init(const char *game_dir)
{
    char path[1200];
    size_t n = 0;
    uint8_t *opt, *bg = NULL, *moji = NULL;
    xbox_overlay_skin k;
    pic pics[6];
    int np = 0, i, font = 0, ox = 0, oy = 0;

    snprintf(path, sizeof path, "%s/data/Screen/optionUS.xpr", game_dir);
    opt = read_file(path, &n);
    if (!opt || n < OPT_MOJI_AT + 512 * 512 || fnv(opt + OPT_BG_AT, 512 * 512 / 2) != OPT_BG_HASH
        || fnv(opt + OPT_MOJI_AT, 512 * 512) != OPT_MOJI_HASH
        || !(bg = wr_dxt_to_rgba(opt + OPT_BG_AT, 512, 512, 1)) || !(moji = wr_dxt_to_rgba(opt + OPT_MOJI_AT, 512, 512, 5))) {
        fprintf(stderr, "[WR] the overlay keeps its own look: %s is not the US disc's\n", path);
        goto out;
    }

    memset(&k, 0, sizeof k);
    k.page = (xbox_overlay_rgb){ 22, 48, 92 };         /* the background's blue */
    k.text = (xbox_overlay_rgb){ 96, 232, 72 };        /* the labels' green */
    k.text_hi = (xbox_overlay_rgb){ 255, 236, 120 };   /* the selected row, towards the values' */
    k.text_dim = (xbox_overlay_rgb){ 70, 120, 96 };
    k.hint = (xbox_overlay_rgb){ 255, 200, 40 };       /* the values' yellow */
    k.attn = (xbox_overlay_rgb){ 255, 72, 40 };        /* the heading's red */
    k.outline = (xbox_overlay_rgb){ 0, 0, 0 };
    k.outline_w = 0.05f;                               /* the lettering's dark edge */
    k.lean = 0.0f;
    k.flash_ms = 500;                                  /* the selected value pulses, as on the page */

    /* The layout's pictures [verified: work/skin/explore.py]: 0 the
     * background, the whole page; 1 OPTIONS, centred at (320, 45), 512 x 64,
     * from (0, 192); 10 and 11 the value arrows, (0, 32) and (32, 32), 32 x 32. */
    pics[np] = page_bg(bg);
    set_pic(&k.header, pics[np++], 0, 0);
    pics[np] = rows_of(pics[0], 368, 480);
    set_pic(&k.footer, pics[np++], 0, 368);
    pics[np] = crop_drawn(moji, 0, 192, 512, 256, &ox, &oy);
    set_pic(&k.title, pics[np++], 64.0f + ox, 13.0f + oy);
    pics[np] = crop_drawn(moji, 0, 32, 32, 64, &ox, &oy);
    set_pic(&k.arrow_left, pics[np++], 0, 0);
    pics[np] = crop_drawn(moji, 32, 32, 64, 64, &ox, &oy);
    set_pic(&k.arrow_right, pics[np++], 0, 0);
    k.tabs_y = 96.0f;
    k.rows_y = 112.0f;
    k.row_pitch = 28.0f;
    k.hint_y = 382.0f;                                 /* above the background's own A OK! / B BACK */
    k.prompts_x = 60.0f;
    k.prompts_y = 444.0f;
    k.prompts_gap = 40.0f;

    font = game_font(game_dir);
    xbox_OverlaySetSkin(&k);
    printf("[WR] the overlay in the game's look (%s)\n", font ? "its font too" : "the overlay's own font");
    for (i = 0; i < np; i++)
        free(pics[i].rgba);
out:
    free(moji);
    free(bg);
    free(opt);
}

#else

void wr_skin_init(const char *game_dir) { (void)game_dir; }

#endif
