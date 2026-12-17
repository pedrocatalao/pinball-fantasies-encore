# Porting another Pinball Dreams table

What porting Ignition and Steel Wheel taught, for Beat Box and Nightmare. What the tables do now
is in `dreams.md`. Add to this as each table goes in.

Addresses are PD.EXE's (1993 DOS release). Data is segment `0a59`, colours `070c`, sound
`1c0d`; a place in the file is segment × 16 + address + 400h (the header).

## The order that worked

1. **Playfield only** (`DreamsSpike`): picture, walls, gates, flippers. Play it before writing
   any rules.
2. **Referee, then rules.** `tools/oracle/dreams.cpp` runs PD.EXE's frame beside `PdRules`.
   Write a routine, run it, fix the first difference.
3. **Between balls**: new ball, player's turn, locked balls. The referee calls these one at a
   time, apart from the frame.
4. **Menu, scores, art.**
5. **Display and sound.**

The `pddnative` recompilation is a good map of what each routine is for. It has no licence and
is another build: copy no code, and check every address. Compare the list of what it does with
ours before calling a table done. Doing that late found the missing ball reset, locked ball
release, boosters, held bonus and extra ball.

## What should carry over

- `PdRules`' machinery: hit rectangles, lanes, targets, event objects and their stack, lamps,
  countdown, roulette, messages and their effects.
- `TableMusic`'s `ForeignModule`, and reading the sound lists.
- The score: the rules are given the engine's score before each frame and it is read back.
- The display: the rules keep the twenty characters, `DreamsTable` writes them over the engine's.

The handlers (objects' routine at +16h) are those Ignition uses; Steel Wheel needed no new
ones. The referee prints `handlers met`.

## What each table needs of its own

| what | where |
|---|---|
| the table's number | `ds:9bdf`: 0 Ignition, 1 Steel Wheel, 2 Beat Box, 3 Nightmare |
| list pointers and constants | `kWords` in `PdRules::setup`, from the set-up at `pd:07a9`, `0901`, `0a59`, `0bb7` |
| the ball reset's own events | `resetBall` (Steel Wheel pushes one, `pd:42fb`) |
| playfield: palette, flippers, bumpers, slingshots, rail feet, ramps | `layoutOf` in `DreamsSpike.cpp` |
| one-way lines | `DreamsSpike`, found by play and stuck-ball runs |
| places a ball can rest | `traps_` or `still_` in `DreamsTable` |
| menu, best scores | `Front` (two banners fit a page), `App`, `TABLE5.HI`/`TABLE6.HI`, `Config` |

The files end `.IGN`, `.STW`, `.BBX` and `.NTM`; the module is `LEVEL1.MOD` onwards. The sound
lists, the music places and the clock all follow from the table's number: jingle and effect
numbers mean the same on every table (`moduleOf`).

`PdRules` takes the table in `setup`, and the referee as its last argument. A third table wants a
third place on Dreams' menu page, which has room for two banners.

## Playfields

The set-up routines (`pd:07a9` onwards) write the same 55 words for each table, so comparing
two of them gives the numbers: the palette's place (the word at `91bf`), its colours past 64
(`8e96`), and the flippers' places (`7cca`, an address in the data segment).

| | Ignition | Steel Wheel |
|---|---|---|
| palette, in segment `070c` | `1ea8`, 125 colours | `20d6`, 110 |
| flippers' places, in the file | `1265c` | `126c0` |
| flippers turn about | 89 and 200, 460 | 92 and 204, 471 |
| bumpers | two | three |
| ramps | none | two |

`--dreams-spike <dir> --dreams-table 2` goes straight to Steel Wheel.

**Ramps** are the engine's second level. `TBLDETHI` is its walls, made as the playfield's are,
filled from a place inside each ramp and stopped at the lines that take the ball down. In the
maps a sensor line of angle `fe` goes up and one of `fd` comes down (`pd:1e02`): each is a box
in Party Land's list for that way (room for five up, ten down). Picture colours from 128 stand
over a ball below. Lines of angle `fc` make the pull on the ball 17 in place of 9, and `fb`
puts it back (`pd:2176`, `21d9`): `beforeProbe` follows them and adds the difference. The
level top of Steel Wheel's high ramp held the ball until it was given a push there (`crest`).
The rules have switch lists of their own for up there (`pd:2183`, `21b2`): tell them which level
the ball is on (`PdRules::setLevel`).

Run random games with the rules on as well as without. With them, Steel Wheel's ball went up and
down for good between its first bumper and the lane above (a straight kick now leans), and
balanced on the posts between the lanes (`still_`).

A rail whose two lines in the map are a ball's width apart vanishes when the walls are widened
by the ball, and the ball goes through it (Steel Wheel's, beside its cages). Put such rails in by
hand (`thin` in `layoutOf`). To find them, flood from the open with the engine's ball and with the
map's lines, the flippers' feet shut in both, and compare.

## Sound lists (sound segment)

With `t` the table's number:

| list | at |
|---|---|
| main tune (a byte) | `3ba + t` |
| jingles' places | the word at `3ae + 2t` |
| effects' samples | the word at `4ba7 + 2t` |
| tunes' places | the word at `3a2 + 2(t + 2)` |
| effects' period | the word at `4baf + 2t`: `190`, `186`, `12c`, `190` |

The effects' period is given to the module as it is (`ForeignModule::period`).

## Differences already seen for table 3

PD.EXE tests the table's number in places `PdRules` follows only for Ignition:

- the hurry-up counts down and ends, where Ignition's counts up (`pd:2c91`)
- jingle 11h turns off the other jingles (`pd:CODE` of the sound segment, `5d3d`)
- the roulette runs longer (`pd:3ed9`)
- tables 2 and 3 have a fourth jackpot text (`update_texts`)

Table 0 alone has the boosters' text. Search the listing for `9bdf` before each table.

## Traps

- **The referee stubs hide state.** The display routine counts the hurry-up and lets go of
  finished messages, so with it stubbed both went wrong unseen. Stub only what draws dots or
  waits.
- **Requests in memory** (sound `8769`, jingle `876a`): clear them before each refereed frame,
  or a routine that should ask again and does not goes unnoticed.
- **PD.EXE has bugs.** Its list of locks ends in FFFFh, which it reads as a full lock. Keep
  `PdRules` faithful and guard in the table class.
- **Balls stick** on rails, flipper pivots and post tops that the original's physics never
  rests on. Run many random games and look for a ball that does not move.
- **Test harnesses** must call `noSound()` every frame, or waits for a jingle never end.
- **Party Land shows through**: its words ("GETTING SICK HUH"), its drop targets in the walls,
  its bumper scores, its music places.

## Commands

    cmake --build build -j
    ENCORE_DATA=<FANTASY> ENCORE_DREAMS=<DREAMS> ctest --test-dir build
    ./build/encore-oracle-dreams <DREAMS> 8 10000 2    # minutes; the last is the table

The one-off harnesses used for traces and screenshots of the matrix were temporary and are not
kept. If the second table needs them again, they belong in `tools/`.
