# Speedy Blupi Co-op

A decompilation of **Speedy Blupi 2** (*Speedy Eggbert 2*), Epsitec's 2001 platform game for Windows, with co-op for up
to 8 players. It is a fork of [jummy0/sb2-decomp](https://github.com/jummy0/sb2-decomp).

> [!IMPORTANT]
> **AI was used to finish this project.** Every code change in this fork was written by
> [Claude](https://claude.com/claude-code), an AI model made by Anthropic. The decompilation itself was
> started and largely written by **HMVocaloid** and **jummy**. They were not involved in this fork and have
> not endorsed it, so please don't blame them for its mistakes. [Details below.](#how-ai-was-used)

https://github.com/user-attachments/assets/dfc3cd0d-f9e6-451a-a1a0-642f7b95dc0a

<p align="center">
  <img src="screenshot-coop.png" width="98.5%" alt="Eight players in a level of the first game: one flies a helicopter, one drives a jeep, one pushes a crate, others wave, laugh and dance, with chat bubbles and the lives of all players">
  <img src="screenshot-lobby.png" width="42%" alt="The lobby of a co-op game with eight players, each in their own color, a join code, and the switch between co-op and battle">
  <img src="screenshot-joining.png" width="56%" alt="Hana has joined the game: a new player appears next to the others in a level of the second game">
  <img src="screenshot-emotes.png" width="56%" alt="The panel with the 38 emotes, and players who dance, cheer, swell from a sting, explode and fly away as an angel">
  <img src="screenshot-battle.png" width="42%" alt="A battle with eight players in eight colors">
  <img src="screenshot-editor.png" width="98.5%" alt="Four players build a level together in the level editor: the mice of the others with their names, a selected area with two chests, a lift with both ends of its way, the chat, and the number of objects">
</p>

## Main differences from the original

- **[Co-op](#playing-the-levels-together):** up to 8 players go through the levels together, in one network or [over the
  internet](#over-the-internet) with a short join code. Everybody has their own color, doors and chests are shared,
  vehicles never run out, and there is a chat with bubbles above the heads. Friends can also join a game that is already
  running. The levels that you made yourself can be played together too, the host can save in the middle of a level, and
  lives can be counted for each player. After a level, a table shows who was how good, and the host can remove players.
  The demos on the title screen show how all that looks.
- **[Recordings](#recordings):** every game is recorded: alone, in co-op and in battles. You can watch it again, go to any
  moment of it on a timeline, follow any of the players, and see your statistics: chests, lost lives and what has cost
  them, and more. A recording can also be saved as a video (MP4), up to 4K with 60 pictures per second.
- **[Best times](#best-times):** the game keeps your best run of every level. You can race against it: a see-through Blupi
  shows where you were then.
- **Emotes:** hold V in co-op and battles to wave, laugh, dance, explode and more, with the game's own animations and
  sounds.
- **[Battles](#battles):** the original's battles are for up to 8 players now. They use the same connection as co-op,
  with join codes and smooth movement, and players who have lost can watch the others. You can make your own missions
  for them, and the host can switch between co-op and battle while everybody stays in the lobby.
- **[Both games in one](#playing-the-game):** the first *Speedy Blupi* can be played here too, with its own levels,
  rules, menus and demos.
- **[Simple setup](#playing-the-game):** put both disc images from blupi.org next to the program, and it takes the files
  it needs from them.
- **[Uncapped FPS](#this-branch):** everything moves as smoothly as your screen can show, without extra delay. The
  original always runs at 20 FPS.
- **[Widescreen](#this-branch):** the level fills the window or the whole screen in any shape, with five zooms and sharp
  integer scaling. F9 brings the original 4:3 view back.
- **More saves and settings:** up to 80 saves instead of 8, in the order that you like, full screen (Alt+Enter), eight
  colors for Blupi, and everything is kept for the next start.
- **[Update notice](#playing-the-game):** the title screen tells you when there is a newer version here.
- **[Cheats menu](#this-branch):** the built-in cheats are in a menu of the pause screen, with sixteen new ones: flying,
  also through walls, a free camera, moon jumps, walking on water, standing on another player's head and more. In
  co-op, the host can use them for all players.
- **[Your own keys](#this-branch):** choose the keys and the buttons of your controller, which can also chat, use emotes
  and open the menu now.
- **[Level editor](#level-editor):** build a level together with friends online, copy and move whole areas, keep pieces
  for other levels, fill rooms with one click, take an item or a color out of the level with a pipette, test from any
  place, and find your way with a map. New menus show all items of both games, and all looks of each, with pictures.
  Drop level files on the window to import them, and a MIDI file to give a level its own music. It checks your level for
  mistakes, lists and replaces items, hides or locks layers, saves pictures of the level, and keeps older versions while
  it saves by itself. There are missions for battles, undo and redo, and it never writes over the game's own levels. A
  tutorial shows you all of it when you open the editor for the first time.
- **[Level hubs](#level-hubs):** make a whole game of your own: a hub with doors to your levels, or to more hubs, as many as
  you like. The doors open one after another, what you have done is kept in your saved game, and friends can play it with
  you.
- **[Any color](#colors):** give blocks, lava, enemies and other things the color that you want, one by one or with a
  pencil. Teleporters with the same color belong together, so a level can have as many as you like.
- **[New items for your own levels](#new-items):** gravity machines that let you walk on ceilings and walls, springs for
  walls and ceilings, a cannon that shoots glue and can aim at you, lightning to all sides, a submarine, fish that bite,
  slippery ice, blocks that you can walk through, one-way doors, three more keys with their doors, colored water,
  connected chests, electric fields, bombs with slime or electricity, bombs on walls, signs, moving saws, timed switches,
  team doors, heavy crates, nests, one-way teleporters, teleporters that need chests, air bubbles, and Blupis who talk to
  you and wait for your answer.
- **[Larger levels, and more of them](#level-editor):** up to 1000x1000 cells instead of 100x100, 20,000 objects instead
  of 200, and as many levels in a save as you like instead of 20, on a page with a small picture of each.
- **Fixes:** the music starts without a pause, and [some old bugs](#intended-differences-from-the-original) are gone.

With the original view and 20 FPS, the levels look and play like in the original. All of this is in the branch `co-op`;
`main` has the decompilation without the additions.

## Playing the game

You need Windows. This repository and its releases contain no files of the original games, only the program. The
program gets those files from the discs, which are free on [blupi.org](https://www.blupi.org/).

1. Download the zip file from the [Releases](https://github.com/joseph22310/speedy-blupi-co-op/releases) page and extract
   it into a new folder, for example in Documents.
2. Download the disc images of both games:
   - [Speedy Blupi](https://blupi.org/download/img/SpeedyBlupi-en.en_US.fr.de.iso.7z) (17 MB)
   - [Speedy Blupi 2](https://blupi.org/download/img/SpeedyBlupi-2-en.en_US.fr.de.iso.7z) (25 MB)
3. Put both files **in the same folder as `sb2-decomp.exe`**. The `.iso.7z` files can stay as you downloaded them. If you
   unpacked them, put the two `.iso` files there instead.
4. Start `sb2-decomp.exe`. The first time, it copies what it needs from the discs into its folder (about 150 MB), which
   takes a few seconds. After that you can delete the disc images.

If the disc images are somewhere else, start the program anyway: a window asks for them. It can download them with your
browser, and it also takes the folders of the installed games instead of the discs. Both games are needed, so that
everybody has the same levels in co-op.

Windows may warn about an unknown program at the first start, because the program is not signed. "More info" and "Run
anyway" start it. You can also [build it yourself](#building).

The game starts in full screen. Alt+Enter, or the button in the settings, switches to a window and back. Your saves are
in the folder `data`: to update the program, replace only `sb2-decomp.exe`.

The button with the arrow on the title screen opens the newest release in your browser. When there is a newer version
than yours, the arrow is yellow and a bubble says so. You are also told each time before you go to the multiplayer
screen, because everybody in a game should have the same version. To know all that, the game asks GitHub for the newest
version when it starts. It sends nothing about you or your game, and it never downloads or installs anything by itself.

The button with the small face at the lower left opens the [Discord server](https://discord.com/invite/xtbcbeQteF)
of the players.

The music is played with the instruments which every Windows has (`gm.dls`). To use other ones, save a General MIDI
SoundFont as `data\GM.DLS.sf2`.

### Copying the files yourself

The setup window doesn't appear when all files are there already:

- `Data`, `Image08` and `Image16` from the Speedy Blupi 2 disc, and the `SOUND` folder from the disc's `english` folder,
  next to `sb2-decomp.exe`
- `Data`, `Image08` and `Image16` from the first game's disc, in a folder called `game1` next to `sb2-decomp.exe`

## Credits

**This project exists because of the people who did the original decompilation:**

- **[HMVocaloid](https://github.com/HMVocaloid)** started it in May 2024 with
  [Speedy-Eggbert-2-Source-Code-Decomp](https://github.com/HMVocaloid/Speedy-Eggbert-2-Source-Code-Decomp)
  and wrote the first version of much of the engine.
- **[jummy](https://github.com/jummy0)** worked on it from the same month, got it compiling and playable, added
  the text, multiplayer menus, BASS music and table extraction tools, and maintains
  [jummy0/sb2-decomp](https://github.com/jummy0/sb2-decomp), which this repository is forked from.

This fork starts from the 166 commits in their repository, and about 38% of the source lines in this branch are
unchanged from it (92% in `main`).

Thanks also to:

- **Ч.У.Ш** on the 4PDA forum, who archived the 2013 Windows Phone version of Speedy Blupi. Some function and
  variable names come from it.
- **Daniel Roux and Epsitec SA**, who made the Blupi games and keep them available at
  [blupi.org](https://www.blupi.org/), and the
  [official Planet Blupi source code](https://github.com/blupi-games/planetblupi/tree/v1.7.0), which the original
  authors compared the game with.
- **[missingno7](https://github.com/missingno7)**, for [blupi_recon](https://github.com/missingno7/blupi_recon), a
  decompilation of the first Speedy Blupi (GPL-3.0). The positions of the first game's pictures in
  [`src/pixmap.cpp`](src/pixmap.cpp) come from it, and the first game's rules were restored by comparing with it.
- **Un4seen Developments**, for the [BASS and BASSMIDI](https://www.un4seen.com/) audio libraries.

## How AI was used

- **What the AI wrote:** all changes after upstream commit
  [`ec06f68`](https://github.com/jummy0/sb2-decomp/commit/ec06f680c7cfd1a9ec69aaa5979d50a8dc7ee32f) (August 4, 2026). In
  this branch that is about 75,900 added and 6,000 removed lines in 157 source files, the tools in
  [`util/verify`](util/verify), and this README. The changes were made in December 2026.
- **What a person did:** chose what to work on, played the game, and reported bugs.
- **How it was done:** the AI compared the code with a disassembly of the original `Blupi.exe` and corrected what
  differed. Code rewritten this way is marked with `// original: 0x...`, the address it was checked against.
- **What that means for you:** the code has been tested a lot, but the original authors have not reviewed it. Check
  it before you rely on it.

Some projects don't accept AI-written code. In particular,
[free-eggbert](https://github.com/openeggbert/free-eggbert), another fork of the same decompilation, has a policy
against AI contributions, so please don't submit code from this fork there.

## Status

Single player and the level editor work, with no known gameplay bugs left. It behaves like the original but is **not** a byte-for-byte match, and most functions compile
to different machine code.

| Check | Result |
| --- | --- |
| The game's 10 recorded demos, compared with the original after every frame | No differences in 5,271 frames |
| 96 levels played twice with random key presses, compared the same way | No differences in about 66,000 frames |
| 433 functions compared one at a time | 409 identical in every trial; the others differ in known ways that are harmless or intended |
| The first game's 7 recorded demos, compared with the level code of blupi_recon | No differences |
| The first game's levels played more than 70,000 times with random key presses, compared the same way: rules, sounds and everything that is drawn | No differences, until Blupi has fallen out of the level |
| Up to 8 players in one level, and going through the doors of both games together, as several copies of the game on one PC, with up to 280 ms of delay and 10% of the messages lost | Works, see [below](#playing-the-levels-together) |
| The 22 battle levels of both games with four and with eight players, as copies of the game on one PC: shots, bombs, invisibility, vehicles, losing, watching, giving up and leaving, also with delays and lost messages | Works, and the level stays the same for all |
| Joining a level that is already running, in 66 levels of both games with random key presses, and while crates, bombs, lifts and doors are at work | The level is the same for the newcomer as for the others |
| Opening the port of a router and joining with a code, with a simulated router in 45 variants (also ones that refuse, answer nonsense or not at all) | Works, or tells what to do. One real router has opened the port too |
| Checking whether others can get in, with simulated servers in 16 cases: a port that is opened by hand, two routers, a VPN, a firewall, servers that are silent or answer nonsense | Tells what is true, or that it couldn't be checked. Not tried with the real servers and a real router yet |
| Recordings of co-op games and battles, compared with the real game after every step: up to 8 players, both games, joining late, being idle or out, and a level of 28 minutes | The level is the same at the end of all of them. In between, a few things happen a moment earlier or later |
| Recordings of 126 levels of both games, played alone with random keys, cheats, vehicles and speeds: the whole state of the level after every step, compared with the real game | No differences in 26,207 steps |
| More than 1,800 damaged recordings | None could stop the game |
| Videos of recordings: all sizes, zooms and qualities, both games, co-op, battles, cancelling at any moment, and whether picture and sound are together | They show the same as the recording. Not tried on an "N" edition of Windows |
| Playing together over the real internet | Works |
| Films | Only tested with a homemade film, the game disc doesn't contain any |
| The new display code of this branch, compared with the DirectDraw code of `main` | No differences in 168,461 pictures (demos, levels, menus, editor) |
| The steps of this branch at 20 FPS, compared with this branch before the rules were changed for any frame rate: 63 levels with random key presses | No differences in 221,548 steps |
| 50 scenes (walking, jumps, vehicles, swimming, lifts, wind, springs...) at 30, 50, 60, 75, 144 and 240 FPS, compared with 20 FPS | Same heights and distances within a few pixels, except after touching a wall in a jump (see below) |
| The 17 demos of both games in steps of 2 to 12 and changing numbers of parts | Same end of every step |

The comparisons with the original ran the original's machine code in a small simulator written for the purpose, which
is not included here. The tools in [`util/verify`](util/verify) cover the function matching.

### This branch

`co-op` runs at any frame rate, shows more of the level, and lets up to 8 players
[play the levels together](#playing-the-levels-together). The original game moves everything 20 times per second, in
steps of 50 milliseconds, and draws one picture per step. Here a step can be made in parts of any length
([`src/step.h`](src/step.h)): before each picture, the game goes on for exactly the time since the last one.

- "FPS" in the settings screens chooses the pictures per second: 20 to 360, or as many as the screen can show, which is
  the default. More than the screen can show are not made, because nobody would see them.
- This is not a smoothing of finished steps. Keys, movements and collisions are calculated anew for every picture, so
  there is no extra delay: walking, turning, jumping and shooting begin with the next picture instead of the next step.
- With 20 FPS every step is made in one part, and the game is exactly the original again.
- Things that move go their way for the time of the part. What the original counts in steps (timers, animations,
  changes of a speed, chance) is still counted once per 50 milliseconds, so jumps have the same height, and the game
  the same speed, at every frame rate. The animations are drawn pictures made for this speed: they still change at most
  20 times per second, only the movements get smoother. This includes the swaying of the picture after the sting of a
  wasp, and its shaking after an explosion or when a fan, a press, a fish or a bird gets Blupi.
- Between two steps things can meet a little earlier than in the original, which only looks at whole steps. Blupi's
  way can then be a few pixels different. For example, he no longer loses some height when he touches a wall in a jump.
- The recorded demos only have the keys for whole steps. They are calculated in whole steps, so they always end like in
  the original, and the way in between is shown in parts.
- With the faster speeds (F6: x1.5, F7: x2, F8: x3), the steps are shorter, and are made in parts in the same way.
- Menus and the level editor are drawn as often as the levels, so the mouse and its text stay together. The menus
  themselves (the intro, the blinking text cursor) keep the 20 steps per second.
- Small repairs next to this: the small map in the list of levels no longer flashes when you go to another level, the
  lift tool of the editor can make lifts of the Dream blocks, and the sound of the doors begins again when you go to
  another hall while it can still be heard.
- Blupi no longer gets stuck in the ground or the ceiling when he swims out of the side of the water. The original has
  this bug too: it moves him up or down without a look at what is there.
- When somebody switches saws on while Blupi stands on them, he comes back next to them. In the original, his last safe
  place can be on the saws, and then he comes back there again and again until he has no life left.

The level fills more of the screen. The rules still use the original 640x480 camera, so the levels play the same
at every size: enemies, scrolling triggers and demo recordings do not depend on what is visible.

- The level fills the window. How much of it you see depends on the zoom, from 1 (1080 lines) to 5 (480 lines, as high
  as the original view). The default is 3 (720 lines). Fewer lines are shown in a window that has fewer.
- `+` and `-` change the zoom while you play, and F9 switches to the original view and back. The level editor has a zoom
  of its own, which is remembered too. It begins with 1 and has three more steps: with each of the zooms 0, -1 and -2, you
  see twice as much of the level in each direction as with the one before, also with integer scaling. The buttons keep
  their size.
- "Fixed 4:3" keeps the 4:3 shape of the original screen, with black bars at the sides. The zoom still works.
- "Integer scaling" makes every pixel of the game exactly 1, 2, 3... pixels of the screen, in levels and menus. What
  remains of the window is black. Some zooms are then the same, so only those that are different get a number. It is on
  until you turn it off; without it, menus and films fill the whole height of the screen.
- All of these are in the settings, with their keys and a full screen button (Alt+Enter). The settings button is on the
  player screen and in the pause menu.
- The button with the keyboard in the settings screens leads to a page for your own keys: moves, jump, action, chat,
  emotes, teleport, idle and pause. Click the button of one of them and press the new key. If something else had this
  key, the two change places. Another button brings the usual keys back. They count for the levels; the menus and the
  editor always have the usual ones. The hints in the game and in the lobby name the keys that you have chosen.
- With a controller (Settings, "Choose input device"), the same page has its buttons. The first four are jump, high jump,
  small jump and action, as in the original. New: 5 is for emotes (hold it, choose with the stick), 6 brings you to a
  teammate, 7 opens the chat and sends what you have typed, and 8 is the menu. Going idle and the pause have no button
  until you choose one. The cross moves Blupi like the stick. So far, the new buttons have only been tested with a
  simulated controller.
- Everything in the settings screens is saved at once in `data\settings.def` and comes back when the game starts:
  also full screen, the volumes, the colors and the input device. The settings are the same for all players. The first
  time, the game starts in full screen (`FullScreen` in `data\config.def` is ignored).
- "Blupi's color" in the settings gives Blupi one of eight colors when you play alone, in the levels of both games: yellow,
  orange, blue, green, red, purple, pink or white. His lives and his own bombs get the same color. The first four are
  pictures that the game already has for several players, the others are made from its yellow Blupi. Only the picture
  changes: rules and saved games stay the same.
- There can be 80 saves. The list has the 8 places of the original and looks like there. When all of them are taken, one
  free place more appears, and another one each time it is used. A page has 16 of them; the buttons for more pages are
  there when the first one is full. Take a save with the mouse to put it in another place: its levels and saved games go
  with it.
- Esc also opens the pause menu in the hub and in the areas with the doors. The original goes back to the list of the
  saves there.
- The pause menu has a button for the cheats. The first page lists 23 of the 25 (the other two were for the old
  connection of the battles), each with a button and the word that you can type instead while you play. A button does
  the same as the word. It is pressed in while the cheat is on, and disabled when there is nothing to do, for example
  when a level has no enemies left.
- The arrow at the bottom leads to two more pages with sixteen new cheats, which the original does not have:

  | Word | What it does |
  | --- | --- |
  | `freecam` | The arrow keys move the camera, and Blupi stands still. The level goes on, so he can still be hurt. Type it again to go back to him. |
  | `flymode1` | Blupi flies, with the arrow keys. Walls still stop him. |
  | `flymode2` | He also flies through walls, but not out of the level. If you switch it off inside a wall, he is back where he went in. |
  | `airjump` | He can jump again in the air, as often as you like. |
  | `moonjump` | He jumps higher and falls slowly. |
  | `waterlungs` | He never runs out of air under water. |
  | `tinyblupi`, `giantblupi` | He is small or big. This is only for looks: what he can reach and what can hit him stays the same. |
  | `safecopter` | The helicopter no longer blows up when it hits the ceiling. |
  | `fastblupi` | He runs twice as fast. He swims, drives and pushes crates as usual. |
  | `waterwalk` | He walks on water and doesn't fall in, also in a vehicle. When he is already in the water, he can jump out of it and stand on it. |
  | `steadyfeet` | Wind and conveyor belts don't move him. |
  | `discoblupi` | He keeps changing color. The others see it too. |
  | `reviveall` | Co-op: the players who have lost all their lives are back, with all of them. |
  | `bringall` | Co-op: all the others come to you. |
  | `headstand` | Co-op: jump on another player's head and stand there. When this player walks, jumps or drives, you go with them. Only the one on top needs the cheat, and it works with several on top of each other. |

  They stay on until you switch them off, also in the next level; only the free camera ends with the level. They do
  nothing in battles and demos. While he flies, Blupi can take chests, reach the goal and get hurt as always.
- In co-op, the host's cheats menu also has two switches: cheats for all players, and whether the others can cheat
  themselves. See [below](#playing-the-levels-together).
- The counters are drawn above the level, with the size and the sharp pixels that they have in the original view.
- The view never goes past the edges of a level. Levels that do not scroll sideways are shown like in the original,
  and levels that only scroll sideways are wider but not higher.
- Menus and films keep the original 640x480 picture in the middle of the window.
- With the original view, levels are drawn exactly like before.

It can also play the levels of the first game, *Speedy Blupi* (*Speedy Eggbert*):

- After you choose a player and press play, the game asks "First or second game?". Every player has separate doors and
  lives in each game. Old players and saved games still work, and count for the second game.
- The first game's levels run on the second game's engine, so its cheats, settings and wide view work there too. They
  have their own backgrounds, Dream blocks, lava and door signs.
- Where the second game changed a rule, these levels keep the one of the first game. For example, Blupi always loses a
  life in the way he did there, never in one of the second game's ways. Things that only the second game has, such as
  its cheats and blocks, work like they do there. The levels that you make yourself follow the game that their
  background comes from, and levels for several players always follow the second game.
- The six saved games are shared: each one remembers which game it belongs to, and the list shows it.
- The [level editor](#level-editor) has the items of both games, and many new tools.
- With the `xmission` cheat you can edit the levels of either game. This no longer writes over the game's own files:
  changed levels are copies in `data` (`world021-1.blp` is level 21 of the first game, `world021-2.blp` that of the
  second). When you clear one, the original level is back.
- `xmission` also reaches the levels for battles: 201 to 212 in the second game, 101 to 110 in the first one
  (`world201-2.blp`, `world101-1.blp`). There, the Blupi button also has red, purple, pink and white, the start points of
  teams 5 to 8. Click again on the same place to turn them around, and use the eraser or the right mouse button to take
  them away. Each click on a bomb with a color changes it to the next of the 8 colors.
- The menus can look like those of either game, whichever you play. The button with a 1 or a 2 on the player screen
  changes it, and `data\settings.def` keeps the choice. The first game's menus come from its own pictures; only the
  buttons that it didn't have are those of the second game.
- The demos on the title screen show co-op: up to 8 players go through the levels of the original demos together, 7 of
  the first game and 10 of the second, whatever the menus look like. They come in a random order. When all have been
  shown, they are shuffled again. The program only has recordings of what the players do (`resource/demos`), the levels
  come from your copy of the games. If one of these levels has been changed, its original demo is shown instead.
- Both games have levels for battles: 10 in the first game and 12 in the second. See [Battles](#battles).
- Without the first game's files, none of this appears.

### Playing the levels together

This branch adds something that the original does not have: up to 8 players in the levels for one player, over a
network or the internet. They can go through a whole game together, or play one level that the host chooses.

- Press the multiplayer button on the title screen or on the player screen. The list shows the games in your network,
  and for each of them whether it is co-op or a battle. Choose one of them to join it. With the button below the list
  you make a game yourself, and are its host. For everybody outside of your network, there is a code: see
  [over the internet](#over-the-internet).
- At the top of the lobby, the host switches between co-op and [battle](#battles), as often as they like. Everybody
  stays in the lobby. It isn't possible while somebody with version 1.23 or older is there.
- The others see your online name. The game asks for it once, before your first game with others. A button on the page
  with the list changes it later. It is kept in `data\netname.def` and has nothing to do with the names of your saved
  games.
- In the lobby, every player has a color. Click on your own Blupi for another one. Red, purple, pink and white are
  new: the game makes them from its own yellow Blupi when it starts. The lobby also shows all keys for the level, and
  below the small map what the host has chosen.
- The button with the tick, next to your name, says that you are ready, as in the battles. Everybody sees who is ready. The
  host can begin without waiting for it, so that nobody who is away holds up the others. After each level, everybody says
  it again. Players with version 1.64 or older don't have this button.
- The host has a page with all settings of the game. The button with the gauge, below the small map, opens it:
  - **Rules and connection**: the lives for each player, how many players a door needs, who has to reach the end of a
    level, a key to go to a teammate (Tab), who can cheat, who can keep your own levels, and whether friends can
    [join over the internet](#over-the-internet).
  - **What you play**: the levels of the first game, those of the second, [level hubs](#level-hubs) or custom levels, then
    the level, and the saved game. A game can begin in the hub, with the doors to all areas, or in one of the levels.

  The others can come and write while the host is there, the last messages are at the bottom. Every change counts at
  once and is kept for the next lobby, except the choice of a custom level. To go to another level, the arrows on the
  map in the lobby or the mouse wheel are enough. With Ctrl, both go ten levels further.
- From the hub, all players go through the doors together, to the areas and the levels, as in a game for one player. The
  doors are those of the host's saved game, and what the players win together is kept there. The host can choose another
  save on the settings page. A free one begins a new game. At first, it is the one that was used last. The lives of
  the host's saved game are not changed.
- In a game that begins in the hub, each of the other players gets a copy of the host's saved game in a free slot, with
  the online name of the host: "Bob's Save File". It is updated after each level, also in later games with the same
  host. If the host plays with another saved game than the first one, there is a copy for each: "Bob's Save File 3" is
  the third. Doors are only opened in it and never closed, so you can go on with it alone. Your other saved games are
  never changed. If you give the copy another name, it is yours and stays as it is. A button in the lobby turns this
  off. In a [level hub](#level-hubs) of the host, the copy also gets this hub with all its levels.
- The host can also choose the levels made in the level editor: "Custom levels" on the settings page. They are those of
  the saved game that is chosen there. Its arrows go to the other ones that have some. The others don't need the files,
  they get the level from the host. You can also [build such a level together](#building-together). "Level hubs" there are
  whole games made of such levels.
- If you like a level that the host has made, press "Keep level": on the small map in the lobby, in the pause menu, or
  next to a [recording](#recordings) of it. It is then one of your own levels, in the first free place of the save that
  you have used last. The host can switch this off on the settings page, for battles in the lobby. The host needs a
  newer version than 1.3 for it.
- In the level editor, the Blupi button has all 8 colors, so each player can have a start point of their own, for example
  in a puzzle for several players. Yellow is the usual start point, and the others only count in co-op. Everybody begins
  at the place of their color. Who has none in this level takes one that is free, and if there is none, the usual one.
  Click again on the same place to turn a Blupi around, use the eraser or the right mouse button to take it away, and
  hold Ctrl to let all begin at one place. A player with version 1.22 or older begins at the usual start point.
- The host can give each player 1 to 10 lives, or play without counting them. At first, it is 5. The lives of all
  players are at the bottom left, and everybody has their own. After a level that has been finished, everybody has at
  least the chosen number again. If the players only go through a door to another area, who had none left goes on with
  one. If nobody has a life left, the level is lost.
- Who has no lives left watches the others until the end of the level: Left and Right go to another player, and Space
  changes to a free camera, which the arrows move. A red cross at the bottom left shows who is out.
- Who wants a break can go idle, with I or the button "zZ" in the menu (Esc). Their Blupi disappears, and they watch the
  others in the same way. I or the button again brings them back: next to the player they were watching if the host
  allows the Tab key, otherwise to where they were, in the same vehicle. They keep their lives and all they carry, and
  what is left of a shield waits for them. The game goes on without them: doors and the end of a level don't need them,
  and they stay idle in the next level too. Everybody can be idle at the same time: the level simply goes on, and the
  first one who comes back continues where they were.
- When enough players are at a door, all Blupis are brought there, wave together and go through it. At first, all of
  them are needed. The host can change this on the settings page: from one player to all, for example 3 of 4. Until
  there are enough, those who are at the door wait, and can go away again. If so many players leave the game that the
  number cannot be reached, all who are left are enough.
- The host can remove a player, with the button with three Blupis in the lobby or in the menu of a level (Esc). It opens a
  page with all players, and a click on the X asks once more before somebody has to go. Who was removed can't come back
  into this game until the host allows it on the same page. The game knows them by their internet address: so another
  player behind the same connection can't come in either, and somebody who gets a new address can. This works in battles
  too.
- "Quit" in the host's menu leads everybody from a level back to the area, from there to the hub, and then to the lobby.
  The others leave the game with it.
- Friends can join while the others play: the list says "in progress" behind the name of such a game, and its lobby
  shows who plays and has a button to join. They appear next to the others, or next to one of them if those are far
  apart. For about three seconds nothing can hurt them, and a message in the middle of the screen tells everybody who has
  joined, with the name in the color of the Blupi.
- To finish a level, everybody has to reach the end, the red arrow or the key. It is enough if each player touches it
  once, when all the chests are there that the level needs. The players don't have to be there at the same time. Who
  gets there stops and waits for the others, and nothing can hurt them. This also works where the end hangs in the air,
  and under water nobody needs air there. An arrow key or a jump lets them go on, for example to help somebody, and
  their touch still counts. Players who have no lives left are not needed.
- When the level is won, everybody does the finish dance there together: who has gone on in the meantime comes back to the
  end, and who sits in a vehicle gets out.
- On the settings page, the host can also choose that one player at the end is enough. Then the cameras of all the others
  go there when the level is won. Their Blupis stay where they are, and dance too.
- When a level has been won, a table shows how it was: how long it took, without the pauses, and for each player the
  chests and the lost lives. The best number of chests is golden, the most lost lives are red. In the lobby, a click on
  the table or Esc closes it. In a game that began in the hub, everybody sees it for ten seconds in the area after it.
- The host can save in the middle of a level: F3, or the button in the menu (Esc). F4 or the button next to it opens a
  saved level, and the button with the opened folder in the lobby does too. There are six places in each of the host's
  saves, and the page shows a small picture of each and when it was. The level goes on at once, with everything as it was:
  chests, keys, doors, crates and enemies. The host is where they were when they saved, with all that they had. The others
  come in as if they joined just then, so they can also be other players than before. They don't need a file, and it also
  works with players who have an older version. In battles, saving isn't possible.
- After a single level, everybody is back in the lobby, and nothing is kept. After an accident, Blupi comes back at the
  last safe place.
- T opens a line to write to the others during a level. Enter sends it, Esc closes it. What somebody writes appears in a
  bubble above their Blupi for a few seconds. The last messages are also at the bottom left for ten seconds, and again
  while you write.
- T opens the chat, also in battles and in the editor, and Enter sends the message. It can have 80 letters on two lines,
  twice as many as in the original.
- V is for emotes, also in battles: hold it, choose one with the arrow keys or the mouse wheel, and let go. A short tap
  on V shows the last one again. There are 38 of them, all made from the game's own animations and sounds, from waving
  to exploding. The levels of the first game have them all too, also those that come from the second game. They change
  nothing in the game: Blupi can be hit as always, and the emote ends when you move.
- When somebody takes a chest, everybody hears it, no matter how far away, and a message at the bottom right tells who it
  was. There is one for the keys too, with their color. It fades out after a few seconds. If there are several, the
  newest is at the bottom.
- You hear what else the others do from the direction where they are, less and less the further away they are, like the
  other sounds of the game: jumps, steps, keys, shots, vehicles.
- Names are above the other Blupis. Those who are out of sight have an arrow at the edge of the screen, in their color.
- Everything in the level is shared: chests, keys, doors, crates, switches, enemies, bombs, dynamite, fans, falling
  bridges and lifts. The number of chests and the keys are the same for everybody. If two players take the same thing
  at the same moment, it counts once.
- A crate that somebody pushes or pulls moves the other players along, and carries those who stand on it. If there is no
  room behind them, it stops like at a wall. Nobody is ever crushed. Several players can push and pull the same crate
  together: with each player more, it gets faster (up to walking speed), and a heavy row of crates slows them down less.
  If they do it against each other, the side with more players wins, and with the same number it stands still.
- Shields, ammunition and the things that Blupi carries belong to the player who has taken them. A shield in the level is
  there for each player once.
- The vehicles of the level (jeeps, tanks, helicopters, hovercrafts and skateboards) stay at their places, so that every
  player can take one, as often as needed. A vehicle that somebody leaves within five blocks of such a place goes away.
  Further off, it stays there, and the next player who takes it has it. There are never more than about 20 of these: the
  one that is furthest away goes first.
- The shots of a teammate do nothing to you. Dynamite does.
- Only the host can change the speed (F5 to F8) or pause the game (Pause key), for everybody. The menus pause nobody,
  not even those of the host: the level goes on behind them, also for your own Blupi.
- Tab brings you right beside a teammate. The host can switch this off.
- At first, only the host can cheat. The cheats menu of the host has two switches for this, on all pages:
  - **Others** lets the others cheat themselves. The host can change it at any time, and a message tells everybody. The
    cheat that opens all doors then does it for everybody, but not in the saved game.
  - **My cheats** makes every cheat that the host uses, with a button or as a word, one for all players. Everybody gets
    the jeep, the shield or the ten lives, and what can be on or off, such as flying, is on for all until the host
    switches it off. Who comes in later has it too. The free camera and `znetdebug` are always only for the one who uses
    them.

  T opens the chat here and I is for going idle, so the cheats that begin with these letters (`tenbombs`, `tinyblupi`
  and `iovercraft`) only work from the cheats menu.
- Everybody's own Blupi moves without any delay. The others are shown a moment later, about 0.1 seconds plus the time
  that the messages need, and move as smoothly as your own.
- Everybody should have the same version of the game. Players who still have version 1.1 can join as usual, but
  `reviveall`, `bringall` and the host's cheats for all players don't reach them, and they see everybody in the usual
  size. If one of them reaches the goal, the level is over for all. At x1.5 speed, they are a little behind the others.
  Going idle only works if the host has a newer version than 1.22, and the table after a level if it is newer than 1.23.
  Up to version 1.3, the host's `fastblupi`, `waterwalk`, `steadyfeet`, `discoblupi` and `headstand` don't reach the
  others, and they see nobody's color change.
  For players with an older version than the host, it shows "-" in place of the lost lives. If the host has version 1.23,
  the last player who is still there can't go idle.

How it works is described in [`src/coop.h`](src/coop.h), [`src/share.h`](src/share.h) and [`src/link.h`](src/link.h).

#### Battles

The host chooses "Battle" at the top of the lobby, for 2 to 8 players. The rules and the lobby are those of the
original: everybody has 10 lives, chooses a team and says when they are ready, and the last one who is left wins. The
rest is the same as in co-op, because DirectPlay is no longer a part of Windows:

- The host chooses the level with the arrows or the mouse wheel. The button next to the arrows changes between the
  games: the first one has 10 battle levels, the second one 12. The second game took over those of the first one, with small changes and level 10 built
  differently. The first game's levels have its own backgrounds, lava and rules.
- The same button leads to the missions that the host has made with the level editor, from all saves together. The
  others don't need the files. Players with version 1.23 or older can play them too, but see the number of another level
  in the lobby.
- Everybody's own Blupi moves without any delay, and the others move smoothly.
- Friends can come in [over the internet](#over-the-internet), with a code or an address.
- There are 8 teams, with the colors of co-op. The levels only have places for 4 of them. Teams 5 to 8 take the places
  that are free, and if there are none, two teams begin next to each other. The bombs there have both colors, and do
  nothing to either of them.
- In the level editor, you can give teams 5 to 8 start points and bombs of their own in these levels too (see `xmission`
  in [This branch](#this-branch)). Only the host needs the changed level. The original levels stay as they are. If
  somebody has version 1.21 or older, teams 5 to 8 begin as described above, so that the level is the same for all.
- All that is taken is gone for the others, also vehicles. There are no names and arrows in the level: you have to find
  the others yourself. A chat bubble shows where somebody is, but not while they are invisible.
- A player who has lost can watch the others until the battle is over, in the same way as in co-op, or go back to the
  lobby with "Quit". This is also true for the host. Then the next battle can begin at once, in the original everybody had
  to make a new game.
- While a battle is running, newcomers can watch it, or say in the lobby that they are ready for the next one.
- The host can pause the battle with the Pause key and change the speed. Menus pause nobody. T opens the line to write to
  the others.

#### Over the internet

- When a player makes a game, it asks the router to open a port (UDP 47620), so that others can come in. Most routers do
  this for programs (UPnP or NAT-PMP). The lobby then has a code like `FW00-00GH`. The host sends it to friends (the
  button with the disk copies it, and so does Ctrl+C), and they type or paste it into the box below the list of games.
- The code and all addresses are hidden in the lobby: it shows `********` in their place. The button with the eye, at the
  top right, shows them and hides them again. Copying works all the time. Each new game begins with them hidden.
- The port is closed again when the game ends. If the program is stopped by force, most routers close it within an hour.
  The button with the globe switches all this off, and the game remembers it. It is on the settings page of the host, and
  for battles in the lobby.
- Only the host needs an open port. Windows may ask the host whether the game may use the network: without a yes, nobody
  can come in.
- **The code contains the internet address of the host**, it is not encrypted. Give it only to people who may know the
  address, and leave it hidden when others see your screen. The game itself needs no server: everything goes directly
  from one player to the other.
- The game also checks whether others can really get in. For this, it asks three public servers for the address that the
  internet sees, and for an answer that only arrives if the port is open: `stun.cloudflare.com`, `stun.voipgate.com` and
  `stunserver2025.stunprotocol.org`. The questions have nothing about you or the game in them, but these servers see
  your internet address, like every web page that you open. They are only asked while you have a game that is open for
  the internet, not if the button with the globe is off, and never by those who join.
- The code is there as soon as your internet address is known, also if nobody gets in yet. Then "not open yet" is behind
  it, and the lobby tells you what to do: open the port by hand in the settings of the router, with "UDP" and the
  address that it shows. You don't have to start again: the lobby says by itself that the port is open now, usually in
  less than half a minute.
- If the router has opened the port and still nothing gets in, the lobby says this too. Then it is probably a firewall.
  If it couldn't be checked, for example because the servers don't answer, "not checked" is behind the code, and your
  friends may get in or not.
- With some providers, many customers share one address, and nobody can come in there. Then another player can be the
  host. To ask the router again and see the explanation once more, press the button with the globe twice.
- Friends can also type an address in place of a code, with any port: `203.0.113.5:51234`. The lobby shows the address of
  the host for this, after a click on the eye. An address like `192.168.1.20`, which it shows too, only works inside
  your own network.
- The button "Port for the games that you make", below the list of the games, changes the port for your own games. With
  a VPN that gives you a port, type that port there before you make a game. The code then has the address of the VPN and
  this port in it.
- The host's line has to send more than the others: about 4 KB a second with two players, 36 KB with five and 100 KB
  with eight (0.8 Mbit/s). Everybody else sends about 3 KB a second.
- The cheat `znetdebug`, typed in a level, shows what goes over the network: packets and KB per second, and for each
  connection the delay and how much is lost. Everybody can use it, and the numbers also go to the file `debug.txt`. The
  cheats `netpacked` and `ynosmooth` do nothing any more: they were for the old connection of the battles.

#### Recordings

- Every game is recorded: alone, in co-op and in battles. In a game with others, each player has a recording on their own
  computer. The button with the red dot opens the list: on the page with the saves, and on the one with the list of games.
  The newest recording is at the top.
- It isn't a video: the file only has what the players have done, and the game plays the level again with it. So an hour
  needs about 0.5 MB alone, 0.7 MB with two players and 1.4 MB with eight. The page shows the size of each recording and
  of all together.
- Alone, a recording goes on until you are back at the list of the saves, with the hub and all levels on the way. Saved
  games and cheats don't disturb it. The menus are not in it, and trying out a level in the editor is not recorded.
- You see what you have seen in the game: your own Blupi, or the player that you were watching while you were out or
  idle. In a recording with others, you can follow any of them: click on a player in the row above the line, or press Tab
  for the next one.
- Move the mouse for the bar at the bottom. A click on the line goes to this moment, and you can also drag it. The keys:

  | Key | What it does |
  | --- | --- |
  | Space | Stops it, or goes on |
  | Left, Right, mouse wheel | 10 seconds back or forward |
  | Page up, Page down | The level before, the next level |
  | Up, Down, or F5 to F8 | The speed: x1, x2, x4 or x8 |
  | Tab | Follows the next player |
  | Esc | Back to the list |

- "Video" next to the list, or the button with the film in the bar, makes a [video](#videos-of-recordings) of it.
- Next to the list, there are the statistics of the chosen recording: how long you have played, levels and battles won,
  your chests and those of the team, keys, vehicles, shots, how far you have gone, and what has cost you your lives.
  "All my games" adds up everything since the first game with this version.
- A level that somebody has made is in the recording itself, so you can still watch it after the level was deleted or
  changed. "Keep level" makes one of your own levels of it again. In a game with others, this only works if the host
  has allowed it.
- The switch at the bottom turns the recording off. The statistics go on. Deleted recordings go to the recycle bin of
  Windows, and still count for "All my games".
- The files are in `data\records`, the statistics in `data\stats.def`. There is no internet address and no code in them,
  but the names of the players and what they have written in the chat.
- To watch a recording from the first game, you need its files. If a later version of this game changes a rule, older
  recordings can look a little different there.

#### Videos of recordings

- A recording can be saved as an MP4 file (H.264 and AAC), which every player, phone and website can show. The page has
  these choices, and keeps them for the next time:

  | Choice | What there is |
  | --- | --- |
  | Part | The whole recording, one of its levels, or from one moment to another: move the ends of the yellow line |
  | Resolution | 720p, 1080p, 1440p or 4K |
  | Pictures per second | 30 or 60 |
  | Quality | Small file, good or best. The page shows how large the file can get at most. Most are much smaller: while the video is made, you see how large it will probably be |
  | Zoom | How large the level is in the video. The page says at which zooms the pixels are sharpest |
  | Player | In a game with others: whose way the video follows |
  | Names and chat | Shown, or not |
  | Sound | Sounds and music, without music, or none |

- The game plays the recording for the video as fast as the computer can, so it can be faster or slower than watching it.
  You can use other windows meanwhile. At the end, the game reads the file again and checks it.
- The videos go to `C:\User\Videos`. "Folder" opens it.
- A video of a game with others shows their names and what they have written, if you don't switch that off.
- The game uses the video encoder of Windows for this. The "N" editions of Windows only have it with the "Media Feature
  Pack" of Microsoft. The page tells you if it isn't there.
- If your graphics card can encode videos, it does that part. That is faster, above all in 4K, and leaves most of the
  processor to other programs. If it can't, or if something is wrong with its video, the processor makes it. To always
  use the processor, add the line `VideoCard=0` to `data\settings.def` while the game is closed.

#### Best times

- When you finish a level alone, the game keeps the run if it was the fastest one so far. This works for all levels of both
  games and for your own ones. The button with the stopwatch, on the page with the recordings, shows all best times.
- "Race my best run" on the same page, or the stopwatch in the pause menu, switches the race on. Then a see-through Blupi
  goes the way of your best run, a clock is at the top right, and after the level you see how much faster or slower you
  were. The other Blupi is only a picture: it touches nothing.
- A run doesn't count if a cheat was used, or if it began with a saved game in the middle of the level. The time goes on
  while you are in the level, but not while a menu is open or the game is paused.
- The runs are small files in `data\best`. If you change one of your own levels, it begins with a new time.

### Level editor

Everything from the original editor is still there. The menu with the items is new. At the bottom right, the red toolbox
opens a menu with the tools, and the button next to it one with the options. A letter in the corner of a tool is its key.
F1 or the button with the question mark shows all keys.

<p align="center">
  <img src="screenshot-items.png" width="80%" alt="The menu with the new items of the level editor: each item has a picture and a name">
</p>

- **Choose an item:** each button at the left is a group of items. A click on it (or the key E) shows all of them with
  their picture and their name, then click on one. You can also hold the button and release it on the item, as in the
  original. The mouse wheel goes to the other groups.
- **All looks of an item:** a small number in the corner of an item says how many looks it has. A click on the number, a
  right click on the item, or the key V shows them all: click on the one that you want. In the original, you only get from
  one to the next, with more clicks on the same place. That still works.
- **Lock the look:** with the key L ("Lock looks" in the options), another click on the same place doesn't change the look
  any more, and all that you place looks the same. L again brings the usual way back.
- **All levels on one page:** before the page of a level, there is one with a small picture of each level and its name.
  Point at one to see it larger, click to open it. A save can have as many levels as you like (up to 30,000).
- **Find a level:** type on this page, or click the magnifier. It then only shows the levels with these letters in their
  name, their number or the name of who made them, from all folders at once, and the folders with such a name. Capital
  letters and accents don't matter, and of several words, each must be there. `#12` only looks at the numbers. Enter opens
  the first one, the arrow keys go to the others. Esc brings the usual page back.
- **Folders for levels:** the button with the folder makes a new one, and F2 or the button with the letters in a folder
  changes its name. If you delete a folder, the levels in it are deleted too; the game asks first.
- **Several levels at once:** Ctrl + click selects a level or takes it out again, Shift + click selects all up to there, and
  Ctrl+A all of them. Drag them to another place in the list, onto a folder or out of it. Del or the red X deletes them:
  they go to the recycle bin of Windows. When levels change their places, their numbers change too.
- **Import many levels at once:** press the button with the arrow on this page. "Pick files" and "Pick folders" open a
  window of Windows, where you can choose zip files, levels (`.xch`) or folders anywhere on your PC, also several. What
  is in the folder `User` (see below) is in the list without that. Each zip file and each folder gets a folder of its own
  on the page with your levels. They go into the free places, so nothing is overwritten. Levels that you already have are
  left out, and if several files are exact copies of each other, you get the level once.
- **Levels as pictures:** the button with the map, on this page and on the page of a level, saves whole levels as PNG
  files: one, those that are selected, a folder, all of your own, or all of one of the two games. They are as large as in
  the game, 64 pixels for each cell. Only very large levels are made smaller. The pictures are in `User\Maps`. All levels
  of the second game need about a minute and 450 MB, those of the first game half of that.
- **Drop files on the window:** drag levels, zip files or folders from Windows onto the game, and they are imported in the
  same way. This works on the title screen, on the page with the players and in the editor. If you are on the page of a
  level or build in it, you stay there.
- **Levels to download:** the folder [levels](levels/README.md) here has some, with a short explanation of how to play them.
- **Who has made it:** when you export a level, your name is kept in the file: the one that you use online. If you have
  none yet, the game asks for it. "Made by" and this name are on the page of the level, and in the lobby next to the name
  of the level. If a friend keeps one of your levels, it still has your name.
- **Own music:** a level can have a MIDI file of yours as its music. Drop it on the page of the level or in its editor, or
  press the button with the folder on the page with the music. It becomes a part of the level file, so everybody who plays
  the level hears it, also in co-op and in recordings. It can have up to 1 MB. Version 1.64 and older play the track that
  was chosen before instead. Only use music that you may share. Your files have their reverb and all variations of the
  instruments, also if you put them in the place of the game's own ones in the folder `sound`.
- **Size:** the page with the backgrounds also has the width and the height of the level, from 100x100 to 1000x1000
  cells.
- **Tutorial:** when you open a level in the editor for the first time, a yellow pointer shows how everything works, in 45
  short steps and on a level of its own. Yours stays as it is. The arrow keys go back and on, Space is for a pause, a
  click on the bar goes to any step, and Esc ends it. "Tutorial" in the tools plays it again.

<p align="center">
  <img src="screenshot-tutorial.png" width="60%" alt="The tutorial shows how to copy and paste: a yellow pointer with the keys Ctrl and V next to it places another copy of two blocks, a chest and a crate. The box below says how it works">
</p>

- **Pick from the level:** point at an item and press Q, or click on it with the middle mouse button (the wheel), to go on
  with it. Its color comes with it. Q also works while you use another tool. If several items are in the same place, a
  small list shows all of them, and you can click on another one.
- **Pipette:** press I. A left click takes an item out of the level, with its look and its color, so you can build with it.
  A right click takes only the color and gives it to the [color pencil](#colors). A small square next to the mouse shows
  which color it is.
- **The last items:** what you have used last is in a row at the top. The keys 1 to 8 choose one of them.
- **Fill a rectangle:** hold Shift and drag. With the right mouse button, everything in it is taken away.
- **Fill a closed room:** press F or choose "Fill" in the tools, choose an item and click into the room: it gets full, up to the
  blocks around it. A frame shows before how far it goes. A click on a block changes all blocks of the same kind that
  touch each other into the chosen one. The right mouse button deletes them.
- **Lines:** press D and draw from one place to another, and your item is placed all the way. With Shift the line is
  straight or goes at an angle of 45 degrees. The right mouse button empties the line instead.
- **Select an area:** press S, or choose it in the tools, and draw a box. You can move it with the mouse, or copy it,
  cut it out, mirror it, turn it by 90 degrees, delete it or keep it as a piece with the buttons at the top. Ctrl+C,
  Ctrl+X, Ctrl+V, Ctrl+M (mirror) and Ctrl+R (turn) work too, and a copy can also go to another level. When you turn an
  area, things that only exist upright, such as trees and enemies, stay upright at their new places.
- **Ready-made pieces:** keep up to 99 things that you have built, and use them in all your levels. They are small files
  in `data` (`piece001.blp` and so on), which you can also give to friends.
- **Test from here:** Ctrl+T begins a test at the mouse. "Test from here" in the tools lets you click the place. After
  it, you are back where you were. With W ("Test path" in the options), a line shows where you ran in the last test, and
  crosses where you died: good for finding out how far Blupi jumps.
- **Moving around:** drag the level with the middle mouse button, or with Space and the left one. The wheel scrolls,
  with Shift sideways. With Ctrl it zooms, like the keys + and -, and the place under the mouse stays where it is. This
  zoom is only for the editor: a test has the zoom of the game. With Shift, the arrow keys are faster. "Camera speed" in
  the options sets how fast the wheel and the arrow keys are, from 50 % to 400 %.
- **More space:** H hides the buttons at the bottom right, and shows them again. You can build there then.
- **Map:** Tab shows the whole level with its start, its end and the chests. Click on it to go there. N keeps a small one
  in the upper right corner while you build.
- **Status line:** with U, a line at the bottom shows the cell and the pixel under the mouse, what is there, how many
  objects the level has, and a slider for the zoom.
- **Layers:** Y opens a small window for the objects, the blocks and the decoration. What is locked stays as it is,
  whatever you do. What is hidden is only hidden in the editor.
- **Item list:** A lists everything in the level, with the number of each. Click on one to go to the first of them, and
  again for the next. All of a kind can be replaced with the item that you have chosen, or deleted.
- **Level check:** K lists what could be wrong: things that hang in the air, a door without a key, a chest that Blupi
  can't reach, a place that he can't get out of, no goal and more. Click on one to go there. The check is simple, so it
  isn't always right.
- **Saved by itself:** the level is saved while you build. O ("Older versions" in the tools) shows how it was before you
  went on with it, and then every ten minutes. Click on one to go back to it: what you have now stays in the list.
- **Pictures:** Z saves the whole level or only the selected area as a PNG file, with its background or without it, so that
  one can see through where nothing is. You can go on building meanwhile.
- **Other windows:** the editor goes on when you click on another window, for example to look at a drawing or a video.
- **Items between the cells:** with "Grid" in the options, you can place items every 64, 32, 16 or 8 pixels. With "Move
  freely", you can drag an item anywhere: hold the middle mouse button on it.
- **Exact places:** Ctrl and the arrow keys move the item under the mouse by one pixel, with Shift by 8. X opens a box
  where you type its place. If an area is selected, the arrow keys move all items in it, and a button at the top lines
  them up: at one side, in the middle, with the same gaps, or to the grid.
- **Items behind others:** with this option, a new item goes behind the one that is already there, for example a
  bomb behind a crate. Without it, the new one takes its place, as in the original.
- **Ways of the lifts:** a dotted line shows where a lift or an enemy goes. With the lift tool, you can drag both ends
  of it.
- **Everything can move:** click with the lift tool on a chest, a bomb or another item, then where it should go, and it
  moves back and forth like a lift. This doesn't work with crates, signs, timed switches and air bubbles.
- **Times:** point at something that moves, and a small box shows how long it waits at both ends and how long it takes to
  go there and back. Type other numbers to change them. Below them is the whole cycle: how long it takes until everything
  begins again.
- **What shoots:** the box of a tank or a helicopter also has how often it shoots, also on its way. With "as usual", it
  shoots once at each end like in the original, if it waits there for 1.05 seconds or more.
- **Eight colors of personal bombs** in every level. In a battle, each one belongs to a team. Elsewhere, the yellow one is
  everybody's own, and the other seven explode.
- **Objects:** a level can have about 20,000 moving things, chests, bombs and so on (the original: 200). The number at the
  bottom shows how many there are.
- **Several goals:** a level can have more than one goal, also several golden keys of the first game. Each of them ends it.
- **Doors for chests:** point at a door that needs chests, and type how many: any number up to 20,000. The original has
  doors for 1 to 20 chests.
- **Lightning:** point at the machine that makes it, and choose how long it is, from 1 to 60 cells. The usual length is 4.
  A block in its way still stops it. Lightning machines to the other sides are in the last button.
- **Gravity machines:** point at one, choose to which side it works, and type how long its field is, from 1 to 60 cells. With
  60, it always goes up to the next block.
- **Teleporters:** give two of them the same [color](#colors), and they belong together, no matter of which kind they are.
  So there can be as many pairs as you like. Without a color, or if no other one has it, everything is as in the original:
  they lead to the next one of the same kind. Point at a teleporter, and a small button next to it shows you the other one.
  A teleporter can also need chests: point at it and type how many, from 1 to 63. Then it has a sign with the number, and
  it only works when so many chests have been found. With 0, it always works. Two that belong together have the same number.
- It has the items of both games. The Dream blocks are the last item of the fifth button, and an arrow
  on the background screen leads to the first game's 24 backgrounds. The first game's lava is next to the usual one in
  the sixth button, and its shield is next to the usual one in the eighth. Both look the same on every background. The
  usual ones look like those of the game that the background comes from. The secret crate has the first game's two looks
  like Dream blocks, too. Your own levels can mix everything.
- You can undo the last 100 steps: Ctrl+Z or the button with the arrow to the left, and Ctrl+Y or the other
  arrow to do them again. One step is all that you draw without releasing the mouse button, and a lift is one step too.
  If the change is not in the picture, the view goes there. The steps are still there after trying the level out or
  after a look at its page, until you open another level.
- On the page of a level, the arrows or the mouse wheel go to the other ones. With Ctrl, both go ten levels further.
- Levels can be saved to files and opened from them. The files are in the folder `User` of the drive that the game is on,
  usually `C:\User`. The list shows all of them, and the mouse wheel goes through its pages. The original stops after 100
  files.
- When you import a level of the first game from a file, it gets the first game's lava, background and rules. The files
  don't say which game they are from, so it is known by its Dream blocks, or by lava without anything that only the
  second game has. For other levels, choose one of the first game's backgrounds.
- One of your own levels can be a mission for [battles](#battles): the button with the bomb on its page changes it, and
  changes it back. A new one begins with some ground for all teams. The Blupi button then has their 8 start points, and
  no chests or goal are needed.

#### Level hubs

A level hub is a level with doors to your other levels, like the hubs of the two games. A door can also lead to another hub
with doors of its own, and so on. So you can make a whole game: with several worlds, with levels directly in the main hub,
or both.

<p align="center">
  <img src="screenshot-hub.png" width="80%" alt="A hub made in the editor: two world doors that are done, one with lava on it that is open, one that is still locked, and doors with numbers above. The golden columns next to the open doors have gone up">
</p>

**The quick way:** on the page of all your levels, select the levels for the hub (Ctrl + click), or open the folder that
they are in. Then press "New level hub", the button with the door, and type a name. The game builds the hub: a house with a
door for each of these levels, and a gate that opens after the level before it. It opens in the editor, and you can change
everything in it. If nothing is selected, it begins with five doors that don't lead anywhere yet. This button is also on the
page "Add a hub", see below.

**Make one yourself, or change it:**

1. Open the level that should be the hub in the editor. Press F2, or choose "Level hub" in the tools. A small window
   lists the other levels of this saved game. Click on a folder to open it, and on its name at the top to go back.
2. Drag a level from the list into the hub, and it gets a door there. If you drop it on a door, this door leads to it.
   You can also click on a level, and then on the place where its door should be. The doors, the gate and the way back are
   also above the list: click on one, then into the level.
3. Point at a door. A box above it has the number of the door (1 to 9999), the level behind it, whether it is always
   open, and its picture. With "Picture...", the door shows any block or item of the editor, in any look and any color
   that it can have. Without one, it is the blue sign with its number.
4. For a hub in the hub, make a second level with doors of its own, and let a door of the first one lead to it. The "Way
   back" is a sign that brings Blupi back to the hub before. In the main hub, it ends the game.
5. A "Gate to next level" is a column next to a door, up to two cells away. It slides up when this door opens, so it shows
   the way to the next level when the one before is done. The editor writes on it when it opens.

**How the doors open:** in the order of their numbers. The one with the lowest number is open at first. When its level
is done, the next one opens. Several doors can have the same number: they open together, and the next number needs all
of them. A hub behind a door is done when all its levels are, or earlier if Blupi finds a golden key in one of them or
reaches a goal in the hub itself. The whole game is won at a goal in the main hub, or when everything is done if it has
none. When Blupi has lost all his lives, the doors to the levels of this hub close again, as in the original. Those to
other hubs stay open. A button at the bottom of the window changes that. With several players, no door closes.

**Play it:** open a saved game. On the page where you choose the first or the second game, press the button with the
door ("Add a hub"), and choose one: also one from another saved game. It is then on this page next to the games, and you
can add as many as you like. "Listed with the games" in the window of the editor does the same. If you only have the files of one game, the page comes as soon as you have made a hub. A
click begins the hub, or goes on with it. Blupi goes through a door when he stands still in front of it, so he can walk
past the others. After each level he is back in front of its door. A small button in the corner of a hub shows a list of
all its levels: you can go straight to each one whose door is open. What you have done is kept for each saved game and
is never taken back when you open an older saved level.

**Play it with friends:** in the lobby, choose "Level hubs" on the settings page. The hubs are those of the saved game
that is chosen there. The others don't need any of the levels, they get them from the host. What you do together is kept
in the host's saved game, and the host can save in the middle of a level.

Each of the others gets the whole hub as well, with all its levels and the hubs in it. It is in the copy of the host's
save, "Bob's Save File", next to the two games on its page, and everything that you have done together is done there too.
So you can go on with it alone. The levels come in the background while you play. If you leave before the last one is
there, the rest comes the next time. When the host changes the hub, you get the new version in the next game, except for
levels that you have changed yourself. If the host doesn't let the others keep levels, or if you have turned off the copy
in the lobby, nothing is copied.

**Give it to others:** export the hub, and you get one zip file with all its levels. When somebody imports this file,
all doors lead to the right levels again.

#### Colors

Many blocks and things can have any color: slime, lava, rocks, tech-blocks, bricks, trees, crates, bombs, birds, chests
and many more. Point at one that you have placed, and a small button with four colors appears in its corner. Click on
it, or press C, and choose a color: with the mouse, with the numbers for red, green and blue, or one that you have used
before. For ice and one-way doors, the button is next to their pictures.

<p align="center">
  <img src="screenshot-colors.png" width="60%" alt="The box for the color above a pink block of slime, next to slime, lava, crates and a bomb in other colors">
</p>

The next ones that you place have the same color, until you choose another one or press "Original color". Q and the middle
mouse button take an item together with its color. The box for the colors also has a pipette: press it (or I), then click
anywhere in the level to take the color of this place, also from the background or from something that has its usual color.

The color pencil (P, or in the tools) is for many of them: choose a color in its panel, then click on everything that
should have it, or hold the mouse button and draw. With "All connected", one click also colors all blocks of the same
kind that touch each other, up to as many cells away as you type. All blocks of slime are one kind, for example,
whatever their shape. The right mouse button brings the original color back.

The slime creature can have any color, and its slime has the same one. Enemies in a tank or a helicopter have two colors: their own one, and that of their slime, which is below the times in the
box. The last square there is for any color. A glue cannon has these two colors as well. A tank and a helicopter for Blupi and a glue supply keep their look, but the
slime that comes out of them gets the color.

Things that already have several colors, such as the Dream blocks, the balls and the houses, stay as they are. So do the
usual keys and their doors, whose colors have a meaning.

#### New items

The last button of the editor has items that the original games don't have. They are only for your own levels, with the
backgrounds of both games. Point at one of them, and the editor tells what it does. For some of them, a small box above
the item lets you type a time or a text, or choose a color or a direction.

| Item | What it does |
| --- | --- |
| Ice | It is slippery: Blupi needs a moment to get going, and slides on when you release the key. |
| Level door, world door | They lead to another level of yours: see [level hubs](#level-hubs). A world door has the picture of an item. |
| Way back | It leads out of a hub, to the one before. |
| Gate to next level | A column next to a door of a hub. It slides up when this door opens. There is a blue and a golden one. |
| Gravity machine | In the glowing field in front of it, Blupi falls to where it points, and walks on the ceiling or on a wall. A jump takes him away from there for a moment. It points up, down, to the left or to the right: each click turns it. The field ends at the next block, at lava, or after as many cells as you type. Put several side by side for a wide one. If there is nothing at its end, it throws him out there. It also works in vehicles and under water. Crates and enemies don't feel it. |
| Springs | For walls and ceilings too: they throw Blupi up, down, to the left or to the right, also where a gravity machine has turned him. In your own levels, the usual spring also throws him down when he jumps against it from below. |
| Walk-through blocks | Click on any block, and everybody can walk and fall through it. It looks like before in the game, so it is good for secrets, also with a chest or something else in it. Click again to make it solid. |
| One-way door | It only opens from one side: to the right, to the left, up or down. |
| New keys, doors for them | Purple, pink and white, in addition to the three keys of the game. A key opens one door. |
| Colored water | Green: half as much air. Red: a quarter. Violet: twice as much. Yellow: Blupi can breathe in it. |
| Air bubbles | They rise from the ground under water and fill Blupi's air. |
| Submarine | Blupi drives through the water with it, and his air doesn't run out. With the action key it shoots slime, if he has a glue supply. Walls don't harm it, but enemies, bombs and other dangers blow it up. He gets out when you press Down on the ground, or with a jump at the surface. It only works in water. |
| Connected chests | All chests with the same number count as one: who takes one of them has them all. So a level can have several ways with a chest in each, and one way is enough. |
| Electric field | It is deadly like lava. A switch in its row turns it off and on again, and you choose how it is at first. |
| Lightning machine | Like the lightning of the game, but to any of the four sides. Lightning to the left or right comes when Blupi is near its row. You choose how long it is. |
| Glue cannon | It shoots glue in any direction. In its box, you choose the direction, how often it shoots, and when it begins. It can turn by itself, by as many degrees and as often as you like, or aim at the closest Blupi: then it has a red lamp, and you choose how far it sees him (1 to 39 cells, usually 15½). It has a color, and so has its glue. |
| Slime bomb | It covers Blupi with slime, also in a vehicle, and is gone without an explosion. It can be on the ground, at a wall or below a ceiling, or move. |
| Electric bomb | It kills Blupi with an electric shock and is gone. It only explodes if he is in a vehicle. It has the same places as the slime bomb. |
| Biting fish | It looks like the fish of the game, but with red eyes. It bites Blupi in half like a saw, and it is still there afterwards. |
| Bomb on a wall | It hangs on the wall at its left or right side. |
| Moving saw | It goes back and forth like a lift. A switch in its row stops it. |
| Bird nest, wasp nest | A bird or a wasp flies out every few seconds. When the nest is blown up, three come out at once, and then no more. |
| Timed switch | It stops the saws and electric fields in its row for some seconds. |
| Team switch, team door | The door opens when somebody stands at each switch of its color at the same time, and then it stays open. If there are fewer players than switches, it is enough that everybody stands at one. So a door with only one switch needs only one player. |
| One-way teleporter | From the entrance to the exit of the same color. There is no way back. Both are solid like the usual ones. It can need chests too. |
| Heavy crate | It takes two players to push it. Who plays alone can push it too. |
| Sign | Blupi reads your text when he stands at it. |
| Talking Blupi | He talks to whoever comes near, in bubbles like those of the chat in co-op. He has a name, any color, and a size from 30 to 400 %, sharp at any of them. |

What a talking Blupi says is on a page of its own: point at him and press "What he says...". Each text is a box there.
The player can choose one of up to four answers, and each answer leads to another text: drag from its yellow dot to the
box that comes next. With each text, and when somebody comes or goes away, he can also do something, such as wave or
laugh, with its sound. In co-op, everybody talks to him on their own.

#### Older versions

Version 1.74 doesn't know how far a glue cannon sees: there, it is always 15½ cells. One can still play such a level together, but to build it
together, everybody needs a newer version.

Version 1.73 and older don't know glue cannons, tanks and helicopters for which you have chosen how often they shoot, springs for
walls and ceilings, and gravity machines and lightning in other directions than those before. In co-op, a level with one of
these only begins if everybody has a newer version, and a player with an older one goes back to the lobby when somebody uses
one while you [build together](#building-together).

Version 1.72 and older don't know gravity machines and the doors of [level hubs](#level-hubs): nothing is at their place. In
co-op, a level with one of them and a hub only begin if everybody has a newer version, and a player with an older one goes
back to the lobby when somebody uses one while you [build together](#building-together).

Version 1.72 and older also show the biting fish as a usual fish, which is gone after it has caught somebody, and the submarine
as a helicopter that doesn't work in water. Teleporters that need chests always work there. Players with version 1.7 to
1.72 can still join a level with these three in co-op.

Version 1.64 and older don't know these fish and submarines, connected chests, electric fields, the bombs with slime or
electricity, talking Blupis, chest doors for more than 20 chests, enemies with a color of their own, teleporters that
belong together by their color, and more than 10,000 objects. In co-op, a level with one of these only begins if
everybody has a newer version. If somebody uses one of them while you [build together](#building-together), a player
with an older version goes back to the lobby. Longer or shorter lightning and several goals work in older versions too,
and so does colored lava, but they show it in its usual color.

Version 1.22 and older only know four colors of personal bombs. If somebody with such a version plays along, the other four
become one of these for everybody.

Version 1.5 and older don't know ice, walk-through blocks, one-way doors, the three new keys, the colors, and the first
game's shield as an item of its own.
When a level is [built together](#building-together), a player with version 1.5 goes back to the lobby as soon as somebody
uses one of them.

Version 1.41 and older don't know levels with the other new items, larger levels, levels with more than 200 objects, and the
levels with the numbers above 20. With others, such a level only begins if everybody has a newer version. The usual levels
can still be played together with them.

#### AI helper

An AI app on your PC can build in the level that is open in the editor, while you watch: for example a snowy mountain, or
only some more chests. The game is an MCP server for that. Claude Desktop, Claude Code and other apps that can use local MCP
servers work with it. The AI itself is not part of the game: you need such an app, and usually an account for it.

The game doesn't show anything of this until you switch it on in a file:

1. Close the game. Open the file `settings.def` in the folder `data` of the game with Notepad, add `BuildAI=1` as a new
   line at the end, and save it. If the file isn't there yet, change something in the settings of the game first.
2. Start the game. The tools of the editor (the red toolbox at the bottom right) have an "AI helper" now. Open a level
   there, and choose it.
3. Press "Copy for Claude Desktop" (it is also for the Code tab of this app) or "Copy for Claude Code (terminal)", and
   paste the text where the panel says. This is only necessary once. Most other apps take the text for Claude Desktop.
4. Tell the app what you want, for example "Build a snowy mountain in my Speedy Blupi level". The level must stay open in
   the editor.

- It sees and changes only the level that is open. It can also check the level for mistakes, such as a chest that nobody can
  reach. This check is a simple one, so try the level out yourself too.
- Ctrl+Z takes back what it has built, one step for each time it has built something. The name, the background, the music
  and the size of the level can only be changed back on its page.
- **It is off** until you do this, and `BuildAI=0` switches it off again. When it is on, only programs on your own PC that
  run under your name can reach it, nothing from the network or the internet. The app sends what it sees of the level to the
  company that runs its AI.
- It works while you [build together](#building-together) too. The others see what it builds, and don't need anything for it.
- The app starts the game's program a second time, without a window. If Windows says that the file is in use when you want to
  replace it with a newer version, close the AI app first. If you move the game to another folder, copy the text again.

#### Building together

- The host chooses one of the own levels in the lobby ("Custom levels" on the settings page, or a mission for a battle),
  and presses the button with the tools on its small picture. The editor opens for all players, also for those who come
  later. Up to 8 can build at once.
- Everybody sees at once what the others do, and their mice with their names. T opens the chat.
- Undo only takes back what you have done yourself. What somebody else has changed since then stays.
- Each player can test the level at any time. The others don't see it, and go on building.
- Esc brings you back to the lobby, and the same button to the others again. If the host leaves the editor, it is over
  for all.
- The level is saved in the files of the host while you build. How it was before is next to it, with the ending `.old`
  instead of `.blp`. The others can keep a copy with ["Keep level"](#playing-the-levels-together). The name of the level,
  its background and its music can only be changed by the host, on its page before.
- Everybody needs a newer version than 1.3 for it. Who has an older one waits in the lobby.

### Intended differences from the original

- Music is played with BASS, which avoids the pause the original has when music starts. To get the original Windows
  music code, set `USE_BASS` to `FALSE` in [`src/def.h`](src/def.h).
- All music is made with 44.1 kHz instead of 22.05 kHz, so hi-hats and cymbals are clearer. The tunes and their
  instruments are the same.
- Music always comes back when you return to a level. In the original it stays off if you change the music volume
  and put it back, or if you open a menu while the game is paused.
- Leaving or losing the last level (199) leads back to the first one, and the golden doors stay open. The original
  asks for the CD, because it looks for a level 190 that does not exist, and it closes the golden doors of the worlds
  10 to 12 when the level is lost.
- Losing all lives in one of your own levels changes nothing in the campaign. The original closes doors there if the
  level has the number 10 or higher: for level 12, those of the levels 11 to 19 in your saved game.
- Every piece of music starts again as soon as it is over. In the original, two of them (`MUSIC000` and `MUSIC006`)
  are followed by three minutes of silence, because of a mistake in the files.
- The game is not installed from the CD: it takes its files from a disc image or an installed game when it starts for the
  first time. The CD is not needed afterwards, and saves are kept in the game's own `data` folder.
- Joysticks can move diagonally, also with their cross, and have more buttons than the original's four.
- The picture is drawn with Direct3D 11 instead of DirectDraw. Menus, films and the original view
  are still the original 640x480 picture, enlarged to fit the window with sharp pixels.
- The game starts in fullscreen. Alt+Enter switches to a window, which can be resized and maximised. Fullscreen covers the
  desktop without changing the screen's resolution.
- The game sleeps between two pictures instead of keeping a processor core busy.
- A level is drawn with as many pictures per second as the screen can show. The original has 20, which can be chosen in
  the settings.
- F6, F7 and F8 play at x1.5, x2 and x3 speed. In the original, all three are x2. F5 is the normal speed.
- The swaying of the picture after the sting of a wasp follows the speed of the game, and ends with the sting. In the
  original, it always takes about 10 seconds: at x2 speed it goes on for 5 seconds after the sting.
- Several players are connected with UDP messages made for this game instead of DirectPlay, so it can't play with the
  original. Without a network game, nothing of this is active.
- The "decompilation" label that jummy added to the corner of the screen has been removed. This is still an
  unofficial rebuild, not the original game.

## Building

You need Visual Studio with the C++ desktop tools. The project file is set to the `v145` toolset; the builds tested
here used `v143` (Visual Studio 2022).

```
git clone --recurse-submodules <address of this repository>
```

Open `sb2-decomp.sln` and build **Release | x86**, or run this in a Developer Command Prompt:

```
msbuild sb2-decomp.sln /p:Configuration=Release /p:Platform=x86 /p:PlatformToolset=v143
```

The result is `Release\sb2-decomp.exe`, which needs no Visual C++ Redistributable. Put it in a folder with `bass.dll` and
`bassmidi.dll` from this repository's `bass` folder, then go on with step 2 of [Playing the game](#playing-the-game).

## Licence

The source code is licensed under the [GNU General Public License v3.0](LICENSE), like the project it is forked from.
This is a modified version.

BASS and BASSMIDI are not covered by that licence. They belong to Un4seen Developments and are free for
non-commercial use only; see [`bass/bass.txt`](bass/bass.txt). The Blupi games and names belong to Epsitec SA. This
project is not affiliated with or endorsed by Epsitec, Anthropic or the original decompilation's authors.
