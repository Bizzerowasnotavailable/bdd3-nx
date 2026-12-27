/*
nx_osk.c -- the Switch on-screen keyboard, for search and name fields.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.
*/
#include "quakedef.h"
#include <switch.h>
#include "nx_log.h"
#include "nx_osk.h"

int NX_OSK (const char *guide, const char *initial, char *out, size_t outsize)
{
	SwkbdConfig	kbd;
	char		text[128];
	Result		rc;
	size_t		i, n = 0;
	size_t		maxlen;

	if (!out || outsize < 2)
		return 0;
	maxlen = q_min (outsize - 1, sizeof (text) - 1);

	rc = swkbdCreate (&kbd, 0);
	if (R_FAILED (rc))
	{
		NX_Log ("osk: swkbdCreate failed: 0x%x", rc);
		return 0;
	}
	swkbdConfigMakePresetDefault (&kbd);
	if (guide && *guide)
		swkbdConfigSetHeaderText (&kbd, guide);
	if (initial && *initial)
		swkbdConfigSetInitialText (&kbd, initial);
	swkbdConfigSetStringLenMax (&kbd, (u32) maxlen);
	swkbdConfigSetStringLenMin (&kbd, 0);
	NX_Log ("osk: opened (%s)", guide ? guide : "");
	NX_LogSync ();
	rc = swkbdShow (&kbd, text, sizeof (text));
	swkbdClose (&kbd);
	if (R_FAILED (rc))
	{
		NX_Log ("osk: cancelled or failed: 0x%x", rc);
		return 0;
	}

	/* The engine's text and search code works on one byte per character. */
	for (i = 0; text[i] && n < outsize - 1; i++)
		if ((unsigned char) text[i] >= 32 && (unsigned char) text[i] < 127)
			out[n++] = text[i];
	out[n] = 0;
	NX_Log ("osk: text is \"%s\"", out);
	return 1;
}
