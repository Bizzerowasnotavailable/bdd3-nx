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
// main_sdl_nx.c -- Nintendo Switch entry point for QSS-M.
// Based on QSS-M's main_sdl.c and Quakespasm-NX's main_sdl_nx.c.

#include "quakedef.h"
#include "nx_log.h"
#include <switch.h>
#if defined(SDL_FRAMEWORK) || defined(NO_SDL_CONFIG)
#if defined(USE_SDL2)
#include <SDL2/SDL.h>
#else
#include <SDL/SDL.h>
#endif
#else
#include "SDL.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

extern cvar_t sv_idlesleep; // woods #idlespeep
extern cvar_t cl_pong; // woods #pong

static Uint32 lastTime = 0; // woods #idle

void userAppInit (void)
{
	/* Make sdmc: available for stdio paths such as sdmc:/switch/bdd3/id1/pak0.pak */
	fsInitialize();
	fsdevMountSdmc();
	socketInitializeDefault();
}

void userAppExit (void)
{
	if (SDL_WasInit(0))
		SDL_Quit();
	socketExit();
	fsdevUnmountAll();
	fsExit();
}

static void Sys_InitSDL (void)
{
#if defined(USE_SDL2)
	SDL_version v;
	SDL_version *sdl_version = &v;
	SDL_GetVersion(&v);
#else
	const SDL_version *sdl_version = SDL_Linked_Version();
#endif

	Sys_Printf("Found SDL version %i.%i.%i\n",sdl_version->major,sdl_version->minor,sdl_version->patch);

	if (SDL_Init(0) < 0) {
		Sys_Error("Couldn't init SDL: %s", SDL_GetError());
	}
}

#define DEFAULT_MEMORY (384 * 1024 * 1024)

static quakeparms_t	parms;

/* Extra launch arguments. Homebrew loaders give no way to type any, so they are
 * read from cmdline.txt next to the game data, e.g. "-condebug +map start".
 * Lines starting with # are ignored; double quotes group words. */
#define NX_MAX_ARGS	64
static char	*nx_argv[NX_MAX_ARGS + 1];

static int NX_ReadArgs (int argc, char **argv)
{
	static const char * const	paths[] = { "sdmc:/switch/bdd3/cmdline.txt", "sdmc:/switch/bdd3-nx/cmdline.txt", "cmdline.txt" };
	static char	buf[2048];
	char	*p, *out;
	FILE	*f = NULL;
	size_t	i, n;
	int	count;

	for (count = 0; count < argc && count < NX_MAX_ARGS; count++)
		nx_argv[count] = argv[count];
	if (!count)
		nx_argv[count++] = (char *) "bdd3-nx";

	for (i = 0; i < Q_COUNTOF(paths) && !f; i++)
		f = fopen (paths[i], "rb");
	if (f)
	{
		n = fread (buf, 1, sizeof(buf) - 1, f);
		fclose (f);
		buf[n] = 0;
		p = buf;
		while (count < NX_MAX_ARGS)
		{
			qboolean quoted = false;
			while (*p && (unsigned char)*p <= ' ')
				p++;
			if (*p == '#')
			{
				while (*p && *p != '\n')
					p++;
				continue;
			}
			if (!*p)
				break;
			nx_argv[count++] = out = p;
			while (*p && (quoted || (unsigned char)*p > ' '))
			{
				if (*p == '"')
					quoted = !quoted;
				else
					*out++ = *p;
				p++;
			}
			if (*p)
				p++;
			*out = 0;
		}
	}
	nx_argv[count] = NULL;
	return count;
}

// returns in megabytes
static int MemAvailable(void)
{
	u64 avail = 0;

	// id0 = 6, id1 = 0 => TotalMemoryAvailable
	Result rc = svcGetInfo( &avail, 6, CUR_PROCESS_HANDLE, 0 );

	// applets get at least like 300 mb, so that's the minimum
	if ( R_FAILED(rc) ) avail = 304 * 1024 * 1024;

	int mb = (int)( avail / ( 1024 * 1024 ) );
	// round to the nearest 16Mb
	mb = ( mb + 8 ) & ~15;
	return mb;
}

/*
NX_Key_f -- "nx_key <key>" presses and releases a key, for the scripts in tests/
*/
static void NX_Key_f (void)
{
	int key = Key_StringToKeynum (Cmd_Argv (1));
	if (Cmd_Argc () != 2 || key <= 0)
	{
		Con_Printf ("nx_key <key>: press and release a key\n");
		return;
	}
	Key_Event (key, true);
	Key_Event (key, false);
}

/*
NX_Script_f -- "nx_script <file>" runs a file one line per frame, for tests.
Unlike exec, commands that a line queues run before the next line. "wait N"
waits N frames.
*/
static char *nx_script, *nx_scriptpos;
static int nx_scriptwait;

static void NX_Script_f (void)
{
	free (nx_script);
	nx_scriptpos = nx_script = (char *) COM_LoadMallocFile (Cmd_Argv (1), NULL);
	nx_scriptwait = 0;
	if (!nx_script)
		Con_Printf ("nx_script: couldn't load %s\n", Cmd_Argv (1));
}

static void NX_ScriptFrame (void)
{
	static int	lastframe;
	char		line[256];
	int			n;

	if (!nx_scriptpos || lastframe == host_framecount)
		return;
	lastframe = host_framecount;
	if (nx_scriptwait > 0 && nx_scriptwait--)
		return;
	if (!*nx_scriptpos)
	{
		nx_scriptpos = NULL;
		return;
	}
	n = strcspn (nx_scriptpos, "\n");
	q_strlcpy (line, nx_scriptpos, q_min ((size_t) n + 1, sizeof (line)));
	nx_scriptpos += n + (nx_scriptpos[n] == '\n');
	if (sscanf (line, "wait %d", &nx_scriptwait) != 1)
		Cbuf_AddText (va ("%s\n", line));
}

int main(int argc, char *argv[])
{
	int		t;
	double	time, oldtime, newtime;

#ifdef DEBUG
	nxlinkStdio ();
#endif

	host_parms = &parms;
	parms.basedir = ".";

	parms.argc = NX_ReadArgs (argc, argv);
	parms.argv = nx_argv;
	NX_LogInit (parms.argc, parms.argv);

	parms.errstate = 0;

	COM_InitArgv(parms.argc, parms.argv);

	isDedicated = (COM_CheckParm("-dedicated") != 0);

	Sys_InitSDL ();

	Sys_Init();

	Sys_Printf("Initializing "ENGINE_NAME_AND_VER"\n");

	int mem_mb = MemAvailable();
	// leave at least 256 MB for the rest of the system
	parms.memsize = (mem_mb > 512) ? DEFAULT_MEMORY : DEFAULT_MEMORY / 2;
	if (COM_CheckParm("-heapsize"))
	{	//in kb
		t = COM_CheckParm("-heapsize") + 1;
		if (t < com_argc)
			parms.memsize = Q_atoi(com_argv[t]) * 1024;
	}
	else if (COM_CheckParm("-mem"))
	{	//in mb, matching vanilla's arg on dos or linux.
		t = COM_CheckParm("-mem") + 1;
		if (t < com_argc)
			parms.memsize = Q_atoi(com_argv[t]) * 1024*1024;
	}
	Sys_Printf("Available memory: %d MB, base heap: %d MB\n", mem_mb, (int)(parms.memsize / (1024*1024)));

	parms.membase = malloc (parms.memsize);

	if (!parms.membase)
		Sys_Error ("Not enough memory free; check disk space\n");

	Sys_Printf("Host_Init\n");
	Host_Init();
	Cmd_AddCommand ("nx_key", NX_Key_f);
	Cmd_AddCommand ("nx_script", NX_Script_f);

	oldtime = Sys_DoubleTime();
	if (isDedicated)
	{
		while (appletMainLoop())
		{
			newtime = Sys_DoubleTime ();
			time = newtime - oldtime;

			while (time < sys_ticrate.value)
			{
				int i;
				qboolean hasClients = false;

				if (sv.active)
				{
					for (i = 0; i < svs.maxclients; i++)
					{
						if (svs.clients[i].active ||
							(svs.clients[i].netconnection != NULL) ||
							svs.clients[i].sendsignon != PRESPAWN_DONE)
						{
							hasClients = true;
							break;
						}
					}

					if (!hasClients && sv_idlesleep.value > 0)
					{
						SDL_Delay(CLAMP(1, (int)sv_idlesleep.value, 50));
					}
					else
						SDL_Delay(1);
				}
				else
					SDL_Delay(1);

				newtime = Sys_DoubleTime ();
				time = newtime - oldtime;
			}

			Host_Frame (time);
			oldtime = newtime;
		}
	}
	else
	while (appletMainLoop())
	{
		int framecount;

		/* If we have no input focus at all, sleep a bit */
		if ((!listening && !VID_HasMouseOrInputFocus()) || (cl.paused && !cl_pong.value)) // woods #listens #pong
		{
			if (sys_throttle.value >= 0)
				SDL_Delay(16);
		}
		/* If we're minimised, sleep a bit more */
		if (!listening && VID_IsMinimized()) // woods #listens
		{
			scr_skipupdate = 1;
			SDL_Delay(32);
		}
		else
		{
			scr_skipupdate = 0;
		}

		if (cl_idle.value > 0 && cls.state == ca_disconnected) // woods #idle
		{
			Uint32 currentTime = SDL_GetTicks();
			int clampedValue = CLAMP(1, cl_idle.value, 60); // don't spam servers
			Uint32 idleInterval = 60000 * clampedValue; // 60000 ms = 1 minute

			if (lastTime == 0) // first reconnect attempt after disconnection
			{
				Con_Printf("\nattempting reconnect... will retry every ^m%d^m %s if this fails\n\n",
					clampedValue, (clampedValue == 1) ? "minute" : "minutes");
				Cbuf_AddText("reconnect\n");
				lastTime = currentTime;
			}
			else if ((currentTime - lastTime) >= idleInterval)
			{
				Con_Printf("\nidle reconnect triggered after ^m%d^m %s\n\n",
					clampedValue, (clampedValue == 1) ? "minute" : "minutes");
				Cbuf_AddText("reconnect\n");
				lastTime = currentTime; // update lastTime to prevent continuous reconnection attempts
			}
		}
		else
		{
			lastTime = 0; // reset lastTime when connected or idle reconnect is disabled
		}

		newtime = Sys_DoubleTime ();
		time = newtime - oldtime;

		NX_ScriptFrame ();
		framecount = host_framecount;
		Host_Frame (time);
		NX_LogFrame ();

		if (host_framecount == framecount)
			svcSleepThread (100000);	/* 0.1 ms: too early for a frame, and the game's config sets sys_throttle 0 */
		else if (time < sys_throttle.value && !cls.timedemo)
			SDL_Delay(1);

		oldtime = newtime;
	}

	// due to appletLockExit, main loop will terminate if user exits via HOME
	// so we clean shit up
	Sys_Quit ();

	return 0;
}
