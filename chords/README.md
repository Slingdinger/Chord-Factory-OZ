# CHORDS FACTORY

Chord progressions for a MIDI track. Each bank holds sixteen chord slots,
one per trig key. A chord is built (root, type, inversion, spread, octave),
typed on the trig keys, or voiced from the slot before it by voice leading:
the module offers the voicings that move the voices least (common notes
kept, no crossing), best first. At most four voices: one MIDI trig's NOTE
and NOT2-4. The slots are saved with the project (`chords.work`, a STORE
client).

## The page

SRC pressed again on MIDI NOTE opens the atelier (a PAGES client); again
closes it. The band shows `CHORDS n/16` and the slot's chord name, then
the four notes, the sixteen slots, and six cells:

| encoder | | with FUNC held |
| --- | --- | --- |
| A | ROOT | VX1: voice 1 a semitone up / down (EDIT) |
| B | TYPE (21 types: MAJ, MIN, 7, MAJ7, MIN7, HDIM, DIM, DIM7, AUG, SUS2, SUS4, 7SU4, 6, MIN6, ADD9, MAD9, MMA7, 9, MIN9, MAJ9, 5) | VX2 |
| C | INV | VX3 |
| D | SPRD: CLS, DRP2, DRP3, OPEN, BASS (OPEN, its bass an octave down), 10E (the bass, the rest an octave up), WIDE (voice k k octaves up) | VX4 |
| E | OCT | BASS: free or the root |
| F | VOIX: the next / previous voice-leading answer, from any chord after a slot that holds one | GAMME: the scale's chord on the next degree (SCALES) |

A slot is **built** (ROOT .. OCT), **led** (VOIX) or **edited** (notes
moved or typed by hand). INV, SPRD and OCT only shape a built chord: on a
led or edited one their cells are empty, and turning one builds the chord
again.

The trig keys: alone, the slot is chosen and heard while held (on the
track's MIDI channel); with FUNC held they are a keyboard from the slot
octave's C (key 1 = C), a key adds or removes its note. While FUNC is held
the keys light as that keyboard: the chord's notes green and, with SCALES,
the track's scale in its CHROMATIC colours (`sc_keyboard`: tonic yellow,
scale red); without SCALES or on KEY OFF, C major in the same colours.

## The trig mode

CHORDS is a MIDI trig mode (FUNC + DOWN's list: TRACKS, CHROMATIC, CHORDS,
QUICK MUTE; mode 2, which is SLOTS on the audio tracks). The trig keys
play the bank's slots through stock's CHROMATIC note, one call per voice,
so the arpeggiator and the KEY take the chord as keys held. LEDs: green
for a slot that holds a chord, yellow while held. The trig mode box on the
main screen shows `n/16`, the chord last played (name and bass, under them
the spread of a built chord, `VOIX n` or `EDIT`) and the sixteen slots.

A chord goes on a trig by live recording (one trig: NOTE and NOT2-4) or,
in GRID RECORDING, with trigs held and **UP**: a chooser of MAIN MENU's
size lists the bank's chords (UP / DOWN, heard; YES places it on the held
trigs, NO closes it). Beside SCALES a chord step plays as written
(SCALES' `HAVE_CHORDS`).

## Detours and pokes

| site | | |
| --- | --- | --- |
| `0x400359fa` | `ch_lbl_list` | the trig modes' list: mode 2 named CHORDS in MIDI mode |
| `0x40036046` | `ch_lbl_bar` | the trig mode's name on the screen |
| `0x40050294` | `ch_mode_key` | the trig key handler's mode 2: a slot's chord in MIDI mode, SLOTS in audio |
| `0x400441f6` | `ch_mode_led` | the trig LED pass's mode 2: the slots' LEDs in MIDI mode |
| `0x40044006` | `ch_kbd_pass` | the LED pass's trig mode test: the keyboard while the page types notes |
| `0x40035f92` | `ch_box_head` | the trig mode box's header for mode 2 |
| `0x40044b74` | `ch_box_pic` | the trig mode box's picture for mode 2 |
| `0x40045502` | `ch_box_bar` | the box's sample play bar (modes 2 / 3): none in MIDI mode |
| `0x4005872e` | poke `7003` -> `7004` | the MIDI trig modes' list has four rows |
| `0x40035a24`, `0x40051efc`, `0x40051f6c` | `ch_midimodes` | the MIDI trig modes: 0, 1, 2, 4 |
| `0x40035a28`, `0x40051f00`, `0x40051f70`, `0x40058722` | `jsr ch_on` | the list's MIDI-mode tests: a MULTI audio track takes the MIDI list too |

## On MULTI audio tracks (OctaZach 244)

On an audio track playing MULTI, the trig mode list is the MIDI tracks' (FUNC + UP / DOWN): TRACKS,
CHROMATIC, CHORDS, QUICK MUTE. SLICES and DELAY CTRL are not offered there. The trig
keys then play the chord slots of the MIDI track with the same number (T1 plays M1's bank), through
MIDI ROUTING: the chords sound on whatever that MIDI track is routed to (M1 -> T1 by default) and go
out as its OUT says. Set the chords up on the MIDI track (its CHORDS page). Port: a Dm7 in M1's slot 1,
T1 MULTI in CHORDS, trig 1 held -> four MULTI voices in sustain, the box shows Dm7.

## The page's top row and CHORDS FILES (OctaZach R2)

The page sits low, and its top row reads FILE, KEY and STRUM. UP puts the cursor on the row,
LEFT and RIGHT move along it, and DOWN takes it back to the slots. STRUM is not built yet.

KEY is each bank's transpose, -12 to +12 semitones: with the cursor on it any encoder moves it a
semitone. The trig keys, the page's audition and what they record play the bank's chords that far
off; the slots stay as they are. It is saved in chords.work (version 2). YES on KEY opens its menu:
COMMIT TO SLOTS, COMMIT TO SEQ TRIGS, COMMIT TO BOTH.

FILE, then YES, opens CHORDS FILES: the Set's `AUDIO/CHORDS` folder, its subfolders (`NAME/`, up to
4 deep) and its bank files (`<name>.CHORDS`).

- YES or RIGHT on a folder opens it, and LEFT goes back up.
- YES on a file asks first; YES again replaces the page's bank (all 16 slots) with the file's, and NO keeps it.
- FUNC + YES saves the page's bank under a name (the stock name editor; on a file's row, its name).
  The first save makes `AUDIO/CHORDS`.
- NO goes back to the page.

A file is `OZ CHORDS BANK1` and a newline, then the 16 slots packed as chords.work packs them.
Each slot is checked on a load, as chords.work's are.
