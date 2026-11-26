# Chord Factory OZ

Chord progressions for the Octatrack's MIDI tracks: build up to 16 chords, play them from the trig
keys, and put them on steps.

This is a working copy of **CHORDS FACTORY**, a module by [Djibdjib](https://github.com/Djibdjib) for
[octabam](https://github.com/sambanks/octabam), a toolkit for building your own Octatrack OS from
1.40C. The original lives at
[`modules/chords`](https://github.com/sambanks/octabam/tree/main/modules/chords) (added in
[PR #1043](https://github.com/sambanks/octabam/pull/1043)). This repo is where it gets modified for
OctaZach.

> **Private, work in progress.** The screenshots below come from the Octatrack emulator in octabam,
> running an MKI build. The emulator has no sound and no LEDs, so the trig key colours aren't shown.

---

## Quick start

| Do this | What happens |
|---|---|
| In MIDI mode, on the **NOTE** page, press **SRC** again | The chord page opens. Press it again to close. |
| On the chord page, tap a **trig key** | Picks that slot (1–16) and plays its chord while held. |
| Turn **A–E** | Build the chord: root, type, inversion, spread, octave. |
| Turn **F** (VOIX) | Voice-lead from the slot before: the smoothest move first. |
| **UP** on the chord page | The top row: **FILE** (save and load banks), **KEY** (transpose the bank), STRUM. |
| **FUNC + DOWN**, choose **CHORDS** | The trig keys play the 16 slots. |
| **GRID REC**, hold trigs, press **UP** | Pick a chord from a list and put it on the held trigs. |

A chord has at most 4 notes, stored as one MIDI trig's NOTE and NOT2–NOT4.

---

## The chord page

### An empty slot

![The chord page, empty slot](images/02-page-empty.png)

At the top, the [top row](#the-top-row-file-key-strum): FILE, KEY and STRUM. Under it the chord's
notes, then the 16 slots, one per trig key; the picked one is boxed, slots with a chord are filled.
Below them, six cells for knobs A–F, each with its **encoder glyph** underneath: the six encoders as they
sit on the panel (A B C over D E F), the column's own one filled. The bar at the foot shows the picked slot (`CHORDS 1/16`) and, on
the right, its chord name (`-` when empty).

### Building a chord

![A chord built on C#](images/03-page-built.png)

Turning a knob builds the chord in the picked slot. Its notes appear over the slots (C#3, E3, G#3) and
its name at the bottom right (`C#m`).

| Knob | Cell | What it sets |
|---|---|---|
| A | ROOT | The root note. |
| B | TYPE | 21 types: MAJ, MIN, 7, MAJ7, MIN7, HDIM, DIM, DIM7, AUG, SUS2, SUS4, 7SU4, 6, MIN6, ADD9, MAD9, MMA7, 9, MIN9, MAJ9, 5. |
| C | INV | The inversion. |
| D | SPRD | The voicing: CLS (close), DRP2, DRP3, OPEN, BASS (open, bass an octave down), 10E (bass, the rest an octave up), WIDE. |
| E | OCT | The octave. |
| F | VOIX | Voice leading (next section). |

![D# MAJ7, first inversion, drop 3](images/04-page-shaped.png)

*Slot 2: D# MAJ7, inversion 1, DRP3: A#2, G3, D4, D#4.*

### Voice leading (VOIX)

![Slot 3 voice-led from slot 2](images/05-page-voix.png)

*Three slots filled, slot 3 picked: F#, voice-led from slot 2.*

On a slot after one that holds a chord, knob F steps through ways to voice this chord so it moves as
little as possible from the one before: shared notes stay put, voices don't cross. The best answer
comes first (`3/8` here is the third of eight). A voice-led slot shows no INV, SPRD or OCT;
turning one of those builds the chord again from scratch.

### With FUNC held

![FUNC held: voices, bass, scale](images/06-page-func.png)

| Knob | Cell | What it does |
|---|---|---|
| A–D | VX1–VX4 | Moves one voice a semitone up or down. The slot becomes *edited*. |
| E | BASS | FREE, or the root always in the bass. |
| F | GAMME | The scale's chord on the next degree (needs SCALES). |

With FUNC held the trig keys are also a keyboard (key 1 = C of the slot's octave): a key adds or removes
that note. The chord's notes light green, and with SCALES the track's scale lights too.

A slot is **built** (A–E), **led** (VOIX) or **edited** (notes moved or typed).

### The top row: FILE, KEY, STRUM

![The cursor on FILE](images/11-top-row.png)

**UP** puts the cursor on the top row, **LEFT / RIGHT** move along it, **DOWN** goes back to the slots.

**KEY** transposes the page's bank, -12 to +12 semitones. With the cursor on KEY, any knob moves it a
semitone. The trig keys, the page and what they record all play the bank's chords that far off; the
slots themselves stay as they are. Each bank has its own KEY, saved with the project.

![KEY +3](images/12-key.png)

**YES** on KEY opens its menu, to write the KEY in for good:

![KEY's menu](images/13-key-menu.png)

| Row | What it does |
|---|---|
| COMMIT TO SLOTS | Moves every chord of the bank by KEY, then sets KEY to +0. |
| COMMIT TO SEQ TRIGS | Moves the notes on the MIDI track's steps in the pattern by KEY. KEY stays. |
| COMMIT TO BOTH | Both, then KEY +0. |

A chord or a step that would leave the MIDI note range is left as it is.

**FILE**, then **YES**, opens CHORDS FILES: bank files in the Set's `AUDIO/CHORDS` folder, so a bank
can move between projects.

![CHORDS FILES](images/14-chords-files.png)

| Key | What it does |
|---|---|
| YES on a file | Asks first; YES again replaces the page's bank (all 16 slots) with the file's. |
| FUNC + YES | Saves the page's bank under a name. The first save makes `AUDIO/CHORDS`. |
| YES / RIGHT on a `NAME/` row | Opens that folder; LEFT goes back up. Up to 4 deep. |
| NO | Back to the page. |

**STRUM** isn't built yet.

---

## CHORDS, the trig mode

![The trig mode list](images/01-trig-mode-list.png)

**FUNC + DOWN** on a MIDI track: TRACKS, CHROMATIC, **CHORDS**, QUICK MUTE.

![The main page in CHORDS mode](images/08-main-chords-mode.png)

In CHORDS mode each trig key plays its slot's chord. Keys holding a chord light green, and yellow while
held. The box on the main page shows how many slots hold a chord and the sixteen slots.

![A chord being played](images/09-main-playing.png)

*Trig 2 held: the box shows the chord last played (F, bass A2, voice-led answer 2).*

**On a MULTI audio track** ([MULTI-SAMPLER](https://github.com/Slingdinger/MULTI-SAMPLER)) the trig
mode list is the MIDI tracks', CHORDS included. The trig keys then play the chord slots of the MIDI
track with the same number (T1 plays M1's), through MIDI ROUTING. Build the chords on that MIDI
track's chord page.

The chord goes through the stock CHROMATIC note, so the arpeggiator and the KEY take it as held keys.

**Two keys at once:** the last one pressed plays. Hold trig 1, press trig 2: trig 1's chord stops and
trig 2's plays. Let go of trig 2 while trig 1 is still held: trig 1's chord plays again. Letting go
of a key that isn't the one sounding does nothing. The chord page's keys work the same way.

---

## Putting chords on steps

- **Live recording:** play a slot while recording; it goes on one trig as NOTE and NOT2–4.
- **Grid recording:** hold the trigs, press **UP**:

![The chord picker](images/10-grid-picker.png)

The picker lists the bank's chords. UP / DOWN browses (each is heard), YES places it on the held trigs,
NO closes.

Beside SCALES, a chord step plays as written rather than being snapped to the scale.

---

## Saving

The slots and each bank's KEY are saved with the project in `chords.work` (a STORE client). There are
16 banks of 16 slots. A bank can also be saved to a file of its own (FILE on the top row).

---

## How it fits together

The module's source is in [`chords/`](chords), as it is in OctaZach: octabam's
`modules/chords` plus this fork's changes. `chords/README.md` is Djibdjib's original technical notes
(every stock address it hooks, what was measured).

| File (in `chords/`) | What it is |
|---|---|
| `chords.c` | The engine: chord building, inversions, spreads, voice leading. Plain C, host-tested. |
| `adapter.c` | The Octatrack side: the page, its drawing, the MIDI sends, the trig mode, saving. |
| `hooks.s` | Small assembly glue: STORE's file calls, SCALES, the trig mode's stock hooks. |
| `generate.py` | Compiles `chords.c` + `adapter.c` and joins `hooks.s` into `chords_unit.s`. |
| `chords_unit.s` | The unit the octabam build links. Generated: edit the sources, then regenerate. |
| `manifest.py` | The octabam module declaration: where it hooks into the OS. |
| `verify.py`, `test_chords.c` | The engine's host tests (every type, root, inversion and spread; voice leading). |

It needs octabam's **STORE** and **PAGES** modules, and works with **SCALES**.

To build it: copy `chords/` over `modules/chords` in an octabam checkout, then build a remix that has
CHORDS FACTORY in it (OctaZach does). After editing `chords.c` or `adapter.c`, run
`python3 chords/generate.py` to refresh `chords_unit.s`; after editing `hooks.s` likewise.

`generate.py --check` compares `chords_unit.s` with a fresh compile. A different m68k-elf-gcc version
produces different (still valid) output, so regenerate with the toolchain you build with.

---

## Changes in this fork

- **The page plays through FOLLOW** (OctaZach 202). The chord heard on the page is sent through
  `ch_fsend` in `hooks.s`, which hands it to 303 FOLLOW's `f3_page_send` when that module is in the
  build (a weak reference), so a MIDI track that FOLLOWs plays its audio track's FM synth. Without
  FOLLOW it's the stock MIDI send, as before.

- **The encoder glyph** (OctaZach 204). Under each column of the page, a small map of the six encoders
  (A B C over D E F, as on the panel), the column's own encoder a filled square, so you can see which
  knob turns which value. Drawn in `page_draw` (`adapter.c`). `chords_unit.s` was regenerated with
  OctaZach's toolchain for this.

- **Last-pressed priority** (OctaZach 216). Holding a chord key and pressing another used to sound both
  chords, and letting go of the first turned off notes the second still held (shared pitches), so the
  second chord was cut. Now the keys held are kept in press order and only the newest sounds: a new
  key ends the sounding chord's notes before its own start, and letting go of the newest plays the
  next one still held again. `ch_chord_key` (trig mode) and `ch_key_down` / `ch_key_up` (the page) in
  `adapter.c`; `verify_chords`' `stack` run checks the note order under the emulator.

- **CHORDS on MULTI audio tracks** (OctaZach 244). A MULTI track's trig mode list is the MIDI tracks',
  and its trig keys play the same-numbered MIDI track's chord slots through MIDI ROUTING (`ch_on`).

- **The top row and CHORDS FILES.** The page sits low under a FILE / KEY / STRUM row. FILE saves and
  loads a bank as a file in `AUDIO/CHORDS`.

- **KEY.** A transpose per bank, -12 to +12, applied as the chords play and saved in `chords.work`
  (version 2; version 1 files still load). Its menu writes it into the slots, the sequenced trigs, or
  both.

## To do

- STRUM (the third name on the top row).
- Step on a chord trig.
- KEY transpose from outside the page.
- Scene mapping (to be defined).
- A view of every chord in the bank at once.

---

## Credits

CHORDS FACTORY is by **Djibdjib**, tested on an MKII (OCTABAM36–43, Nov 2026, with SCALES). octabam is
by Sam Banks and contributors, under the MIT licence ([`LICENSE`](LICENSE), octabam's). Changes in this
repo by Slingdinger.
