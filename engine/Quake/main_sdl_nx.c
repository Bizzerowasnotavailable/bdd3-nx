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

int main(int argc, char *argv[])
{
	int		t;
	double	time, oldtime, newtime;

#ifdef DEBUG
	nxlinkStdio ();
#endif

	host_parms = &parms;
	parms.basedir = ".";

	parms.argc = argc;
	parms.argv = argv;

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

		Host_Frame (time);

		if (time < sys_throttle.value && !cls.timedemo)
			SDL_Delay(1);

		oldtime = newtime;
	}

	// due to appletLockExit, main loop will terminate if user exits via HOME
	// so we clean shit up
	Sys_Quit ();

	return 0;
}
