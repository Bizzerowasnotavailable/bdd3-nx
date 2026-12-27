# Reverse engineering notes

What the PC game does, how the port does the same thing, and how sure we are.

The game is **not** remade. The levels, enemies, weapons and rules are in the
game's own `progs.dat`, which the port runs unchanged from your files. Only the
engine around it is rebuilt from source: the PC engine is a private fork of an
open-source engine, so the port takes the public source and adds the fork's
changes back.

Those changes were read from the user's own copy of `AVIAO3GAME.exe`
(2,287,104 bytes, 64-bit) and `AVIAO3.exe` (the launcher) with capstone and
rz-ghidra. Neither file, nor any code taken from them, is in the repo. Addresses
below are offsets from the module base (RVAs).

**How to read the "Basis" column**

| Mark | Meaning |
| --- | --- |
| code | Read from the disassembled or decompiled exe |
| data | Read from the game's own files |
| assumed | Fits what we saw, but nothing in the exe or data proves it |

"Basis" says how we know what the PC game does. It does not say the port was
seen doing it; that is in [What was run](#what-was-run).

## Engine

| Fact | Basis |
| --- | --- |
| The engine is QSS-M 1.6.2, a Quake 1 engine (QuakeSpasm family, GPL-2.0) | code (version string, matching functions) |
| `AVIAO3.exe` is only a launcher: it picks the language, then starts the engine with `-language <file>` | code |
| Launcher and engine talk over the pipe `\\.\pipe\Aviaozinho` (achievements, stats, language list) | code |
| `progs.dat`: version 6, 3,338 functions, 39,436 statements | data |

The port is built from:

| Part | Source |
| --- | --- |
| Engine | [QSS-M 1.6.5](https://github.com/timbergeron/QSS-M), the closest public release |
| Switch start-up, file system and platform files, GL loader | [Quakespasm-NX-Modern](https://github.com/Thorhax/Quakespasm-NX-Modern) |
| Fork behaviour (text, menus, horde, builtins) | Rebuilt from this page: `bdd3_text.c`, `bdd3_menu.c`, `menu.c`, `host*.c`, `pr_cmds.c` |
| deko3d renderer | New: `nx_dk.c`, `engine/shaders/` |

## QuakeC builtins

The game's `progs.dat` names 96 builtins. All but two have the same number and
meaning as in QSS-M.

| Builtin | PC | Port | Basis |
| --- | --- | --- | --- |
| `#50 unlock_achievement(string)` | 0xfdb30. Sends the name to the launcher. Does nothing when `sv_cheats` is on. Called from 3 places | Writes it to the log only (there is no Steam) | code |
| `#71 update_stat(string, float)` | 0xfdb90. Sends a stat to the launcher. Never called | Same, log only | code |
| `ex_draw_*`, `ex_bot_*`, `ex_localsound`, `ex_walkpathtogoal` | Declared, never called | Not needed | data |

## Text

Stock QSS-M draws text with Quake's 256-character `conchars`. The fork draws all
of it from Unicode glyph images in `id1/fonts/`.

| Behaviour | PC | Basis |
| --- | --- | --- |
| 20 glyph pages, one per Unicode range | table 0x1cad70, loader 0x37ac0 | code |
| Image layout: 128 columns of 16x16 cells, drawn 8x8 | 0x37b60 | code |
| Glyph with shadow | 0x37de0 | code |
| UTF-8 decoding | 0x37720 | code |
| Font 1 for both Chinese files, Japanese and Korean, font 0 for the rest | 0x379c0 | code |
| `M_DrawCharacter`, `Draw_String`, `M_Print`, wrapped text | 0x3aa70, 0x3acc0, 0xab500, 0xab650 | code |
| Titles are centred by byte count, so accented titles sit slightly left | menu functions | code |
| Title pictures are replaced by text | menu functions | code |

## Menus

| Menu | Draw / key functions | Basis |
| --- | --- | --- |
| Main | 0xad0e0 / 0xadad0 | code |
| Single player (campaign, levels, horde) | 0xae0e0 / 0xae920 | code |
| Skill | 0xb0de0 / 0xb14d0 | code |
| Multiplayer | 0xb1c80 | code |
| Mods | 0xb2420 | code |
| Options (14 rows; "extras" can be selected but is not drawn) | 0xb6510 / 0xb7cf0 | code |
| Controller (12 rows) | 0xbaef0 / 0xbbd30, change value 0xbabf0 | code |
| Campaign: `campaign.json`, 29 maps, type to search | 0xd3080 / 0xd3360 / 0xd3890 | code, data |
| Horde: `horde.json` | 0xd40c0 / 0xd43a0 / 0xd48d0 | code, data |
| Lore: `lore.json` | 0xd2310 | code, data |
| How to play: `help.json` | 0xd1d60 | code, data |
| Languages | 0xb2ba0 / 0xb2e80 / 0xb27f0 | code |
| Game over | 0x63290 / 0xd2950 | code |

Each menu was built on QSS-M's own menu code, then changed to match the
decompiled layout, cursor movement, sounds and console commands.

### Game over

`Host_AutoLoad` (0x7f8f0), called from the restart paths 0x7fd30 and 0x80070,
opens this menu when `sv_autoload` is 1. The game's `config.cfg` sets 1 but its
`autoexec.cfg` then sets 0, so on a stock install it never appears, on PC or
here. (Basis: code, data)

## Horde mode

`map` (0x7f1f0) looks for `horda_` in the map name. A horde map switches the game
folder with `game mg1`; any other map switches back with `game id1`. In horde
mode the load and save menus show `$horde_load_save_disabled` for 4 seconds
instead of opening. (Basis: code)

The horde menu only queues `map <name>.bsp`. It does not set the difficulty, so
horde uses the `skill` left by the last campaign game (Normal after a fresh start).
The horde script in `mg1/pak0.pak` plans each wave as if it were 2 waves later on
Hard and 4 later on Nightmare, but announces "boss wave" by the real number:

| Difficulty | Bosses come in waves | "Boss wave" is announced in |
| --- | --- | --- |
| Easy, Normal | 3, 6 | 3, 6 |
| Hard | 1, 4, 7 | 3, 6 |
| Nightmare | 2, 5, 7 | 3, 6 |

So a horde started after a Hard campaign has a boss in wave 1 and none in the
announced boss wave. PC does the same; the port keeps it. (Basis: code, data.
Worked out from the script for waves 1 to 7, not watched on PC)

## Questions

`SCR_ModalMessage` (0x63700) draws the question once, stops everything else and
waits without a time limit for `y`, `n`, Escape, or a controller's `A` or `B`. "New
game" asks this way when a game is running (0xae920). The game's texts name only
the `y` and `n` keys, so with a controller it looks frozen. The port waits the same
way, but puts `A` and `B` in the text (or adds a line with them) and keeps drawing
the question while it waits. (Basis: code, data)

## Language

| Behaviour | Basis |
| --- | --- |
| `languages.txt` lists `name,file` per line | data |
| `settings.txt` stores `language,N` | data |
| N counts from 0, and a missing entry means row 0 (Portuguese) | code: launcher 0x9010 (`atoi`, then select row N) |
| The in-game list came from the launcher through the pipe. The port reads `languages.txt` | code |

## Music

The engine plays loose files `id1/Music/track02.ogg` to `track32.ogg` (there is
no 22) as `music/trackNN`. `MusicPak.pk3` holds `sound/cdtracks/track002..011.ogg`,
a DarkPlaces path that this engine family does not read, so the file is unused on
PC too. (Basis: data, and QSS-M's source for the search path)

The port decodes Ogg Vorbis with the bundled public-domain `stb_vorbis`.

## Renderer

The PC game draws with OpenGL: old fixed-function calls plus a few GLSL programs
for the world, models, water, sky and gamma. The port keeps those engine files as
they are and implements the GL calls they make on top of deko3d.

| OpenGL on PC | deko3d in the port |
| --- | --- |
| `glBegin` ... `glEnd`, 2D, particles, sprites | Batched into a stream buffer, drawn with `ff.vert` / `ff.frag` |
| `glTexEnv` modes on two units, alpha test, fog | Switches in `ff.frag`, hardware alpha test |
| World, water, sky, model and gamma GLSL | Same formulas in `engine/shaders/`, compiled by `uam` at build time |
| Matrix stack, `glPushAttrib` | Kept on the CPU |
| Vertex and index buffers | GPU memory pools; replaced buffers are freed when the GPU is done with them |
| Lightmaps `E5BGR9` | Same format |
| Bottom-left origin, depth -1..1 | deko3d device flags, so no shader changes |
| Anti-aliasing (`vid_fsaa`), needs a restart | Multisampled image, resolved before the screen is shown, copied or read. 2x, 4x, 8x; changes at once |

Not done: compressed `.dds` textures (the game has none). `glShadeModel` has no effect, because the faces the engine draws
flat have one colour already.

One shader is written differently: the PC model shader leaves `main()` early for
outlines. On Switch that compiles to an instruction (`PRET`) that the Eden emulator
does not support, and Eden closes. The port uses branches with the same result.

The Mesa OpenGL path used for bring-up, which still had that early return, was
removed with the rest of the unused code (JOURNEY log 27). deko3d is the only
renderer now.

## Gaps and deviations

Things that differ from the PC game on purpose:

| Area | PC | Port |
| --- | --- | --- |
| Achievements and stats | Sent to Steam | Written to the log |
| Steam LAN, relay play, Workshop, launcher window | Present | Not possible on Switch |
| Mods entry | Opens a small menu with Workshop first | Opens the mods list directly |
| Yes/no questions | Text names only `y` and `n` | Names `A` and `B` |
| Save menu, load menu, quicksave, quickload | F2, F3, F6, F9; no controller button | Also left stick click, right stick click, `X`, `Y`, if those are free |
| Save hint (`qc_tutorial`) | Names the F keys | Names the buttons bound to the same commands |
| Main loop between frames | Spins (`sys_throttle 0`) | Sleeps 0.1 ms at a time |
| Glyph images | All 20 loaded at start (about 45 MB) | Loaded when first needed |
| Screen size | Chosen in the video menu | 1280x720 in handheld, 1920x1080 docked, follows the console. In handheld the UI scale cvars are multiplied by 720/1080, so menus, HUD and console keep the docked layout |
| Search boxes and name fields | Typed on a keyboard | Switch on-screen keyboard (`Y` in search boxes; `A` or `Y` on name fields); a keyboard still works |
| Horde row when Levels is hidden | Row and action do not match | Fixed |
| Skill menu's start-map flag after picking a level | Left over from the previous choice | Reset |

Still assumed or unchecked:

- The stray arrow after "languages" in Options was inferred from the string
  (`\r` is glyph 13), not seen on PC.
- Quake's special bracket and small-number characters are not in the glyph
  images. The port draws plain `[`, `]` and digits.
- Centred messages and notify lines are counted in characters, not bytes.
- No screen was compared side by side with the running PC game.

Oddities that are the PC game's own, so the port keeps them (Basis: code, data):

- `gl_nearest`, `r_oit` and `noaddons` in `autoexec.cfg` are unknown to the PC exe
  as well, so the console warns about them.
- Three maps place an `item_plasma_pickup`, which the game's `progs.dat` does not
  have, so the console prints "No spawn function".
- Horde takes its difficulty from the last campaign game, see [Horde mode](#horde-mode).
- The controller's `X` is bound to `use`. The engine only has `+use`, so `X` does
  nothing on PC. The port uses it for quicksave.

## What was run

| Part | State |
| --- | --- |
| Boot with the game files (early Mesa GL build, since removed) | Ran in Eden, confirmed by a person |
| Menus, lore and help pages, English, Russian and Japanese text (early Mesa GL build, since removed) | Ran in Eden, screenshots checked. Small text changes were made after that |
| deko3d renderer, menus | Ran in Eden |
| Campaign map (`start`) and horde map (`horda_favela`, up to the wave 3 boss) with deko3d | Ran in Eden, played by a person, no renderer errors in the logs |
| Horde started from the main menu and from inside a campaign game | Ran in Eden |
| Questions name `A` and `B` and are redrawn while they wait | Run in Eden and answered |
| Save and load buttons and their hint text | Quicksave and quickload work in Eden. The text was checked in all 16 languages with a test program |
| Per-run log | Works in Eden |
| Crash report | The tool that reads crash addresses was tested on a made-up log. **Not run yet** |
| Music, saving, loading, game over | Work in Eden, confirmed by a person |
| Switching back from horde to the campaign, anti-aliasing 2x, 4x and 8x | Work in Eden, confirmed by a person, no renderer errors in the logs |
| 720p handheld / 1080p docked, including dock/undock changes in a map | Work in Eden, confirmed by a person |
| Handheld UI size (scale cvars x height/1080) and face button names | Work in Eden, confirmed by a person |
| On-screen keyboard | Written and built. **Not run yet** |
| Real Switch hardware | **Not run yet** |
