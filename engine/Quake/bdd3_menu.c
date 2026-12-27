/*
bdd3_menu.c -- BRAZILIAN DRUG DEALER 3 menus

Included at the end of menu.c, because it uses that file's list and ticker helpers.
Layouts, state changes and console commands follow the PC executable. The function
addresses are in docs/REVERSE-ENGINEERING.md.

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

See the GNU General Public License for more details.
*/

/*
==============================================================================

SHARED DRAWING

==============================================================================
*/

/*
================
M_Loc

Localised text for a menu. fallback is upstream's English text. Most English
strings keep upstream's padding; the ones that do not start at the left edge, as
on PC.
================
*/
const char *M_Loc (const char *key, const char *fallback)
{
	const char *value = LOC_GetRawString (key);
	return value ? value : fallback;
}

// the PC engine centres by byte count, so accented titles sit slightly to the left
void M_DrawLocTitle (int y, const char *text)
{
	M_PrintWhite ((40 - (int) strlen (text)) * 4, y, text);
}

static void M_DrawPlaque (void)
{
	M_DrawTransPic (16, 4, Draw_CachePic ("gfx/qplaque.lmp"));
}

static void M_DrawDot (int cursor)
{
	int f = (int) (realtime * 10) % 6;
	M_DrawTransPic (44, 24 + cursor * 20, Draw_CachePic (va ("gfx/menudot%i.lmp", f + 1)));
}

// big menu items: text at 1.5x scale, 20 pixels apart
static void M_BeginBigItems (void)
{
	glPushMatrix ();
	glScalef (1.5f, 1.5f, 1.5f);
}

static void M_DrawBigItem (int row, const char *text)
{
	M_Print (48, (32 + row * 20) * 2 / 3, text);
}

static void M_EndBigItems (void)
{
	glPopMatrix ();
}

static void M_DrawWrappedText (int x0, int y, const char *text, int cols)
{
	int x = x0, col = 0;

	while (*text)
	{
		unsigned c = BDD3_DecodeChar (&text);
		if (c == '\r')
			continue;
		if (c == '\n')
		{
			x = x0;
			y += 8;
			col = 0;
			if (*text == ' ')
				text++;
			continue;
		}
		if (col >= cols)
		{
			x = x0;
			y += 8;
			col = 0;
		}
		BDD3_DrawGlyph (x, y, c, 255, 255, 255);
		x += 8;
		col++;
	}
}

static qboolean M_IsBackKey (int key)
{
	return key == K_ESCAPE || key == K_BBUTTON || key == K_MOUSE4 || key == K_MOUSE2;
}

static qboolean M_IsEnterKey (int key)
{
	return key == K_ENTER || key == K_KP_ENTER || key == K_ABUTTON || key == K_MOUSE1;
}

static qboolean M_MoveCursor (int key, int *cursor, int count)
{
	if (key == K_UPARROW)
		*cursor = *cursor > 0 ? *cursor - 1 : count - 1;
	else if (key == K_DOWNARROW)
		*cursor = *cursor < count - 1 ? *cursor + 1 : 0;
	else
		return false;
	S_LocalSound ("misc/menu1.wav");
	return true;
}

/*
==============================================================================

HORDE MODE

Horde maps live in the mg1 folder. The map command switches folders by itself.

==============================================================================
*/

qboolean bdd3_horde;

qboolean BDD3_HordeSwitch (const char *map)
{
	qboolean wanted = strstr (map, "horda_") != NULL;

	if (wanted == bdd3_horde)
		return false;
	bdd3_horde = wanted;
	Cbuf_AddText (wanted ? "game mg1\n" : "game id1\n");
	Cbuf_AddText (va ("map \"%s\"\n", map));
	return true;
}

// loading and saving are off in horde mode
static qboolean M_HordeBlocksSaves (void)
{
	if (!bdd3_horde)
		return false;
	SCR_ModalMessage (LOC_GetString ("$horde_load_save_disabled"), 4.0f);
	return true;
}

/*
==============================================================================

CAMPAIGN AND HORDE MENUS

Searchable lists read from campaign.json and horde.json: [{"name": map, "data": description}]

==============================================================================
*/

#define MAX_VIS_JSONMAPS	17

typedef struct
{
	const char		*file;
	const char		*titlekey;
	enum m_state_e	state;
	json_t			*json;
	mapitem_t		*items;
	int				*filtered;
	menulist_t		list;
	menuticker_t	ticker;
	int				prev_cursor;
	qboolean		scrollbar_grab;
} jsonmaps_t;

static jsonmaps_t campaignmenu = {"campaign.json", "$menu_campaign", m_campaign};
static jsonmaps_t hordemenu = {"horde.json", "$menu_horde", m_horde};
static jsonmaps_t *jsonmaps_active; // for M_JsonMaps_Match

static json_t *M_LoadJson (const char *file)
{
	char	*text = (char *) COM_LoadMallocFile (file, NULL);
	json_t	*json = JSON_Parse (text);

	if (!text)
		Con_Printf ("Couldn't load %s\n", file);
	else if (!json)
		Con_Printf ("Couldn't parse %s\n", file);
	free (text);
	return json;
}

static void M_JsonMaps_Refilter (jsonmaps_t *m)
{
	int i;

	VEC_CLEAR (m->filtered);
	for (i = 0; i < (int) VEC_SIZE (m->items); i++)
		if (!m->list.search.len ||
			q_strcasestr (m->items[i].name, m->list.search.text) ||
			q_strcasestr (LOC_GetString (m->items[i].date), m->list.search.text))
			VEC_PUSH (m->filtered, i);

	m->list.numitems = VEC_SIZE (m->filtered);
	m->list.cursor = CLAMP (0, m->list.cursor, q_max (0, m->list.numitems - 1));
	M_List_CenterCursor (&m->list);
}

static void M_JsonMaps_Open (jsonmaps_t *m)
{
	key_dest = key_menu;
	m_state = m->state;
	m_entersound = true;

	if (!m->json && (m->json = M_LoadJson (m->file)) != NULL && m->json->root->type == JSON_ARRAY)
	{
		const jsonentry_t *e;
		for (e = m->json->root->firstchild; e; e = e->next)
		{
			mapitem_t item;
			item.name = JSON_FindString (e, "name");
			item.date = JSON_FindString (e, "data");
			item.active = false;
			if (!item.name)
				continue;
			if (!item.date)
				item.date = "";
			VEC_PUSH (m->items, item);
		}
	}
	if (!descriptionsParsed)
		ExtraMaps_ParseDescriptions (); // sets the width of the name column

	memset (&m->list, 0, sizeof (m->list));
	m->list.viewsize = MAX_VIS_JSONMAPS;
	m->list.search.maxlen = 32;
	m->scrollbar_grab = false;
	M_Ticker_Init (&m->ticker);
	M_JsonMaps_Refilter (m);
	IN_UpdateGrabs ();
}

void M_Menu_Campaign_f (void)
{
	M_JsonMaps_Open (&campaignmenu);
}

void M_Menu_Horde_f (void)
{
	M_JsonMaps_Open (&hordemenu);
}

static void M_JsonMaps_Draw (jsonmaps_t *m)
{
	const int	x = 16, y = 32, cols = 36;
	int			i, first, count;

	if (!keydown[K_MOUSE1])
		m->scrollbar_grab = false;
	if (m->prev_cursor != m->list.cursor)
	{
		m->prev_cursor = m->list.cursor;
		M_Ticker_Init (&m->ticker);
	}
	else
		M_Ticker_Update (&m->ticker);

	Draw_String (x, 4, LOC_GetString (m->titlekey));
	M_DrawQuakeBar (x - 8, 16, cols + 2);

	M_List_GetVisibleRange (&m->list, &first, &count);
	for (i = 0; i < count; i++)
	{
		const mapitem_t	*item = &m->items[m->filtered[first + i]];
		qboolean		selected = first + i == m->list.cursor;

		M_PrintScroll2 (x, y + i * 8, (cols - 2) * 8, item->name, LOC_GetString (item->date),
			selected ? m->ticker.scroll_time : 0.0);
		if (selected)
			M_DrawArrowCursor (x - 8, y + i * 8);
	}

	if (M_List_GetOverflow (&m->list) > 0)
	{
		M_List_DrawScrollbar (&m->list, x + cols * 8 - 8, y);
		if (m->list.scroll > 0)
			M_DrawEllipsisBar (x, y - 8, cols);
		if (m->list.scroll + m->list.viewsize < m->list.numitems)
			M_DrawEllipsisBar (x, y + m->list.viewsize * 8, cols);
	}

	if (m->list.search.len > 0)
	{
		M_DrawTextBox (16, 176, 32, 1);
		M_Print (24, 184, m->list.search.text);
		M_DrawCharacter (24 + 8 * m->list.search.len, 184,
			m->list.numitems ? 10 + ((int) (realtime * 4) & 1) : 11);
	}
}

static qboolean M_JsonMaps_Match (int index, char initial)
{
	return q_tolower (jsonmaps_active->items[jsonmaps_active->filtered[index]].name[0]) == initial;
}

static void M_JsonMaps_Mousemove (jsonmaps_t *m, int cy)
{
	cy -= 32;
	if (m->scrollbar_grab)
	{
		if (!keydown[K_MOUSE1])
		{
			m->scrollbar_grab = false;
			return;
		}
		M_List_UseScrollbar (&m->list, cy);
	}
	M_List_Mousemove (&m->list, cy);
}

// returns the chosen map, or NULL
static const char *M_JsonMaps_Key (jsonmaps_t *m, int key);

// M_SearchOSK types through the open list's key handler
static void M_JsonMaps_TypeKey (int key)
{
	M_JsonMaps_Key (jsonmaps_active, key);
}

static const char *M_JsonMaps_Key (jsonmaps_t *m, int key)
{
	listsearch_t *search = &m->list.search;

	jsonmaps_active = m;

#ifdef __SWITCH__
	if (key == K_YBUTTON)
	{
		M_SearchOSK (M_JsonMaps_TypeKey, search->text);
		return NULL;
	}
#endif
	if (key >= 32 && key < 127 && !keydown[K_CTRL])
	{
		if (search->len < search->maxlen)
		{
			search->text[search->len++] = key;
			search->text[search->len] = 0;
			M_JsonMaps_Refilter (m);
		}
		return NULL;
	}
	if (m->scrollbar_grab)
	{
		if (M_IsBackKey (key))
			m->scrollbar_grab = false;
		return NULL;
	}
	if (m->list.numitems > 0)
	{
		if (M_List_Key (&m->list, key))
			return NULL;
		if (M_List_CycleMatch (&m->list, key, M_JsonMaps_Match))
			return NULL;
		if (M_Ticker_Key (&m->ticker, key))
			return NULL;
	}

	if (key == K_BACKSPACE || (key == K_ESCAPE && search->len > 0))
	{
		if (search->len > 0)
		{
			search->len = key == K_ESCAPE ? 0 : search->len - 1;
			search->text[search->len] = 0;
			M_JsonMaps_Refilter (m);
		}
		return NULL;
	}
	if (M_IsBackKey (key))
	{
		M_Menu_SinglePlayer_f ();
		return NULL;
	}
	if (key == K_MOUSE1 && m_mousex >= 16 + 35 * 8 - 8 && M_List_UseScrollbar (&m->list, m_mousey - 32))
	{
		m->scrollbar_grab = true;
		return NULL;
	}
	if (M_IsEnterKey (key))
	{
		if (m->list.numitems > 0)
			return m->items[m->filtered[m->list.cursor]].name;
		S_LocalSound ("misc/menu3.wav");
	}
	return NULL;
}

static void M_Campaign_Key (int key)
{
	const char *map = M_JsonMaps_Key (&campaignmenu, key);
	if (!map)
		return;
	M_SetSkillMenuMap (map);
	M_Menu_Skill_f ();
}

static void M_Horde_Key (int key)
{
	const char *map = M_JsonMaps_Key (&hordemenu, key);
	if (map)
		Cbuf_AddText (va ("map %s.bsp\n", map));
}

/*
==============================================================================

LORE AND HELP MENUS

Trees read from lore.json and help.json. A node with Children and Titles is a list;
a list whose first entry has an Image is a full-screen page.

==============================================================================
*/

#define MAX_PAGE_DEPTH	16

typedef struct
{
	const char			*file;
	const char			*titlekey;
	enum m_state_e		state;
	qboolean			big;				// 1.5x items (lore) or normal size (help)
	json_t				*json;
	const jsonentry_t	*path[MAX_PAGE_DEPTH];	// Children arrays from the root to the open one
	int					cursors[MAX_PAGE_DEPTH];
	int					depth;
} pagemenu_t;

static pagemenu_t loremenu = {"lore.json", "$menu_lore", m_lore, true};
static pagemenu_t helpmenu = {"help.json", "$menu_how_to_play", m_help, false};

static void M_Pages_Open (pagemenu_t *m)
{
	key_dest = key_menu;
	m_state = m->state;
	m_entersound = true;
	m->depth = 0;
	m->cursors[0] = 0;
	if (!m->json && (m->json = M_LoadJson (m->file)) != NULL)
	{
		const jsonentry_t *menus = JSON_Find (m->json->root, "Menus", JSON_OBJECT);
		m->path[0] = menus ? JSON_Find (menus, "Children", JSON_ARRAY) : NULL;
	}
	IN_UpdateGrabs ();
}

void M_Menu_Lore_f (void)
{
	M_Pages_Open (&loremenu);
}

void M_Menu_Help_f (void)
{
	M_Pages_Open (&helpmenu);
}

static const jsonentry_t *M_Pages_Item (const pagemenu_t *m, int index)
{
	const jsonentry_t *e = m->path[m->depth] ? m->path[m->depth]->firstchild : NULL;
	while (e && index-- > 0)
		e = e->next;
	return e;
}

static int M_Pages_Count (const pagemenu_t *m)
{
	int n = 0;
	while (M_Pages_Item (m, n))
		n++;
	return n;
}

static const char *M_Pages_Image (const pagemenu_t *m)
{
	const jsonentry_t *e = M_Pages_Item (m, 0);
	return e ? JSON_FindString (e, "Image") : NULL;
}

static void M_Pages_DrawImage (const char *image, const char *subtitle)
{
	qpic_t		*pic = Draw_CachePic (LOC_GetString (image));
	int			width = 0, widest = 0, height = 8;
	const char	*text, *s;

	M_DrawTransPic (160 - pic->width / 2, 0, pic);
	if (!subtitle)
		return;

	// The last line does not count towards the width, as on PC: a one-line
	// subtitle starts in the middle of the screen.
	text = LOC_GetString (subtitle);
	for (s = text; *s; )
	{
		const char	*prev = s;
		unsigned	c = BDD3_DecodeChar (&s);
		if (c == '\n')
		{
			if (prev > text && prev[-1] == ' ')
				width -= 8;
			if (*s == ' ')
				width -= 8;
			widest = q_max (widest, width);
			width = 0;
			height += 8;
		}
		else
			width += 8;
	}
	M_DrawWrappedText (q_max (0, (320 - widest) / 2), 192 - height, text, 48);
}

static void M_Pages_Draw (pagemenu_t *m)
{
	const char			*image = M_Pages_Image (m);
	const jsonentry_t	*e;
	int					row = 0;

	M_DrawPlaque ();
	if (image)
	{
		M_Pages_DrawImage (image, JSON_FindString (M_Pages_Item (m, 0), "SubTitle"));
		return;
	}

	Draw_String (72, 4, LOC_GetString (m->titlekey));
	if (m->big)
		M_BeginBigItems ();
	for (e = M_Pages_Item (m, 0); ; e = e->next, row++)
	{
		const char *title = e ? JSON_FindString (e, "Title") : "$menu_back";
		if (title && m->big)
			M_DrawBigItem (row, LOC_GetString (title));
		else if (title)
			M_Print (72, 32 + row * 20, LOC_GetString (title));
		if (!e)
			break;
	}
	if (m->big)
		M_EndBigItems ();
	M_DrawDot (m->cursors[m->depth]);
}

static void M_Pages_Back (pagemenu_t *m)
{
	if (m->depth > 0)
	{
		m->depth--;
		m_entersound = true;
	}
	else
		M_Menu_Main_f ();
}

static void M_Pages_Key (pagemenu_t *m, int key)
{
	const jsonentry_t	*item, *children;
	int					*cursor = &m->cursors[m->depth];

	if (M_IsBackKey (key))
	{
		M_Pages_Back (m);
		return;
	}
	if (M_Pages_Image (m))
	{
		if (M_IsEnterKey (key))
			M_Pages_Back (m);
		return;
	}
	if (M_MoveCursor (key, cursor, M_Pages_Count (m) + 1))
		return;
	if (!M_IsEnterKey (key))
		return;

	item = M_Pages_Item (m, *cursor);
	if (!item)
	{
		M_Pages_Back (m); // the "back" row
		return;
	}
	children = JSON_Find (item, "Children", JSON_ARRAY);
	if (children && m->depth < MAX_PAGE_DEPTH - 1)
	{
		m->depth++;
		m->path[m->depth] = children;
		m->cursors[m->depth] = 0;
		m_entersound = true;
	}
}

static void M_Pages_Mousemove (pagemenu_t *m, int cy)
{
	if (!M_Pages_Image (m))
		M_UpdateCursor (cy, 32, 20, M_Pages_Count (m) + 1, &m->cursors[m->depth]);
}

/*
==============================================================================

LANGUAGES MENU

==============================================================================
*/

#define MAX_VIS_LANGUAGES	19

static menulist_t languagelist;

void M_Menu_Languages_f (void)
{
	key_dest = key_menu;
	m_state = m_languages;
	m_entersound = true;
	memset (&languagelist, 0, sizeof (languagelist));
	languagelist.viewsize = MAX_VIS_LANGUAGES;
	languagelist.numitems = BDD3_NumLanguages ();
	languagelist.cursor = q_max (0, BDD3_CurrentLanguage ());
	M_List_CenterCursor (&languagelist);
	IN_UpdateGrabs ();
}

static void M_Languages_Draw (void)
{
	int i, first, count;

	Draw_String (16, 4, LOC_GetString ("$menu_languages"));
	M_DrawQuakeBar (8, 16, 38);
	if (!languagelist.numitems)
		return;
	M_List_GetVisibleRange (&languagelist, &first, &count);
	for (i = 0; i < count; i++)
	{
		M_Print (16, 32 + i * 8, BDD3_Language (first + i)->name);
		if (first + i == languagelist.cursor)
			M_DrawArrowCursor (8, 32 + i * 8);
	}
}

static void M_Languages_Key (int key)
{
	if (M_IsBackKey (key))
	{
		M_Menu_Options_f ();
		return;
	}
	if (!languagelist.numitems || M_List_Key (&languagelist, key))
		return;
	if (M_IsEnterKey (key))
	{
		BDD3_SelectLanguage (languagelist.cursor);
		M_Menu_Main_f ();
	}
}

/*
==============================================================================

CONTROLLER MENU

==============================================================================
*/

extern cvar_t joy_deadzone_look, joy_deadzone_move, joy_outer_threshold_look, joy_outer_threshold_move;
extern cvar_t joy_deadzone_trigger, joy_sensitivity_yaw, joy_sensitivity_pitch, joy_exponent, joy_exponent_move;
extern cvar_t joy_invert, joy_swapmovelook, joy_enable;

static const struct
{
	const char	*key;
	const char	*fallback;
	cvar_t		*cvar;
	float		max;	// 0 = on/off
	float		step;
} controlleritems[] =
{
	{"$menu_controller_deadzone_look",			"Look Deadzone",	&joy_deadzone_look,			1,		0.01f},
	{"$menu_controller_deadzone_move",			"Move Deadzone",	&joy_deadzone_move,			1,		0.01f},
	{"$menu_controller_outer_threshold_look",	"Look Threshold",	&joy_outer_threshold_look,	1,		0.01f},
	{"$menu_controller_outer_threshold_move",	"Move Threshold",	&joy_outer_threshold_move,	1,		0.01f},
	{"$menu_controller_deadzone_trigger",		"Trigger Deadzone",	&joy_deadzone_trigger,		1,		0.01f},
	{"$menu_controller_sensitivity_yaw",		"Yaw Sens.",		&joy_sensitivity_yaw,		360,	1},
	{"$menu_controller_sensitivity_pitch",		"Pitch Sens.",		&joy_sensitivity_pitch,		360,	1},
	{"$menu_controller_exponent",				"Exponent",			&joy_exponent,				10,		0.1f},
	{"$menu_controller_exponent_move",			"Move Exp.",		&joy_exponent_move,			10,		0.1f},
	{"$menu_controller_invert",					"Invert",			&joy_invert,				0,		0},
	{"$menu_controller_swapmovelook",			"Swap",				&joy_swapmovelook,			0,		0},
	{"$menu_controller_enable",					"Enable",			&joy_enable,				0,		0},
};

static int controller_cursor;

void M_Menu_Controller_f (void)
{
	key_dest = key_menu;
	m_state = m_controller;
	m_entersound = true;
	IN_UpdateGrabs ();
}

static void M_Controller_Draw (void)
{
	int i;

	M_DrawLocTitle (4, M_Loc ("$menu_options", "OPTIONS"));
	M_DrawLocTitle (32, M_Loc ("$menu_controller_title", "Controller"));
	for (i = 0; i < (int) countof (controlleritems); i++)
	{
		int		y = 48 + i * 8;
		float	value = controlleritems[i].cvar->value;

		M_Print (16, y, M_Loc (controlleritems[i].key, controlleritems[i].fallback));
		if (controlleritems[i].max)
			M_DrawSlider (186, y, value / controlleritems[i].max, value, "%.3f");
		else
			M_DrawCheckbox (186, y, value != 0);
	}
	M_DrawArrowCursor (168, 48 + controller_cursor * 8);
}

static void M_Controller_Adjust (int dir)
{
	cvar_t	*cvar = controlleritems[controller_cursor].cvar;
	float	max = controlleritems[controller_cursor].max;

	S_LocalSound ("misc/menu3.wav");
	if (!max)
		Cvar_SetValue (cvar->name, !cvar->value);
	else
		Cvar_SetValue (cvar->name, CLAMP (0.001f, cvar->value + dir * controlleritems[controller_cursor].step, max));
}

static void M_Controller_Key (int key)
{
	if (M_IsBackKey (key))
		M_Menu_Options_f ();
	else if (M_MoveCursor (key, &controller_cursor, countof (controlleritems)))
		return;
	else if (key == K_LEFTARROW || key == K_MWHEELDOWN)
		M_Controller_Adjust (-1);
	else if (key == K_RIGHTARROW || key == K_MWHEELUP || M_IsEnterKey (key))
		M_Controller_Adjust (1);
}

/*
==============================================================================

GAME-OVER MENU

Shown by Host_AutoLoad when sv_autoload is 1 and the player restarts after dying.

==============================================================================
*/

qboolean	bdd3_drawgameover;
static int	gameover_cursor;

void BDD3_GameOver_Draw (void)
{
	GL_SetCanvas (CANVAS_MENU);
	M_DrawPlaque ();
	M_BeginBigItems ();
	M_DrawBigItem (GAMEOVER_QUICKLOAD, M_Loc ("$menu_quickload", "Quickload"));
	M_DrawBigItem (GAMEOVER_LOAD, M_Loc ("$menu_standardload", "Normal Load"));
	M_DrawBigItem (GAMEOVER_RESTART, M_Loc ("$menu_restart", "Restart"));
	Draw_String (72, 4, M_Loc ("$menu_gameover", "Game Over")); // scaled too, as on PC
	M_EndBigItems ();
	M_DrawDot (gameover_cursor);
}

int BDD3_GameOverMenu (void)
{
	int lastkey, lastchar;

	S_ClearBuffer ();
	for (;;)
	{
		realtime = Sys_DoubleTime ();
		Key_BeginInputGrab ();
		Sys_SendKeyEvents ();
		Key_GetGrabbedInput (&lastkey, &lastchar);
		Key_EndInputGrab ();
		if (lastkey == K_ENTER || lastkey == K_KP_ENTER || lastkey == K_ABUTTON)
			return gameover_cursor;
		M_MoveCursor (lastkey, &gameover_cursor, GAMEOVER_ITEMS);

		bdd3_drawgameover = true;
		SCR_UpdateScreen ();
		bdd3_drawgameover = false;
		Sys_Sleep (16);
	}
}
