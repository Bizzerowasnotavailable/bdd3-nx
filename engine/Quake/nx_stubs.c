/*
 * nx_stubs.c -- Nintendo Switch stubs for desktop-only features.
 *
 * SDL's Switch video driver refers to EGL, but only calls it for an SDL window,
 * and this port has none (nx_dk.c draws).  Linking the real EGL would add all of
 * Mesa, 5 MB, for nothing.
 */

#include <stddef.h>

#define EGL_STUB(name)	void *name (void) { return NULL; }
EGL_STUB (eglBindAPI)
EGL_STUB (eglChooseConfig)
EGL_STUB (eglCreateContext)
EGL_STUB (eglCreatePbufferSurface)
EGL_STUB (eglCreateWindowSurface)
EGL_STUB (eglDestroyContext)
EGL_STUB (eglDestroySurface)
EGL_STUB (eglGetConfigAttrib)
EGL_STUB (eglGetDisplay)
EGL_STUB (eglGetError)
EGL_STUB (eglGetPlatformDisplay)
EGL_STUB (eglGetProcAddress)
EGL_STUB (eglInitialize)
EGL_STUB (eglMakeCurrent)
EGL_STUB (eglQueryAPI)
EGL_STUB (eglQueryString)
EGL_STUB (eglSwapBuffers)
EGL_STUB (eglSwapInterval)
EGL_STUB (eglTerminate)
EGL_STUB (eglWaitGL)
EGL_STUB (eglWaitNative)
