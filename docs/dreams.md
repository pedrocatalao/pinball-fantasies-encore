# Pinball Dreams on this engine

Pinball Dreams' tables, as far as they have got: Ignition, on a page of its own in the menu. The
game files are the player's own (1993 DOS release, `PD.EXE` and its data); none are here.
For porting another table, see `dreams-porting.md`.

In the same spirit as Fantasies (`own-engine.md`): what a table does is rewritten by hand,
reading its lists from the player's own program, and a referee compares it with the original.
What the two games have in common is the engine's: players, high scores, the dot matrix, lamps,
sound, pause, nudge and physics. Only a game's own rules are its own.

## What there is

| | |
|---|---|
| `src/engine/dreams/DreamsSpike` | the picture, walls, gates and flippers, laid over the first table |
| `src/engine/dreams/PdRules` | a frame of the rules: hits, scores, event objects, lamps |
| `src/engine/dreams/Ignition` | Party Land's class with its rules taken out and those put in |
| `tools/oracle/dreams.cpp` | the referee for the rules |

Ignition scores and lights its lamps, and a game runs to its end: serving, drains, the bonus
count, players and best scores are Party Land's own code, and so is the score on the display.
The rules are told where the ball is when it moves, and which line of the map it crossed; what
it scores is added to the engine's score. At each new ball the targets, lamps and objects are
put right as PD.EXE does it; a locked ball brings a new one to the plunger and comes back in
place of the next to drain; a held bonus is counted twice; an extra ball is played.

With Pinball Dreams' folder (`DREAMS`) beside `FANTASY`, the menu has a page of its own for
it, reached from the banners with the left and right arrows: a banner as the four tables have,
Pinball Dreams' own, from `PDTIT.VGA`, the screen its tables are chosen on. Ignition's best scores are kept
in `TABLE5.HI`. No recording of it is kept or sent.

Two places where this is not PD.EXE:

- after giving back the last locked ball PD.EXE still says one is locked (its list of locks ends
  in FFFFh, which it reads as a full one); Ignition looks for a real one
- the boosters' count adds nothing to the score in PD.EXE either (it lands past the score's
  twelve digits), and is left out

## The dot matrix

In play, and between games, the matrix shows what PD.EXE would: its routines for the display
(`pd:2c65`, `pd:2d49`, `pd:3962`) are in `PdRules`, which keeps the twenty characters the
program has on its own display, and `Ignition` writes them in Fantasies' letters over whatever
the engine drew. So the messages scroll, flash and count up as they did, the hurry-up runs, and
after a while without score the table's own texts come round. The program's marks that the
letters have no shape for are left blank.

The bonus count, the match, the best scores, the tilt and the quit question are the engine's,
in its own words but for a lost ball's, which says "BALL LOST".

A message that flashes every frame does so here too, which at 60 frames a second is more
visible than on the original's screen.

## The sound

The module is `LEVEL1.MOD`, and which of it is played for what is read from PD.EXE: the rules
leave their requests in its data, as the program's do, and `Ignition` takes one a frame. What
the engine itself asks for (a new game, a ball served, the bonus, the game over) is Party
Land's places and samples, which `ForeignModule` (`engine/game/TableMusic.h`) turns into
Ignition's; its effects for things Ignition has none of are not played.

The effects are all played at the one period PD.EXE gives them, 400. PD.EXE's driver counts a
period in 3,600,000 beats a second, not the Amiga's 3,546,895, so the module and the effects
are played by that clock: a quarter of a semitone higher than a module player has them. The
sound has not been compared with the original running, nor has the matrix.

## The referee

    encore-oracle-dreams <PinballDreams dir> [seeds] [frames]

PD.EXE's frame of play (`pd:1476`) and ours are given the same ball, and the two data segments
must then be the same byte for byte (but where the program keeps a segment's address). The
routines that only draw or wait are made to return at once. Six seeds of 6000 frames take about
six minutes, most of it the countdown, which stands for thousands of frames.

It also compares the twenty characters of the display, frame by frame, and the sound requests
made in each.

It does not yet cover: a ball lost, the bonus count and the next player (`pd:15f4`); and a new
game's resets.
