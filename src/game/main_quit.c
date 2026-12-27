/*
 * main_quit.c - QUIT, a seventh entry of the game's main menu, last, under
 * EXIT (which goes back to the title screen). A on it asks once more
 * (LEAVE GAME becomes PRESS A AGAIN), a second A ends the game as QUIT GAME
 * on the PC SETTINGS page does; moving off it or B takes the question back.
 *
 * The menu is data\Screen\mainmenuUS.xpr, laid out as options_row.c
 * describes: 3 textures (scr_moji.tga, 512x512 DXT5 at +0x700, the words),
 * 20 pictures, two pages: MainMenu (21 elements) and the EXIT question.
 * An entry is a selectable word (Exit_ON: item 5), a bar shown while it is
 * selected (Exit_Ryouiki, its parent the word) and a small label (Exit_mode).
 * The cursor (sub_000A6FC0) goes by element: up and down are s16 steps at
 * +0x16 and +0x18 of the word's record, 0 none. A gives the word's item to
 * the front end's state 2 (0x000DEB0F), whose switch knows 0 to 5; item 6 is
 * taken before it, in wr_main_quit_input [verified: decompile, layout dump].
 *
 * A copy of the layout is relocated instead of the original
 * (recomp_hooks.c, sub_000A68A0): the six entries 43 lines apart along the
 * same slant, not 50, and QUIT the seventh, so it ends where EXIT did, clear
 * of the A and B line. The copy and the new words go into the lowest 48 rows
 * of scr_moji.tga, which are empty.
 *
 * The words are made from the player's own copy of the game when the menu
 * loads (nothing of it is in this repository): Q from the O of OPTIONS with a
 * tail drawn on, U from DIFFICULTY (green there; only its shape is taken),
 * I from OPTIONS, T from EXIT, filled with OPTIONS' yellow row by row,
 * outlined and shadowed as the sheet's words are. The small labels' letters
 * are cut from the sheet's small labels.
 */
#include "main_quit.h"
#include "options_row.h"
#include "pc_page.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "recomp_types.h"

#define LOGP "[WR] "
#define GP(a) ((uint8_t *)XBOX_PTR(a))

static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, GP(a), 4); return v; }
static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, GP(a), 2); return v; }
static void wr32(uint32_t a, uint32_t v) { memcpy(GP(a), &v, 4); }
static void wr16(uint32_t a, uint32_t v) { uint16_t w = (uint16_t)v; memcpy(GP(a), &w, 2); }

#define L_SIZE    0x700u              /* the layout's bytes; scr_moji.tga follows */
#define TEX_W     512
#define N_PIC     20
#define N_ELEM    21
#define E_FIRST   3                   /* Mission_ON; Exit_ON is 8 */
#define E_BAR     9                   /* Mission_Ryouiki; Exit_Ryouiki 14 */
#define E_LABEL   15                  /* Mission_mode; Exit_mode 20 */
#define N_ROW     6
#define E_QUIT    21                  /* added: the word, its bar, its two labels */
#define E_QBAR    22
#define E_QLABEL  23
#define E_QAGAIN  24
#define N_ALL     25
#define ITEM_QUIT 6
#define ROW_DY    43
#define AWAY      4096
#define COPY_Y    504                 /* the layout's copy: rows 504-511, 4 KB */
#define COPY_ROOM (8 / 4 * (TEX_W / 4) * 16)
#define ART_Y     464
#define QUIT_W    72
#define QUIT_H    36
#define LEAVE_X   80
#define LEAVE_W   112
#define AGAIN_X   200
#define AGAIN_W   136
#define SMALL_H   16

typedef struct { uint8_t r, g, b, a; } px;

/* ── the words ─────────────────────────────────────────────────────── */

static const px *s_src;
static px at(int x, int y) { return s_src[(size_t)y * TEX_W + x]; }
static float lum(px p) { int m = p.r > p.g ? p.r : p.g; if (p.b > m) m = p.b; return p.a ? (float)m : 0; }
static float clamp1(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

/* A letter's fill, 0 to 1, into c (QUIT_W wide) at cx: 32 rows from y, columns
 * x0 to x1, measured against a full column (ref) of the same word. The
 * outline's edge colour is 90 of 255. */
static void letter(float *c, int cx, int y, int x0, int x1, int ref)
{
    int r, x;
    for (r = 0; r < 32; r++) {
        float full = lum(at(ref, y + r));
        if (full < 120)
            full = 255;
        for (x = x0; x <= x1; x++) {
            float v = clamp1((lum(at(x, y + r)) / full - 0.34f) / 0.66f), *d = &c[(r + 1) * QUIT_W + cx + x - x0];
            if (v > *d)
                *d = v;
        }
    }
}

static float grown(const float *c, int x, int y, int by)
{
    float m = 0;
    int i, j;
    for (j = y - by; j <= y + by; j++)
        for (i = x - by; i <= x + by; i++)
            if (i >= 0 && i < QUIT_W && j >= 0 && j < QUIT_H && c[j * QUIT_W + i] > m)
                m = c[j * QUIT_W + i];
    return m;
}

static void draw_quit(px *out)
{
    static float c[QUIT_W * QUIT_H];
    int x, y;

    memset(c, 0, sizeof c);
    letter(c, 3, 58, 314, 327, 362);                    /* O of OPTIONS */
    for (y = 22; y < 33; y++) {                         /* the Q's tail: a slanted bar out of the bowl */
        float a = 7.5f + (float)(y - 22) * 0.62f, e = y < 32 ? 1.0f : 0.5f;
        for (x = 0; x < 17; x++) {
            float l = (float)x - a + 0.5f, r = a + 5.0f - (float)x + 0.5f, v = e * clamp1(l < r ? l : r);
            if (v > c[(y + 1) * QUIT_W + 3 + x])
                c[(y + 1) * QUIT_W + 3 + x] = v;
        }
    }
    letter(c, 21, 176, 345, 360, 281);                  /* U of DIFFICULTY */
    letter(c, 39, 58, 360, 365, 362);                   /* I of OPTIONS */
    letter(c, 47, 92, 102, 117, 68);                    /* T of EXIT */
    for (y = 0; y < QUIT_H; y++)
        for (x = 0; x < QUIT_W; x++) {
            int k = y - 1 < 1 ? 1 : y - 1 > 28 ? 28 : y - 1;
            px yel = at(362, 59 + k), *d = &out[y * QUIT_W + x];
            float f = c[y * QUIT_W + x], o = grown(c, x, y, 1), o2 = grown(c, x, y, 2) * 0.47f, a;
            if (o2 > o)
                o = o2;
            a = f + (1 - f) * o;
            a += (1 - a) * grown(c, x - 3, y - 3, 1) * 0.75f;
            f = a > 0 ? f / a : 0;                      /* straight alpha over black */
            d->r = (uint8_t)((float)yel.r * f + 0.5f);
            d->g = (uint8_t)((float)yel.g * f + 0.5f);
            d->b = (uint8_t)((float)yel.b * f + 0.5f);
            d->a = (uint8_t)(a * 255 + 0.5f);
        }
}

/* The small labels' letters: 14 rows from y, columns x0 to x1; `edge` columns
 * of their outline kept each side. */
typedef struct { short y, x0, x1, edge; } small;
static const small k_leave[] = {
    { 8, 373, 380, 1 }, { 8, 383, 390, 1 }, { 93, 372, 401, 1 },                         /* L E (TITLE) AVE (SAVE) */
    { 0, 0, 0, 0 }, { 93, 256, 266, 1 }, { 93, 268, 290, 1 }, { 93, 293, 301, 1 } };     /* G AM E (GAME) */
static const small k_again[] = {
    { 107, 144, 152, 1 }, { 107, 123, 132, 1 }, { 107, 134, 141, 1 },                    /* P R E (REPLAY) */
    { 107, 303, 311, 1 }, { 107, 303, 311, 1 }, { 0, 0, 0, 0 },                          /* S S (OPTIONS) */
    { 140, 418, 428, 0 }, { 0, 0, 0, 0 }, { 140, 418, 428, 0 },                          /* A, A (CAR) */
    { 93, 256, 266, 1 }, { 140, 418, 428, 0 }, { 93, 164, 166, 1 }, { 93, 181, 190, 1 } };   /* G, A, I N (MISSION) */

static void draw_small(px *out, int w, const small *g, int n)
{
    int i, x, y, cx = 2;
    for (i = 0; i < n; i++, g++) {
        if (!g->y) {
            cx += 4;
            continue;
        }
        for (y = 0; y < 14; y++)
            for (x = g->x0 - g->edge; x <= g->x1 + 2 * g->edge; x++) {
                int tx = cx + x - g->x0, under, oa;
                px s = at(x, g->y + y), *d;
                if (!s.a || tx < 0 || tx >= w)
                    continue;
                d = &out[(y + 1) * w + tx];
                under = d->a * (255 - s.a) / 255;
                oa = s.a + under;
                d->r = (uint8_t)((s.r * s.a + d->r * under) / oa);
                d->g = (uint8_t)((s.g * s.a + d->g * under) / oa);
                d->b = (uint8_t)((s.b * s.a + d->b * under) / oa);
                d->a = (uint8_t)oa;
            }
        cx += g->x1 - g->x0 + 3;
    }
}

/* Pixels that show in the sheet's words above the title, and in the U: the
 * US menu's. */
#define SRC_WORDS 49459
#define SRC_U     809

static int draw_words(uint32_t tex)
{
    px *src = (px *)wr_dxt_to_rgba(GP(tex), TEX_W, TEX_W, 5);
    px *p = NULL;
    int ok = 0, x, y, words = 0, u = 0, used = 0;

    if (!src)
        goto out;
    s_src = src;
    for (y = 0; y < 126; y++)
        for (x = 0; x < TEX_W; x++)
            words += at(x, y).a != 0;
    for (y = 176; y < 208; y++)
        for (x = 340; x < 366; x++)
            u += at(x, y).a != 0;
    for (y = 460; y < TEX_W; y++)
        for (x = 0; x < TEX_W; x++)
            used += at(x, y).a != 0;
    if (abs(words - SRC_WORDS) > 60 || abs(u - SRC_U) > 20 || used) {
        fprintf(stderr, LOGP "mainmenuUS.xpr: its words are not the ones expected (%d, %d, %d); no QUIT entry\n",
                words, u, used);
        goto out;
    }
    p = calloc((size_t)QUIT_W * QUIT_H + (size_t)(LEAVE_W + AGAIN_W) * SMALL_H, sizeof *p);
    if (!p)
        goto out;
    draw_quit(p);
    wr_dxt5_put((uint8_t *)p, QUIT_W, QUIT_H, GP(tex), 0, ART_Y);
    draw_small(p + QUIT_W * QUIT_H, LEAVE_W, k_leave, (int)(sizeof k_leave / sizeof k_leave[0]));
    wr_dxt5_put((uint8_t *)(p + QUIT_W * QUIT_H), LEAVE_W, SMALL_H, GP(tex), LEAVE_X, ART_Y);
    draw_small(p + QUIT_W * QUIT_H + LEAVE_W * SMALL_H, AGAIN_W, k_again, (int)(sizeof k_again / sizeof k_again[0]));
    wr_dxt5_put((uint8_t *)(p + QUIT_W * QUIT_H + LEAVE_W * SMALL_H), AGAIN_W, SMALL_H, GP(tex), AGAIN_X, ART_Y);
    ok = 1;
out:
    s_src = NULL;
    free(src);
    free(p);
    return ok;
}

/* ── the layout ────────────────────────────────────────────────────── */

static int layout_is_main(uint32_t L, uint32_t *page)
{
    uint32_t pool, P, E;

    if (rd32(L) != 3 || rd32(L + 8) != N_PIC || rd32(L + 0x10) || rd32(L + 0x18) || rd32(L + 0x20) != 2
            || rd32(L + 0x24) >= L_SIZE || rd32(L + 0x28) >= L_SIZE || rd32(L + rd32(L + 0x24)) >= L_SIZE)
        return 0;
    pool = L + rd32(L + 0x28);
    P = L + rd32(L + rd32(L + 0x24));
    if (rd32(P) >= 0x200 || strcmp((const char *)GP(pool + rd32(P)), "MainMenu") || rd32(P + 4) != N_ELEM
            || rd32(P + 8) >= L_SIZE || rd32(P + 0xC))
        return 0;
    E = P + rd32(P + 8) + 32 * (E_FIRST + N_ROW - 1);
    if (rd32(E) >= 0x200 || strcmp((const char *)GP(pool + rd32(E)), "Exit_ON") || rd16(E + 0x14) != N_ROW - 1)
        return 0;
    *page = P;
    return 1;
}

static void place(uint32_t e, int x, int y)
{
    wr16(e + 10, (uint32_t)x);
    wr16(e + 12, (uint32_t)y);
}

static void picture(uint32_t p, int x, int w, int h)
{
    wr32(p + 0, 0);                                     /* scr_moji.tga */
    wr32(p + 4, (uint32_t)(x * 8) | (uint32_t)(ART_Y * 8) << 16);
    wr32(p + 8, (uint32_t)((x + w) * 8) | (uint32_t)((ART_Y + h) * 8) << 16);
    wr32(p + 12, (uint32_t)w | (uint32_t)h << 16);
    wr32(p + 16, 0);
    wr32(p + 20, 1);
}

uint32_t wr_main_quit_patch(uint32_t L)
{
    static const char *const names[4] = { "Quit_ON", "Quit_Ryouiki", "Quit_mode", "Quit_again" };
    uint32_t P, D = L + L_SIZE + COPY_Y / 4 * (TEX_W / 4) * 16, pics = L_SIZE, elems = pics + (N_PIC + 3) * 24;
    uint32_t text = elems + N_ALL * 32, pool, E, x, y;
    int k;

    if (!layout_is_main(L, &P) || text + 64 > COPY_ROOM || !draw_words(L + L_SIZE))
        return 0;
    /* The original as it is, then longer copies of its pictures and of the
     * page's elements, and the new names. */
    memcpy(GP(D), GP(L), L_SIZE);
    memcpy(GP(D + pics), GP(L + rd32(L + 0xC)), N_PIC * 24);
    picture(D + pics + N_PIC * 24, 0, QUIT_W, QUIT_H);
    picture(D + pics + (N_PIC + 1) * 24, LEAVE_X, LEAVE_W, SMALL_H);
    picture(D + pics + (N_PIC + 2) * 24, AGAIN_X, AGAIN_W, SMALL_H);
    E = D + elems;
    memcpy(GP(E), GP(P + rd32(P + 8)), N_ELEM * 32);
    /* The six entries closer, each still on the slant (30 across for 50 down). */
    x = rd16(E + 32 * E_FIRST + 10);
    y = rd16(E + 32 * E_FIRST + 12);
    for (k = 0; k < N_ROW; k++) {
        uint32_t w = E + 32 * (uint32_t)(E_FIRST + k), b = E + 32 * (uint32_t)(E_BAR + k), t = E + 32 * (uint32_t)(E_LABEL + k);
        int dx = (int)x - k * ROW_DY * 3 / 5 - rd16(w + 10), dy = (int)y + k * ROW_DY - rd16(w + 12);
        place(w, rd16(w + 10) + dx, rd16(w + 12) + dy);
        place(b, rd16(b + 10), rd16(b + 12) + dy);
        place(t, rd16(t + 10) + dx, rd16(t + 12) + dy);
    }
    x -= N_ROW * ROW_DY * 3 / 5;
    y += N_ROW * ROW_DY;
    memcpy(GP(E + 32 * E_QUIT), GP(E + 32 * (E_FIRST + N_ROW - 1)), 32);
    memcpy(GP(E + 32 * E_QBAR), GP(E + 32 * (E_BAR + N_ROW - 1)), 32);
    memcpy(GP(E + 32 * E_QLABEL), GP(E + 32 * (E_LABEL + N_ROW - 1)), 32);
    memcpy(GP(E + 32 * E_QAGAIN), GP(E + 32 * (E_LABEL + N_ROW - 1)), 32);
    wr16(E + 32 * E_QUIT + 6, N_PIC);
    wr16(E + 32 * E_QLABEL + 6, N_PIC + 1);
    wr16(E + 32 * E_QAGAIN + 6, N_PIC + 2);
    place(E + 32 * E_QUIT, (int)x, (int)y - 1);         /* its letters start a row lower than EXIT's */
    place(E + 32 * E_QBAR, 0, (int)y - 10);
    place(E + 32 * E_QLABEL, (int)x - 7 - LEAVE_W, (int)y + 18);
    place(E + 32 * E_QAGAIN, (int)x - 11 - AGAIN_W + AWAY, (int)y + 18);
    wr16(E + 32 * E_QUIT + 0x14, ITEM_QUIT);
    wr16(E + 32 * E_QBAR + 0x1E, E_QUIT);
    wr16(E + 32 * (E_FIRST + N_ROW - 1) + 0x18, E_QUIT - (E_FIRST + N_ROW - 1));         /* down from EXIT */
    wr16(E + 32 * E_QUIT + 0x16, (uint32_t)(E_FIRST + N_ROW - 1 - E_QUIT));              /* and back up */
    wr16(E + 32 * E_QUIT + 0x18, 0);
    pool = rd32(L + 0x28);
    for (k = 0; k < 4; k++) {
        wr32(E + 32 * (uint32_t)(E_QUIT + k), text - pool);
        memcpy(GP(D + text), names[k], strlen(names[k]) + 1);
        text += (uint32_t)strlen(names[k]) + 1;
    }
    wr32(D + 8, N_PIC + 3);
    wr32(D + 0xC, pics);
    P = P - L;                                          /* the page's record, in the copy */
    wr32(D + P + 4, N_ALL);
    wr32(D + P + 8, elems - P);
    {
        static int told;
        if (!told++)
            fprintf(stderr, LOGP "main menu: QUIT added (layout copy at 0x%08X)\n", D);
    }
    return D;
}

/* ── the menu ──────────────────────────────────────────────────────── */

static uint32_t s_screen;
static int s_armed;

static void ask(uint32_t objs, int on)
{
    uint32_t leave = MEM32(objs + 4u * E_QLABEL), again = MEM32(objs + 4u * E_QAGAIN);
    if (on == s_armed)
        return;
    s_armed = on;
    MEMF(leave + 0xC) = MEMF(leave + 0xC) + (on ? (float)AWAY : -(float)AWAY);
    MEMF(again + 0xC) = MEMF(again + 0xC) - (on ? (float)AWAY : -(float)AWAY);
}

void wr_main_quit_input(uint32_t fe)
{
    uint32_t scr = MEM32(fe + 0xC), ev = MEM32(0x001CD50Cu), objs, item;

    if (MEM32(fe + 0x20) != 2 || !scr || MEM32(MEM32(scr + 4) + 4) != N_ALL) {
        s_screen = 0;
        return;
    }
    if (scr != s_screen) {              /* built anew: its labels are where the layout put them */
        s_screen = scr;
        s_armed = 0;
    }
    objs = MEM32(scr + 8);
    item = MEM16(MEM32(MEM32(objs + 4u * MEM32(scr + 0x14)) + 4) + 0x14);
    if (!ev || !MEM8(fe + 0x2D))        /* +0x2D: the screen takes input (not while it fades) */
        return;
    if (item != ITEM_QUIT || (ev != 1 && ev != 2)) {
        if (s_armed && (ev == 3 || ev == 4)) {          /* B: the question only */
            MEM32(0x001CD50Cu) = 0;
            wr_menu_sound(2);
        }
        ask(objs, 0);
        return;
    }
    MEM32(0x001CD50Cu) = 0;
    wr_menu_sound(1);
    if (!s_armed)
        ask(objs, 1);
    else
        wr_quit_game("MAIN MENU > QUIT");
}
