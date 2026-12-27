/*
bdd3_text.h -- BRAZILIAN DRUG DEALER 3 text drawing

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

See the GNU General Public License for more details.
*/
#ifndef BDD3_TEXT_H
#define BDD3_TEXT_H

/*
The game's engine does not draw text with gfx/conchars. It decodes strings as
UTF-8 and draws 16x16 cells from the atlas pages fonts/glyphs<font>_<page>.png.
See docs/REVERSE-ENGINEERING.md, "Text".
*/

qboolean BDD3_GlyphsActive (void);		// false if the atlas is missing (then conchars are used)
void BDD3_SetGlyphFont (int font);		// 0 = default, 1 = Chinese/Japanese/Korean
void BDD3_SetGlyphFontForLanguage (const char *locfile);

unsigned BDD3_DecodeChar (const char **str);	// next code point; advances *str
int BDD3_CountChars (const char *str);

void BDD3_DrawGlyph (int x, int y, unsigned codepoint, byte r, byte g, byte b);
void BDD3_DrawText (int x, int y, const char *str, int maxchars, byte r, byte g, byte b);
unsigned BDD3_LegacyChar (int num);		// conchars index -> code point

/* language selection (settings.txt / languages.txt, shared with the PC launcher) */
typedef struct
{
	char	name[64];
	char	file[64];
} bdd3_language_t;

int BDD3_NumLanguages (void);
const bdd3_language_t *BDD3_Language (int index);
int BDD3_CurrentLanguage (void);
void BDD3_InitLanguage (void);			// called instead of loading loc_english.txt
void BDD3_SelectLanguage (int index);	// load strings + font, and save the choice

#ifdef __SWITCH__
/* controller buttons in place of the keyboard keys the game's texts name */
void BDD3_BindButtons_f (void);							// console command, after quake.rc
const char *BDD3_ButtonText (const char *text);			// F2, F3, F6, F9 -> the buttons bound to the same thing
const char *BDD3_DialogText (const char *text, qboolean ask);	// y/n -> A/B
#endif

#endif
