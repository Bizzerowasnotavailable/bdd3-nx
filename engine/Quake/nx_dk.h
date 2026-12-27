/* nx_dk.h -- OpenGL subset used by the engine, on top of deko3d. GPL-2.0-or-later. */
#ifndef NX_DK_H
#define NX_DK_H

#include <stddef.h>

int   NXDK_Init (int width, int height);
void  NXDK_Shutdown (void);
void *NXDK_GetProcAddress (const char *name);
void  NXDK_SwapBuffers (void);
void  NXDK_SetSwapInterval (int interval);
int   NXDK_GetSwapInterval (void);
void  NXDK_SetSamples (int samples);		/* anti-aliasing: 0, 2, 4 or 8 */
int   NXDK_GetSamples (void);
void  NXDK_GetSize (int *width, int *height);
void  NXDK_Stats (char *out, size_t size);

/* gl_vidsdl.c talks to an SDL window with a GL context. SDL's Switch window
 * always claims the display for EGL, so there is none in this build and the
 * calls it makes are answered here. */
#ifdef NX_DK_REPLACE_SDL_WINDOW
#define NX_DK_WINDOW				((SDL_Window *) &nx_dk_window)
static char nx_dk_window;

static inline SDL_Window *NXDK_CreateWindow (int width, int height)
{
	return NXDK_Init (width, height) ? NX_DK_WINDOW : NULL;
}

static inline int NXDK_GetAttribute (int attr, int *value)
{
	*value = attr == SDL_GL_DEPTH_SIZE ? 24 : attr == SDL_GL_STENCIL_SIZE ? 8
		: attr == SDL_GL_MULTISAMPLESAMPLES ? NXDK_GetSamples () : 0;
	return 0;
}

static inline int NXDK_SetAttribute (int attr, int value)
{
	if (attr == SDL_GL_MULTISAMPLESAMPLES)
		NXDK_SetSamples (value);
	return 0;
}

#define SDL_CreateWindow(title, x, y, w, h, flags)	((void)(flags), NXDK_CreateWindow (w, h))
#define SDL_DestroyWindow(win)				((void)(win), NXDK_Shutdown ())
#define SDL_GetWindowSize(win, w, h)		((void)(win), NXDK_GetSize (w, h))
#define SDL_GetWindowFlags(win)				((void)(win), (Uint32)(SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN | SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_MOUSE_FOCUS))
#define SDL_GetWindowDisplayIndex(win)		((void)(win), 0)
#define SDL_GetWindowPixelFormat(win)		((void)(win), (Uint32) SDL_PIXELFORMAT_ABGR8888)
#define SDL_SetWindowTitle(win, title)		((void)(win), (void)(title))
#define SDL_SetWindowFullscreen(win, flags)	((void)(win), (void)(flags), 0)
#define SDL_MinimizeWindow(win)				((void)(win))
#define SDL_SetWindowGammaRamp(win, r, g, b)	((void)(win), -1)
#define SDL_GetWindowGammaRamp(win, r, g, b)	((void)(win), -1)
#define SDL_SetWindowBrightness(win, b)		((void)(win), (void)(b), -1)
#define SDL_GL_SetAttribute(attr, value)	NXDK_SetAttribute (attr, value)
#define SDL_GL_GetAttribute(attr, value)	NXDK_GetAttribute (attr, value)
#define SDL_GL_CreateContext(win)			((SDL_GLContext)(win))
#define SDL_GL_DeleteContext(ctx)			((void)(ctx))
#define SDL_GL_GetProcAddress				NXDK_GetProcAddress
#define SDL_GL_SwapWindow(win)				((void)(win), NXDK_SwapBuffers ())
#define SDL_GL_SetSwapInterval(n)			(NXDK_SetSwapInterval (n), 0)
#define SDL_GL_GetSwapInterval()			NXDK_GetSwapInterval ()
#endif

#endif
