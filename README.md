# BDD3-NX

Nintendo Switch port (NRO) of **BRAZILIAN DRUG DEALER 3: I OPENED A PORTAL TO HELL IN THE FAVELA TRYING TO REVIVE MIT AIA I NEED TO CLOSE IT**, rendered with deko3d.

This is a 1:1 engine port, not a remake. The game's own `progs.dat`, maps, models,
sounds and menus files run unchanged from your copy. The engine is the open-source
one the PC game was forked from (QSS-M, a Quake 1 engine), with the fork's changes
added back.

This repository contains no game files. You supply your own copy of the game.

## Status

**About 99% of the game is reimplemented** (the average of the table below) and it
is playable: campaign and horde maps run in the Eden emulator with the deko3d
renderer. **It has not been tried on a real Switch yet.**

Known differences from the PC game:

- Achievements and stats go to the log. There is no Steam on Switch.
- No Steam LAN, relay play, Workshop or launcher window. These are left out of the
  percentage, because they cannot work here.
- The language is chosen in Options, not in the launcher.
- Yes/no questions also show which button is `y` and which is `n`.

Bugs of the PC game are kept. The one you are most likely to notice: horde has no
difficulty menu and uses the difficulty of the last campaign game. After playing on
Hard or Nightmare, bosses come in the wrong waves. To avoid it, start a campaign
game on Normal first, or restart the game.

## Progress

"Reimplemented" is how much of what the PC game does is in the port. The last column
is what somebody has seen working; "not confirmed" means it is written, but nobody
has reported on it yet.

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
Saving and loading            host_cmd.c, menu.c             ██████████ 100%  not confirmed
Game-over menu                bdd3_menu.c                    ██████████ 100%  not confirmed
Music (Ogg Vorbis)            snd_vorbis_nx.c                ██████████ 100%  not confirmed
deko3d renderer               nx_dk.c, engine/shaders/       █████████░  95%  yes
Log and crash report          nx_log.c                       ██████████ 100%  log yes, crash no
Controller                    in_sdl.c                       █████████░  90%  yes
```

What is missing: anti-aliasing (renderer), and typing in search and name fields
without a keyboard (controller).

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
2. Copy `bdd3-nx.nro` to `sdmc:/switch/`.
3. Start it from the homebrew menu. On a console, open the homebrew menu by
   holding **R** while starting a game, so the port gets all the memory.

In the Eden emulator the SD card is the folder `sdmc` in Eden's data folder (on
Windows `%APPDATA%\eden\sdmc`). You can also open the NRO directly in Eden; it
still reads the game files from there.

## Controls

These come from the game's own `id1/config.cfg` and can be changed in Options.

| Control | Action |
| --- | --- |
| Left stick / right stick | Move / look |
| `ZR` | Fire |
| `A` | Jump. Menus: accept |
| `B` | Menus: back |
| `L` / `R` | Previous / next weapon |
| D-pad | Menus: move |
| `+` | Menu |
| `-` | Hold: score screen |

The game also binds `X` to `use`, which is not a command in the PC engine either, so
`X` does nothing.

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

Extra launch options go in `sdmc:/switch/bdd3/cmdline.txt`, for example
`+map 1MAPA1`.

## Build

You need devkitPro (devkitA64, libnx, deko3d, uam, switch-sdl2; also switch-mesa
for the OpenGL build) and Rust. There is no make and no PowerShell.

```
cargo run -p xtask -- build                  dist/bdd3-nx.nro, deko3d
cargo run -p xtask -- build --gpu-checks     the same with deko3d's error checking
cargo run -p xtask -- build --renderer gl    dist/bdd3-nx-gl.nro, Mesa OpenGL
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
DRUG DEALER 3 belongs to its authors.

The port is GPL-2.0 (see [LICENSE](LICENSE)). It is based on
[QSS-M](https://github.com/timbergeron/QSS-M) 1.6.5 by Tim Bergeron and
contributors, in the QuakeSpasm line by Ozkan Sezer, Steven Atkinson and others.
Switch platform files come from
[Quakespasm-NX-Modern](https://github.com/Thorhax/Quakespasm-NX-Modern) by
Thorhax. It also uses deko3d, libnx, SDL2, glad and stb_vorbis.
