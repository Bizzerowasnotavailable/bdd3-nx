/*
nx_log.c -- per-run log on the SD card for the Switch build.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

Every start writes a new file, sdmc:/switch/bdd3/logs/run-<date>-<time>.log, and
the last ten are kept. The file holds the whole console, renderer errors, slow
frames, a summary every ten seconds and, after a crash, the registers and a
backtrace as offsets into the ELF (`xtask symbolize <log>` names them).
*/

#include "quakedef.h"
#include "nx_log.h"
#ifdef NX_DEKO3D
#include "nx_dk.h"
#endif
#include <switch.h>
#include <dirent.h>
#include <fcntl.h>
#include <malloc.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define LOG_DIR		"sdmc:/switch/bdd3/logs"
#define LOG_KEEP	10

const char * volatile nx_lastcall = "none";

static int		log_fd = -1;
static Mutex	log_mutex;
static u64		log_start, log_lastsync;
static qboolean	log_linestart = true, log_dirty, log_running;

static double Log_Seconds (u64 since)
{
	return armTicksToNs (armGetSystemTick () - since) / 1e9;
}

static void Log_Sync (void)
{
	if (log_fd >= 0 && log_dirty)
		fsync (log_fd);
	log_dirty = false;
	log_lastsync = armGetSystemTick ();
}

/* Text goes out with one write per call, so nothing sits in our own buffers. */
static void Log_Write (const char *text)
{
	char	out[2048];
	size_t	n = 0;

	if (log_fd < 0)
		return;
	for (; *text; text++)
	{
		if (n > sizeof (out) - 32)
		{
			write (log_fd, out, n);
			n = 0;
		}
		if (log_linestart)
			n += snprintf (out + n, 24, "[%9.3f] ", Log_Seconds (log_start));
		log_linestart = (*text == '\n');
		if (*text != '\r')
			out[n++] = *text;
	}
	if (n)
		write (log_fd, out, n);
	log_dirty = true;
	/* While loading, a crash can come at any time; in the main loop NX_LogFrame syncs. */
	if (!log_running && Log_Seconds (log_lastsync) > 0.1)
		Log_Sync ();
}

void NX_LogText (const char *text)
{
	mutexLock (&log_mutex);
	Log_Write (text);
	mutexUnlock (&log_mutex);
}

void NX_Log (const char *fmt, ...)
{
	char	text[1024];
	va_list	args;

	va_start (args, fmt);
	q_vsnprintf (text, sizeof (text) - 1, fmt, args);
	va_end (args);

	mutexLock (&log_mutex);
	if (!log_linestart)
		Log_Write ("\n");
	Log_Write (text);
	if (!log_linestart)
		Log_Write ("\n");
	mutexUnlock (&log_mutex);
}

void NX_LogSync (void)
{
	mutexLock (&log_mutex);
	Log_Sync ();
	mutexUnlock (&log_mutex);
}

/* Removes the oldest of our own logs so that LOG_KEEP - 1 remain. */
static void Log_Prune (void)
{
	for (;;)
	{
		char	oldest[64] = "", path[128];
		int		count = 0;
		struct dirent *e;
		DIR		*d = opendir (LOG_DIR);

		if (!d)
			return;
		while ((e = readdir (d)) != NULL)
		{
			size_t len = strlen (e->d_name);
			if (strncmp (e->d_name, "run-", 4) || len < 8 || len >= sizeof (oldest) || strcmp (e->d_name + len - 4, ".log"))
				continue;
			count++;
			if (!oldest[0] || strcmp (e->d_name, oldest) < 0)
				q_strlcpy (oldest, e->d_name, sizeof (oldest));
		}
		closedir (d);
		if (count < LOG_KEEP)
			return;
		q_snprintf (path, sizeof (path), "%s/%s", LOG_DIR, oldest);
		if (unlink (path) != 0)
			return;
	}
}

void NX_LogInit (int argc, char **argv)
{
	char		path[128];
	time_t		now = time (NULL);
	struct tm	*t = localtime (&now);
	u64			total = 0, used = 0;
	u32			hos = hosversionGet ();
	int			i;

	mutexInit (&log_mutex);
	log_start = log_lastsync = armGetSystemTick ();
	mkdir ("sdmc:/switch", 0777);
	mkdir ("sdmc:/switch/bdd3", 0777);
	mkdir (LOG_DIR, 0777);
	Log_Prune ();
	q_snprintf (path, sizeof (path), LOG_DIR "/run-%04d%02d%02d-%02d%02d%02d.log",
		t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
	log_fd = open (path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
	if (log_fd < 0)
		return;

	svcGetInfo (&total, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
	svcGetInfo (&used, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
	NX_Log ("BDD3-NX log: %s", path);
	NX_Log ("build %s", nx_build_id);
	NX_Log ("firmware %u.%u.%u%s, applet type %d, %s, memory %u of %u MB used",
		HOSVER_MAJOR (hos), HOSVER_MINOR (hos), HOSVER_MICRO (hos), hosversionIsAtmosphere () ? " (Atmosphere)" : "",
		(int) appletGetAppletType (), appletGetOperationMode () == AppletOperationMode_Console ? "docked" : "handheld",
		(unsigned)(used >> 20), (unsigned)(total >> 20));
	for (i = 1; i < argc; i++)
		NX_Log ("argument %d: %s", i, argv[i]);
	NX_LogSync ();
}

void NX_LogFrame (void)
{
	static double	worst, elapsed;
	static int		frames, slow, lastframe, lastmode = -1;
	static u64		last;
	double			seconds;
	int				mode;

	log_running = true;
	if (Log_Seconds (log_lastsync) > 1.0)
		NX_LogSync ();

	/* Host_Frame returns early until the next frame is due; those calls draw nothing. */
	if (last && host_framecount == lastframe)
		return;
	lastframe = host_framecount;

	/* The first call only starts the clock. Our own clock, so loading inside a frame counts. */
	if (!last)
	{
		last = armGetSystemTick ();
		return;
	}
	seconds = Log_Seconds (last);
	last = armGetSystemTick ();
	elapsed += seconds;
	frames++;
	worst = q_max (worst, seconds);
	if (seconds > 1.0 / 25)
		slow++;
	if (seconds > 0.25)
		NX_Log ("slow frame: %.0f ms (map \"%s\")", seconds * 1000, cl.mapname);

	mode = appletGetOperationMode ();
	if (mode != lastmode)
	{
		if (lastmode != -1)
			NX_Log ("switched to %s", mode == AppletOperationMode_Console ? "docked" : "handheld");
		lastmode = mode;
	}
	if (elapsed >= 10)
	{
		char			gpu[160] = "";
		struct mallinfo	mi = mallinfo ();
#ifdef NX_DEKO3D
		NXDK_Stats (gpu, sizeof (gpu));
#endif
		NX_Log ("perf: %.1f fps, worst %.0f ms, %d of %d frames over 40 ms, map \"%s\", heap %u MB%s",
			frames / elapsed, worst * 1000, slow, frames, cl.mapname, (unsigned)(mi.uordblks >> 20), gpu);
		worst = elapsed = 0;
		frames = slow = 0;
	}
}

void NX_LogClose (const char *reason)
{
	if (log_fd < 0)
		return;
	NX_Log ("end of run: %s", reason);
	NX_LogSync ();
	close (log_fd);
	log_fd = -1;
}

/*
===============================================================================
Crash handler. libnx calls it on this stack when the process faults.
===============================================================================
*/

alignas (16) u8	__nx_exception_stack[0x8000];
u64				__nx_exception_stack_size = sizeof (__nx_exception_stack);

static qboolean Crash_Readable (u64 addr, u64 size)
{
	MemoryInfo	mem;
	u32			page;
	return addr && !(addr & 7) && R_SUCCEEDED (svcQueryMemory (&mem, &page, addr))
		&& (mem.perm & Perm_R) && addr + size <= mem.addr + mem.size;
}

void __libnx_exception_handler (ThreadExceptionDump *ctx)
{
	static qboolean	again;
	MemoryInfo		mem = {0};
	u32				page;
	u64				base, fp;
	int				i;

	if (again || log_fd < 0)
		return;
	again = true;
	/* The faulting thread may hold the lock; nothing else matters any more. */
	mutexInit (&log_mutex);

	svcQueryMemory (&mem, &page, (u64) &__libnx_exception_handler);
	base = mem.addr;
	NX_Log ("*** CRASH *** build %s", nx_build_id);
	NX_Log ("reason 0x%x, address 0x%lx, last renderer call: %s", ctx->error_desc, ctx->far.x, nx_lastcall);
	NX_Log ("map \"%s\", client state %d, frame %d", cl.mapname, (int) cls.state, host_framecount);
	NX_LogSync ();
	NX_Log ("pc +0x%lx  lr +0x%lx  sp 0x%lx  (module at 0x%lx)", ctx->pc.x - base, ctx->lr.x - base, ctx->sp.x, base);
	for (i = 0; i < 28; i += 4)
		NX_Log ("x%-2d %016lx %016lx %016lx %016lx", i,
			ctx->cpu_gprs[i].x, ctx->cpu_gprs[i + 1].x, ctx->cpu_gprs[i + 2].x, ctx->cpu_gprs[i + 3].x);
	for (i = 0, fp = ctx->fp.x; i < 40 && Crash_Readable (fp, 16); i++)
	{
		u64	next = ((u64 *) fp)[0], ret = ((u64 *) fp)[1];
		NX_Log ("backtrace %2d: +0x%lx", i, ret - base);
		if (next <= fp)
			break;
		fp = next;
	}
	NX_LogClose ("crash");
}
