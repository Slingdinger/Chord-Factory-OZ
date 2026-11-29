# STRUM — spec for the chords page

Strum/arpeggiation to add to this module. The page itself is described in `README.md`; this
file is only the strum addition. Mockups in `./strum-mockups/` (five iterations, Nov 15 2026, before the top row).
**Mock-first — build on approval.**

## The ask

A strum block, top-right of the chord page, that spreads the slot's up-to-4 notes across time
instead of firing them together. Three controls (from the mockups):

- **STRUM** — mode. Drawn: `OFF`, `U-D` (up-down). Naming implies `U` (up) and `D` (down) too.
- **LEN** — strum length/time. Drawn two ways: `60MS` and a bare `120` (highlighted).
- **CRV** — timing curve. Drawn: `LIN`, `EXP`.

The chord-builder row (ROOT/TYPE/INV/SPRD/OCT/VOIX) and the FUNC view (VX1–4/BASS/GAMME) are
unchanged — strum only adds the top-right block. A chord is still NOTE + NOT2–NOT4 on one MIDI
trig; strum re-times those 4 note-ons.

## Decided (25 Nov 2026)

The page changed since the mockups: it sits low, and its top row is FILE / KEY / STRUM. STRUM
is that row's third item, not a block of its own.

- **Panel:** YES on STRUM opens a box over the page, like KEY's menu. Its rows are ALL (the global
  on/off), SLOT (GLOBAL or OWN), MODE, LEN and CRV. UP / DOWN picks a row; an encoder, LEVEL, or LEFT / RIGHT changes it; NO closes the box.
- **Global on/off:** the panel's ALL row, and FUNC + YES on STRUM. The top row reads STRUM ON or
  STRUM OFF.
- **Scope:** each bank has a global MODE / LEN / CRV that every slot follows by default; a slot
  set to OWN has its own (it starts as a copy of the global). MODE / LEN / CRV in the panel edit
  whichever the slot plays. A new bank: the global UP over a 1/16, every slot GLOBAL, ALL off.
  Saved with the bank (chords.work version 4) and in FILE's bank files (BANK3). A bank saved by
  R6-S8 keeps its strummed slots as OWN and gets a global of OFF, so it sounds the same.
- **MODE:** OFF, UP (1 2 3 4), DOWN (4 3 2 1), ALT UP (1 3 2 4), ALT DOWN (4 2 3 1). More later.
  1-4 are the voices lowest first; the voices are stored in pitch order, so that is pitch order.
- **LEN:** 0-127, with a note-fraction readout beside it as STEP VIEW's note window shows LEN
  in the sequencer's ticks: 384 a bar, `24 1/16`, 127 about a third of a bar, one about 5 ms at 120 BPM. Between two fractions it shows the nearer,
  with `-` before it when LEN is short of it and `+` after it when past it (`23 -1/16`, `25 1/16+`). It is the time from the first note to the last,
  tempo-synced.
- **LEN A / LEN B:** the crossfader slides LEN between them (A at the A side); the panel's title
  shows the length now when they differ. The scene mapping Zach asked for (A fast, B slow).
- **CRV:** LIN, EXP (speeding up), LOG (slowing down), RND (humanized), SWING (every other gap
  twice as long).
- **OCT:** -3..+3: the chord again that many octaves above (+) or below (-), within LEN. Saves
  from before U0 (OCT 0-3, down for DOWN and ALT DOWN) load as the same sound.
  Notes past 0..127, or already played, are left out.
- **Live:** the trig keys in CHORDS mode and the page's audition play strummed.
- **Recorded steps:** a chord recorded with strum on keeps that slot's MODE / LEN / CRV with its
  step (captured at record, in chords.work), so a later edit of the slot does not change it. On
  playback CHORDS re-times NOT2-4 on the way out (phase 2, below).

## Built (R6): phase 1, live

The panel, ALL (the panel's row, and FUNC + YES on STRUM), per-slot MODE / LEN / CRV saved in
chords.work (version 3) and in FILE's bank files (BANK2; BANK1 files load with STRUM OFF), and
strummed playing: the trig keys in CHORDS mode and the page's audition. Live recording still takes
the chord as one trig. The clock is the sequencer's tick (96 a quarter note, 5.2 ms at 120 BPM):
a detour at `0x400a1eda` counts it and posts each due note to the sys task (event 43), which sounds
it as the trig keys' notes. Letting go of the key before a note is due drops that note.

## ARP as the trigger (T6)

A strummed chord key on a track with ARP on (Part + 0x8f170 + 36t) feeds NOTE_EVT only the lowest
note, so the arp holds one key. `ch_arp_hook` takes the 6 bytes at `0x4009fa58` in the step sender
(`move.l %d7,-(%sp)` / `jsr 0x40099ee4`, the arp's step, which writes its note at fp-4), makes the
call itself and hands the note to `ch_arp_step`: the chord moved by the note's distance from the
key, its strum's first note written back for stock to send, the rest in the scheduler as a
recorded step's notes (raw 2). They end at the next step (the mask's bit 8 + t) or N.LEN.

## Later

- A panel option for what letting go of a key does: the strum plays to its end (today) or stops
  with the key (R6 to T3).

## Phase 2: recorded steps

- **Capture.** chord_on, while live recording (`0x460d172a`), posts its four notes (0x46) and then
  `ch_cap_rec` (sys event 43, after them in the queue). The recorder `0x40041bc4` leaves each
  note's step at `0x46c7d4cc + note * 4` ({bank, pattern, track, step}); `ch_cap_rec` checks the
  step's NOTE lock and keeps a record in `ch_cap` (512 × 12 bytes in chords.work): the step, its
  NOTE and NOT2-4, MODE, LEN, LEN B, CRV | OCT << 4. TRIG + UP (`ch_pk_yes`) records the steps it
  places. A chord recorded with strum off clears its step's record.
- **Playback.** `ch_trig_hook` at `0x400a1df8` (the tick's trig mask stored, before stock's sender
  `0x4009f794`): for a new trig, the record matching the trig's snapshot (`0x46c76fe0 + t * 32`:
  NOTE, NOT2-4) on the playing bank and pattern (`0x800065bd`, `0x800065be`). The snapshot keeps
  only the strum's first note (NOT2-4 64); the rest wait in the scheduler and `ch_seq_tick` sends
  them in the tick, moved as stock moved the first (its booked note `0x46c77a1a + t * 32`), on its
  channel, through MIDI ROUTING's `rt_route` (weak) with the step site's return address, else the
  stock sender. The track's LEN countdown (`0x46c7a7f0`) is lengthened by the strum.
- **SCALES.** The snapshot's NOT2-4 are set so stock's voices 2-4 come out 0xff (skipped), not 64:
  SCALES' output detour (`0x4009fb58`) then still sees a chord and plays the first note as written.
  With 64 it snapped that note to the track's scale and the later notes followed it, so a chord out
  of the scale (often after KEY) played as another chord. The ARP's steps the same (the snapshot's
  NOT2 made non-64 while a strummed key feeds the arp, put back when it is let go).
- **Ends.** The next trig or the LEN's end (the mask's bit t / 8 + t), and stock's first note no
  longer booked (a stop, a mute): the waiting notes are dropped and the sounding ones get their
  note-offs.
- **Known limits.** Matching is by notes, so two steps of one track and pattern holding the same
  chord share a record. SCALES' fold is not applied to the later notes. A trig copy and paste
  loses the record (EVENTS' edit.steps can't be had beside PLOCKS P2); a pattern or MIDI track
  copy, paste and undo carry it (edit.copy_pre, V2).

## Where it touches the code

- `chords.c` — the engine computes the 4 notes; strum timing could live here (pure, host-testable)
  or in the adapter. If LEN is musical/tempo-relative, timing belongs in `adapter.c` (it has the clock).
- `adapter.c` — the page draw (add the STRUM/LEN/CRV block top-right), the knob handling for the new
  controls, and the MIDI send: today it sends the 4 note-ons together; strum schedules them over LEN
  on CRV. Also the trig-mode playback path and the grid-placed path if scope is per-step.
- `hooks.s` — only if strum needs a new timer/clock hook; the FOLLOW send (`ch_fsend`) already exists.
- Storage — if strum is per-slot it joins the slot record in `chords.work` (bump the STORE format).

## Origin

From the Music Machines thread, Nov 15 2026.
