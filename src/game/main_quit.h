#ifndef WR_MAIN_QUIT_H
#define WR_MAIN_QUIT_H

#include <stdint.h>

/* The main menu's layout at L (sub_000A68A0's argument, not yet relocated):
 * the address of a copy with QUIT added, its words drawn; else 0 and
 * nothing changed (another screen, or not the US menu). */
uint32_t wr_main_quit_patch(uint32_t L);

/* Before the front end's frame (fe): A on QUIT asks once more, then quits. */
void wr_main_quit_input(uint32_t fe);

#endif
