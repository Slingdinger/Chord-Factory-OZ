# CHORDS FACTORY

Chord progressions for a MIDI track. Each bank holds sixteen chord slots,
one per trig key. A chord is built (root, type, inversion, spread, octave),
typed on the trig keys, or voiced from the slot before it by voice leading:
the module offers the voicings that move the voices least (common notes
kept, no crossing), best first. At most eight notes. A recorded step holds
the lowest four (one MIDI trig's NOTE and NOT2-4), and CHORDS keeps the rest
with the step. The slots are saved with the project (`chords.work`, a STORE
client).

## The page

SRC pressed again on MIDI NOTE opens the atelier (a PAGES client); again
closes it. Under the top row, the notes row: the chord's notes lowest first and a `+` after the
last (none at eight), from the left. Then the sixteen slots in a row of their own, and six equal
cells, each with its label, value and encoder glyph centred:

| encoder | | with FUNC held |
| --- | --- | --- |
| A | ROOT | |
| B | TYPE (21 types: MAJ, MIN, 7, MAJ7, MIN7, HDIM, DIM, DIM7, AUG, SUS2, SUS4, 7SU4, 6, MIN6, ADD9, MAD9, MMA7, 9, MIN9, MAJ9, 5) | |
| C | INV | |
| D | SPRD: CLS, DRP2, DRP3, OPEN, BASS (OPEN, its bass an octave down), 10E (the bass, the rest an octave up), WIDE (voice k k octaves up) | |
| E | OCT | BASS: free or the root |
| F | VOIX: the next / previous voice-leading answer, from any chord after a slot that holds one: `n/m`, the lowest four notes led, then `An/m`, every note led | GAMME: the scale's chord on the next degree (SCALES) |

**The notes row.** UP from the slots puts the cursor on its first note (UP again: the chord's name
on the top row). LEFT / RIGHT move along it. On a note, LEVEL moves it a semitone a detent, over
the others (no unison), and turned below the bottom it goes; while the chord sounds, only that
note is sent again. YES on a `+` adds the note before it an octave up. YES on the name opens
CHORD FILES, the FILE window for single chords (`AUDIO/CHORDS/<name>.CHORD`): YES
loads one into the slot (after a confirm), FUNC + YES saves the slot's chord.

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
for a slot that holds a chord, yellow while held. No trig mode box is drawn
on the main screen while CHORDS is the mode: the MIDI pages keep their whole height (the
CHORDS page and the LEDs show the chords). The CHORDS page has no band at its foot.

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

The page's top row reads the chord's name, FILE, KEY and STRUM, a dotted divider before each of
the last three. The name is the root in capitals and the type in small letters (`C#m`, `Dmaj7`;
a major triad is its root alone), hard left in a column as wide as the longest name. FILE, KEY and
STRUM are centred between their dividers. UP from the notes row puts the cursor on the name, LEFT
and RIGHT move along the row, and DOWN takes it back to the notes row.

FILE, then YES, opens CHORDS FILES: the Set's `AUDIO/CHORDS` folder, its subfolders (`NAME/`, up to
4 deep) and its bank files (`<name>.CHORDS`).

- YES or RIGHT on a folder opens it, and LEFT goes back up.
- YES on a file asks first; YES again replaces the page's bank (all 16 slots) with the file's, and NO keeps it.
- FUNC + YES saves the page's bank under a name (the stock name editor; on a file's row, its name).
  The first save makes `AUDIO/CHORDS`.
- NO goes back one screen: in a folder, to the folder above; at the top, to the page.

In every CHORDS window (FILES, KEY's menu, STRUM's panel, the TRIG + UP chooser), SRC, AMP, LFO,
FX1 and FX2 close the window and open their page.

A file is `OZ CHORDS BANK1` and a newline, then the 16 slots packed as chords.work packs them.
Each slot is checked on a load, as chords.work's are.

## KEY (OctaZach R3)

KEY moves the page's bank by semitones, -12 to +12, without changing the slots. With the cursor on
KEY, any encoder or LEVEL moves it one semitone a detent; the row reads KEY +3. The trig keys in CHORDS mode,
the page's audition and what they record all play that far off. Each bank keeps its own KEY, saved
in chords.work (version 2; a version 1 file loads with every KEY +0).

YES on KEY opens a menu (NO shuts it):

- COMMIT TO SLOTS moves every chord of the bank (its notes, root and octave), then KEY is +0.
- COMMIT TO SEQ TRIGS moves the locked NOTE of every step of the page's MIDI track in the pattern
  edited (NOT2-4 are offsets from it, so the chord moves whole). KEY stays as it is.
- COMMIT TO BOTH does both, then KEY is +0.

A chord or step that would leave 0..127 is left as it is, and the toast counts it. Steps recorded
while KEY was set already hold the shifted notes, so COMMIT TO SEQ TRIGS moves them again.

## STRUM (OctaZach R6)

Each slot can play its notes one after another instead of together. Each bank has a global
strum that every slot follows; a slot set to OWN has its own instead. YES on STRUM opens a panel:

- **ALL** turns strum on or off for every slot (FUNC + YES on STRUM does the same); the top row reads
  STRUM ON or STRUM OFF.
- **SLOT**: GLOBAL (MODE, LEN and CRV below are the bank's global) or OWN (they are this slot's;
  turning OWN on starts from the global).
- **MODE**: OFF, UP, DOWN, ALT UP (1 3 2 4) or ALT DOWN (4 2 3 1), the voices lowest first.
- **LEN A** and **LEN B**: the strum's length at the crossfader's A and B sides; between them it
  slides with the crossfader (the panel's title shows the length now, `XF LEN 42`, when they
  differ). Each is 0-127 from the first note to the last, in the sequencer's ticks (24 a 1/16, 96 a 1/4;
  one is about 5 ms at 120 BPM, 127 about a third of a bar), with the nearest fraction beside it: `-` before it when short of it, `+` after it when past it
  (`23 -1/16`, `25 1/16+`). It follows the tempo.
- **CRV**: LIN (even gaps), EXP (the gaps shrink: speeding up), LOG (they grow: slowing down), RND
  (even gaps, each a little off) or SWING (every other gap twice as long).
- **OCT**: -3 to +3 (0 is OFF): the chord played again that many octaves above (+) or below (-),
  all within LEN.

UP / DOWN pick a row; an encoder, LEVEL or LEFT / RIGHT changes it; YES or NO shuts the panel. A new bank's global is UP over
a 1/16 with every slot GLOBAL, and ALL is off. The settings are saved with the project and in FILE's bank files.

The trig keys in CHORDS mode and the page's audition play strummed; letting go of a key before a
note is due no longer drops it: the strum plays to its end, each note sounding as long as the
key was held. A new chord ends the last one's strum.

With the track's ARP on, a strummed chord key gives the arpeggiator only its lowest note, and
each arp step strums the whole chord, moved by the arp's note (RNGE plays it in octaves); the
strum ends at the next step. With strum off (MODE OFF or ALL off) the arp cycles the chord's notes
as before.

Recorded steps strum too. A chord recorded live, or placed with TRIG + UP, keeps the strum it was
played with (its slot's, or the global's, at that moment), so a later change to STRUM leaves it as
it was; a chord recorded with strum off plays together. On playback the step's first note sounds
with the step and the rest follow as recorded, through MIDI ROUTING when the track is routed, and
the step's LEN is lengthened by the strum. The next trig on the track, a stop or a mute ends them,
as it ends the step. ALL off plays every step's chord together. A step whose notes were edited
plays together. A copied pattern or MIDI track (FUNC + REC, FUNC + STOP, and its undo) takes its
steps' strum and notes 5-8 along; a trig copied and pasted (trigs held, REC / STOP) does not. Up
to 512 such steps are kept in the project (the oldest replaced after that).
