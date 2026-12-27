/*
Copyright (C) 1996-2001 Id Software, Inc.
Copyright (C) 2002-2005 John Fitzgibbons and others
Copyright (C) 2007-2008 Kristian Duske
Copyright (C) 2010-2014 QuakeSpasm developers
Copyright (C) 2018-2026 QuakespasmNX / Quakespasm-NX-Modern contributors

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.

*/
// sys_sdl_nx.c -- Nintendo Switch (libnx) system layer for QSS-M.
// Derived from QSS-M's sys_sdl_unix.c and Quakespasm-NX's sys_sdl_nx.c.

#include "arch_def.h"
#include "quakedef.h"
#include "nx_log.h"

#include <switch.h>
#include <sys/types.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <fcntl.h>
#include <time.h>
#include <limits.h>

#if defined(SDL_FRAMEWORK) || defined(NO_SDL_CONFIG)
#include <SDL2/SDL.h>
#else
#include "SDL.h"
#endif

qboolean		isDedicated;
cvar_t		sys_throttle = {"sys_throttle", "0.02", CVAR_ARCHIVE};

static size_t	sys_handles_max;	/* spike -- removed limit, was 32 (johnfitz -- was 10) */
static FILE		**sys_handles;
static int findhandle (void)
{
	size_t i, n;

	for (i = 1; i < sys_handles_max; i++)
	{
		if (!sys_handles[i])
			return i;
	}
	n = sys_handles_max+10;
	sys_handles = realloc(sys_handles, sizeof(*sys_handles)*n);
	if (!sys_handles)
		Sys_Error ("out of handles");
	while (sys_handles_max < n)
		sys_handles[sys_handles_max++] = NULL;
	return i;
}

qofs_t Sys_filelength (FILE *f)
{
	long		pos, end;

	pos = ftell (f);
	fseek (f, 0, SEEK_END);
	end = ftell (f);
	fseek (f, pos, SEEK_SET);

	return end;
}

qofs_t Sys_FileOpenRead (const char *path, int *hndl)
{
	FILE	*f;
	int		i;
	qofs_t retval;

	i = findhandle ();
	f = fopen(path, "rb");

	if (!f)
	{
		*hndl = -1;
		retval = -1;
	}
	else
	{
		sys_handles[i] = f;
		*hndl = i;
		retval = Sys_filelength(f);
	}

	return retval;
}

int Sys_FileOpenWrite (const char *path)
{
	FILE	*f;
	int		i;

	i = findhandle ();
	f = fopen(path, "wb");

	if (!f)
		Sys_Error ("Error opening %s: %s", path, strerror(errno));

	sys_handles[i] = f;
	return i;
}

int Sys_FileOpenStdio (FILE *file)
{
	int		i;
	i = findhandle ();
	sys_handles[i] = file;
	return i;
}

void Sys_FileClose (int handle)
{
	fclose (sys_handles[handle]);
	sys_handles[handle] = NULL;
}

void Sys_FileSeek (int handle, qofs_t position)
{
	fseek (sys_handles[handle], position, SEEK_SET);
}

int Sys_FileRead (int handle, void *dest, int count)
{
	return fread (dest, 1, count, sys_handles[handle]);
}

int Sys_FileWrite (int handle, const void *data, int count)
{
	return fwrite (data, 1, count, sys_handles[handle]);
}

int Sys_FileType (const char *path)
{
	struct stat	st;

	if (stat(path, &st) != 0)
		return FS_ENT_NONE;
	if (S_ISDIR(st.st_mode))
		return FS_ENT_DIRECTORY;
	if (S_ISREG(st.st_mode))
		return FS_ENT_FILE;

	return FS_ENT_NONE;
}

static int Sys_NumCPUs (void)
{
	/* An application process has 3 usable CPU cores on Switch. */
	return 3;
}

static char	cwd[MAX_OSPATH];

static void Sys_GetBasedir (char *argv0, char *dst, size_t dstsize)
{
	char	*tmp;

	if (getcwd(dst, dstsize - 1) == NULL)
		q_strlcpy(dst, ".", dstsize);

	tmp = dst;
	while (*tmp != 0)
		tmp++;
	while (*tmp == 0 && tmp != dst)
	{
		--tmp;
		if (tmp != dst && *tmp == '/')
			*tmp = 0;
	}
}

/* BDD3-NX: game data lives on the SD card.  The NRO holds no game files.
 * Search order:
 *   1. -basedir <path> command line argument (handled in COM_InitFilesystem)
 *   2. sdmc:/switch/bdd3              (recommended layout)
 *   3. sdmc:/switch/bdd3-nx
 *   4. current working directory (next to the NRO)
 */
static qboolean NX_HasGameData (const char *dir)
{
	char path[MAX_OSPATH];
	q_snprintf(path, sizeof(path), "%s/id1/pak0.pak", dir);
	return Sys_FileType(path) == FS_ENT_FILE;
}

void Sys_Init (void)
{
	const char *basedir = NULL;

	memset (cwd, 0, sizeof(cwd));
	Sys_GetBasedir(host_parms->argv[0], cwd, sizeof(cwd));

	if (NX_HasGameData("sdmc:/switch/bdd3"))
		basedir = "sdmc:/switch/bdd3";
	else if (NX_HasGameData("sdmc:/switch/bdd3-nx"))
		basedir = "sdmc:/switch/bdd3-nx";
	else if (NX_HasGameData("."))
		basedir = ".";
	else
		basedir = "sdmc:/switch/bdd3"; /* will produce the usual "pak0.pak not found" message */

	q_strlcpy(cwd, basedir, sizeof(cwd));
	host_parms->basedir = cwd;
	host_parms->userdir = host_parms->basedir; /* code elsewhere relies on this ! */
	host_parms->numcpus = Sys_NumCPUs ();
	Sys_Printf("Detected %d CPUs.\n", host_parms->numcpus);
	Sys_Printf("Basedir: %s\n", host_parms->basedir);

	appletLockExit ();
}

void Sys_mkdir (const char *path)
{
	int rc = mkdir (path, 0777);
	if (rc != 0 && errno == EEXIST)
	{
		struct stat st;
		if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
			rc = 0;
	}
	if (rc != 0)
	{
		rc = errno;
		Sys_Error("Unable to create directory %s: %s", path, strerror(rc));
	}
}

static const char errortxt1[] = "\nERROR-OUT BEGIN\n\n";
static const char errortxt2[] = "\nQUAKE ERROR: ";

static void NX_WriteErrorLog (const char *text)
{
	FILE *f;
	char path[MAX_OSPATH];

	q_snprintf(path, sizeof(path), "%s/error.log", host_parms->basedir);
	f = fopen(path, "w");
	if (!f)
		f = fopen("error.log", "w");
	if (f)
	{
		fprintf(f, "Error: %s\n", text);
		fclose(f);
	}
}

void Sys_Error (const char *error, ...)
{
	va_list		argptr;
	char		text[1024];

	host_parms->errstate++;

	va_start (argptr, error);
	q_vsnprintf (text, sizeof(text), error, argptr);
	va_end (argptr);

	NX_WriteErrorLog(text);
	NX_Log ("*** ERROR *** %s (last renderer call: %s)", text, nx_lastcall);
	NX_LogSync ();

	fputs (errortxt1, stderr);
	Con_Redirect(NULL);
	PR_SwitchQCVM(NULL);
	Host_Shutdown ();
	fputs (errortxt2, stderr);
	fputs (text, stderr);
	fputs ("\n\n", stderr);
	NX_LogClose ("error");
	if (!isDedicated)
		PL_ErrorDialog(text);

	appletUnlockExit ();
	exit (1);
}

void Sys_Printf (const char *fmt, ...)
{
	va_list argptr;
	char text[1024];

	va_start(argptr, fmt);
	q_vsnprintf (text, sizeof (text), fmt, argptr);
	va_end(argptr);

	unsigned char* ch = (unsigned char*)text;
	unsigned char* dst = (unsigned char*)text;

	while (*ch)
	{
		if (*ch == '^' && *(ch + 1) != '\0' && *(ch + 1) == 'm')
		{
			ch += 2; // Skip over '^' and 'm'
			continue;
		}
		*dst = dequake[*ch];
		dst++;
		ch++;
	}
	*dst = '\0';

	NX_LogText (text);
	printf ("%s", text);
	fflush(stdout);
}

void Sys_Quit (void)
{
	Host_Shutdown();
	NX_LogClose ("clean exit");

	appletUnlockExit ();
	exit (0);
}

double Sys_DoubleTime (void)
{
	return SDL_GetTicks() / 1000.0;
}

const char *Sys_ConsoleInput (void)
{
	/* No stdin on the Switch.  The on-screen keyboard could be hooked here later. */
	return NULL;
}

void Sys_Sleep (unsigned long msecs)
{
	SDL_Delay (msecs);
}

void Sys_SendKeyEvents (void)
{
	/* The dialogs wait for a key in their own loop, so closing the game has to work from here too. */
	if (!appletMainLoop ())
		Sys_Quit ();
	IN_Commands();		//ericw -- allow joysticks to add keys so they can be used to confirm SCR_ModalMessage
	IN_SendKeyEvents();
}

void Sys_ActivateKeyFilter (qboolean active)
{
	/* Text input filtering only matters for the Windows/Linux SDL text path. */
	(void)active;
}

void Sys_Image_BGRA_To_Clipboard(byte* bmbits, int width, int height, int size)
{
	(void)bmbits; (void)width; (void)height; (void)size;
}
