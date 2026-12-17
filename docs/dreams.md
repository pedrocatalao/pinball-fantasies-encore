# Pinball Dreams on this engine

Pinball Dreams' tables, as far as they have got: Ignition and Steel Wheel, on a page of their own
in the menu. The
game files are the player's own (1993 DOS release, `PD.EXE` and its data); none are here.
For porting another table, see `dreams-porting.md`.

In the same spirit as Fantasies (`own-engine.md`): what a table does is rewritten by hand,
reading its lists from the player's own program, and a referee compares it with the original.
What the two games have in common is the engine's: players, high scores, the dot matrix, lamps,
sound, pause, nudge and physics. Only a game's own rules are its own.

## The physics

The ball moves by this engine's Fantasies physics, not Pinball Dreams'. So a shot does not
travel as it does in the original, and every surface bounces alike where PD.EXE has constants of
its own for each. Dreams' physics is left for a change of its own.

## Where the game around the rules differs

From a comparison with the `pddnative` recompilation (another build of the program, used as a
checklist). The rules themselves are PD.EXE's by the referee. What runs around them is this
engine's Party Land, and does these otherwise:

| | Pinball Dreams | here |
|---|---|---|
| ball waiting at the plunger | the players and ball number, the player's own blinking | the score |
| after a lock | "shoot the ball, player n" | the score |
| bonus count | "bonus x n", a step for each, its own two effects | Party Land's count |
| boosters | counted out on the display with an effect | not shown (they add nothing to the score) |
| no game on | the lamps tour, with the table's tunes | the table's texts, lamps still |
| nudge and tilt | more than three nudges within 70 frames | Party Land's |
| plunger, scrolling, physics | its own | Fantasies' |

The match drawn at the end of a Fantasies game is left out: Pinball Dreams has none.

## What there is

| | |
|---|---|
| `src/engine/dreams/DreamsSpike` | the picture, walls, gates and flippers, laid over the first table |
| `src/engine/dreams/PdRules` | a frame of the rules: hits, scores, event objects, lamps |
| `src/engine/dreams/DreamsTable` | Party Land's class with its rules taken out and those put in |
| `tools/oracle/dreams.cpp` | the referee for the rules |

A table scores and lights its lamps, and a game runs to its end: serving, drains, the bonus
count, players and best scores are Party Land's own code, and so is the score on the display.
The rules are told where the ball is when it moves, and which line of the map it crossed; what
it scores is added to the engine's score. At each new ball the targets, lamps and objects are
put right as PD.EXE does it; a locked ball brings a new one to the plunger and comes back in
place of the next to drain; a held bonus is counted twice; an extra ball is played.

With Pinball Dreams' folder (`DREAMS`) beside `FANTASY`, the menu has a page of its own for
it, reached from the banners with the left and right arrows: two banners as the four tables have,
Pinball Dreams' own, from `PDTIT.VGA`, the screen its tables are chosen on. F1 or F2 plays one, or
enter or a controller's button the one the cursor is on. Best scores are kept in `TABLE5.HI`
(Ignition) and `TABLE6.HI` (Steel Wheel). No recording of either is kept or sent.

Steel Wheel has two ramps, the engine's second level: the ball goes up and comes down where the
maps' sensor lines say, and is hidden under them on the way past below.

Two places where this is not PD.EXE:

- after giving back the last locked ball PD.EXE still says one is locked (its list of locks ends
  in FFFFh, which it reads as a full one); here a real one is looked for
- the boosters' count adds nothing to the score in PD.EXE either (it lands past the score's
  twelve digits), and is left out
- Steel Wheel's ball is helped where this engine's physics would hold it for good: given a push
  off the level top of the high ramp; a bumper's straight-up kick leans to one side (the first
  bumper is right under a lane); and a ball still for two seconds up the table is rolled off

## The dot matrix

In play, and between games, the matrix shows what PD.EXE would: its routines for the display
(`pd:2c65`, `pd:2d49`, `pd:3962`) are in `PdRules`, which keeps the twenty characters the
program has on its own display, and `DreamsTable` writes them in Fantasies' letters over whatever
the engine drew. So the messages scroll, flash and count up as they did, the hurry-up runs, and
after a while without score the table's own texts come round. The program's marks that the
letters have no shape for are left blank.

The bonus count, the match, the best scores, the tilt and the quit question are the engine's,
in its own words but for a lost ball's, which says "BALL LOST".

A message that flashes every frame does so here too, which at 60 frames a second is more
visible than on the original's screen.

## The sound

The module is `LEVEL1.MOD` or `LEVEL2.MOD`, and which of it is played for what is read from PD.EXE: the rules
leave their requests in its data, as the program's do, and `DreamsTable` takes one a frame. What
the engine itself asks for (a new game, a ball served, the bonus, the game over) is Party
Land's places and samples, which `ForeignModule` (`engine/game/TableMusic.h`) turns into
the table's; its effects for things Dreams has none of are not played.

A table's effects are all played at the one period PD.EXE gives it (400 for Ignition, 390 for
Steel Wheel). PD.EXE's driver counts a
period in 3,600,000 beats a second, not the Amiga's 3,546,895, so the module and the effects
are played by that clock: a quarter of a semitone higher than a module player has them. The
sound has not been compared with the original running, nor has the matrix.

## The referee

    encore-oracle-dreams <PinballDreams dir> [seeds] [frames] [table: 1 or 2]

PD.EXE's frame of play (`pd:1476`) and ours are given the same ball, and the two data segments
must then be the same byte for byte (but where the program keeps a segment's address). The
routines that only draw or wait are made to return at once. Six seeds of 6000 frames take about
six minutes, most of it the countdown, which stands for thousands of frames.

It also compares the twenty characters of the display, frame by frame, and the sound requests
made in each.

It does not yet cover: a ball lost, the bonus count and the next player (`pd:15f4`); and a new
game's resets.
