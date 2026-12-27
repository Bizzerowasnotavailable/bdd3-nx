/*
 * nx_stubs.c -- Nintendo Switch stubs for desktop-only features.
 *
 * libcurl is not linked into the Switch build.  Every call site in the engine
 * checks curl_easy_init() for NULL and disables the online feature
 * (server browser, web download check) when it fails, so returning NULL here
 * is the same as "no network helper available".
 */

#include <stddef.h>

void *curl_easy_init(void)
{
	return NULL;
}

int curl_easy_setopt(void *curl, int option, ...)
{
	(void)curl;
	(void)option;
	return 0;
}

int curl_easy_perform(void *curl)
{
	(void)curl;
	return 0;
}

void curl_easy_cleanup(void *curl)
{
	(void)curl;
}

const char *curl_easy_strerror(int code)
{
	(void)code;
	return "curl is disabled in this build";
}

int curl_easy_getinfo(void *curl, int info, ...)
{
	(void)curl;
	(void)info;
	return 0;
}

int curl_global_init(long flags)
{
	(void)flags;
	return 0;
}

void curl_global_cleanup(void)
{
}
