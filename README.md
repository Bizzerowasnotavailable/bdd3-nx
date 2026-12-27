![BRAZILIAN DRUG DEALER 3 banner](banner.jpg)

# BDD3-NX

Nintendo Switch port (NRO) of **BRAZILIAN DRUG DEALER 3: I OPENED A PORTAL TO HELL IN THE FAVELA TRYING TO REVIVE MIT AIA I NEED TO CLOSE IT**, rendered with deko3d.

This is a 1:1 engine port, not a remake. The game's own `progs.dat`, maps, models,
sounds and menus files run unchanged from your copy. The engine is the open-source
one the PC game was forked from (QSS-M, a Quake 1 engine), with the fork's changes
added back.

This repository contains no game files. You supply your own copy of the game.

## Status

**About 99% of the game is reimplemented** (the average of the table below) and it
is playable: maps, combat, horde, music, saving and the game-over menu work in the
Eden emulator with the deko3d renderer. **It has not been tried on a real Switch
yet.**

It renders at 1280x720 in handheld mode and 1920x1080 when docked, and follows a
dock or undock change while running. Menus, HUD and console keep the same layout in
handheld as in docked. The on-screen keyboard is new and **has not been run yet**.
One hang in handheld mode is still being checked (see
[TODO.md](TODO.md#p0---needs-a-run-by-the-user)).

Known differences from the PC game:

- Achievements and stats go to the log. There is no Steam on Switch.
- No Steam LAN, relay play, Workshop or launcher window. These are left out of the
  percentage, because they cannot work here.
- The language is chosen in Options, not in the launcher.
- Yes/no questions and the save/load hint name controller buttons instead of `y`, `n`
  and F2, F3, F6, F9. The game files are not changed.
- Saving and loading have controller buttons (see [Controls](#controls)).

Bugs of the PC game are kept. The one you are most likely to notice: horde has no
difficulty menu and uses the difficulty of the last campaign game. After playing on
Hard or Nightmare, bosses come in the wrong waves. To avoid it, start a campaign
game on Normal first, or restart the game.

## Progress

"Reimplemented" is how much of what the PC game does is in the port. The last column
is what somebody has seen working.

```
System                        Source                         Reimplemented    Seen working in Eden
----------------------------  -----------------------------  ---------------  --------------------
Switch build, no make         xtask/                         ██████████ 100%  builds
QuakeC game logic             pr_*.c, the game's progs.dat   ██████████ 100%  campaign and horde
Glyph text, 16 languages      bdd3_text.c                    ██████████ 100%  3 languages
Main, options, other menus    menu.c, bdd3_menu.c            ██████████ 100%  yes
Campaign, horde menus         bdd3_menu.c                    ██████████ 100%  yes
Lore and how-to-play pages    bdd3_menu.c                    ██████████ 100%  yes
Horde mode                    bdd3_menu.c, host_cmd.c        ██████████ 100%  yes, up to wave 3
Saving and loading            host_cmd.c, menu.c             ██████████ 100%  yes
Game-over menu                bdd3_menu.c                    ██████████ 100%  yes
Music (Ogg Vorbis)            snd_vorbis_nx.c                ██████████ 100%  yes
deko3d renderer               nx_dk.c, engine/shaders/       ██████████ 100%  yes
Log and crash report          nx_log.c                       ██████████ 100%  log yes, crash no
Controller                    in_sdl.c                       █████████░  90%  yes
On-screen keyboard            nx_osk.c, menu.c               ██████████ 100%  not yet
720p/1080p by console mode    nx_dk.c, gl_vidsdl.c           ██████████ 100%  yes
```

Search boxes and name fields no longer need a keyboard: the port opens the Switch's
on-screen keyboard, see [Controls](#controls). A USB keyboard still works.

Anti-aliasing is off, as in the game's own settings. Turn it on under Options, in the
graphics menu (2x, 4x or 8x). It changes at once and makes the GPU work harder.

The full list of what was recovered from the PC game, and how sure each part is,
is in [docs/REVERSE-ENGINEERING.md](docs/REVERSE-ENGINEERING.md).

## Install

1. Copy the contents of the Steam folder `AVIAOZIN3/` to `sdmc:/switch/bdd3/`:

   ```
   switch/bdd3/
     id1/
       pak0.pak pak1.pak pak2.pak
       campaign.json horde.json help.json lore.json
       config.cfg autoexec.cfg localization/ fonts/ gfx/ maps/ Music/ ...
     mg1/pak0.pak
     qssm.pak
     languages.txt settings.txt
   ```

   The Windows programs (`.exe`, `.dll`) are not needed.
2. Copy `bdd3-nx.nro` from the [latest release](https://github.com/Bizzerowasnotavailable/bdd3-nx/releases/latest)
   to `sdmc:/switch/`.
3. Start it from the homebrew menu. On a console, open the homebrew menu by
   holding **R** while starting a game, so the port gets all the memory.

In the Eden emulator the SD card is the folder `sdmc` in Eden's data folder (on
Windows `%APPDATA%\eden\sdmc`). You can also open the NRO directly in Eden; it
still reads the game files from there.

## Controls

These come from the game's own `id1/config.cfg`, except the four save and load
buttons, which the port adds. They can be changed in Options.

| Control | Action |
| --- | --- |
| Left stick / right stick | Move / look |
| `ZR` | Fire |
| `A` | Jump. Menus: accept |
| `B` | Menus: back |
| `L` / `R` | Previous / next weapon |
| `X` / `Y` | Quicksave / quickload |
| Click left / right stick | Save menu / load menu |
| D-pad | Menus: move |
| `+` | Menu |
| `-` | Hold: score screen |

The port only takes buttons that have no job. On PC `X` is bound to `use`, which is
not a command in that engine, so nothing is lost.

Text entry (port only): in a menu with a search box, press `Y` to open the Switch's
on-screen keyboard. Name fields: press `A` in Setup (Hostname, Your name) or in a
bookmark edit (Hostname/IP, Bookmark Name), and `Y` in the name maker and in LAN
config (on Port or Address). `B` on the keyboard closes it without a change. The log
says `osk: opened` and `osk: text is "..."`.

## Logging

Every start writes a new file, `sdmc:/switch/bdd3/logs/run-<date>-<time>.log`. The
last ten are kept. A log holds the build, system and memory details, everything
the console printed, renderer errors, slow frames, a speed summary every ten
seconds, and how the run ended. After a crash it also holds the crash report.

To turn the crash addresses into function names, use the computer that built the
NRO:

```
cargo run -p xtask -- symbolize path/to/run-20261227-120000.log
```

The log also shows the screen size: `deko3d: starting, 1280x720` in handheld mode
(720p) and `1920x1080` when docked. When the mode changes, `deko3d: now 1920x1080`
or `deko3d: now 1280x720` follows.

Extra launch options go in `sdmc:/switch/bdd3/cmdline.txt`, for example
`+map 1MAPA1`.

## Build

You need devkitPro (devkitA64, libnx, deko3d, uam, switch-sdl2) and Rust. There is
no make and no PowerShell.

```
cargo run -p xtask -- build                  dist/bdd3-nx.nro (about 2.9 MB)
cargo run -p xtask -- build --gpu-checks     the same with deko3d's error checking
cargo run -p xtask -- env                    shows the tools it found
```

On Windows without the Microsoft linker, use
`cargo +nightly-x86_64-pc-windows-gnu run -p xtask -- build`.

## Tests

The scripts in `tests/` drive the game in an emulator and collect its screenshots:

```
cargo run -p xtask -- test tests/menus.cfg --emu path/to/eden --sd path/to/sdmc
```

## Docs

- [docs/REVERSE-ENGINEERING.md](docs/REVERSE-ENGINEERING.md) - what the PC game does and how the port matches it
- [TODO.md](TODO.md) - open work
- [JOURNEY.md](JOURNEY.md) - the development log

## Legal and credits

You must own the game. No game data or game code is distributed here. BRAZILIAN
DRUG DEALER 3 and the banner artwork belong to their authors.

The port is GPL-2.0 (see [LICENSE](LICENSE)). It is based on
[QSS-M](https://github.com/timbergeron/QSS-M) 1.6.5 by Tim Bergeron and
contributors, in the QuakeSpasm line by Ozkan Sezer, Steven Atkinson and others.
Switch platform files come from
[Quakespasm-NX-Modern](https://github.com/Thorhax/Quakespasm-NX-Modern) by
Thorhax. It also uses deko3d, libnx, SDL2, glad and stb_vorbis.
