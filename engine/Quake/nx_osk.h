/*
nx_osk.h -- the Switch on-screen keyboard

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.
*/
#ifndef NX_OSK_H
#define NX_OSK_H

#include <stddef.h>

/* Shows the software keyboard with `guide` as its title and `initial` as the
 * starting text. On OK, copies up to outsize - 1 plain ASCII characters of the
 * text into `out` and returns 1. Returns 0 after Cancel or an error. */
int NX_OSK (const char *guide, const char *initial, char *out, size_t outsize);

#endif
