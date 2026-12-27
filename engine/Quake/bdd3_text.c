/*
bdd3_text.c -- BRAZILIAN DRUG DEALER 3 text drawing and language selection

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

See the GNU General Public License for more details.
*/

#include "quakedef.h"
#include "q_ctype.h"
#include "bdd3_text.h"

#define GLYPH_CELL		16		// texels per cell
#define GLYPH_COLUMNS	128		// cells per atlas row
#define GLYPH_SIZE		8		// size on the canvas

typedef struct
{
	unsigned	first, last;	// code points, inclusive
	gltexture_t	*texture;
	int			font;			// font the texture was loaded for, -1 = not loaded
} glyphpage_t;

// page order matters: the index is part of the file name
static glyphpage_t glyphpages[] =
{
	{0x0000, 0x007F, NULL, -1},	// Basic Latin (and the menu cursor, 11 and 13)
	{0x0080, 0x00FF, NULL, -1},	// Latin-1 (and the slider, 128-131)
	{0x0100, 0x017F, NULL, -1},	// Latin Extended-A
	{0x2000, 0x206F, NULL, -1},	// General Punctuation
	{0x0180, 0x024F, NULL, -1},	// Latin Extended-B
	{0x1E00, 0x1EFF, NULL, -1},	// Latin Extended Additional
	{0x1100, 0x11FF, NULL, -1},	// Hangul Jamo
	{0x3130, 0x318F, NULL, -1},	// Hangul Compatibility Jamo
	{0xAC00, 0xD7AF, NULL, -1},	// Hangul Syllables
	{0x0400, 0x04FF, NULL, -1},	// Cyrillic
	{0x0500, 0x052F, NULL, -1},	// Cyrillic Supplement
	{0x2DE0, 0x2DFF, NULL, -1},	// Cyrillic Extended-A
	{0xA640, 0xA69F, NULL, -1},	// Cyrillic Extended-B
	{0x1C80, 0x1C8F, NULL, -1},	// Cyrillic Extended-C
	{0x3000, 0x303F, NULL, -1},	// CJK Symbols and Punctuation
	{0x3400, 0x4DBF, NULL, -1},	// CJK Extension A
	{0x4E00, 0x9FFF, NULL, -1},	// CJK Unified Ideographs
	{0x3040, 0x309F, NULL, -1},	// Hiragana
	{0x30A0, 0x30FF, NULL, -1},	// Katakana
	{0x31F0, 0x31FF, NULL, -1},	// Katakana Phonetic Extensions
};

static int glyphfont;

/*
================
BDD3_LoadPage

Pages are loaded the first time one of their characters is drawn. The PC engine
loads all 20 at startup, which costs about 45 MB of texture memory.
================
*/
static gltexture_t *BDD3_LoadPage (glyphpage_t *page)
{
	const char *name;

	if (page->font == glyphfont)
		return page->texture;

	if (page->texture)
		TexMgr_FreeTexture (page->texture);
	name = va ("fonts/glyphs%d_%d", glyphfont, (int) (page - glyphpages));
	page->texture = TexMgr_LoadImage (NULL, name, 0, 0, SRC_EXTERNAL, NULL, name, 0,
		TEXPREF_NEAREST | TEXPREF_ALPHA | TEXPREF_PERSIST | TEXPREF_NOPICMIP | TEXPREF_ALLOWMISSING);
	page->font = glyphfont;
	return page->texture;
}

static glyphpage_t *BDD3_FindPage (unsigned codepoint)
{
	size_t i;

	for (i = 0; i < countof (glyphpages); i++)
		if (codepoint >= glyphpages[i].first && codepoint <= glyphpages[i].last)
			return &glyphpages[i];
	return NULL;
}

qboolean BDD3_GlyphsActive (void)
{
	if (isDedicated)
		return false;
	return BDD3_LoadPage (&glyphpages[0]) != NULL;
}

void BDD3_SetGlyphFont (int font)
{
	glyphfont = font;
}

void BDD3_SetGlyphFontForLanguage (const char *locfile)
{
	BDD3_SetGlyphFont (
		!q_strcasecmp (locfile, "loc_chinese.txt") ||
		!q_strcasecmp (locfile, "loc_chinese2.txt") ||
		!q_strcasecmp (locfile, "loc_japanese.txt") ||
		!q_strcasecmp (locfile, "loc_korean.txt"));
}

/*
================
BDD3_LegacyChar

Engine code still passes Quake character numbers, where +128 selects the brown
set. The game has one white set, so the high bit is dropped for printable
characters. 128-143 (the slider) exist in the atlas. The bracket and small number
tiles do not, so they become the plain characters.
================
*/
unsigned BDD3_LegacyChar (int num)
{
	num &= 255;
	if (num >= 0xA0)
		num &= 0x7F;
	if ((num & 0x7F) >= 16 && (num & 0x7F) <= 27)
		return "[]0123456789"[(num & 0x7F) - 16];
	return num;
}

/*
================
BDD3_DecodeChar
================
*/
unsigned BDD3_DecodeChar (const char **str)
{
	const byte *s = (const byte *) *str;
	unsigned c = *s;

	if (!c)
		return ' ';
	if ((c & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80)
	{
		*str += 2;
		return (c & 0x1F) << 6 | (s[1] & 0x3F);
	}
	if ((c & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80)
	{
		*str += 3;
		return (c & 0x0F) << 12 | (s[1] & 0x3F) << 6 | (s[2] & 0x3F);
	}
	if ((c & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80)
	{
		*str += 4;
		return (c & 0x07) << 18 | (s[1] & 0x3F) << 12 | (s[2] & 0x3F) << 6 | (s[3] & 0x3F);
	}
	*str += 1;
	return BDD3_LegacyChar (c);
}

int BDD3_CountChars (const char *str)
{
	int n;
	for (n = 0; *str; n++)
		BDD3_DecodeChar (&str);
	return n;
}

/*
================
BDD3_DrawCodepoints

Every glyph is drawn four times: black at (+1,+1), (+1,0) and (0,+1), then in
colour at (0,0). A shadow only reaches into the next cell, which is drawn later
anyway, so all the black quads of a run can go first.
================
*/
static void BDD3_GlyphQuad (const glyphpage_t *page, int x, int y, unsigned codepoint)
{
	unsigned idx = codepoint - page->first;
	float w = page->texture->source_width, h = page->texture->source_height;
	float s0 = (idx % GLYPH_COLUMNS) * GLYPH_CELL / w, s1 = ((idx % GLYPH_COLUMNS) + 1) * GLYPH_CELL / w;
	float t0 = (idx / GLYPH_COLUMNS) * GLYPH_CELL / h, t1 = ((idx / GLYPH_COLUMNS) + 1) * GLYPH_CELL / h;

	glTexCoord2f (s0, t0);
	glVertex2f (x, y);
	glTexCoord2f (s1, t0);
	glVertex2f (x + GLYPH_SIZE, y);
	glTexCoord2f (s1, t1);
	glVertex2f (x + GLYPH_SIZE, y + GLYPH_SIZE);
	glTexCoord2f (s0, t1);
	glVertex2f (x, y + GLYPH_SIZE);
}

static void BDD3_DrawCodepoints (int x, int y, const unsigned *text, int count, byte r, byte g, byte b)
{
	int i, start;

	glEnable (GL_BLEND);
	glTexEnvf (GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	for (start = 0; start < count; )
	{
		glyphpage_t *page = BDD3_FindPage (text[start]);
		int end = start + 1;

		if (text[start] == ' ' || !page || !BDD3_LoadPage (page))
		{
			start = end;
			continue;
		}
		while (end < count && text[end] >= page->first && text[end] <= page->last)
			end++;

		GL_Bind (page->texture);
		glBegin (GL_QUADS);
		glColor4f (0, 0, 0, 1);
		for (i = start; i < end; i++)
		{
			if (text[i] == ' ')
				continue;
			BDD3_GlyphQuad (page, x + i * GLYPH_SIZE + 1, y + 1, text[i]);
			BDD3_GlyphQuad (page, x + i * GLYPH_SIZE + 1, y, text[i]);
			BDD3_GlyphQuad (page, x + i * GLYPH_SIZE, y + 1, text[i]);
		}
		glColor4f (r / 255.f, g / 255.f, b / 255.f, 1);
		for (i = start; i < end; i++)
			if (text[i] != ' ')
				BDD3_GlyphQuad (page, x + i * GLYPH_SIZE, y, text[i]);
		glEnd ();
		start = end;
	}

	glDisable (GL_BLEND);
	glTexEnvf (GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glColor4f (1, 1, 1, 1);
}

void BDD3_DrawGlyph (int x, int y, unsigned codepoint, byte r, byte g, byte b)
{
	if (codepoint != ' ')
		BDD3_DrawCodepoints (x, y, &codepoint, 1, r, g, b);
}

void BDD3_DrawText (int x, int y, const char *str, int maxchars, byte r, byte g, byte b)
{
	unsigned buf[128];
	int n;

	while (*str && maxchars > 0)
	{
		for (n = 0; *str && n < maxchars && n < (int) countof (buf); n++)
			buf[n] = BDD3_DecodeChar (&str);
		BDD3_DrawCodepoints (x, y, buf, n, r, g, b);
		x += n * GLYPH_SIZE;
		maxchars -= n;
	}
}

/*
==============================================================================

LANGUAGE SELECTION

On PC the launcher reads languages.txt, saves the chosen line number (from 0) as
"language,N" in settings.txt, and starts the game with "-language <file>".
There is no launcher here, so the engine reads and writes the same files.

==============================================================================
*/

#define MAX_LANGUAGES	32

static bdd3_language_t	languages[MAX_LANGUAGES];
static int				numlanguages;
static int				curlanguage;

int BDD3_NumLanguages (void)
{
	return numlanguages;
}

const bdd3_language_t *BDD3_Language (int index)
{
	return index >= 0 && index < numlanguages ? &languages[index] : NULL;
}

int BDD3_CurrentLanguage (void)
{
	return curlanguage;
}

static char *BDD3_Trim (char *s)
{
	char *end;

	while (*s && q_isspace (*s))
		s++;
	end = s + strlen (s);
	while (end > s && q_isspace (end[-1]))
		*--end = 0;
	return s;
}

// languages.txt is Latin-1; the glyph code needs UTF-8
static void BDD3_Latin1ToUTF8 (const char *in, char *out, size_t outsize)
{
	size_t n = 0;

	for (; *in && n + 3 < outsize; in++)
	{
		byte c = *in;
		if (c < 0x80)
			out[n++] = c;
		else
		{
			out[n++] = 0xC0 | (c >> 6);
			out[n++] = 0x80 | (c & 0x3F);
		}
	}
	out[n] = 0;
}

static void BDD3_ReadLanguageList (void)
{
	char	line[256], *comma;
	FILE	*f = fopen (va ("%s/languages.txt", com_basedir), "rb");

	numlanguages = 0;
	if (!f)
		return;
	while (numlanguages < MAX_LANGUAGES && fgets (line, sizeof (line), f))
	{
		comma = strrchr (line, ',');
		if (!comma)
			continue;
		*comma = 0;
		BDD3_Latin1ToUTF8 (BDD3_Trim (line), languages[numlanguages].name, sizeof (languages[0].name));
		q_strlcpy (languages[numlanguages].file, BDD3_Trim (comma + 1), sizeof (languages[0].file));
		numlanguages++;
	}
	fclose (f);
}

static int BDD3_FindLanguage (const char *file)
{
	int i;
	for (i = 0; i < numlanguages; i++)
		if (!q_strcasecmp (languages[i].file, file))
			return i;
	return -1;
}

static void BDD3_LoadLanguage (const char *file)
{
	LOC_LoadFile (va ("localization/%s", file));
	BDD3_SetGlyphFontForLanguage (file);
}

void BDD3_InitLanguage (void)
{
	char		line[256];
	const char	*file;
	int			i;
	FILE		*f;

	BDD3_ReadLanguageList ();
	// the launcher (AVIAO3.exe 0x9010) picks the first line when nothing is saved
	file = numlanguages ? languages[0].file : "loc_english.txt";

	i = COM_CheckParm ("-language");
	if (i && i < com_argc - 1)
		file = com_argv[i + 1];
	else if ((f = fopen (va ("%s/settings.txt", com_basedir), "rb")) != NULL)
	{
		while (fgets (line, sizeof (line), f))
			if (!strncmp (line, "language,", 9) && BDD3_Language (atoi (line + 9)))
				file = BDD3_Language (atoi (line + 9))->file;
		fclose (f);
	}

	curlanguage = BDD3_FindLanguage (file);
	BDD3_LoadLanguage (file);
}

void BDD3_SelectLanguage (int index)
{
	const bdd3_language_t	*lang = BDD3_Language (index);
	char					line[256], *keep = NULL;
	size_t					len = 0;
	FILE					*f;

	if (!lang)
		return;
	curlanguage = index;
	BDD3_LoadLanguage (lang->file);

	// keep any other settings the launcher stored
	f = fopen (va ("%s/settings.txt", com_basedir), "rb");
	if (f)
	{
		while (fgets (line, sizeof (line), f))
		{
			size_t n = strlen (line);
			char *grown;
			if (!strncmp (line, "language,", 9))
				continue;
			grown = (char *) realloc (keep, len + n);
			if (!grown)
				break;
			keep = grown;
			memcpy (keep + len, line, n);
			len += n;
		}
		fclose (f);
	}
	f = fopen (va ("%s/settings.txt", com_basedir), "wb");
	if (f)
	{
		fprintf (f, "language,%d\n", index);
		if (len)
			fwrite (keep, 1, len, f);
		fclose (f);
	}
	else
		Con_Printf ("Couldn't save the language to settings.txt\n");
	free (keep);
}

#ifdef __SWITCH__
/*
==============================================================================

CONTROLLER BUTTONS (port only)

The PC game saves and loads with F2, F3, F6 and F9 and binds no controller button to
them, and its texts name those keys. Here buttons without a job get them, and the
texts name the buttons. The files of the game are not changed.

==============================================================================
*/

static const struct { int fkey, button; } savebuttons[] =
{
	{K_F2, K_LTHUMB},	// save menu
	{K_F3, K_RTHUMB},	// load menu
	{K_F6, K_XBUTTON},	// quicksave
	{K_F9, K_YBUTTON},	// quickload; the one button that is not next to A (jump)
};

static const struct { int key; const char *name; } buttonnames[] =
{
	{K_ABUTTON, "A"}, {K_BBUTTON, "B"}, {K_XBUTTON, "X"}, {K_YBUTTON, "Y"},
	{K_LSHOULDER, "L"}, {K_RSHOULDER, "R"}, {K_LTRIGGER, "ZL"}, {K_RTRIGGER, "ZR"},
	{K_LTHUMB, "L3"}, {K_RTHUMB, "R3"},
};

// the button that does the same as a key, or NULL
static const char *BDD3_ButtonForKey (int key)
{
	const char	*bind = keybindings[0][key];
	size_t		i;

	if (!bind || !*bind)
		return NULL;
	for (i = 0; i < countof (buttonnames); i++)
	{
		const char *other = keybindings[0][buttonnames[i].key];
		if (other && !strcmp (other, bind))
			return buttonnames[i].name;
	}
	return NULL;
}

void BDD3_BindButtons_f (void)
{
	size_t i;

	for (i = 0; i < countof (savebuttons); i++)
	{
		const char *bind = keybindings[0][savebuttons[i].fkey];
		const char *old = keybindings[0][savebuttons[i].button];

		if (!bind || !*bind || BDD3_ButtonForKey (savebuttons[i].fkey))
			continue;
		if (old && *old && strcmp (old, "use")) // "use" is the game's own dead binding for X
			continue;
		Key_SetBinding (savebuttons[i].button, bind, 0);
	}
}

const char *BDD3_ButtonText (const char *text)
{
	static char	out[1024];
	size_t		n = 0;

	while (*text && n < sizeof (out) - 8)
	{
		if (text[0] == 'F' && strchr ("2369", text[1]) && text[1] && !q_isdigit (text[2]))
		{
			const char *name = BDD3_ButtonForKey (K_F1 + text[1] - '1');
			if (name)
			{
				while (*name)
					out[n++] = *name++;
				text += 2;
				continue;
			}
		}
		out[n++] = *text++;
	}
	out[n] = 0;
	return out;
}

const char *BDD3_DialogText (const char *text, qboolean ask)
{
	static char	out[1024];
	size_t		n = 0;
	qboolean	yes = false, no = false;
	char		prev = 0;

	while (*text && n < sizeof (out) - 8)
	{
		if (!strncmp (text, "(y/n)", 5))
		{
			memcpy (out + n, "(A/B)", 5);
			n += 5;
			text += 5;
			yes = no = true;
			continue;
		}
		out[n] = *text;
		// "y=yes/n=no"; French has "o=oui", Italian "s=si", Russian once "n:"
		if (!q_isalpha (prev))
		{
			if (strchr ("yos", text[0]) && text[1] == '=')
				out[n] = 'A', yes = true;
			else if (text[0] == 'n' && (text[1] == '=' || text[1] == ':'))
				out[n] = 'B', no = true;
		}
		prev = *text++;
		n++;
	}
	out[n] = 0;
	if (ask && !(yes && no))
	{
		const char *y = LOC_GetRawString ("$menu_yes"), *x = LOC_GetRawString ("$menu_no");
		q_strlcat (out, va ("\n\nA = %s   B = %s", y ? y : "yes", x ? x : "no"), sizeof (out));
	}
	return out;
}
#endif
