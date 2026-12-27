/*
 * Ogg/Vorbis streaming music support using the bundled stb_vorbis decoder.
 *
 * devkitPro has no guaranteed libvorbisfile, and the game's soundtrack
 * (id1/Music/trackNN.ogg) is Ogg Vorbis only, so the decoder ships with the
 * engine source. Same codec interface as QSS-M's snd_vorbis.c.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 */

#include "quakedef.h"

#if defined(USE_CODEC_VORBIS)
#include "snd_codec.h"
#include "snd_codeci.h"
#include "snd_vorbis.h"

#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "thirdparty/stb_vorbis.c"
#pragma GCC diagnostic pop
/* stb_vorbis leaks these short macros */
#undef L
#undef C
#undef R

typedef struct
{
	stb_vorbis	*dec;
	byte		*data;	/* the whole compressed file: tracks are 0.3 - 3 MB */
} vorbis_priv_t;

static qboolean S_VORBIS_CodecInitialize (void)
{
	return true;
}

static void S_VORBIS_CodecShutdown (void)
{
}

static qboolean S_VORBIS_CodecOpenStream (snd_stream_t *stream)
{
	vorbis_priv_t	*priv;
	stb_vorbis_info	info;
	long		length = FS_filelength (&stream->fh);
	int		err = 0;

	if (length <= 0)
		return false;

	priv = (vorbis_priv_t *) calloc (1, sizeof(*priv));
	if (!priv)
		return false;
	priv->data = (byte *) malloc (length);
	if (!priv->data || FS_fread (priv->data, 1, length, &stream->fh) != (size_t)length)
	{
		Con_Printf ("Couldn't read %s\n", stream->name);
		goto fail;
	}

	priv->dec = stb_vorbis_open_memory (priv->data, (int)length, &err, NULL);
	if (!priv->dec)
	{
		Con_Printf ("%s is not a valid Ogg Vorbis file (error %i).\n", stream->name, err);
		goto fail;
	}

	info = stb_vorbis_get_info (priv->dec);
	if (info.channels != 1 && info.channels != 2)
	{
		Con_Printf ("Unsupported number of channels %d in %s\n", info.channels, stream->name);
		goto fail;
	}

	stream->info.rate = info.sample_rate;
	stream->info.channels = info.channels;
	stream->info.bits = 16;
	stream->info.width = 2;
	stream->priv = priv;
	return true;

fail:
	if (priv->dec)
		stb_vorbis_close (priv->dec);
	free (priv->data);
	free (priv);
	return false;
}

static int S_VORBIS_CodecReadStream (snd_stream_t *stream, int bytes, void *buffer)
{
	vorbis_priv_t	*priv = (vorbis_priv_t *) stream->priv;
	const int	channels = stream->info.channels;
	short		*out = (short *) buffer;
	int		want = bytes / (2 * channels);
	int		got = 0;

	while (got < want)
	{
		int n = stb_vorbis_get_samples_short_interleaved (priv->dec, channels,
						out + got * channels, (want - got) * channels);
		if (n <= 0)
			break;
		got += n;
	}
	return got * 2 * channels;
}

static void S_VORBIS_CodecCloseStream (snd_stream_t *stream)
{
	vorbis_priv_t *priv = (vorbis_priv_t *) stream->priv;

	stb_vorbis_close (priv->dec);
	free (priv->data);
	free (priv);
	S_CodecUtilClose (&stream);
}

static int S_VORBIS_CodecRewindStream (snd_stream_t *stream)
{
	/* 0 on success, like ov_time_seek() */
	return stb_vorbis_seek_start (((vorbis_priv_t *) stream->priv)->dec) ? 0 : -1;
}

snd_codec_t vorbis_codec =
{
	CODECTYPE_VORBIS,
	true,	/* always available. */
	"ogg",
	S_VORBIS_CodecInitialize,
	S_VORBIS_CodecShutdown,
	S_VORBIS_CodecOpenStream,
	S_VORBIS_CodecReadStream,
	S_VORBIS_CodecRewindStream,
	NULL, /* jump */
	S_VORBIS_CodecCloseStream,
	NULL
};

#endif	/* USE_CODEC_VORBIS */
