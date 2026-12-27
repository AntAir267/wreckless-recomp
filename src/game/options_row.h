#ifndef WR_OPTIONS_ROW_H
#define WR_OPTIONS_ROW_H

#include <stdint.h>

/* The row's item (the cursor's index in the screen's layout: the rows'
 * own are 10 per row, EXIT 60) and its row in the screen's code (the rows
 * are 0 to 5 and EXIT 6; recomp_hooks.c, sub_000DDDC0). */
#define WR_OPTIONS_PC_ITEM 70
#define WR_OPTIONS_PC_ROW  7

/* The PC SETTINGS page (pc_page.c): elements of the same layout, off the
 * screen (x + WR_PC_AWAY) until the page is open, when the OPTIONS rows go
 * there instead. Places 0-8 a setting each (a label, its value and the value's
 * two arrows; pc_page.c scrolls a longer list through them), 9 MORE SETTINGS,
 * 10 QUIT GAME, 11 EXIT. Items 100 + 10 x place. */
#define WR_PC_AWAY        4096.0f
#define WR_PC_SETTINGS    9
#define WR_PC_ROW_MORE    9
#define WR_PC_ROW_QUIT    10
#define WR_PC_ROW_EXIT    11
#define WR_PC_ROWS        12
#define WR_PC_ITEM(r)     (100 + 10 * (r))
#define WR_PG_Y0          108                 /* row 0's y, then a row every WR_PG_DY */
#define WR_PG_DY          21
#define WR_PG_LX          130                 /* the labels' x, as OPTIONS' */
#define WR_PG_VX          345                 /* the values'; their arrows 20 before, WR_PG_ARROW after */
#define WR_PG_ARROW       130                 /* clear of "1920x1440" */
#define WR_E_OPT_FIRST    2                   /* the OPTIONS rows to PcSetting */
#define WR_E_OPT_LAST     24
#define WR_E_PC_FIRST     25
#define WR_E_PC_LABEL(r)  (WR_E_PC_FIRST + 4 * (r))       /* r 0-8 */
#define WR_E_PC_VALUE(r)  (WR_E_PC_FIRST + 4 * (r) + 1)
#define WR_E_PC_MORE      (WR_E_PC_FIRST + 4 * WR_PC_SETTINGS)
#define WR_E_PC_QUIT      (WR_E_PC_MORE + 1)
#define WR_E_PC_EXIT      (WR_E_PC_MORE + 2)
#define WR_E_COUNT        (WR_E_PC_EXIT + 1)

/* The layout at L (sub_000A68A0's argument, not yet relocated): for the
 * OPTIONS screen's, the address of a copy with the PC SETTINGS row added,
 * and its label drawn; else 0 and nothing changed. */
uint32_t wr_options_row_patch(uint32_t L);

/* A DXT1 or DXT5 texture (dxt 1 or 5), w x h, as RGBA bytes (malloc). */
uint8_t *wr_dxt_to_rgba(const uint8_t *src, int w, int h, int dxt);

/* An RGBA picture w x h into a 512-wide DXT5 texture at (x, y), all multiples of 4. */
void wr_dxt5_put(const uint8_t *rgba, int w, int h, uint8_t *tex, int x, int y);

/* 1 while the screen last loaded has the row. */
int wr_options_row_on(void);

#endif
