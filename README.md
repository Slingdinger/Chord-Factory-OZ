# Chord Factory OZ

Chord progressions for the Octatrack's MIDI tracks: build up to 16 chords of up to eight notes, play
them from the trig keys, strum them, and put them on steps.

This is a working copy of **CHORDS FACTORY**, a module by [Djibdjib](https://github.com/Djibdjib) for
[octabam](https://github.com/sambanks/octabam), a toolkit for building your own Octatrack OS from
1.40C. The original lives at
[`modules/chords`](https://github.com/sambanks/octabam/tree/main/modules/chords) (added in
[PR #1043](https://github.com/sambanks/octabam/pull/1043)). This repo is where it gets modified for
OctaZach.

> **Private, work in progress.** The screenshots below come from the Octatrack emulator in octabam,
> running an MKI build. The emulator has no sound and no LEDs, so the trig key colours aren't shown.

---

## Contents

- [Quick start](#quick-start)
- [The chord page](#the-chord-page)
  - [Building a chord](#building-a-chord)
  - [Voice leading (VOIX)](#voice-leading-voix)
  - [The notes row](#the-notes-row)
  - [With FUNC held](#with-func-held)
  - [CHORD FILES: single chords](#chord-files-single-chords)
- [The top row: FILE, KEY, STRUM](#the-top-row-file-key-strum)
  - [KEY](#key)
  - [STRUM](#strum)
  - [FILE: bank files](#file-bank-files)
- [CHORDS, the trig mode](#chords-the-trig-mode)
- [Putting chords on steps](#putting-chords-on-steps)
- [Saving](#saving)
- [How it fits together](#how-it-fits-together)
- [Changes in this fork](#changes-in-this-fork)
- [To do](#to-do)
- [Credits](#credits)

---

## Quick start

| Do this | What happens |
|---|---|
| In MIDI mode, on the **NOTE** page, press **SRC** again | The chord page opens. Press it again to close. |
| On the chord page, tap a **trig key** | Picks that slot (1–16) and plays its chord while held. |
| Turn **A–E** | Build the chord: root, type, inversion, spread, octave. |
| Turn **F** (VOIX) | Voice-lead from the slot before: the smoothest move first. |
| **UP** from the slots | The chord's notes: move, add or remove single notes. |
| **UP** again | The top row: the chord's name (single-chord files), **FILE** (bank files), **KEY** (transpose the bank), **STRUM**. |
| **FUNC + DOWN**, choose **CHORDS** | The trig keys play the 16 slots. |
| **GRID REC**, hold trigs, press **UP** | Pick a chord from a list and put it on the held trigs. |

A chord has at most eight notes. A recorded step holds the lowest four in one MIDI trig's NOTE and
NOT2–NOT4; CHORDS keeps the rest with the step.

---

## The chord page

### An empty slot

![The chord page, empty slot](images/02-page-empty.png)

From the top:

1. **The top row**: the chord's name at the left (`-` when the slot is empty), then FILE, KEY and
   STRUM between dividers ([below](#the-top-row-file-key-strum)).
2. **The notes row**: the chord's notes, lowest first, from the left, with a `+` after the last (up
   to eight notes).
3. **The 16 slots** in a row of their own, one per trig key. The picked one is boxed; slots with a
   chord are filled.
4. **Six cells** for knobs A–F, each with its **encoder glyph** underneath: the six encoders as they sit
   on the panel (A B C over D E F), the column's own one filled.

### Building a chord

![C#m built in slot 1](images/03-page-built.png)

Turning a knob builds the chord in the picked slot. Its notes fill the notes row (C#3 E3 G#3) and
its name shows at the left of the top row (`C#m`): the root in capitals, the type in small letters. A major
chord is its root alone (`C`).

| Knob | Cell | What it sets |
|---|---|---|
| A | ROOT | The root note. |
| B | TYPE | 21 types: MAJ, MIN, 7, MAJ7, MIN7, HDIM, DIM, DIM7, AUG, SUS2, SUS4, 7SU4, 6, MIN6, ADD9, MAD9, MMA7, 9, MIN9, MAJ9, 5. |
| C | INV | The inversion. |
| D | SPRD | The voicing: CLS (close), DRP2, DRP3, OPEN, BASS (open, bass an octave down), 10E (bass, the rest an octave up), WIDE (each voice a further octave up). |
| E | OCT | The octave. |
| F | VOIX | Voice leading (next section). |

![D#maj7, first inversion, drop 3](images/04-page-shaped.png)

*Slot 2: D#maj7, inversion 1, DRP3: A#2 G3 D4 D#4.*

### Voice leading (VOIX)

![Slot 3 voice-led from slot 2](images/05-page-voix.png)

*Slot 3: F#, voice-led from slot 2, the third of eight answers.*

On a slot after one that holds a chord, knob F steps through ways to voice this chord so it moves as
little as possible from the one before: shared notes stay put, voices don't cross. The best answer
comes first. `n/m` leads the lowest four notes; past those, `An/m` leads every note.

A slot is **built** (A–E), **led** (VOIX) or **edited** (notes moved or added by hand). INV, SPRD and
OCT only shape a built chord: on a led or edited one their cells are empty, and turning one builds
the chord again.

![Five slots filled](images/07-page-bank.png)

*A bank in progress: Dm7, G7, Cmaj7, Am (led), Em.*

### The notes row

**UP** from the slots puts the cursor on the first note; **LEFT / RIGHT** move along the row.
**UP** again goes to the chord's name on the top row, and **DOWN** returns to the slots.

![The cursor on a note](images/15-notes-row.png)

| On | Do this | What happens |
|---|---|---|
| A note | Turn **LEVEL** | Moves that note a semitone a detent, past the others (no unison). Turned below the bottom, the note goes. While the chord sounds, only that note is sent again. |
| A `+` | **YES** | Adds the note before it, an octave up. |
| The name | **YES** | Opens [CHORD FILES](#chord-files-single-chords). |

![A# moved up to B](images/16-note-moved.png)

*The second note moved from A#2 to B2. The name follows (F#sus4) and VOIX reads EDIT.*

![A note added](images/17-note-added.png)

*Em with B3 added: YES on the `+` after G3.*

![Eight notes](images/18-eight-notes.png)

*Eight notes, the most a chord holds.*

### With FUNC held

![FUNC held](images/06-page-func.png)

| Knob | Cell | What it does |
|---|---|---|
| E | BASS | FREE, or the root always in the bass. |
| F | GAMME | The scale's chord on the next degree (needs SCALES). |

With FUNC held the trig keys are a keyboard (key 1 = C of the slot's octave): a key adds or removes
that note. The chord's notes light green and, with SCALES, the track's scale lights in its CHROMATIC
colours (tonic yellow, scale red). Without SCALES, C major in the same colours.

### CHORD FILES: single chords

![The cursor on the name](images/19-name-cursor.png)

**YES** on the chord's name (top row) opens CHORD FILES: single chords saved as files
(`AUDIO/CHORDS/<name>.CHORD`), so one chord can move between slots, banks and projects.

![CHORD FILES](images/20-chord-files.png)

| Key | What it does |
|---|---|
| YES on a file | Asks first; YES again loads it into the slot. |
| FUNC + YES | Saves the slot's chord under a name. |
| NO | Back one screen: in a folder, to the folder above; at the top, to the page. |
| SRC, AMP, LFO, FX1, FX2 | Close the window and open that page. |

---

## The top row: FILE, KEY, STRUM

![The cursor on FILE](images/11-top-row.png)

**UP** from the notes row puts the cursor on the chord's name, at the left. **LEFT / RIGHT** move
along the row (the name, FILE, KEY, STRUM), **DOWN** goes back to the notes.

### KEY

KEY moves the page's bank by semitones, -12 to +12, without changing the slots. With the cursor on
KEY, any knob or LEVEL moves it a semitone. The trig keys, the page and what they record all play
that far off. Each bank has its own KEY, saved with the project.

![KEY +3](images/12-key.png)

**YES** on KEY opens its menu, to write the KEY in for good:

![KEY's menu](images/13-key-menu.png)

| Row | What it does |
|---|---|
| COMMIT TO SLOTS | Moves every chord of the bank by KEY, then sets KEY to +0. |
| COMMIT TO SEQ TRIGS | Moves the notes on the MIDI track's steps in the pattern by KEY. KEY stays. |
| COMMIT TO BOTH | Both, then KEY +0. |

A chord or a step that would leave the MIDI note range is left as it is; the message counts them.
Steps recorded while KEY was set already hold the moved notes, so COMMIT TO SEQ TRIGS moves them
again.

### STRUM

STRUM plays a chord's notes one after another instead of together. Each bank has a **global**
strum that every slot follows; a slot set to **OWN** has its own.

**YES** on STRUM opens the panel. **FUNC + YES** on STRUM turns it on or off for the whole bank.

![The STRUM panel](images/21-strum-panel.png)

*The panel for slot 1. LEN A and LEN B differ, so the title shows the length now: `XF LEN 24`, the
crossfader at A.*

| Row | What it sets |
|---|---|
| **ALL** | Strum on or off for every slot. The top row reads STRUM ON or STRUM OFF. |
| **SLOT** | GLOBAL (the rows below are the bank's global) or OWN (they are this slot's; turning OWN on starts from the global). |
| **MODE** | OFF, UP, DOWN, ALT UP (1 3 2 4), ALT DOWN (4 2 3 1), the notes lowest first. |
| **LEN A**, **LEN B** | The strum's length, first note to last, at the crossfader's A and B sides; between them it slides with the crossfader. 0–127 in the sequencer's ticks (24 a 1/16, 96 a 1/4), with the nearest note value beside it: `-` before it when short of it, `+` after it when past it (`23 -1/16`, `25 1/16+`). It follows the tempo. |
| **CRV** | LIN (even gaps), EXP (speeding up), LOG (slowing down), RND (even, each a little off), SWING (every other gap twice as long). |
| **OCT** | -3 to +3 (0 is OFF): the chord played again that many octaves above or below, within LEN. |

UP / DOWN pick a row (the cursor opens on MODE); LEFT / RIGHT, a knob or LEVEL change it; YES or NO
shuts the panel. A new bank's global is UP over a 1/16, every slot GLOBAL, ALL off.

![SLOT OWN](images/22-strum-own.png)

*SLOT set to OWN: this slot keeps its own strum, starting from the global's values.*

![STRUM ON](images/23-strum-on.png)

*The top row with strum on.*

**How a strum plays**

- **Live:** the trig keys in CHORDS mode and the page's audition play strummed. Letting go of a key
  early doesn't cut the strum: it plays to its end, each note as long as the key was held. A new
  chord ends the last one's strum.
- **With ARP on:** a strummed chord key gives the arpeggiator only its lowest note, and each arp step
  strums the whole chord, moved by the arp's note (RNGE plays it in octaves). With strum off the arp
  cycles the chord's notes as before.
- **Recorded steps:** a chord recorded live, or placed with TRIG + UP, keeps the strum it was played
  with, so a later change to STRUM leaves it alone. On playback the step's first note sounds with the
  step and the rest follow, through MIDI ROUTING when the track is routed; the step's LEN is lengthened
  by the strum. The next trig, a stop or a mute ends it. ALL off plays every step's chord together.
- A copied pattern or MIDI track (FUNC + REC, FUNC + STOP, and its undo) keeps its steps' strum and
  notes 5–8. A single trig copied and pasted doesn't.
- Up to 512 strummed steps are kept in the project; past that the oldest is replaced.

### FILE: bank files

**FILE**, then **YES**, opens CHORDS FILES: bank files (all 16 slots, KEY and strum) in the Set's
`AUDIO/CHORDS` folder, so a bank can move between projects.

![CHORDS FILES](images/14-chords-files.png)

*A bank just saved as CHORDS 1.*

| Key | What it does |
|---|---|
| YES on a file | Asks first; YES again replaces the page's bank with the file's. |
| FUNC + YES | Saves the page's bank under a name. The first save makes `AUDIO/CHORDS`. |
| YES / RIGHT on a `NAME/` row | Opens that folder; LEFT goes back up. Up to 4 deep. |
| NO | Back one screen: in a folder, to the folder above; at the top, to the page. |
| SRC, AMP, LFO, FX1, FX2 | Close the window and open that page. |

---

## CHORDS, the trig mode

![The trig mode list](images/01-trig-mode-list.png)

**FUNC + DOWN** on a MIDI track: TRACKS, CHROMATIC, **CHORDS**, QUICK MUTE.

In CHORDS mode each trig key plays its slot's chord. Keys holding a chord light green, and yellow
while held. The chord goes through the stock CHROMATIC note, so the arpeggiator and the KEY take it
as held keys.

![The main page in CHORDS mode](images/08-main-chords-mode.png)

*No trig mode box on the main page in CHORDS mode: the MIDI pages keep their whole height. The LEDs
and the chord page show the chords.*

**Two keys at once:** the last one pressed plays. Hold trig 1, press trig 2: trig 1's chord stops and
trig 2's plays. Let go of trig 2 while trig 1 is still held: trig 1's chord plays again. Letting go
of a key that isn't the one sounding does nothing. The chord page's keys work the same way.

**On a MULTI audio track** ([MULTI-SAMPLER](https://github.com/Slingdinger/MULTI-SAMPLER)) the trig
mode list is the MIDI tracks', CHORDS included. The trig keys then play the chord slots of the MIDI
track with the same number (T1 plays M1's), through MIDI ROUTING. Build the chords on that MIDI
track's chord page.

---

## Putting chords on steps

- **Live recording:** play a slot while recording. It goes on one trig as NOTE and NOT2–4; notes 5–8
  and the strum are kept with the step.
- **Grid recording:** hold the trigs, press **UP**:

![The chord picker](images/10-grid-picker.png)

*Two trigs held: `CHORD ON 2 STEPS`, the bank's chords with their bass and spread.*

![The next chord](images/10b-grid-picker-down.png)

UP / DOWN browses (each is heard), YES places it on the held trigs, NO closes.

Beside SCALES, a chord step plays as written rather than being snapped to the scale.

---

## Saving

The slots, each bank's KEY and strum, and the recorded steps' notes 5–8 and strum are saved with the
project in `chords.work` (a STORE client). There are 16 banks of 16 slots. Older files load: a bank
from before KEY loads at KEY +0, one from before the global strum keeps its strummed slots as OWN.

A bank can also be saved to a file of its own (FILE), and a single chord too (CHORD FILES).

---

## How it fits together

The module's source is in [`chords/`](chords), as it is in OctaZach: octabam's
`modules/chords` plus this fork's changes. [`chords/README.md`](chords/README.md) is the technical
reference (every stock address it hooks); [`chords/STRUM.md`](chords/STRUM.md) is STRUM's design
and how it reaches the sequencer.

| File (in `chords/`) | What it is |
|---|---|
| `chords.c` | The engine: chord building, inversions, spreads, voice leading. Plain C, host-tested. |
| `adapter.c` | The Octatrack side: the page, its drawing, the MIDI sends, the trig mode, KEY, STRUM's scheduler, files, saving. |
| `hooks.s` | Assembly glue: STORE's file calls, SCALES, the trig mode's stock hooks, the sequencer tick and the trig sender STRUM uses. |
| `generate.py` | Compiles `chords.c` + `adapter.c` and joins `hooks.s` into `chords_unit.s`. |
| `chords_unit.s` | The unit the octabam build links. Generated: edit the sources, then regenerate. |
| `manifest.py` | The octabam module declaration: where it hooks into the OS. |
| `verify.py`, `test_chords.c` | The engine's host tests (every type, root, inversion and spread; voice leading). |

It needs octabam's **STORE** and **PAGES** modules. It works with **SCALES**, **MIDI ROUTING** and
**EVENTS** (with EVENTS a pattern copy keeps its steps' strum and notes 5–8).

To build it: copy `chords/` over `modules/chords` in an octabam checkout, then build a remix that has
CHORDS FACTORY in it (OctaZach does). After editing `chords.c`, `adapter.c` or `hooks.s`, run
`python3 chords/generate.py` to refresh `chords_unit.s`.

`generate.py --check` compares `chords_unit.s` with a fresh compile. A different m68k-elf-gcc version
produces different (still valid) output, so regenerate with the toolchain you build with.

---

## Changes in this fork

- **The page plays through FOLLOW.** The chord heard on the page is sent through `ch_fsend` in
  `hooks.s`, which hands it to 303 FOLLOW's `f3_page_send` when that module is in the build (a weak
  reference). Without FOLLOW it's the stock MIDI send.
- **The encoder glyph.** Under each column, a small map of the six encoders, the column's own filled.
- **Last-pressed priority.** Only the newest key held sounds; letting go of it plays the next one
  still held again (`ch_chord_key`, `ch_key_down` / `ch_key_up` in `adapter.c`).
- **CHORDS on MULTI audio tracks.** A MULTI track's trig mode list is the MIDI tracks', and its trig
  keys play the same-numbered MIDI track's chord slots through MIDI ROUTING (`ch_on`).
- **The top row and CHORDS FILES.** The page's top row reads the chord's name, FILE, KEY and STRUM. FILE saves and
  loads a bank as a file in `AUDIO/CHORDS`.
- **KEY.** A transpose per bank, applied as the chords play, with a menu to commit it.
- **STRUM.** A global strum per bank and OWN slots; MODE, LEN A / LEN B on the crossfader, CRV, OCT;
  live, under the ARP, and on recorded steps.
- **Eight notes.** A chord holds up to eight; the notes row edits them one at a time; VOIX leads every
  note too; CHORD FILES saves single chords.
- **Names.** A chord's name is its root in capitals and its type in small letters (`C#m`, `Dmaj7`;
  a major chord is its root alone): on the top row and in the picker.
- **Layout.** The chord's name sits at the left of the top row, with FILE, KEY and STRUM centred
  between dividers. The notes row starts at the left, the slots have a row of their own, and the
  six cells are equal with their contents centred. The band at the foot is gone.
- **No trig mode box** on the main page in CHORDS mode.

## To do

- Step on a chord trig: take a recorded step's notes into a slot.
- KEY transpose from outside the page.
- A panel option for what letting go of a key does to a strum: play to its end (now) or stop.
- A view of every chord in the bank at once.

---

## Credits

CHORDS FACTORY is by **Djibdjib**, tested on an MKII (OCTABAM36–43, Nov 2026, with SCALES). octabam is
by Sam Banks and contributors, under the MIT licence ([`LICENSE`](LICENSE), octabam's). Changes in this
repo by Slingdinger.
