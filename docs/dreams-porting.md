# Porting another Pinball Dreams table

What porting Ignition taught, for Steel Wheel, Beat Box and Nightmare. What Ignition does now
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
- The display: the rules keep the twenty characters, `Ignition` writes them over the engine's.

The handlers (objects' routine at +16h) are only those Ignition uses. Expect new ones: the
referee prints `handlers met`.

## What is Ignition's alone, and needs a table of its own

| what | where | Ignition's |
|---|---|---|
| the table's number | `ds:9bdf` | 0 |
| list pointers and constants | `PdRules::setup`, from `pd:07a9` | the whole of `kWords` |
| files | `DreamsSpike::load` | `TABLE2M.IGN`, `TBLDETLO.IGN`, `LEVEL1.MOD` |
| palette | `kIgnitionPalette` in the colour segment | `1ea8` |
| flippers | `kPivotX`, `kPivotY`, `kSwing`, `kFlipperPlaces` | check each |
| the sound's clock and the effects' period | 3,600,000 (`1c0d:4d61`), `sound:4baf` (a word per table) | not the Amiga's clock |
| the ball's picture | `kBallShape`, file offset `12724` | four planes, 15 by 15 |
| places a ball can rest | `traps_` in `Ignition` | the top lanes |
| one-way lines, rails | `DreamsSpike` | found by play and stuck-ball runs |
| jingle and effect numbers | the constants at the top of `Ignition.cpp` | |
| module places for Party Land's | `moduleOf` | |
| menu, best scores | `Front::kIgnition`, `TABLE5.HI`, `Config` | one Dreams table only |

The other tables' files end `.STW`, `.BBX` and `.NTM`. The program's set-up calls `pd:07a9` for
table 0, `0901`, `0a59` and `0bb7` for tables 1 to 3 (seen at `pd:0765`).

The class `Ignition` is mostly not about Ignition. Before the second table, split it into a
Dreams table class and what differs, and name `DreamsSpike` for what it now is.

## Sound lists (sound segment)

With `t` the table's number:

| list | at |
|---|---|
| main tune (a byte) | `3ba + t` |
| jingles' places | the word at `3ae + 2t` |
| effects' samples | the word at `4ba7 + 2t` |
| tunes' places | the word at `3a2 + 2(t + 2)` |
| effects' period | the word at `4baf + 2t`: `190`, `186`, `12c`, `190` |

`kEffectNote` is the note for Ignition's period. The module's sample names give the places each
piece of music is at, which is the quickest way to match them.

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
    ./build/encore-oracle-dreams <DREAMS> 8 10000      # minutes

The one-off harnesses used for traces and screenshots of the matrix were temporary and are not
kept. If the second table needs them again, they belong in `tools/`.
