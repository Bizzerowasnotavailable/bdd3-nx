/*
bdd3_menu.h -- BRAZILIAN DRUG DEALER 3 menus

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

See the GNU General Public License for more details.
*/
#ifndef BDD3_MENU_H
#define BDD3_MENU_H

extern qboolean	bdd3_drawgameover;	// SCR_UpdateScreen draws the game-over menu
extern qboolean	bdd3_horde;			// playing a horda_* map from the mg1 folder

enum
{
	GAMEOVER_QUICKLOAD,
	GAMEOVER_LOAD,
	GAMEOVER_RESTART,
	GAMEOVER_ITEMS
};

void BDD3_GameOver_Draw (void);
int BDD3_GameOverMenu (void);		// modal; returns the chosen GAMEOVER_* item

qboolean BDD3_HordeSwitch (const char *map);	// true if "map" must be run again after a "game" command

#endif
