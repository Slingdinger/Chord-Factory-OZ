/* CHORDS FACTORY: the firmware side of the engine, the atelier page. hooks.s
 * calls in; PAGES opens it (SRC again on MIDI NOTE, after TURING's). */
#include "chords.h"

#define U8(a)  (*(volatile uint8_t *)(uintptr_t)(a))
#define U32(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define FN(addr, ...) ((uint32_t (*)(__VA_ARGS__))(uintptr_t)(addr))
/* The platform leaves a unit's .bss as the boot left it, nonzero on the unit
 * (TRAPS trap-dram-bss): state read before the unit first writes it lives in
 * .data; verify.py checks the symbols' sections. */
#define DATA __attribute__((section(".data")))

enum {
    UI_TRACK  = 0x100b14ccu,    /* byte: the MIDI track the pages edit (MIDI_TRACKS.md) */
    BANK      = 0x80000002u,    /* byte: the current bank (MIDI_TRACKS.md) */
    FUNC_HELD = 0x46c7dd26u,    /* long: nonzero while [FUNCTION] is down */
    MIDI_MODE = 0x80000012u,    /* long: nonzero in MIDI mode */
    PAGE      = 0x460d1684u,    /* long: the page shown, 0 = SRC */
    SETUP     = 0x400bcd14u,    /* -> the setup window's record, +8 nonzero while open */
    SCRDIRTY  = 0x46c7c72cu,    /* long 1: the screen is drawn again */
    WCREATE   = 0x4005829cu,    /* (w, h, dx, dy, class, closed) -> handle, centred + (dx, dy) */
    WDESTROY  = 0x40055db4u,    /* (&handle) */
    LPUSH     = 0x40031494u,    /* (layer) */
    LPOP      = 0x4003146cu,
    CLEAR     = 0x40035624u,    /* (surface) */
    TEXT      = 0x40012bd8u,    /* (font, surface, x, y, limit, text); y = the bottom row, from the bottom */
    TWIDTH    = 0x40012f30u,    /* (font, limit, text) -> pixels */
    FILL      = 0x40012254u,    /* (surface, x1, y1, x2, y2, mode): 1 set, 0 clear, -1 toggle */
    FONT      = 0x400ba876u,    /* the small UI font: labels */
    FONT5     = 0x400ba84eu,    /* the values */
    MIDI_SEND = 0x40010bc8u,    /* (len, bytes): the MIDI OUT queue (MIDI_TRACKS.md section 4) */
    F_COPY    = 0x40016388u,    /* (dst, src, 0) -> < 0 error */
    NOTE_EVT  = 0x4009e9a8u,    /* (track, note, velocity, post): a MIDI track's note on (velocity 0: off), the
                                 * call stock's CHROMATIC note 0x40043664 makes once it has kept the note; post
                                 * 1 also posts the note's event (0x46 / 0x4a) from ONE static record 0x46c77bea */
    POST      = 0x40000c3cu,    /* (queue, record): an event to a task's queue */
    SYS_QUEUE = 0x460d17aeu,    /* the queue 0x4009e9a8 posts its note events to (the sys task: live recording) */
    EV_TIME   = 0x46104cf4u,    /* long: the time a note event carries (where live recording puts it) */
    NOW       = 0x46c7a19cu,    /* long: the clock a note-off event's length is counted on */
    BANK_RAM  = 0x46c82456u,    /* -> the bank's RAM (MIDI_TRACKS.md: B) */
    UI_PART   = 0x100b14cfu,    /* byte: the Part the pages edit */
    HELD      = 0x460d174au,    /* u16: the trig keys held in GRID RECORDING, bit k = trig k + 1 */
    STEP_PAGE = 0x460d174cu,    /* long: the step of trig key 1 on the page shown (STEP_LOCKS.md) */
    UI_PATTERN = 0x100b14d0u,   /* byte: the pattern edited */
    CS1_PATTERNS = 0x1001614eu, /* the battery-backed copy of the current bank's patterns, same offsets */
    EDITED    = 0x100f8598u,    /* long 1: the project edited (the lock editor's, 0x40050ea0) */
    LOCKS_DONE = 0x40027e00u,   /* (): after a lock is written (the lock editor's call) */
    TRACK_DONE = 0x4009da20u,   /* (track): its step records again; a MIDI track is 8 + t (0x40051eb2) */
    NOTIFY    = 0x4005a2b8u,    /* (text, ticks): stock's toast; 0x30, about 0.8 s (QUANTIZE_LIVE_REC_TOGGLE) */
    PAGE_DRAW = 0x4004d948u,    /* (-1): the page's values drawn again (the lock editor's, 0x40050efe) */
    SCREEN    = 0x400bf10au,    /* the main screen's surface (the trig mode's box draws on it) */
    TEXTF     = 0x40013904u,    /* (font, surface, x, y, align, inverse, widest, format, ...): the box's numbers */
    TRIG_MODE = 0x460d16f0u,    /* long: the trig keys' mode, 2 = CHORDS on a MIDI track */
    LEDS      = 0x4007e998u,    /* (0): the trig LEDs drawn again (the pass, then ch_leds) */
    SET_LEVEL = 0x400135b0u,    /* (led, level): 2k red, 2k + 1 green of trig key k (SCALES' kl_chromatic) */
    LED_ON    = 0x400131a0u,    /* (led) */
};

/* The whole screen; class 6 gives way to every stock popup. y from the bottom. */
enum { PAGE_W = 128, PAGE_H = 64, PAGE_DX = -1, PAGE_CLASS = 6, CELL_W = 21, BAND = 8 };
/* Centred, a 128-wide window landed one column right, leaving stock's track
 * tab in column 0 (under the port); 130 wide, WCREATE made none. PAGE_DX
 * moves it back. X0: the drawings' left margin. */
enum { X0 = 0 };
/* Ticks of the display loop an edit sounds for (calibrated under the port:
 * INVESTIGATION.md), and the velocity. */
enum { HOLD_TICKS = 60, VELOCITY = 100 };

ChSlot   ch_bank[CH_BANKS][CH_SLOTS];
/* R3: each bank's KEY, -12..+12 semitones: the trig keys, the page's audition and what they record
 * play the bank's chords that far off (the slots as they are); saved in chords.work. */
DATA int8_t ch_key[CH_BANKS];
static ChVoicing ch_keyed_v;
/* STRUM (R6): each slot's MODE (0 OFF, 1 UP, 2 DOWN, 3 ALT UP 1 3 2 4, 4 ALT DOWN 4 2 3 1), LEN
 * (0-127, 96 a bar: stock's note LEN scale, 6 a 1/16) and CRV (0 LIN), and ALL, the global switch;
 * saved in chords.work and with a bank in FILE's files. A new or empty slot is OFF. */
/* S9: each bank has a global MODE / LEN / CRV (ch_strum_g); a slot follows it unless its CRV byte
 * has ST_OWN, when its own three play. A new bank: the global UP over a 1/16, every slot GLOBAL,
 * ALL off. */
/* T3: six bytes a setting: MODE, LEN (A: the crossfader's A side), CRV (and ST_OWN), LEN B (the
 * crossfader's B side), OCT (signed: the chord again 1-3 octaves above, or below when negative), a spare. Before T3,
 * three (MODE, LEN, CRV): ST3_B. */
enum { ST_MODE, ST_LEN, ST_CRV, ST_LENB, ST_OCT, ST_RES, ST_B, ST3_B = 3, ST_MODES = 5, ST_CRVS = 5, ST_OCTS = 4, ST_OCT_MAX = 3,
       ST_BANK_B = CH_SLOTS * ST_B, ST_ALL_B = CH_BANKS * ST_BANK_B, ST_OWN = 0x80, ST_G_B = CH_BANKS * ST_B };
DATA uint8_t ch_strum[CH_BANKS][CH_SLOTS][ST_B];
DATA uint8_t ch_strum_g[CH_BANKS][ST_B];
DATA uint8_t ch_strum_all;

static void strum_clean(uint8_t *st) {
    if (st[ST_MODE] >= ST_MODES || st[ST_LEN] > 127 || st[ST_LENB] > 127 || (st[ST_CRV] & ~ST_OWN) >= ST_CRVS
        || (int8_t)st[ST_OCT] < -ST_OCT_MAX || (int8_t)st[ST_OCT] > ST_OCT_MAX || st[ST_RES])
        for (unsigned i = 0; i < ST_B; i++) st[i] = 0;
}

static void strum_g_fresh(uint8_t *g) {
    g[ST_MODE] = 1; g[ST_LEN] = g[ST_LENB] = 24; g[ST_CRV] = g[ST_OCT] = g[ST_RES] = 0;
}

/* S10: LEN counts the sequencer's ticks (384 a bar); before, 4 ticks a step (96 a bar) */
static uint8_t len_old(uint8_t v) { return (uint8_t)(v > 31 ? 127 : v * 4); }
static void strum_len_old(uint8_t *st) { st[ST_LEN] = len_old(st[ST_LEN]); st[ST_LENB] = len_old(st[ST_LENB]); }

/* T5: a recorded strummed chord's step (phase 2): bank, pattern, track, step; the step's NOTE and
 * NOT2-4 as recorded (playback matches the trig's notes against them); MODE, LEN, LEN B, and CRV
 * with OCT (CRV | OCT << 4). Bank 0xff: free. */
enum { CAP_N = 512, CAP_B = 16, CAP_B6 = 12, CAP_BANK = 0, CAP_PAT, CAP_TRK, CAP_STEP, CAP_NOTES, CAP_ST = 8,
       CAP_X = 12 /* V0: the chord's notes 5-8 (0xff none), the step holding 1-4 */ };
DATA uint8_t ch_cap[CAP_N][CAP_B];
DATA uint16_t ch_cap_next;

/* U0: OCT is signed, -3..+3 (below, above); before, 0-3 the strum's way (down for DOWN, ALT DOWN) */
static void strum_oct_old(uint8_t *st) {
    if (st[ST_OCT] && (st[ST_MODE] == 2 || st[ST_MODE] == 4)) st[ST_OCT] = (uint8_t)-(int8_t)st[ST_OCT];
}

/* a setting of three bytes (before T3) into six: LEN B as LEN, OCT 0 */
static void strum_from3(uint8_t *d, const uint8_t *s3) {
    d[ST_MODE] = s3[0]; d[ST_LEN] = d[ST_LENB] = s3[1]; d[ST_CRV] = s3[2]; d[ST_OCT] = d[ST_RES] = 0;
}

/* the strum a slot plays: its own (OWN) or its bank's global */
static const uint8_t *strum_of(unsigned b, unsigned slot) {
    const uint8_t *st = ch_strum[b][slot];
    return st[ST_CRV] & ST_OWN ? st : ch_strum_g[b];
}

/* a slot strummed before S9 (MODE set) keeps its own */
static void strum_own_old(uint8_t *st) { if (st[ST_MODE]) st[ST_CRV] |= ST_OWN; }

/* v moved k semitones, into ch_keyed_v; a note past 0..127 is left out */
static const ChVoicing *keyed(const ChVoicing *v, int k) {
    if (!k) return v;
    ch_keyed_v.n = 0;
    for (unsigned i = 0; i < v->n; i++) {
        int n = (int)v->note[i] + k;
        if (n >= 0 && n <= 127) ch_keyed_v.note[ch_keyed_v.n++] = (uint8_t)n;
    }
    return &ch_keyed_v;
}
DATA uint8_t ch_ready;

int32_t ch_scale(unsigned t);           /* hooks.s: SCALES' scale of track t, or -1 */
int32_t ch_keyboard(unsigned t, unsigned first, unsigned green);   /* hooks.s: SCALES' sc_keyboard, 0 none drawn */
uint32_t ch_fsend(uint32_t len, const uint8_t *bytes);   /* hooks.s: MIDI_SEND, through 303 FOLLOW when carried */
int32_t ch_channel(unsigned t);         /* hooks.s: the edited Part's CHAN of MIDI track t (0 off, else ch + 1), -1 */

static void ready(void) {
    if (ch_ready) return;
    for (unsigned b = 0; b < CH_BANKS; b++)
        for (unsigned i = 0; i < CH_SLOTS; i++) ch_slot_clear(&ch_bank[b][i]);
    ch_ready = 1;
}

/* ---- what sounds: the notes on, their channel, the ticks left ---- */

DATA uint8_t ch_on_n, ch_on_ch, ch_on_held;
DATA uint8_t ch_on_note[CH_VOICES * 4];
DATA uint16_t ch_on_left;
uint8_t ch_msg[4];

static void send(uint8_t status, uint8_t a, uint8_t b) {
    ch_msg[0] = status;
    ch_msg[1] = a;
    ch_msg[2] = b;
    ch_fsend(3, ch_msg);   /* hooks.s: the stock sender, or 303 FOLLOW's (OctaZach 202) */
}

/* ---- R6: STRUM's scheduler ----
 * A strummed chord's first note sounds at once; the others wait here. The sequencer's tick
 * (hooks.s ch_seq_hook at 0x400a1eda: 96 a quarter note) counts ch_ticks and, when a note is
 * due, posts it to the sys task (event 43 calls fn(arg) there, the task that handles the keys);
 * ch_strum_fire sounds it there, as the trig keys' notes. When the tick stops (the page tick sees
 * ch_ticks still), the page tick sounds what waits, one a display tick. */
enum { SQ_N = 48, SQ_REC = 24, SYS_CALL = 43 };
/* raw: 0 a trig key's note, 1 the page's audition, 2 a recorded step's (T5: sounded in the tick),
 * 3 a trig key's note-off (T5: the key let go before its strum ended), 4 a trig key's note still to
 * sound after its key was let go (pad: how long it sounds, the ticks the key was held) */
typedef struct { uint8_t on, posted, raw, key, t, note, vel, pad; uint32_t due; } StrumNote;
DATA StrumNote ch_sq[SQ_N];
DATA volatile uint32_t ch_ticks;
DATA uint32_t ch_ticks_seen;
DATA uint8_t ch_tick_idle;
void ch_strum_fire(uint32_t i);

/* The sequencer's tick (an interrupt, level 3): the count, a recorded step's notes sounded, the sys task woken for the rest. */
static void seq_fire(StrumNote *e);
static void seq_watch(void);
/* U4: one wake-up of the sys task at a time (ch_kick), which sounds every note then due
 * (ch_strum_run); posted again when 16 ticks pass unanswered. Before, a post a note: on the unit,
 * while recording, posts went unanswered (a note 1.5 s late, one 21 s), notes missing or late. */
DATA volatile uint8_t ch_kick;
DATA uint32_t ch_kick_at;
DATA uint8_t ch_kick_rec[SQ_REC];
void ch_strum_run(uint32_t arg);

void ch_seq_tick(void) {
    uint32_t now = ++ch_ticks;
    seq_watch();
    unsigned due = 0;
    for (unsigned i = 0; i < SQ_N; i++) {
        StrumNote *e = &ch_sq[i];
        if (!e->on || (int32_t)(now - e->due) < 0) continue;
        if (e->raw == 2) { e->on = 0; seq_fire(e); continue; }
        due = 1;
    }
    if (!due || (ch_kick && now - ch_kick_at < 16)) return;
    ch_kick = 1;
    ch_kick_at = now;
    uint8_t *r = ch_kick_rec;
    uint32_t fn = (uint32_t)(uintptr_t)ch_strum_run;
    r[0] = SYS_CALL; r[1] = 0;
    r[2] = (uint8_t)(fn >> 24); r[3] = (uint8_t)(fn >> 16); r[4] = (uint8_t)(fn >> 8); r[5] = (uint8_t)fn;
    for (unsigned k = 6; k < SQ_REC; k++) r[k] = 0;
    FN(POST, uint32_t, const uint8_t *)(SYS_QUEUE, r);
}

/* a note to sound later; 0 no room (sound it now) */
static unsigned sq_add(unsigned raw, unsigned key, unsigned t, unsigned note, unsigned vel, uint32_t due) {
    for (unsigned i = 0; i < SQ_N; i++) {
        StrumNote *e = &ch_sq[i];
        if (e->on) continue;
        e->posted = 0; e->raw = (uint8_t)raw; e->key = (uint8_t)key; e->t = (uint8_t)t;
        e->note = (uint8_t)note; e->vel = (uint8_t)vel; e->due = due;
        e->on = 1;
        return 1;
    }
    return 0;
}

/* T3: a strummed chord's notes in the order they sound, the chord again |OCT| octaves above (OCT > 0) or below (OCT < 0)
 * (a note past 0..127 or already in the list left out), and
 * each one's tick from the first, by LEN (the crossfader between LEN and LEN B) and CRV: LIN even
 * gaps, EXP gaps shrinking (speeding up), LOG growing, RND even gaps a little off, SWING every other
 * gap twice as long. 0: not strummed (the chord as it is, all at once). */
enum { ST_NOTES = CH_VOICES * ST_OCTS, XFADER = 0x460d16c8u };
DATA uint32_t ch_rnd = 0x2545f491u;

static unsigned strum_len(const uint8_t *st) {
    unsigned xf = U32(XFADER) & 127;
    int a = st[ST_LEN], b = st[ST_LENB];
    return (unsigned)(a + (b - a) * (int)xf / 127);
}

static unsigned strum_plan(const uint8_t *st, const ChVoicing *v, uint8_t *notes, uint8_t *due) {
    static const uint8_t alt[CH_VOICES] = {0, 2, 1, 3, 4, 6, 5, 7};
    unsigned n = v->n, len = st ? strum_len(st) : 0;
    if (!st || !ch_strum_all || !st[ST_MODE] || n < 1 || (n < 2 && !st[ST_OCT])) return 0;
    uint8_t o[CH_VOICES];
    unsigned m = 0;
    for (unsigned i = 0; i < CH_VOICES; i++) {
        unsigned x = st[ST_MODE] <= 2 ? i : alt[i];
        if (x < n) o[m++] = (uint8_t)x;
    }
    unsigned down = st[ST_MODE] == 2 || st[ST_MODE] == 4;
    if (down) for (unsigned i = 0; i < n / 2; i++) { uint8_t x = o[i]; o[i] = o[n - 1 - i]; o[n - 1 - i] = x; }
    unsigned c = 0;
    int oct = (int8_t)st[ST_OCT], octs = oct < 0 ? -oct : oct;
    for (int k = 0; k <= octs; k++)
        for (unsigned i = 0; i < n; i++) {
            int note = v->note[o[i]] + (oct < 0 ? -12 : 12) * k;
            unsigned dup = note < 0 || note > 127;
            for (unsigned q = 0; q < c && !dup; q++) dup = notes[q] == note;
            if (!dup) notes[c++] = (uint8_t)note;
        }
    if (c < 2) return 0;
    unsigned crv = st[ST_CRV] & ~ST_OWN, g = c - 1, w = 0;
    for (unsigned j = 0; j < c; j++) {
        unsigned t;
        if (crv == 1) t = len - len * (g - j) * (g - j) / (g * g);         /* EXP: speeds up */
        else if (crv == 2) t = len * j * j / (g * g);                       /* LOG: slows down */
        else if (crv == 4) {                                                /* SWING: 2 1 2 1 ... */
            unsigned tot = g + (g + 1) / 2;
            t = len * w / tot;
            w += (j % 2) ? 1 : 2;
        } else t = len * j / g;
        if (crv == 3 && j && j < g) {                                       /* RND: +-a third of a gap */
            ch_rnd = ch_rnd * 1103515245u + 12345u;
            int span = (int)(len / g / 3), r = span ? (int)((ch_rnd >> 16) % (unsigned)(2 * span + 1)) - span : 0;
            t = (unsigned)((int)t + r);
        }
        due[j] = (uint8_t)(t > 255 ? 255 : t);
    }
    return c;
}

static void silence(void) {
    for (unsigned i = 0; i < SQ_N; i++) if (ch_sq[i].raw == 1) ch_sq[i].on = 0;   /* the audition's strum */
    for (unsigned k = 0; k < ch_on_n; k++) send((uint8_t)(0x80 | ch_on_ch), ch_on_note[k], 0);
    ch_on_n = 0;
    ch_on_held = 0;
    ch_on_left = 0;
}

/* The chord on the UI track's channel: held (until the key is let go) or
 * for HOLD_TICKS. */
static void sound_st(const ChVoicing *v, unsigned held, const uint8_t *st);
static void sound(const ChVoicing *v, unsigned held) { sound_st(v, held, 0); }
/* the page's audition: the slot in the page's bank's KEY, strummed as the slot's STRUM */
static void hear(const ChVoicing *v, unsigned held);
static void sound_st(const ChVoicing *v, unsigned held, const uint8_t *st) {
    silence();
    int32_t ch = ch_channel(U8(UI_TRACK) & 7);
    if (ch <= 0 || !v->n) return;
    ch_on_ch = (uint8_t)((ch - 1) & 15);
    uint8_t nt[ST_NOTES], due[ST_NOTES];
    unsigned sn = strum_plan(st, v, nt, due), c = sn ? sn : v->n;
    ch_on_n = 0;
    for (unsigned j = 0; j < c; j++) {
        unsigned note = sn ? nt[j] : v->note[j];
        if (sn && due[j] && sq_add(1, 0, 0, note, VELOCITY, ch_ticks + due[j])) continue;
        ch_on_note[ch_on_n++] = (uint8_t)note;
        send((uint8_t)(0x90 | ch_on_ch), (uint8_t)note, VELOCITY);
    }
    ch_on_held = (uint8_t)held;
    ch_on_left = held ? 0 : HOLD_TICKS;
}

/* ---- CHORDS, the trig mode: a key plays its slot's chord through the call
 * stock's CHROMATIC note makes (one per voice), so the arpeggiator and the
 * KEY take it as keys held. Not stock's CHROMATIC note itself: it keeps a
 * held note in one of 16 cells, note % 16, so two voices 16 apart (F#3 and
 * A#4) shared a cell and the first never got its note-off (image 36, D#m7).
 * The notes a key turned on are kept here and turned off on its release,
 * whatever the slot became since. ---- */

DATA uint8_t ch_held_n[CH_SLOTS], ch_held_t[CH_SLOTS];
DATA uint8_t ch_held[CH_SLOTS][CH_VOICES * 4];
DATA uint8_t ch_current[8];     /* the slot each MIDI track last played + 1, 0 none (TURING, later) */
DATA uint32_t ch_held_at[CH_SLOTS];
DATA uint32_t ch_held_tick[CH_SLOTS];                   /* T5: ch_ticks at the press */
DATA uint32_t ch_held_on[CH_SLOTS][CH_VOICES * 4];      /* T5: ch_ticks each note started */

/* The note events stock's 0x4009e9a8 posts, one record each: {0x46 on /
 * 0x4a off, 8, note, velocity, time, length}. Posted from its one static
 * record, a chord's four were one note four times by the time the sys task
 * read them (live recording kept the last voice only, 4 Nov 2026 under the
 * port); a ring of records keeps each voice. */
enum { EV_RING = 16, EV_B = 12 };
DATA uint8_t ch_ev[EV_RING][EV_B];
DATA uint8_t ch_ev_next;

static void post(unsigned code, unsigned note, unsigned vel, uint32_t length) {
    uint8_t *r = ch_ev[ch_ev_next];
    ch_ev_next = (uint8_t)((ch_ev_next + 1) % EV_RING);
    uint32_t t = U32(EV_TIME);
    r[0] = (uint8_t)code; r[1] = 8; r[2] = (uint8_t)note; r[3] = (uint8_t)vel;
    r[4] = (uint8_t)(t >> 24); r[5] = (uint8_t)(t >> 16); r[6] = (uint8_t)(t >> 8); r[7] = (uint8_t)t;
    r[8] = (uint8_t)(length >> 24); r[9] = (uint8_t)(length >> 16); r[10] = (uint8_t)(length >> 8); r[11] = (uint8_t)length;
    FN(POST, uint32_t, const uint8_t *)(SYS_QUEUE, r);
}

/* The chord keys held, in press order (ch_stack[ch_depth - 1] the newest);
 * only the newest sounds. A press ends the sounding chord's notes, then plays
 * its own; letting go of the newest while older keys are held plays the next
 * newest again (last-pressed priority, as a mono synth's keys). Two chords
 * sounding at once shared pitches: the first one's release turned off notes
 * the second still held (the choke, 16 Nov 2026). */
/* ---- T5: STRUM phase 2 -- recorded steps strum on playback ----
 * Recording: a chord recorded live (or placed by TRIG + UP) keeps the strum it was played with, in
 * ch_cap, keyed by its step: live, the sys task records the four notes (0x40041bc4, from chord_on's
 * 0x46 posts) and leaves each note's step at REC_WHERE + note * 4 ({bank, pattern, track, step});
 * ch_cap_rec, posted after them, reads it there and checks the step's NOTE. A chord recorded with
 * strum off clears its step's record.
 * Playback: the sequencer's tick (hooks.s ch_trig_hook at 0x400a1df8, before stock's note sender
 * 0x4009f794) finds a new trig's record by its notes (the trig's snapshot NOTE and NOT2-4, on the
 * playing pattern and track), leaves stock only the first note to play, and the tick (ch_seq_tick)
 * sounds the rest when due, moved as stock moved the first (TRNSP), through MIDI ROUTING. They end
 * when stock ends the first (LEN, the next trig, a stop): seq_watch. */
enum { LIVE_REC = 0x460d172au, REC_WHERE = 0x46c7d4ccu, PLAY_BANK = 0x800065bdu, PLAY_PTN = 0x800065beu,
       SNAP = 0x46c76fe0u, VOICE0_ST = 0x46c77a19u, VOICE0_NOTE = 0x46c77a1au, OWNER = 0x46c78152u,
       BANK0 = 0x400e21e0u, BANK_SZ = 0x9b340u, LEN_LEFT = 0x46c7a7f0u /* long a track: its LEN's ticks left */ };
int32_t ch_rsend(unsigned t, uint32_t len, const uint8_t *bytes);     /* hooks.s: MIDI ROUTING's, else stock */

static volatile uint8_t *locks_at(unsigned b, unsigned p, unsigned t, unsigned step) {
    return (volatile uint8_t *)(uintptr_t)(BANK0 + b * BANK_SZ + p * 0x8ed8u + 0x48d0u + t * 0x8b0u + 0x30u
                                           + step * 32u);
}

/* the step's record kept (st: the strum) or cleared (st 0); the notes from the step's locks */
static void cap_step(unsigned b, unsigned p, unsigned t, unsigned step, const uint8_t *st, const ChVoicing *v) {
    unsigned extra = v && v->n > CH_TRIG_VOICES;
    if (b >= CH_BANKS || p >= 16 || t >= 8 || step >= 64) return;
    int at = -1, free_at = -1;
    for (unsigned i = 0; i < CAP_N; i++) {
        uint8_t *c = ch_cap[i];
        if (c[CAP_BANK] == 0xff) { if (free_at < 0) free_at = (int)i; continue; }
        if (c[CAP_BANK] == b && c[CAP_PAT] == p && c[CAP_TRK] == t && c[CAP_STEP] == step) { at = (int)i; break; }
    }
    if (!st && !extra) { if (at >= 0) ch_cap[at][CAP_BANK] = 0xff; return; }
    if (at < 0) at = free_at;
    if (at < 0) { at = ch_cap_next; ch_cap_next = (uint16_t)((ch_cap_next + 1) % CAP_N); }  /* full: the oldest */
    uint8_t *c = ch_cap[at];
    volatile uint8_t *l = locks_at(b, p, t, step);
    c[CAP_BANK] = (uint8_t)b; c[CAP_PAT] = (uint8_t)p; c[CAP_TRK] = (uint8_t)t; c[CAP_STEP] = (uint8_t)step;
    c[CAP_NOTES] = l[0]; c[CAP_NOTES + 1] = l[3]; c[CAP_NOTES + 2] = l[4]; c[CAP_NOTES + 3] = l[5];
    static const uint8_t none[ST_B];
    if (!st) st = none;                         /* not strummed: notes 5-8 only */
    c[CAP_ST] = st[ST_MODE]; c[CAP_ST + 1] = st[ST_LEN]; c[CAP_ST + 2] = st[ST_LENB];
    c[CAP_ST + 3] = (uint8_t)((st[ST_CRV] & ~ST_OWN) | (st[ST_OCT] & 15) << 4);   /* OCT a signed nibble */
    for (unsigned k = 0; k < 4; k++)
        c[CAP_X + k] = extra && CH_TRIG_VOICES + k < v->n ? v->note[CH_TRIG_VOICES + k] : 0xff;
}

/* live recording: what ch_cap_rec takes after the sys task has recorded the chord */
enum { CP_N = 4 };
typedef struct { uint8_t note, on, st[ST_B]; ChVoicing v; } CapPend;
DATA CapPend ch_cpend[CP_N];
DATA uint8_t ch_cpend_next;
DATA uint8_t ch_cp_rec[CP_N][SQ_REC];
void ch_cap_rec(uint32_t i);

static void cap_post(const ChVoicing *v, const uint8_t *st) {
    unsigned note0 = v->note[0];
    unsigned i = ch_cpend_next;
    ch_cpend_next = (uint8_t)((i + 1) % CP_N);
    CapPend *c = &ch_cpend[i];
    c->note = (uint8_t)note0;
    c->on = st != 0;
    for (unsigned k = 0; k < ST_B; k++) c->st[k] = st ? st[k] : 0;
    c->v = *v;
    uint8_t *r = ch_cp_rec[i];
    uint32_t fn = (uint32_t)(uintptr_t)ch_cap_rec;
    r[0] = SYS_CALL; r[1] = 0;
    r[2] = (uint8_t)(fn >> 24); r[3] = (uint8_t)(fn >> 16); r[4] = (uint8_t)(fn >> 8); r[5] = (uint8_t)fn;
    r[6] = r[7] = r[8] = 0; r[9] = (uint8_t)i;
    for (unsigned k = 10; k < SQ_REC; k++) r[k] = 0;
    FN(POST, uint32_t, const uint8_t *)(SYS_QUEUE, r);
}

void ch_cap_rec(uint32_t i) {
    if (i >= CP_N) return;
    const CapPend *c = &ch_cpend[i];
    const volatile uint8_t *w = (const volatile uint8_t *)(uintptr_t)(REC_WHERE + c->note * 4u);
    unsigned b = w[0], p = w[1], t = w[2], step = w[3];
    if (b >= CH_BANKS || p >= 16 || t >= 8 || step >= 64 || locks_at(b, p, t, step)[0] != c->note) return;
    cap_step(b, p, t, step, c->on ? c->st : 0, &c->v);
}

/* ---- V2: the step records follow stock's copies (EVENTS edit.copy_pre and edit.steps) ----
 * A pattern or a MIDI track copied by memcpy between the banks' RAM, the clipboard (CLIP) and the
 * undo buffer (UNDO) takes its records along: the clipboard's and the undo buffer's are kept under
 * banks CAP_CLIP and CAP_UNDO (pattern 0, never played, not saved). A trig copy and paste (trigs
 * held, REC / STOP) does not: EVENTS' edit.steps can't be had beside PLOCKS P2. */
enum { CLIP = 0x460c8122u, UNDO = 0x460bf218u, PTN_B = 0x8ed8u, MTRK0 = 0x48d0u, MTRK_B = 0x8b0u,
       CAP_CLIP = 16, CAP_UNDO = 17 };

/* an address memcpy copies len bytes from or to: its bank (or CAP_CLIP / CAP_UNDO), pattern and
 * MIDI track (0xff: a whole pattern); 0 none of ours */
static unsigned cap_loc(uint32_t a, uint32_t len, unsigned *b, unsigned *p, unsigned *t) {
    uint32_t off;
    *p = 0;
    if (a - CLIP < 8 * PTN_B) { *b = CAP_CLIP; off = a - CLIP; }
    else if (a - UNDO < 8 * PTN_B && a < CLIP) { *b = CAP_UNDO; off = a - UNDO; }
    else if (a - BANK0 < 16 * BANK_SZ) {
        *b = (a - BANK0) / BANK_SZ;
        off = (a - BANK0) % BANK_SZ;
        *p = off / PTN_B;
        if (*p >= 16) return 0;
        off %= PTN_B;
    } else return 0;
    if (len == PTN_B) { *t = 0xff; return off == 0; }
    if (len != MTRK_B) return 0;
    if (off >= MTRK0 && (off - MTRK0) % MTRK_B == 0 && (off - MTRK0) / MTRK_B < 8) { *t = (off - MTRK0) / MTRK_B; return 1; }
    if (*b >= CAP_CLIP && off % MTRK_B == 0 && off / MTRK_B < 8) { *t = off / MTRK_B; return 1; }
    return 0;
}

static void copy_bytes(void *dst, const void *src, uint32_t n);
static uint8_t *cap_free(void) {
    for (unsigned i = 0; i < CAP_N; i++) if (ch_cap[i][CAP_BANK] == 0xff) return ch_cap[i];
    uint8_t *c = ch_cap[ch_cap_next];
    ch_cap_next = (uint16_t)((ch_cap_next + 1) % CAP_N);
    return c;
}

/* every record of (b, p, t or every track) copied to (b2, p2, t2): the destination's own cleared first */
static void cap_copy(unsigned b, unsigned p, unsigned t, unsigned b2, unsigned p2, unsigned t2) {
    if (b == b2 && p == p2 && t == t2) return;
    for (unsigned i = 0; i < CAP_N; i++) {
        uint8_t *c = ch_cap[i];
        if (c[CAP_BANK] == b2 && c[CAP_PAT] == p2 && (t2 == 0xff || c[CAP_TRK] == t2)) c[CAP_BANK] = 0xff;
    }
    for (unsigned i = 0; i < CAP_N; i++) {
        const uint8_t *c = ch_cap[i];
        if (c[CAP_BANK] != b || c[CAP_PAT] != p || (t != 0xff && c[CAP_TRK] != t)) continue;
        uint8_t *d = cap_free();
        copy_bytes(d, c, CAP_B);
        d[CAP_BANK] = (uint8_t)b2;
        d[CAP_PAT] = (uint8_t)p2;
        if (t2 != 0xff) d[CAP_TRK] = (uint8_t)t2;
    }
}

/* EVENTS edit.copy_pre: memcpy(dst, src, len) about to run */
void ch_ed_copy_pre(uint32_t dst, uint32_t src, uint32_t len) {
    unsigned b, p, t, b2, p2, t2;
    if (!cap_loc(src, len, &b, &p, &t) || !cap_loc(dst, len, &b2, &p2, &t2)) return;
    cap_copy(b, p, t, b2, p2, t2);
}

/* the record a trig's snapshot matches: its notes, on the playing pattern and track; 0 none */
static const uint8_t *cap_match(unsigned t, const volatile uint8_t *sn) {
    unsigned b = U8(PLAY_BANK), p = U8(PLAY_PTN);
    for (unsigned i = 0; i < CAP_N; i++) {
        const uint8_t *c = ch_cap[i];
        if (c[CAP_BANK] != b || c[CAP_PAT] != p || c[CAP_TRK] != t || c[CAP_NOTES] != sn[0]) continue;
        unsigned ok = 1;
        for (unsigned k = 1; k < 4 && ok; k++) {
            unsigned x = c[CAP_NOTES + k], y = sn[2 + k];
            ok = x == y || ((x == 0xff || x == 64) && (y == 0xff || y == 64));
        }
        if (ok) return c;
    }
    return 0;
}

/* the step notes sounding, per track, and the first note as the strum planned it (raw, before stock
 * moved it) */
DATA uint8_t ch_sqon[8][ST_NOTES], ch_sqon_n[8], ch_sqon_ch[8], ch_sq_raw0[8], ch_sq_ext[8];
DATA uint8_t ch_smsg[4];

static void seq_off(unsigned t) {
    for (unsigned i = 0; i < SQ_N; i++) if (ch_sq[i].raw == 2 && ch_sq[i].t == t) ch_sq[i].on = 0;
    for (unsigned k = 0; k < ch_sqon_n[t]; k++) {
        ch_smsg[0] = (uint8_t)(0x80 | ch_sqon_ch[t]); ch_smsg[1] = ch_sqon[t][k]; ch_smsg[2] = 0;
        ch_rsend(t, 3, ch_smsg);
    }
    ch_sqon_n[t] = 0;
}

/* stock's first note no longer sounding (LEN, a stop, a mute): the rest end with it */
static void seq_watch(void) {
    for (unsigned t = 0; t < 8; t++) {
        if (ch_sq_ext[t]) {
            int32_t left = (int32_t)U32(LEN_LEFT + t * 4u);
            if (left > 0) U32(LEN_LEFT + t * 4u) = (uint32_t)left + ch_sq_ext[t];
            ch_sq_ext[t] = 0;
        }
        unsigned busy = ch_sqon_n[t];
        for (unsigned i = 0; i < SQ_N && !busy; i++) busy = ch_sq[i].on && ch_sq[i].raw == 2 && ch_sq[i].t == t;
        if (busy && U32(VOICE0_NOTE + t * 32u) == 0xffffffffu) seq_off(t);
    }
}

static void seq_fire(StrumNote *e) {
    unsigned t = e->t;
    uint32_t sent0 = U32(VOICE0_NOTE + t * 32u);
    if (sent0 > 127 || ch_sqon_n[t] >= ST_NOTES) return;
    int note = (int)sent0 - ch_sq_raw0[t] + e->note;
    if (note < 0 || note > 127) return;
    unsigned ch = U8(VOICE0_ST + t * 32u) & 15u;
    if (U8(OWNER + ch * 128u + (unsigned)note) != 0xff) return;          /* stock's already */
    for (unsigned k = 0; k < ch_sqon_n[t]; k++) if (ch_sqon[t][k] == note) return;
    ch_sqon[t][ch_sqon_n[t]++] = (uint8_t)note;
    ch_sqon_ch[t] = (uint8_t)ch;
    ch_smsg[0] = (uint8_t)(0x90 | ch); ch_smsg[1] = (uint8_t)note; ch_smsg[2] = e->vel ? e->vel : 100;
    ch_rsend(t, 3, ch_smsg);
}

/* the tick's trig mask (bit t a new trig on MIDI track t, bit 8 + t its LEN ended), before stock
 * sends: an interrupt */
void ch_seq_trigs(uint32_t mask) {
    for (unsigned t = 0; t < 8; t++) if ((mask >> t | mask >> (8 + t)) & 1) { seq_off(t); ch_sq_ext[t] = 0; }
    for (unsigned t = 0; t < 8; t++) {
        if (!(mask >> t & 1)) continue;
        volatile uint8_t *sn = (volatile uint8_t *)(uintptr_t)(SNAP + t * 32u);
        const uint8_t *c = cap_match(t, sn);
        if (!c) continue;
        ChVoicing v;
        v.n = 0;
        v.note[v.n++] = sn[0];
        for (unsigned k = 3; k < 6; k++) {
            int x = sn[k], n = (int)sn[0] + x - 64;
            if (x != 64 && x != 0xff && n >= 0 && n <= 127) v.note[v.n++] = (uint8_t)n;
        }
        unsigned xn = 0;                                        /* V0: the notes past the step's four */
        for (unsigned k = 0; k < 4 && v.n < CH_VOICES; k++)
            if (c[CAP_X + k] <= 127) { v.note[v.n++] = c[CAP_X + k]; xn++; }
        for (unsigned i = 1; i < v.n; i++)                      /* pitch order, the lowest first */
            for (unsigned j = i; j && v.note[j] < v.note[j - 1]; j--) {
                uint8_t x = v.note[j]; v.note[j] = v.note[j - 1]; v.note[j - 1] = x;
            }
        uint8_t st[ST_B] = {c[CAP_ST], c[CAP_ST + 1], (uint8_t)(c[CAP_ST + 3] & 15), c[CAP_ST + 2],
                            (uint8_t)((c[CAP_ST + 3] >> 4) >= 8 ? (c[CAP_ST + 3] >> 4) - 16 : c[CAP_ST + 3] >> 4), 0};
        strum_clean(st);
        uint8_t nt[ST_NOTES], due[ST_NOTES];
        unsigned n = strum_plan(st, &v, nt, due);
        if (!n) {                               /* not strummed: stock sends the four, the rest with them */
            ch_sq_raw0[t] = sn[0];
            for (unsigned k = 0; k < xn; k++) sq_add(2, 0, t, c[CAP_X + k], sn[1], ch_ticks);
            continue;
        }
        /* U1: NOT2-4 such that stock's voices 2-4 (NOTE + NOTx - 64, a byte) are 0xff, which it
         * skips: stock sends the first note alone, and SCALES still sees a chord (NOT2-4 not 64) and
         * plays it as written. With NOT2-4 64 SCALES snapped the first note to the scale, and the
         * rest followed it: an out-of-scale chord (KEY) came out another chord. */
        sn[0] = nt[0];
        sn[3] = sn[4] = sn[5] = (uint8_t)(63 - nt[0]);
        ch_sq_raw0[t] = nt[0];
        ch_sq_ext[t] = due[n - 1];      /* the step's LEN, once stock has set it, longer by the strum */
        for (unsigned j = 1; j < n; j++) sq_add(2, 0, t, nt[j], sn[1], ch_ticks + due[j]);
    }
}

/* ---- T6: ARP as STRUM's trigger ----
 * A strummed chord key on a track whose ARP is on gives the arpeggiator one key, the chord's lowest
 * note; each step the arp plays strums the whole chord instead, moved by the arp's note's distance
 * from that key (RNGE: octaves). ch_arp_hook (hooks.s, at 0x4009fa58 in stock's step sender) runs
 * the arp's step 0x40099ee4 and hands its note here: the strum's first note goes back in its place,
 * for stock to send, the rest wait in the tick's scheduler (as a recorded step's, raw 2), and they
 * end when stock ends the step's (the next step, N.LEN). */
DATA uint8_t ch_arp_slot[8], ch_arp_key[8], ch_arp_vel[8], ch_arp_st[8][ST_B];
DATA ChVoicing ch_arp_v[8];

static unsigned arp_on(unsigned t) {
    unsigned part = U32(BANK_RAM) + 6322u * (U8(UI_PART) & 3u);
    return U8(part + 0x8f170u + 36u * (t & 7u)) != 0;
}

/* the arp's step on track t (an interrupt): played, its notes in buf (the first one, 0xff after) */
void ch_arp_step(uint32_t t, uint32_t played, uint8_t *buf) {
    if (!played || t >= 8 || !ch_arp_slot[t] || !ch_strum_all || buf[0] > 127) return;
    int off = (int)buf[0] - ch_arp_key[t];
    ChVoicing v;
    v.n = 0;
    for (unsigned k = 0; k < ch_arp_v[t].n; k++) {
        int n = ch_arp_v[t].note[k] + off;
        if (n >= 0 && n <= 127) v.note[v.n++] = (uint8_t)n;
    }
    if (!v.n) return;
    uint8_t nt[ST_NOTES], due[ST_NOTES];
    unsigned n = strum_plan(ch_arp_st[t], &v, nt, due);
    for (unsigned k = 1; k < 4; k++) buf[k] = 0xff;
    if (!n) {                                   /* not strummed: the chord at once, as stock sends four */
        for (unsigned k = 0; k < v.n && k < 4; k++) buf[k] = v.note[k];
        return;
    }
    buf[0] = nt[0];
    ch_sq_raw0[t] = nt[0];
    /* U1: SCALES snaps a step's notes to the scale unless its NOT2-4 (the snapshot, read at the
     * send) say chord: the strum's first note plays as written, the rest move with it */
    volatile uint8_t *sn = (volatile uint8_t *)(uintptr_t)(SNAP + t * 32u);
    if (sn[3] == 64 && sn[4] == 64 && sn[5] == 64) sn[3] = 0;
    for (unsigned j = 1; j < n; j++) sq_add(2, 0, t, nt[j], ch_arp_vel[t], ch_ticks + due[j]);
}

DATA uint8_t ch_stack[CH_SLOTS], ch_depth;
DATA uint8_t ch_pg_stack[CH_SLOTS], ch_pg_depth;     /* the same, for the CHORDS page's keys */

static void tails_end(void);
/* U6: a chord sounding again because the newer key was let go (last-pressed priority) is not
 * recorded again: its press already was, and live recording stacked it onto the step then
 * playing. Nor are its note-offs. */
DATA uint8_t ch_norec[CH_SLOTS];
static void chord_on_rec(unsigned key, unsigned rec);
static void chord_on(unsigned key) { chord_on_rec(key, 1); }
static void chord_on_rec(unsigned key, unsigned rec) {
    tails_end();                                /* the last chord's strum, let go, ends here */
    unsigned b = U8(BANK) & 15;
    const ChVoicing *v = keyed(&ch_bank[b][key].v, ch_key[b]);
    unsigned t = U8(UI_TRACK) & 7;
    if (!v->n) return;
    /* the track's VEL, as stock's CHROMATIC note reads it (0x400436ac) */
    unsigned vel = U8(U32(BANK_RAM) + U8(UI_PART) * 0x18b2u + t * 0x20u + 0x8f163u);
    const uint8_t *st = strum_of(b, key);
    uint8_t nt[ST_NOTES], due[ST_NOTES];
    unsigned sn = strum_plan(st, v, nt, due), c = sn ? sn : v->n, m = 0;
    /* live recording takes the chord whole (one trig, NOTE and NOT2-4), the lowest first */
    ch_norec[key] = (uint8_t)!rec;
    if (rec) {
        for (unsigned k = 0; k < v->n && k < CH_TRIG_VOICES; k++) post(0x46, v->note[k], vel, 0);   /* the step's four */
        if (U32(LIVE_REC)) cap_post(v, sn ? st : 0);  /* T5: the step keeps its strum; V0 its notes 5-8 */
    }
    /* T6: ARP on: the arp gets the lowest note alone, and each of its steps strums the chord */
    if (t < 8) ch_arp_slot[t] = 0;
    if (sn && t < 8 && arp_on(t)) {
        ch_arp_v[t] = *v;
        for (unsigned k = 0; k < ST_B; k++) ch_arp_st[t][k] = st[k];
        ch_arp_key[t] = v->note[0];
        ch_arp_vel[t] = (uint8_t)vel;
        ch_arp_slot[t] = (uint8_t)(key + 1);
        c = 1;
        sn = 0;
    }
    /* the notes sound in the strum's order, the first now, the rest from the tick (R6) */
    for (unsigned j = 0; j < c; j++) {
        unsigned note = sn ? nt[j] : v->note[j];
        if (sn && due[j] && sq_add(0, key, t, note, vel, ch_ticks + due[j])) continue;
        ch_held_on[key][m] = ch_ticks;
        ch_held[key][m++] = (uint8_t)note;
        FN(NOTE_EVT, unsigned, unsigned, unsigned, unsigned)(t, note, vel, 0);
    }
    ch_held_at[key] = U32(NOW);
    ch_held_tick[key] = ch_ticks;
    ch_held_n[key] = (uint8_t)m;
    ch_held_t[key] = (uint8_t)t;
    ch_current[t] = (uint8_t)(key + 1);
}

/* T5: the trig keys' strums still running after their keys were let go: their notes still to
 * sound dropped, their offs sent now */
static void tails_end(void) {
    for (unsigned i = 0; i < SQ_N; i++) {
        StrumNote *e = &ch_sq[i];
        if (!e->on || (e->raw != 3 && e->raw != 4)) continue;
        e->on = 0;
        if (e->raw == 3) FN(NOTE_EVT, unsigned, unsigned, unsigned, unsigned)(e->t, e->note, 0, 0);
    }
}

/* T5: a key let go before its strum ended: the strum goes on; each note sounds as long as the key
 * was held (at least 6 ticks), from when it started */
static void chord_let_go(unsigned key) {
    uint32_t held = ch_ticks - ch_held_tick[key];
    if (held < 6) held = 6;
    if (held > 255) held = 255;
    unsigned pending = 0;
    for (unsigned i = 0; i < SQ_N; i++)
        if (ch_sq[i].on && ch_sq[i].raw == 0 && ch_sq[i].key == key) { ch_sq[i].raw = 4; ch_sq[i].pad = (uint8_t)held; pending = 1; }
    if (!pending) return;
    uint32_t length = U32(NOW) - ch_held_at[key];
    for (unsigned k = 0; k < ch_held_n[key]; k++) {
        uint32_t off = ch_held_on[key][k] + held;
        if (!ch_norec[key]) post(0x4a, ch_held[key][k], 0, length);
        if ((int32_t)(off - ch_ticks) <= 0 || !sq_add(3, 0xff, ch_held_t[key], ch_held[key][k], 0, off))
            FN(NOTE_EVT, unsigned, unsigned, unsigned, unsigned)(ch_held_t[key], ch_held[key][k], 0, 0);
    }
    ch_held_n[key] = 0;
}

static void chord_off(unsigned key) {
    uint32_t length = U32(NOW) - ch_held_at[key];
    if (ch_held_t[key] < 8 && ch_arp_slot[ch_held_t[key]] == key + 1) {
        unsigned t = ch_held_t[key];
        volatile uint8_t *sn = (volatile uint8_t *)(uintptr_t)(SNAP + t * 32u);
        ch_arp_slot[t] = 0;
        if (sn[3] == 0 && sn[4] == 64 && sn[5] == 64) sn[3] = 64;    /* as ch_arp_step found it */
    }
    for (unsigned i = 0; i < SQ_N; i++) if (ch_sq[i].raw == 0 && ch_sq[i].key == key) ch_sq[i].on = 0;
    for (unsigned k = 0; k < ch_held_n[key]; k++) {
        FN(NOTE_EVT, unsigned, unsigned, unsigned, unsigned)(ch_held_t[key], ch_held[key][k], 0, 0);
        if (!ch_norec[key]) post(0x4a, ch_held[key][k], 0, length);
    }
    ch_held_n[key] = 0;
}

/* A strummed note due (the sys task, from ch_seq_tick's post or the page tick): it sounds, and is
 * kept with its key's (or the audition's) notes, so their note-off ends it. */
/* the sys task, woken by ch_seq_tick: every note due sounds */
void ch_strum_run(uint32_t arg) {
    (void)arg;
    ch_kick = 0;
    uint32_t now = ch_ticks;
    for (unsigned i = 0; i < SQ_N; i++)
        if (ch_sq[i].on && ch_sq[i].raw != 2 && (int32_t)(now - ch_sq[i].due) >= 0) ch_strum_fire(i);
}

void ch_strum_fire(uint32_t i) {
    if (i >= SQ_N || !ch_sq[i].on) return;
    StrumNote *e = &ch_sq[i];
    e->on = 0;
    if (e->raw == 2) return;                    /* a step's: sounded in the tick (seq_fire) */
    if (e->raw == 3) { FN(NOTE_EVT, unsigned, unsigned, unsigned, unsigned)(e->t, e->note, 0, 0); return; }
    if (e->raw == 4) {
        FN(NOTE_EVT, unsigned, unsigned, unsigned, unsigned)(e->t, e->note, e->vel, 0);
        if (!sq_add(3, 0xff, e->t, e->note, 0, ch_ticks + e->pad))
            FN(NOTE_EVT, unsigned, unsigned, unsigned, unsigned)(e->t, e->note, 0, 0);
        return;
    }
    if (e->raw) {
        if (ch_on_n >= ST_NOTES) return;
        ch_on_note[ch_on_n++] = e->note;
        send((uint8_t)(0x90 | ch_on_ch), e->note, e->vel);
        return;
    }
    if (ch_held_n[e->key] >= ST_NOTES) return;
    ch_held_on[e->key][ch_held_n[e->key]] = ch_ticks;
    ch_held[e->key][ch_held_n[e->key]++] = e->note;
    FN(NOTE_EVT, unsigned, unsigned, unsigned, unsigned)(e->t, e->note, e->vel, 0);
}

static int stack_find(unsigned key) {
    for (unsigned i = 0; i < ch_depth; i++) if (ch_stack[i] == key) return (int)i;
    return -1;
}

void ch_chord_key(unsigned key, unsigned edge) {
    ready();
    key &= 15;
    int i = stack_find(key);
    if (edge) {
        if (i >= 0 || !ch_bank[U8(BANK) & 15][key].v.n) return;
        if (ch_depth) chord_off(ch_stack[ch_depth - 1]);     /* its notes off first: shared pitches start again */
        ch_stack[ch_depth++] = (uint8_t)key;
        chord_on(key);
        return;
    }
    if (i < 0) return;
    unsigned top = (unsigned)i == ch_depth - 1u;
    for (unsigned j = (unsigned)i; j + 1 < ch_depth; j++) ch_stack[j] = ch_stack[j + 1];
    ch_depth--;
    if (!top) return;                                         /* an older key: silent already */
    if (ch_depth) chord_off(key);                             /* an older key sounds again: this one ends */
    else { chord_let_go(key); chord_off(key); }               /* T5: a strum still running goes on */
    if (ch_depth) chord_on_rec(ch_stack[ch_depth - 1], 0);    /* the one still held, again (not recorded) */
}

/* Every chord key let go at once (the keys left CHORDS). */
void ch_chord_release_all(void) {
    if (ch_depth) chord_off(ch_stack[ch_depth - 1]);
    ch_depth = 0;
}

/* The trig LEDs in CHORDS: a slot that holds a chord green, a key held
 * yellow, an empty slot dark. */
void ch_leds(void) {
    ready();
    const ChSlot *bank = ch_bank[U8(BANK) & 15];
    for (unsigned k = 0; k < CH_SLOTS; k++) {
        unsigned held = stack_find(k) >= 0, full = bank[k].v.n != 0;
        FN(SET_LEVEL, unsigned, unsigned)(2 * k, held ? 15 : 0);
        FN(LED_ON, unsigned)(2 * k);
        FN(SET_LEVEL, unsigned, unsigned)(2 * k + 1, held || full ? 15 : 0);
        FN(LED_ON, unsigned)(2 * k + 1);
    }
}

/* ---- chords.work, through STORE (modules/store/README.md), client 8 ----
 * 'CHRD', version 1, payload length CH_FILE_B, CRC-32; then ch_pack's
 * payload: every bank's sixteen slots. Written at the bank writer and before
 * the project store when it changed; chords.strd is its copy at the project
 * store, copied back at a reload. As TURING's turing.work. */

/* VERSION 8 (V0): as 7, the slots eight notes each (CH_SLOT_B) and ch_cap's records the steps'
 * notes 5-8 too (CAP_B 16); before, four (CH_SLOT4_B) and 12. Older files are read with the slots
 * moved up by OLD_D and their slots and records widened.
 * VERSION 7 (U0): as 6, OCT signed (-3..+3). VERSION 6 (T3): the slots, each bank's KEY (ch_key, a signed byte), each slot's STRUM (ST_B bytes),
 * ALL, each bank's global STRUM, then the recorded steps' strum (ch_cap, CAP_N records of CAP_B).
 * 5 (S10) and 4 (S9): STRUM in three bytes, and no ch_cap; 4's LEN 4 ticks a step. 3 (R6) ended
 * after ALL (no global); 2 (R3) after the KEYs; 1 had the slots. */
enum { MAGIC = 0x43485244u, VERSION = 8u, VERSION7 = 7u, VERSION6 = 6u, VERSION5 = 5u, VERSION4 = 4u, VERSION3 = 3u, VERSION2 = 2u, VERSION1 = 1u,
       WORK2_B = CH_FILE_B + CH_BANKS, O3_ALL = WORK2_B + CH_BANKS * CH_SLOTS * ST3_B, WORK3_B = O3_ALL + 1,
       WORK45_B = WORK3_B + CH_BANKS * ST3_B,
       W_ALL = WORK2_B + ST_ALL_B, W_G = W_ALL + 1, W_CAP = W_G + ST_G_B, WORK_B = W_CAP + CAP_N * CAP_B,
       OLD_D = CH_FILE_B - CH_FILE4_B, WORK67_B = W_CAP - OLD_D + CAP_N * CAP_B6 };
static const char WORK[] = "%s/chords.work", STRD[] = "%s/chords.strd", BAK[] = "%s/chords.bak";

int32_t  ch_file_path(const char *format, char *out);
int32_t  ch_file_open(const char *path, const char *mode);
int32_t  ch_file_read(void *buffer, uint32_t length);
int32_t  ch_file_write(const void *buffer, uint32_t length);
void     ch_file_close(void);
uint32_t ch_file_crc(const void *buffer, uint32_t length);
void     ch_file_refuse(void);
extern char    ch_path[260], ch_path2[260];
extern uint8_t ch_fbuf[WORK_B], ch_fsaved[WORK_B];             /* hooks.s, in the image: zero at boot */
DATA uint8_t ch_nowrite, ch_backup;
_Static_assert(WORK_B == 14449, "hooks.s reserves 14452 bytes for ch_fbuf and ch_fsaved");

static unsigned same(const void *a, const void *b, uint32_t n) {
    const uint8_t *x = a, *y = b;
    while (n--) if (*x++ != *y++) return 0;
    return 1;
}

static void copy_bytes(void *dst, const void *src, uint32_t n) {
    uint8_t *d = dst;
    const uint8_t *s = src;
    while (n--) *d++ = *s++;
}

static int32_t file_copy(const char *to, const char *from) {
    ch_file_path(to, ch_path);
    ch_file_path(from, ch_path2);
    return (int32_t)FN(F_COPY, const char *, const char *, uint32_t)(ch_path, ch_path2, 0);
}

static void pack_work(uint8_t *out) {
    ch_pack(ch_bank, out);
    for (unsigned b = 0; b < CH_BANKS; b++) out[CH_FILE_B + b] = (uint8_t)ch_key[b];
    copy_bytes(out + WORK2_B, ch_strum, ST_ALL_B);
    out[W_ALL] = ch_strum_all;
    copy_bytes(out + W_G, ch_strum_g, ST_G_B);
    copy_bytes(out + W_CAP, ch_cap, CAP_N * CAP_B);
}

static void fresh(void) {
    ch_ready = 0;
    ready();
    for (unsigned b = 0; b < CH_BANKS; b++) ch_key[b] = 0;
    for (unsigned i = 0; i < ST_ALL_B; i++) (&ch_strum[0][0][0])[i] = 0;
    for (unsigned b = 0; b < CH_BANKS; b++) strum_g_fresh(ch_strum_g[b]);
    for (unsigned i = 0; i < CAP_N; i++) for (unsigned k = 0; k < CAP_B; k++) ch_cap[i][k] = k && k < CAP_X ? 0 : 0xff;
    ch_strum_all = 0;
    pack_work(ch_fsaved);
}

static void save(void) {
    if (ch_nowrite) return;
    ready();
    pack_work(ch_fbuf);
    if (same(ch_fbuf, ch_fsaved, WORK_B)) return;
    if (ch_backup) {
        ch_backup = 0;
        file_copy(BAK, WORK);
    }
    uint32_t head[4] = {MAGIC, VERSION, WORK_B, ch_file_crc(ch_fbuf, WORK_B)};
    ch_file_path(WORK, ch_path);
    if (ch_file_open(ch_path, "w") < 0) return;
    int32_t ok = ch_file_write(head, sizeof head) == 1 && ch_file_write(ch_fbuf, WORK_B) == 1;
    ch_file_close();
    if (ok) copy_bytes(ch_fsaved, ch_fbuf, WORK_B);
}

static void load(void) {
    uint32_t head[4];
    ch_nowrite = 0;
    ch_backup = 0;
    fresh();
    ch_file_path(WORK, ch_path);
    if (ch_file_open(ch_path, "r") < 0) return;
    unsigned good = ch_file_read(head, sizeof head) == 1 && head[0] == MAGIC
                 && ((head[1] == VERSION && head[2] == WORK_B)
                     || ((head[1] == VERSION7 || head[1] == VERSION6) && head[2] == WORK67_B)
                     || ((head[1] == VERSION5 || head[1] == VERSION4) && head[2] == WORK45_B - OLD_D)
                     || (head[1] == VERSION3 && head[2] == WORK3_B - OLD_D)
                     || (head[1] == VERSION2 && head[2] == WORK2_B - OLD_D)
                     || (head[1] == VERSION1 && head[2] == CH_FILE4_B))
                 && ch_file_read(ch_fbuf, head[2]) == 1;
    ch_file_close();
    if (!good || ch_file_crc(ch_fbuf, head[2]) != head[3]) {
        ch_nowrite = 1;
        ch_file_refuse();
        return;
    }
    if (head[1] < VERSION) {                    /* four notes a slot: the rest moved up to where 8's is */
        for (uint32_t i = head[2]; i-- > CH_FILE4_B;) ch_fbuf[i + OLD_D] = ch_fbuf[i];
        ch_unpack4(ch_fbuf, CH_BANKS * CH_SLOTS, &ch_bank[0][0]);
    } else ch_unpack(ch_fbuf, ch_bank);
    for (unsigned b = 0; b < CH_BANKS; b++) {
        int k = head[1] != VERSION1 ? (int8_t)ch_fbuf[CH_FILE_B + b] : 0;
        ch_key[b] = (int8_t)(k < -12 || k > 12 ? 0 : k);
    }
    if (head[1] >= VERSION6) {
        unsigned old = head[1] == VERSION6;
        copy_bytes(ch_strum, ch_fbuf + WORK2_B, ST_ALL_B);
        for (unsigned i = 0; i < CH_BANKS * CH_SLOTS; i++) {
            strum_clean(&ch_strum[0][0][0] + i * ST_B);
            if (old) strum_oct_old(&ch_strum[0][0][0] + i * ST_B);
        }
        ch_strum_all = ch_fbuf[W_ALL] != 0;
        copy_bytes(ch_strum_g, ch_fbuf + W_G, ST_G_B);
        for (unsigned b = 0; b < CH_BANKS; b++) {
            ch_strum_g[b][ST_CRV] &= (uint8_t)~ST_OWN;
            strum_clean(ch_strum_g[b]);
            if (old) strum_oct_old(ch_strum_g[b]);
        }
        if (head[1] == VERSION) copy_bytes(ch_cap, ch_fbuf + W_CAP, CAP_N * CAP_B);
        else
            for (unsigned i = 0; i < CAP_N; i++) {
                copy_bytes(ch_cap[i], ch_fbuf + W_CAP + i * CAP_B6, CAP_B6);
                for (unsigned k = CAP_B6; k < CAP_B; k++) ch_cap[i][k] = 0xff;
            }
        for (unsigned i = 0; i < CAP_N; i++) {
            uint8_t *c = ch_cap[i];
            if (c[CAP_BANK] >= CH_BANKS) { c[CAP_BANK] = 0xff; continue; }
            if (old && (c[CAP_ST] == 2 || c[CAP_ST] == 4) && (c[CAP_ST + 3] >> 4))
                c[CAP_ST + 3] = (uint8_t)((c[CAP_ST + 3] & 15) | ((16 - (c[CAP_ST + 3] >> 4)) & 15) << 4);
        }
    } else if (head[1] >= VERSION3) {
        for (unsigned i = 0; i < CH_BANKS * CH_SLOTS; i++) {
            uint8_t *st = &ch_strum[0][0][0] + i * ST_B;
            strum_from3(st, ch_fbuf + WORK2_B + i * ST3_B);
            strum_clean(st);
            if (head[1] == VERSION3) strum_own_old(st);
            if (head[1] < VERSION5) strum_len_old(st);
        }
        ch_strum_all = ch_fbuf[O3_ALL] != 0;
        for (unsigned b = 0; b < CH_BANKS; b++) {
            uint8_t *g = ch_strum_g[b];
            if (head[1] >= VERSION4) strum_from3(g, ch_fbuf + WORK3_B + b * ST3_B);
            else g[ST_MODE] = 0, g[ST_LEN] = g[ST_LENB] = 6, g[ST_CRV] = 0;   /* R6's banks: their unset slots stay still */
            if (head[1] < VERSION5) strum_len_old(g);
            g[ST_CRV] = 0;
            strum_clean(g);
        }
    }
    pack_work(ch_fsaved);
}

void ch_st_loadall_post(void)  { load(); }
void ch_st_loadmask_post(void) { load(); }
void ch_st_newproj(void) {
    ch_nowrite = 0;
    ch_backup = 0;
    fresh();
}
void ch_st_bankw_post(void) { save(); }
void ch_st_pstore_pre(void) { save(); }
void ch_st_pstore_post(void) {
    if (!ch_nowrite) file_copy(STRD, WORK);
}
void ch_st_preload_post(void) {
    if (file_copy(WORK, STRD) >= 0) load();
    else ch_st_newproj();
}
void ch_answer(unsigned answer) {
    if (!answer) return;
    if (answer == 2) ch_backup = 1;
    ch_nowrite = 0;
    ch_fsaved[0] = 0xff;                        /* an n of 255: matches nothing, the next save writes */
}

/* ---- the atelier ---- */

extern const uint8_t ch_layer[];
DATA uint32_t ch_win;
DATA uint8_t  ch_pushed;
DATA uint8_t  ch_slot;          /* the slot edited, 0..15 */
DATA uint8_t  ch_func;          /* FUNC as last drawn */
DATA uint8_t  ch_answers;       /* LEAD's answers for the slot edited, 0 when not LEAD */
DATA uint8_t  ch_answers_all;   /* V0: the same, every voice led (lead CH_LEAD_MAX + n) */
DATA uint8_t  ch_ncur;          /* V0: the notes row's cursor (ch_menu 4): note k (V6: the name is ch_menu 5) */
uint8_t  ch_win_t, ch_win_b;    /* the track and bank the page shows */
char     ch_text[12];

static void text(uint32_t font, uint32_t s, int x, int y, const char *t) {
    FN(TEXT, uint32_t, uint32_t, int, int, int, const char *)(font, s, x, y, -1, t);
}

static int width(uint32_t font, const char *t) {
    return (int)FN(TWIDTH, uint32_t, int, const char *)(font, -1, t);
}

static void centred(uint32_t font, uint32_t s, int cx, int y, const char *t) {
    int w = width(font, t), x = cx - w / 2;
    if (x + w > PAGE_W) x = PAGE_W - w;
    if (x < 0) x = 0;
    text(font, s, x, y, t);
}

static void fill(uint32_t s, int x1, int y1, int x2, int y2, int mode) {
    FN(FILL, uint32_t, int, int, int, int, int)(s, x1, y1, x2, y2, mode);
}

static ChSlot *slot(void) {
    return &ch_bank[ch_win_b][ch_slot];
}

static void hear(const ChVoicing *v, unsigned held) {
    sound_st(keyed(v, ch_key[ch_win_b]), held, strum_of(ch_win_b, ch_slot));
}

/* V3: one note of the audition changed (old out, new in; -1 none): while the audition sounds and
 * no strum is still on its way, only those two are sent, the others ringing on -- the whole chord
 * sent again at every detent clicked. Else the chord is heard as hear() does. */
static void hear_change(const ChVoicing *v, int old, int now) {
    unsigned busy = 0;
    for (unsigned i = 0; i < SQ_N && !busy; i++) busy = ch_sq[i].on && ch_sq[i].raw == 1;
    if (!ch_on_n || busy) { hear(v, 0); return; }
    int k = ch_key[ch_win_b];
    if (old >= 0) {
        int o = old + k;
        for (unsigned i = 0; i < ch_on_n; i++)
            if (ch_on_note[i] == o) {
                send((uint8_t)(0x80 | ch_on_ch), (uint8_t)o, 0);
                for (unsigned j = i + 1; j < ch_on_n; j++) ch_on_note[j - 1] = ch_on_note[j];
                ch_on_n--;
                break;
            }
    }
    int n = now + k;
    if (now >= 0 && n >= 0 && n <= 127 && ch_on_n < ST_NOTES) {
        ch_on_note[ch_on_n++] = (uint8_t)n;
        send((uint8_t)(0x90 | ch_on_ch), (uint8_t)n, VELOCITY);
    }
    if (!ch_on_held) ch_on_left = HOLD_TICKS;
}

static const ChVoicing *before(void) {
    return ch_slot ? &ch_bank[ch_win_b][ch_slot - 1].v : 0;
}

static const char *const note_names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const degrees[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};

static char *put_s(char *p, const char *s) {
    while (*s) *p++ = *s++;
    return p;
}

static char *put_u(char *p, unsigned v) {
    char d[4];
    unsigned n = 0;
    do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = d[--n];
    return p;
}

/* As stock's NOTE page and its locks: 60 is C4 (a MIDI track's default
 * NOTE, 60, reads C 4; a step locked to 50 reads D 3 -- under the port,
 * 4 Nov 2026; images 35-40 named 48 C4, an octave high), so OCT n builds
 * on C(n - 1). */
static const char *note_name(unsigned n) {
    char *p = put_s(ch_text, note_names[n % 12]);
    p = n < 12 ? put_s(p, "-1") : put_u(p, n / 12 - 1);
    *p = 0;
    return ch_text;
}

/* The value font has no lower case: the types in four capitals, in
 * ch_types' order (the band's FONT names them as written). */
static const char *const type_cells[] = {
    "MAJ", "MIN", "7", "MAJ7", "MIN7", "HDIM", "DIM", "DIM7", "AUG", "SUS2", "SUS4",
    "7SU4", "6", "MIN6", "ADD9", "MAD9", "MMA7", "9", "MIN9", "MAJ9", "5",
};
/* V3: a chord's name as the page shows it: its root, a space, the TYPE column's name (C MAJ,
 * D MIN7); ? an unknown chord, - none. out: 12 bytes. */
static void chord_label(const ChVoicing *v, char *out) {
    unsigned r, t;
    if (!v->n) { out[0] = '-'; out[1] = 0; return; }
    if (!ch_identify(v, &r, &t) || t >= sizeof type_cells / sizeof type_cells[0]) { out[0] = '?'; out[1] = 0; return; }
    /* V9: the root in capitals, the type in ch_types' own small letters (Cmaj7, D#m7; a major
     * triad is its root alone), as the trig mode box named chords */
    char *p = put_s(out, note_names[r]);
    p = put_s(p, ch_types[t].name);
    *p = 0;
}

static const char *const spread_cells[CH_SPREADS] = {"CLS", "DRP2", "DRP3", "OPEN", "BASS", "10E", "WIDE"};

static const char *const labels[6] = {"ROOT", "TYPE", "INV", "SPRD", "OCT", "VOIX"};
static const char *const func_labels[6] = {"", "", "", "", "BASS", "GAMME"};   /* V0: no VX1-4 */

static const char *value(const ChSlot *c, unsigned k) {
    char *p = ch_text;
    if (k >= 2 && k <= 4 && c->mode != CH_MODE_BUILT) return "";   /* INV, SPRD, OCT: only a built chord's */
    switch (k) {
    case 0: return note_names[c->root];
    case 1: return c->type < sizeof type_cells / sizeof type_cells[0] ? type_cells[c->type] : "?";
    case 2: p = put_u(p, c->inv); break;
    case 3: return spread_cells[c->spread];
    case 4: p = put_u(p, c->oct - 1u); break;      /* the octave of its C, as note_name */
    case 5:
        if (c->mode == CH_MODE_EDIT) return "EDIT";
        if (!ch_answers) return "-";
        if (c->lead >= CH_LEAD_MAX) {           /* V0: every voice led */
            *p++ = 'A';
            p = put_u(p, c->lead - CH_LEAD_MAX + 1u);
            *p++ = '/';
            p = put_u(p, ch_answers_all);
        } else {
            p = put_u(p, c->lead + 1u);
            *p++ = '/';
            p = put_u(p, ch_answers);
        }
        break;
    }
    *p = 0;
    return ch_text;
}

static const char *func_value(const ChSlot *c, unsigned k) {
    if (k < 4) return "";
    if (k == 4) return c->flags & CH_BASS_ROOT ? "ROOT" : "FREE";
    return c->degree < 7 ? degrees[c->degree] : "-";
}

/* R2: the page's top row; 0 the cursor is on the slots, 1 FILE, 2 KEY, 3 STRUM. */
DATA uint8_t ch_menu;
enum { MENU_M = 4 };
static char key_text[10];
/* KEY +3, KEY -2, KEY +0 */
static const char *key_label(int k) {
    char *p = put_s(key_text, "KEY ");
    *p++ = k < 0 ? '-' : '+';
    p = put_u(p, (unsigned)(k < 0 ? -k : k));
    *p = 0;
    return key_text;
}
/* R3: KEY's menu over the page (ch_km_layer pushed): 0 shut, else the row + 1 */
DATA uint8_t ch_km;
DATA uint8_t ch_km_pushed;
static const char *const km_rows[3] = {"COMMIT TO SLOTS", "COMMIT TO SEQ TRIGS", "COMMIT TO BOTH"};
/* R6: STRUM's panel over the page (ch_sm_layer pushed): 0 shut, else the row + 1 (ALL MODE LEN CRV) */
DATA uint8_t ch_sm;
DATA uint8_t ch_sm_pushed;
enum { SM_ROWS = 7 };
static const char *const sm_rows[SM_ROWS] = {"ALL", "SLOT", "MODE", "LEN A", "LEN B", "CRV", "OCT"};
static const char *const st_crvs[ST_CRVS] = {"LIN", "EXP", "LOG", "RND", "SWING"};
DATA uint8_t ch_sm_xf;          /* the crossfader the panel was drawn at */
static const char *const st_modes[ST_MODES] = {"OFF", "UP", "DOWN", "ALT UP", "ALT DOWN"};
/* stock's note LEN fractions (STEP VIEW's sg_lv / sg_lt): the value of each, 96 a bar */
enum { LEN_N = 14 };                    /* LEN in ticks, 384 a bar */
static const uint8_t len_v[LEN_N] = {3, 6, 9, 12, 18, 24, 36, 48, 60, 72, 84, 96, 108, 120};
static const char *const len_t[LEN_N] = {"1/128", "1/64", "3/128", "1/32", "3/64", "1/16", "3/32", "1/8", "5/32",
                                         "3/16", "7/32", "1/4", "9/32", "5/16"};
static char sm_text[16];
/* LEN's readout: the value, then the nearest fraction; between two, - before it when the value
 * is short of it, + after it when past it */
static const char *len_label(unsigned v) {
    unsigned best = 0;
    for (unsigned i = 1; i < LEN_N; i++) {
        int d = (int)len_v[i] - (int)v, e = (int)len_v[best] - (int)v;
        if ((d < 0 ? -d : d) < (e < 0 ? -e : e)) best = i;
    }
    char *p = put_u(sm_text, v);
    p = put_s(p, v && v < len_v[best] ? "  -" : "  ");
    p = put_s(p, v ? len_t[best] : "0");
    if (v > len_v[best]) p = put_s(p, "+");
    *p = 0;
    return sm_text;
}
enum { KM_X1 = 10, KM_X2 = 117, KM_TOP = 13, KM_PITCH = 8 };

static void kl_sync(void);
static void page_draw(void) {
    kl_sync();
    if (!ch_win) return;
    ready();
    uint32_t s = ch_win + 36;
    const ChSlot *c = slot();
    unsigned func = U32(FUNC_HELD) != 0;
    ch_func = (uint8_t)func;
    FN(CLEAR, uint32_t)(s);
    fill(s, 0, 0, PAGE_W - 1, PAGE_H - 1, 0);
    /* Everything sits low (R1), the rows above the notes free. The notes, lowest left, on screen
     * rows 14..20. */
    /* V6: the notes row, screen rows 14..20: the chord's notes lowest first and one '+' after the
     * last (none at eight), from the left; the cursor (ch_menu 4, ch_ncur 1..) inverted. Each
     * note takes its own width (a sharp's is 13 px, a natural's 7), 5 px between them, less when
     * the row is long (3 with eight sharps). The chord's name is on the top row. */
    char nm[12];
    chord_label(&c->v, nm);
    unsigned last = c->v.n < CH_VOICES ? c->v.n + 1 : c->v.n;
    if (ch_ncur > last) ch_ncur = (uint8_t)last;
    if (!ch_ncur) ch_ncur = 1;
    int sum = 0, n1 = (int)last - 1, g = 5;
    for (unsigned k = 0; k < last; k++) sum += width(FONT, k < c->v.n ? note_name(c->v.note[k]) : "+");
    if (n1 && sum + g * n1 > PAGE_W - 2) {
        g = (PAGE_W - 2 - sum) / n1;
        if (g < 1) g = 1;
    }
    int x = 1;                                      /* V9: from the left, under the chord's name */
    for (unsigned k = 0; k < last; k++) {
        const char *t = k < c->v.n ? note_name(c->v.note[k]) : "+";
        int w = width(FONT, t);
        if (x + w > PAGE_W - 1) break;
        text(FONT, s, x, 42, t);
        if (ch_menu == 4 && ch_ncur == k + 1u) fill(s, x - 1, 41, x + w, 48, -1);
        x += w + g;
    }
    /* The sixteen slots, a row of their own: a box each, filled when it holds a chord, the one
     * edited outlined twice; screen rows 24..29. */
    for (unsigned i = 0; i < CH_SLOTS; i++) {
        int x = X0 + (int)i * 8;
        fill(s, x + 1, 31, x + 6, 36, 1);
        if (!ch_bank[ch_win_b][i].v.n) fill(s, x + 2, 32, x + 5, 35, 0);
        if (i == ch_slot) {
            fill(s, x, 30, x + 7, 30, 1);
            fill(s, x, 37, x + 7, 37, 1);
        }
    }
    /* The six cells (V9): 20 px each with a dotted divider between, 125 px in all, centred on the
     * page (2 px left, 1 right). In each, centred: the label, the value a row under it, and the
     * encoder glyph (OctaZach, Zach 14 Nov 2026): the six encoders as they sit on the panel, A B C
     * over D E F, a dot each, this column's a filled square; 3 x 3 cells 5 px apart. */
    for (unsigned k = 0; k < 6; k++) {
        int lx = 2 + (int)k * 21;
        const char *l = func ? func_labels[k] : labels[k];
        text(FONT, s, lx + (20 - width(FONT, l)) / 2, 22, l);
        const char *v = func ? func_value(c, k) : value(c, k);
        text(FONT5, s, lx + (20 - width(FONT5, v)) / 2, 13, v);
        for (unsigned e = 0; e < 6; e++) {
            int x = lx + 3 + (int)(e % 3) * 5, y = e < 3 ? 6 : 1;
            if (e == k) fill(s, x, y, x + 2, y + 2, 1);
            else fill(s, x + 1, y + 1, x + 1, y + 1, 1);
        }
        if (k < 5) for (int y = 1; y < 28; y += 2) fill(s, lx + 20, y, lx + 20, y, 1);
    }
    /* The top row (R2; V9): the chord's name hard left in a column as wide as the longest name
     * (so the others stay put as the chord changes), then FILE, KEY and STRUM, a dotted divider
     * before each (as between the cells below). Those three are centred between their dividers
     * (STRUM's and the page's edge); their columns share what the name leaves. UP puts the cursor
     * on the row (inverted, 2 px each side: clear of the dividers). */
    {
        const char *it[4] = {nm, "FILE", "KEY", ch_strum_all ? "STRUM ON" : "STRUM OFF"};
        static const uint8_t id[4] = {5, 1, 2, 3};          /* the item's ch_menu */
        int w[4], c[4], tot = 0;
        if (ch_key[ch_win_b] || ch_menu == 2) it[2] = key_label(ch_key[ch_win_b]);
        int name_w = width(FONT, "C#mmaj7");                /* the longest names: C#madd9, C#7sus4 too */
        if (width(FONT, "C#madd9") > name_w) name_w = width(FONT, "C#madd9");
        if (width(FONT, "C#7sus4") > name_w) name_w = width(FONT, "C#7sus4");
        for (unsigned m = 0; m < 4; m++) w[m] = width(FONT, it[m]);
        c[0] = 1 + name_w + 3;
        for (unsigned m = 1; m < 4; m++) tot += w[m];
        int rest = PAGE_W - c[0] - 3, pad = ((rest - tot) / 3) & ~1;     /* three dividers */
        if (pad < 4) pad = 4;
        for (unsigned m = 1; m < 4; m++) { c[m] = w[m] + pad; rest -= c[m]; }
        if (rest > 1) c[3] += rest & ~1;                    /* what is left goes to STRUM's column */
        int mx = 0;
        for (unsigned m = 0; m < 4; m++) {
            int tx = m ? mx + (c[m] - w[m]) / 2 : 1;
            text(FONT, s, tx, 55, it[m]);
            if (ch_menu == id[m]) fill(s, tx > 2 ? tx - 2 : 0, 53, tx + w[m] + 1, 62, -1);
            mx += c[m];
            if (m < 3) for (int y = 53; y < 63; y += 2) fill(s, mx, y, mx, y, 1);
            mx++;
        }
    }
    fill(s, 0, 51, PAGE_W - 1, 51, 1);
    /* KEY's menu (R3): a box over the page, its title KEY +n, three rows, the cursor inverted.
     * Screen coordinates from the top: the box 13..48. */
    if (ch_km) {
        fill(s, KM_X1, 63 - 48, KM_X2, 63 - KM_TOP, 0);
        fill(s, KM_X1, 63 - 48, KM_X2, 63 - 48, 1);
        fill(s, KM_X1, 63 - 48, KM_X1, 63 - KM_TOP, 1);
        fill(s, KM_X2, 63 - 48, KM_X2, 63 - KM_TOP, 1);
        centred(FONT, s, 64, 63 - (KM_TOP + 6), key_label(ch_key[ch_win_b]));
        fill(s, KM_X1, 63 - (KM_TOP + 7), KM_X2, 63 - KM_TOP, -1);     /* the title band, white on black */
        for (unsigned r = 0; r < 3; r++) {
            int top = KM_TOP + 10 + KM_PITCH * (int)r;
            text(FONT, s, KM_X1 + 5, 59 - top, km_rows[r]);
            if (ch_km == r + 1u) fill(s, KM_X1 + 2, 63 - (top + 5), KM_X2 - 2, 63 - (top - 1), -1);
        }
    }
    /* V9: no band at the foot (it read CHORDS n/16 and the chord last played): the rows above
     * are spread over its 8 rows. */
    /* STRUM's panel (R6; SLOT S9; LEN B, OCT T3): the whole screen, its title STRUM  SLOT n (with
     * the crossfader's LEN when LEN and LEN B differ), seven rows 7 apart, the cursor inverted;
     * MODE to OCT are the global's while SLOT is GLOBAL. */
    if (ch_sm) {
        const uint8_t *st = strum_of(ch_win_b, ch_slot);
        unsigned own = (ch_strum[ch_win_b][ch_slot][ST_CRV] & ST_OWN) != 0;
        int b0 = 63;                            /* the whole screen, the band under it */
        fill(s, 0, 63 - b0, PAGE_W - 1, 63, 0);
        fill(s, KM_X1, 63 - b0, KM_X2, 63 - b0, 1);
        fill(s, KM_X1, 63 - b0, KM_X1, 63, 1);
        fill(s, KM_X2, 63 - b0, KM_X2, 63, 1);
        char title[24];
        char *q = put_u(put_s(title, st[ST_LEN] != st[ST_LENB] ? "SLOT " : "STRUM  SLOT "), ch_slot + 1u);
        if (st[ST_LEN] != st[ST_LENB]) q = put_u(put_s(q, "  XF LEN "), strum_len(st));
        *q = 0;
        centred(FONT, s, 64, 63 - 6, title);
        fill(s, KM_X1, 63 - 7, KM_X2, 63, -1);
        for (unsigned r = 0; r < SM_ROWS; r++) {
            int top = 9 + 7 * (int)r;
            static const char *const octs[2 * ST_OCT_MAX + 1] = {"-3", "-2", "-1", "OFF", "+1", "+2", "+3"};
            const char *v = r == 0 ? (ch_strum_all ? "ON" : "OFF") : r == 1 ? (own ? "OWN" : "GLOBAL")
                          : r == 2 ? st_modes[st[ST_MODE]] : r == 3 ? len_label(st[ST_LEN])
                          : r == 4 ? len_label(st[ST_LENB]) : r == 5 ? st_crvs[st[ST_CRV] & ~ST_OWN]
                          : octs[(int8_t)st[ST_OCT] + ST_OCT_MAX];
            text(FONT, s, KM_X1 + 5, 59 - top, sm_rows[r]);
            text(FONT, s, KM_X1 + 45, 59 - top, v);
            if (ch_sm == r + 1u) fill(s, KM_X1 + 2, 63 - (top + 5), KM_X2 - 2, 63 - (top - 1), -1);
        }
        ch_sm_xf = (uint8_t)(U32(XFADER) & 127);
    }
    U32(SCRDIRTY) = 1;
    FN(LEDS, unsigned)(0);      /* the keys again: CHORDS' slots (trig mode 2), or the keyboard while FUNC is held */
}

/* The slot's notes again, the answers counted, and heard. */
static void count_answers(const ChSlot *c);
static void apply(unsigned heard) {
    ChSlot *c = slot();
    ch_slot_apply(c, before());
    count_answers(c);
    if (heard) hear(&c->v, 0);
    page_draw();
}

/* A slot chosen: its LEAD answers counted again (the slot before may have
 * changed); its notes kept as they were. */
static void count_answers(const ChSlot *c) {
    ch_answers = ch_answers_all = 0;
    if (c->v.n && c->mode == CH_MODE_LEAD && before() && before()->n) {
        ChVoicing out[CH_LEAD_MAX];
        unsigned f = c->flags & CH_BASS_ROOT;
        ch_answers = (uint8_t)ch_lead(before(), c->root, c->type, f, out, CH_LEAD_MAX);
        ch_answers_all = (uint8_t)ch_lead(before(), c->root, c->type, f | CH_LEAD_ALL, out, CH_LEAD_MAX);
    }
}

static void select_slot(unsigned i) {
    ch_slot = (uint8_t)i;
    count_answers(slot());
}

static void km_shut(void);
static void sm_shut(void);
/* S10: LEVEL turns KEY while the cursor is on it (hooks.s ch_kl_layer, pushed only then) */
extern const uint8_t ch_kl_layer[];
DATA uint8_t ch_kl_pushed;
static void kl_sync(void) {
    unsigned want = ch_win && (ch_menu == 2 || ch_menu == 4);
    if (want && !ch_kl_pushed) { FN(LPUSH, const void *)(ch_kl_layer); ch_kl_pushed = 1; }
    else if (!want && ch_kl_pushed) { FN(LPOP, const void *)(ch_kl_layer); ch_kl_pushed = 0; }
}
void ch_win_closed(void) {
    km_shut();
    sm_shut();
    ch_win = 0;
    kl_sync();
    silence();
    ch_win = 0;
    ch_pg_depth = 0;
    if (ch_pushed) {
        ch_pushed = 0;
        FN(LPOP, const void *)(ch_layer);
    }
}

static void page_close(void) {
    if (ch_win) FN(WDESTROY, uint32_t *)(&ch_win);
    ch_win_closed();
}

/* PAGES' calls. */
unsigned ch_page_shown(void) {
    return ch_win != 0;
}

void ch_page_close(void) {
    page_close();
}

void ch_page_open(void) {
    if (ch_win) return;
    ready();
    ch_win_t = U8(UI_TRACK) & 7;
    ch_win_b = U8(BANK) & 15;
    ch_win = FN(WCREATE, int, int, int, int, int, void (*)(void))(PAGE_W, PAGE_H, PAGE_DX, 0, PAGE_CLASS, ch_win_closed);
    if (!ch_win) return;
    FN(LPUSH, const void *)(ch_layer);
    ch_pushed = 1;
    ch_menu = 0;
    select_slot(ch_slot < CH_SLOTS ? ch_slot : 0);
    page_draw();
}

static void up_layer_tick(void);

/* 244: CHORDS owns mode 2 in MIDI mode and on a MULTI audio track (hooks.s ch_on). */
static unsigned ch_side(void) {
    if (U32(MIDI_MODE)) return 1;
    unsigned part = U32(BANK_RAM) + 6322u * (U8(UI_PART) & 3u);
    return U8(part + 0x8eda2u + (U8(UI_TRACK) & 7u)) == 5u;
}

void ch_page_tick(void) {
    up_layer_tick();
    /* the sequencer's tick stopped (ch_ticks still for 3 display ticks): what waits sounds here */
    if (ch_ticks != ch_ticks_seen) { ch_ticks_seen = ch_ticks; ch_tick_idle = 0; }
    else if (ch_tick_idle < 3) ch_tick_idle++;
    else
        for (unsigned i = 0; i < SQ_N; i++)
            if (ch_sq[i].on) { ch_strum_fire(i); break; }
    if (ch_on_left && !--ch_on_left && !ch_on_held) silence();
    if (ch_win && ch_sm && ch_sm_xf != (U32(XFADER) & 127)) page_draw();   /* the title's crossfader LEN */
    /* A chord key still held when the keys leave CHORDS (another trig mode,
     * audio mode): its release goes elsewhere, so its notes end here. */
    if (U32(TRIG_MODE) != 2 || !ch_side())
        ch_chord_release_all();
    if (!ch_win) return;
    if (U32(PAGE) != 0 || !U32(MIDI_MODE) || U32(U32(SETUP) + 8)) { page_close(); return; }
    unsigned t = U8(UI_TRACK) & 7, b = U8(BANK) & 15;
    if (t != ch_win_t || b != ch_win_b) {
        silence();
        ch_win_t = (uint8_t)t;
        ch_win_b = (uint8_t)b;
        select_slot(ch_slot);
        page_draw();
    } else if ((U32(FUNC_HELD) != 0) != ch_func) {
        page_draw();
    }
}

/* An encoder turned. A ROOT, B TYPE: the chord; after a slot that holds
 * one, LEAD (the smoothest voicing from it), else built. C INV, D SPREAD,
 * E OCT: built. F VOIX: the next or previous LEAD answer, from any chord when
 * the slot before holds one. With FUNC held:
 * A-D move voice 1-4 by a semitone (EDIT), E the bass free or the root, F
 * the scale's chord on the next degree (SCALES; 3 or 4 notes as the type). */
static int wrap(int v, int delta, int n) {
    v = (v + delta) % n;
    return v < 0 ? v + n : v;
}

static int clampi(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

/* V0: the notes row. LEVEL on note k moves it a semitone a detent, over the others (no unison),
 * the cursor with it; turned below 0 it goes. YES on a '+' adds the note before it an octave up
 * (else the nearest free note above). The chord becomes EDIT, named again. */
static void edited(ChSlot *c, int old, int now) {
    c->mode = CH_MODE_EDIT;
    ch_answers = ch_answers_all = 0;
    unsigned r, t;
    if (ch_identify(&c->v, &r, &t)) { c->root = (uint8_t)r; c->type = (uint8_t)t; }
    hear_change(&c->v, old, now);
    page_draw();
}

static unsigned has_note(const ChVoicing *v, int x) {
    for (unsigned k = 0; k < v->n; k++) if (v->note[k] == x) return 1;
    return 0;
}

static void note_turn(ChSlot *c, int delta) {
    unsigned i = ch_ncur - 1u;
    if (!ch_ncur || i >= c->v.n) return;
    int x = c->v.note[i], d = delta < 0 ? -1 : 1, was = x;
    for (int m = delta < 0 ? -delta : delta; m--;) {
        x += d;
        while (x >= 0 && x <= 127 && has_note(&c->v, x)) x += d;
    }
    if (x > 127) return;
    ch_toggle(&c->v, c->v.note[i]);             /* out */
    if (x < 0) {                                /* turned past the bottom: gone */
        if (ch_ncur > c->v.n) ch_ncur = (uint8_t)(c->v.n + (c->v.n < CH_VOICES));
        edited(c, was, -1);
        return;
    }
    ch_toggle(&c->v, (unsigned)x);
    for (unsigned k = 0; k < c->v.n; k++) if (c->v.note[k] == x) ch_ncur = (uint8_t)(k + 1);
    edited(c, was, x);
}

static void note_add(ChSlot *c) {
    if (c->v.n >= CH_VOICES) return;
    int x = c->v.n ? c->v.note[c->v.n - 1] + 12 : c->oct * 12 + c->root;
    if (x > 127) x = c->v.n ? c->v.note[c->v.n - 1] + 1 : 60;
    while (x <= 127 && has_note(&c->v, x)) x++;
    if (x > 127) return;
    ch_toggle(&c->v, (unsigned)x);
    for (unsigned k = 0; k < c->v.n; k++) if (c->v.note[k] == x) ch_ncur = (uint8_t)(k + 1);
    edited(c, -1, x);
}

void ch_page_enc(unsigned index, int delta);
void ch_key_lvl(unsigned index, int delta) {
    if (!ch_win || (ch_menu != 2 && ch_menu != 4)) { kl_sync(); return; }
    ch_page_enc(index, delta);
}

void ch_page_enc(unsigned index, int delta) {
    if (!ch_win) { ch_win_closed(); return; }
    ready();
    if (ch_km || ch_sm) return;
    if (ch_menu == 2) {                 /* R3: the cursor on KEY: any encoder moves it a semitone a detent */
        ch_key[ch_win_b] = (int8_t)clampi(ch_key[ch_win_b] + delta, -12, 12);
        if (slot()->v.n) hear(&slot()->v, 0);
        page_draw();
        return;
    }
    ChSlot *c = slot();
    if (ch_menu == 4 && index == 6) { note_turn(c, delta); return; }   /* V0: LEVEL on a note */
    unsigned lead_ok = before() && before()->n;
    if (U32(FUNC_HELD)) {
        if (index == 4) {
            c->flags ^= CH_BASS_ROOT;
            if (c->v.n) apply(c->mode == CH_MODE_LEAD);
            else page_draw();
        } else if (index == 5) {
            unsigned r, t, d = c->degree < 7 ? (unsigned)wrap(c->degree, delta, 7) : 0;
            unsigned four = ch_types[c->type].n == 4;
            if (!ch_diatonic(ch_scale(ch_win_t), d, four, &r, &t)) return;
            c->degree = (uint8_t)d;
            c->root = (uint8_t)r;
            c->type = (uint8_t)t;
            c->lead = 0;
            c->mode = lead_ok ? CH_MODE_LEAD : CH_MODE_BUILT;
            apply(1);
        }
        return;
    }
    switch (index) {
    case 0: c->root = (uint8_t)wrap(c->root, delta, 12); break;
    case 1: c->type = (uint8_t)wrap(c->type, delta, (int)ch_ntypes); break;
    case 2: c->inv = (uint8_t)clampi(c->inv + delta, 0, ch_types[c->type].n - 1); break;
    case 3: c->spread = (uint8_t)clampi(c->spread + delta, 0, CH_SPREADS - 1); break;
    case 4: c->oct = (uint8_t)clampi(c->oct + delta, 1, CH_OCT_MAX - 1); break;
    case 5:
        /* VOIX: whatever made the chord (built, LEAD, edited), the next or
         * previous LEAD answer when the slot before holds one; from built or
         * edited, the smoothest first (an edited chord led as what it is,
         * when ch_identify names it). */
        if (!c->v.n) return;
        if (!lead_ok) {
            FN(NOTIFY, const char *, unsigned)("NO CHORD BEFORE", 0x30);
            return;
        }
        if (c->mode != CH_MODE_LEAD || !ch_answers) {
            unsigned r, t;
            if (c->mode == CH_MODE_EDIT && ch_identify(&c->v, &r, &t)) { c->root = (uint8_t)r; c->type = (uint8_t)t; }
            c->mode = CH_MODE_LEAD;
            c->lead = 0;
        } else {                                /* V0: the lowest four's answers, then every voice's */
            int pos = c->lead < CH_LEAD_MAX ? c->lead : ch_answers + c->lead - CH_LEAD_MAX;
            pos = clampi(pos + delta, 0, ch_answers + ch_answers_all - 1);
            c->lead = (uint8_t)(pos < ch_answers ? pos : CH_LEAD_MAX + pos - ch_answers);
        }
        apply(1);
        return;
    default: return;
    }
    if (index <= 1) {
        c->degree = CH_NONE;
        c->lead = 0;
        c->mode = lead_ok ? CH_MODE_LEAD : CH_MODE_BUILT;
    } else {
        c->mode = CH_MODE_BUILT;
    }
    apply(1);
}

/* A trig key: alone, slot k chosen and heard while held; with FUNC held, the
 * key of the slot's octave (trig 1 = C) in or out of the chord (EDIT). */
void ch_key_down(unsigned code) {
    if (!ch_win) { ch_win_closed(); return; }
    unsigned k = code & 15;
    ready();
    if (U32(FUNC_HELD)) {
        ChSlot *c = slot();
        if (!ch_toggle(&c->v, c->oct * 12u + k)) return;
        c->mode = CH_MODE_EDIT;
        ch_answers = 0;
        unsigned r, t;
        if (ch_identify(&c->v, &r, &t)) { c->root = (uint8_t)r; c->type = (uint8_t)t; }
        hear(&c->v, 0);
        page_draw();
        return;
    }
    for (unsigned i = 0; i < ch_pg_depth; i++) if (ch_pg_stack[i] == k) return;
    ch_pg_stack[ch_pg_depth++] = (uint8_t)k;
    select_slot(k);
    hear(&slot()->v, 1);
    page_draw();
}

/* Let go: the newest key held ends its chord, and the next newest still held
 * is chosen and heard again (as CHORDS' keys, ch_chord_key). */
void ch_key_up(unsigned code) {
    unsigned k = code & 15, i = 0;
    while (i < ch_pg_depth && ch_pg_stack[i] != k) i++;
    if (i == ch_pg_depth) return;
    unsigned top = i == ch_pg_depth - 1u;
    for (; i + 1 < ch_pg_depth; i++) ch_pg_stack[i] = ch_pg_stack[i + 1];
    ch_pg_depth--;
    if (!top || k != ch_slot) return;
    if (ch_pg_depth && ch_win) {
        select_slot(ch_pg_stack[ch_pg_depth - 1]);
        hear(&slot()->v, 1);
        page_draw();
    } else if (ch_on_held) {
        /* T5: the audition's strum still running goes on, then ends */
        uint32_t last = 0;
        for (unsigned i = 0; i < SQ_N; i++)
            if (ch_sq[i].on && ch_sq[i].raw == 1 && ch_sq[i].due - ch_ticks > last) last = ch_sq[i].due - ch_ticks;
        if (!last) { silence(); return; }
        ch_on_held = 0;
        ch_on_left = (uint16_t)(last / 3 + 8);
    }
}

/* An encoder pushed: nothing (a push nudges the knob). */
void ch_page_push(unsigned code, unsigned event) {
    (void)code;
    (void)event;
    if (!ch_win) ch_win_closed();
}

/* ---- CHORDS' box on the main screen (the trig mode's: SLOTS' in audio) ----
 * Its header, where SLOTS shows its page (1-16): the slots holding a chord,
 * n/16. Its picture, under it (x 61..117, y 7..24 from the bottom): the
 * chord the UI track played last -- its name and bass, under them its spread
 * (built), VOIX n (LEAD) or EDIT -- and the sixteen slots, a box each,
 * filled when it holds a chord, the one last played taller. */

static unsigned filled(const ChSlot *bank) {
    unsigned n = 0;
    for (unsigned k = 0; k < CH_SLOTS; k++) n += bank[k].v.n != 0;
    return n;
}

void ch_box_header(void) {
    ready();
    FN(TEXTF, uint32_t, uint32_t, int, int, int, int, const char *, const char *, unsigned)(
        FONT, SCREEN, 0x75, 0x1a, 2, 1, "00/16", "%d/16", filled(ch_bank[U8(BANK) & 15]));
}

void ch_box_picture(void) {
    ready();
    const ChSlot *bank = ch_bank[U8(BANK) & 15];
    unsigned cur = ch_current[U8(UI_TRACK) & 7];
    fill(SCREEN, 61, 7, 117, 24, 0);                /* down to y 7: no sample bar in MIDI mode (ch_box_bar) */
    for (unsigned k = 0; k < CH_SLOTS; k++) {
        int x = 63 + 3 * (int)k;
        if (cur == k + 1) fill(SCREEN, x, 7, x + 1, 11, 1);        /* the one last played: taller */
        else if (bank[k].v.n) fill(SCREEN, x, 8, x + 1, 10, 1);
        else fill(SCREEN, x, 8, x + 1, 8, 1);
    }
    if (!cur || !bank[cur - 1].v.n) return;
    const ChSlot *c = &bank[cur - 1];
    char line[24], name[12];
    chord_label(&c->v, name);
    char *p = put_s(line, name);
    *p++ = ' ';
    p = put_s(p, note_name(c->v.note[0]));          /* the bass */
    *p = 0;
    text(FONT, SCREEN, 62, 19, line);
    /* Under it, how the chord was made: a built one's spread, LEAD's answer
     * (VOIX n, the page's n/m without the count: ch_lead is too slow for
     * the box's refresh), or EDIT. */
    if (c->mode == CH_MODE_BUILT) p = put_s(line, spread_cells[c->spread]);
    else if (c->mode == CH_MODE_LEAD) p = put_u(put_s(line, "VOIX "), c->lead + 1u);
    else p = put_s(line, "EDIT");
    *p = 0;
    text(FONT, SCREEN, 62, 13, line);
}

/* With the page open and FUNC held the trig keys type notes (ch_key_down:
 * key k = the slot's octave's C + k), so the LED pass shows them as a
 * keyboard (hooks.s ch_kbd_pass), the chord's notes green: SCALES draws it
 * (sc_keyboard: the track's scale in the CHROMATIC keys' colours, tonic
 * yellow, scale red). Without SCALES in the remix, or on KEY OFF, CHORDS
 * draws the same colours for C major (stock's CHROMATIC keyboard). */
void ch_kbd_leds(void) {
    ready();
    const ChSlot *c = slot();
    unsigned first = c->oct * 12u, green = 0;
    for (unsigned k = 0; k < CH_SLOTS; k++)
        for (unsigned v = 0; v < c->v.n; v++)
            if (c->v.note[v] == first + k) green |= 1u << k;
    if (ch_keyboard(ch_win_t, first, green)) return;
    for (unsigned k = 0; k < CH_SLOTS; k++) {
        unsigned deg = (first + k) % 12u, in = green >> k & 1;
        unsigned red = !in && (0xab5u >> deg & 1), grn = in || (red && deg == 0);
        FN(SET_LEVEL, unsigned, unsigned)(2 * k, red ? 15 : 0);
        FN(LED_ON, unsigned)(2 * k);
        FN(SET_LEVEL, unsigned, unsigned)(2 * k + 1, grn ? 15 : 0);
        FN(LED_ON, unsigned)(2 * k + 1);
    }
}

/* ---- TRIG + UP in GRID RECORDING: the chord chooser ----
 * While trig keys are held on a MIDI track, a layer of ours takes UP (its
 * press only: everything else goes on to stock's). UP opens a window of MAIN
 * MENU's size, drawn as SCALES' chooser (SYSTEM > PERSONALIZE's recipe): the
 * band, CHORDS at the right with an icon, a rule, five rows -- the bank's
 * slots that hold a chord, their number and name, the bass and a built
 * chord's spread at the right -- and the scroll arrows. UP / DOWN move the cursor and sound the
 * chord (HOLD_TICKS); YES copies it on the steps held when the window opened
 * and closes it; NO closes it. The chord already on the first held step is
 * marked with a ticked box, and the cursor starts there.
 *
 * A chord on a step: NOTE its bass, NOT2-4 64 + the other voices' intervals
 * (64, none, for a voice it lacks); VEL and LEN stay. Written as stock's lock
 * editor writes a lock (0x40050e60): the bank's RAM and its battery-backed
 * copy, the edited flags, 0x40027e00; then the track's records again. */

enum {
    WTITLE    = 0x40057c84u,    /* (window, title, 0): its frame and title band (SCALES') */
    WINSIDE   = 0x400356a8u,    /* (surface): the inside cleared */
    TEXTFIT   = 0x40012f88u,    /* (font, width, text) -> the characters that fit */
    ICON      = 0x400128a8u,    /* (icon, surface, x, y) */
    RULE      = 0x40011910u,    /* (surface, x, y, w, h) */
    ARROW_UP  = 0x400b4315u,    /* PERSONALIZE's scroll arrows */
    ARROW_DOWN = 0x400b4317u,
};
/* SCALES' chooser: MAIN MENU's 118 x 64 at x -1, STEMS's class 5; five rows
 * 7 apart, the first's bar at 34; the bar from 3 to 107; the mark at 77. */
enum { PK_W = 118, PK_H = 64, PK_DX = -1, PK_CLASS = 5, PK_ROWS = 5, PK_PITCH = 7, PK_ROW0 = 34,
       PK_BAR1 = 3, PK_BAR2 = 107, PK_MARK = 77, PK_RIGHT = 102 };

extern const uint8_t ch_up_layer[], ch_pk_layer[], ch_pk_icon[];
DATA uint8_t  ch_up_pushed;     /* ch_up_layer pushed: trigs held */
DATA uint32_t ch_pk_win;
DATA uint8_t  ch_pk_pushed;
DATA uint8_t  ch_pick;          /* the slot last placed + 1, 0 none */
uint8_t  ch_pk_rows[CH_SLOTS], ch_pk_n, ch_pk_sel, ch_pk_top, ch_pk_mark, ch_pk_t, ch_pk_b;
uint16_t ch_pk_held;
uint32_t ch_pk_page;
char ch_band[24];

static volatile uint8_t *step_locks(uint32_t base, unsigned t, unsigned step) {
    return (volatile uint8_t *)(uintptr_t)(base + U8(UI_PATTERN) * 0x8ed8u + 0x48d0u + t * 0x8b0u + 0x30u
                                           + step * 32u);
}

static unsigned chord_lock(const ChVoicing *v, unsigned k) {
    unsigned x = k < v->n ? 64u + v->note[k] - v->note[0] : 64u;
    return x > 127 ? 127 : x;
}

static void lock_step(unsigned t, unsigned step, const ChVoicing *v) {
    volatile uint8_t *ram = step_locks(U32(BANK_RAM), t, step), *cs1 = step_locks(CS1_PATTERNS, t, step);
    ram[0] = cs1[0] = v->note[0];
    for (unsigned k = 1; k < CH_TRIG_VOICES; k++) ram[2 + k] = cs1[2 + k] = (uint8_t)chord_lock(v, k);
}

/* The slot whose chord the step holds + 1, 0 none. */
static unsigned step_chord(unsigned t, unsigned step, const ChSlot *bank) {
    volatile uint8_t *l = step_locks(U32(BANK_RAM), t, step);
    for (unsigned i = 0; i < CH_SLOTS; i++) {
        const ChVoicing *v = &bank[i].v;
        if (!v->n || l[0] != v->note[0]) continue;
        unsigned k = 1;
        while (k < CH_TRIG_VOICES && l[2 + k] == chord_lock(v, k)) k++;
        if (k == CH_TRIG_VOICES) return i + 1;
    }
    return 0;
}

static void pk_scroll(void) {
    if (ch_pk_sel < ch_pk_top) ch_pk_top = ch_pk_sel;
    else if (ch_pk_sel >= ch_pk_top + PK_ROWS) ch_pk_top = (uint8_t)(ch_pk_sel - (PK_ROWS - 1));
}

static void pk_draw(void) {
    if (!ch_pk_win) return;
    uint32_t s = ch_pk_win + 36;
    const ChSlot *bank = ch_bank[ch_pk_b];
    /* The band: the steps the chord goes on. */
    unsigned n = 0;
    for (unsigned k = 0; k < 16; k++) n += ch_pk_held >> k & 1;
    char *p = put_s(ch_band, "CHORD ON ");
    p = put_u(p, n);
    p = put_s(p, n == 1 ? " STEP" : " STEPS");
    *p = 0;
    FN(WTITLE, uint32_t, const char *, int)(ch_pk_win, ch_band, 0);
    FN(WINSIDE, uint32_t)(s);
    int w = (int)U32(s), top = (int)U32(s + 4) - 20;
    text(FONT, s, w - 6 - width(FONT, "CHORDS"), top + 2, "CHORDS");
    FN(ICON, const void *, uint32_t, int, int)(ch_pk_icon, s, 6, top);
    FN(RULE, uint32_t, int, int, int, int)(s, 4, top - 1, w - 6, 1);
    if (ch_pk_top > 0) text(FONT, s, w - 8, PK_ROW0 + 1, (const char *)ARROW_UP);
    if (ch_pk_top + PK_ROWS < ch_pk_n)
        text(FONT, s, w - 8, PK_ROW0 + 1 - (PK_ROWS - 1) * PK_PITCH, (const char *)ARROW_DOWN);
    for (unsigned r = 0; r < PK_ROWS && ch_pk_top + r < ch_pk_n; r++) {
        unsigned row = ch_pk_top + r, i = ch_pk_rows[row];
        int y = PK_ROW0 - (int)r * PK_PITCH;
        const ChSlot *c = &bank[i];
        char name[12], line[24];
        chord_label(&c->v, name);
        p = put_u(line, i + 1);
        *p++ = ' ';
        p = put_s(p, name);
        *p = 0;
        text(FONT, s, 4, y + 1, line);
        if (ch_pk_mark == i + 1) text(FONT, s, PK_MARK - 9, y + 1, "\x16");     /* PERSONALIZE's ticked box */
        p = put_s(line, note_name(c->v.note[0]));                                /* the bass, the spread */
        if (c->mode == CH_MODE_BUILT) {
            *p++ = ' ';
            p = put_s(p, spread_cells[c->spread]);
        }
        *p = 0;
        text(FONT, s, PK_RIGHT - width(FONT, line), y + 1, line);
        if (row == ch_pk_sel) fill(s, PK_BAR1, y, PK_BAR2, y + 6, -1);
    }
    U32(SCRDIRTY) = 1;
}

void ch_pk_closed(void) {
    silence();
    ch_pk_win = 0;
    if (ch_pk_pushed) {
        ch_pk_pushed = 0;
        FN(LPOP, const void *)(ch_pk_layer);
    }
}

void ch_pk_close(void) {
    if (ch_pk_win) FN(WDESTROY, uint32_t *)(&ch_pk_win);
    ch_pk_closed();
}

/* UP with trigs held: the chooser on the bank's chords. */
void ch_trig_up(void) {
    ready();
    unsigned held = U8(HELD) << 8 | U8(HELD + 1);
    if (!held || ch_pk_win || !U32(MIDI_MODE)) return;
    const ChSlot *bank = ch_bank[U8(BANK) & 15];
    ch_pk_n = 0;
    for (unsigned i = 0; i < CH_SLOTS; i++)
        if (bank[i].v.n) ch_pk_rows[ch_pk_n++] = (uint8_t)i;
    if (!ch_pk_n) {
        FN(NOTIFY, const char *, unsigned)("NO CHORD IN THIS BANK", 0x30);
        return;
    }
    ch_pk_t = U8(UI_TRACK) & 7;
    ch_pk_b = U8(BANK) & 15;
    ch_pk_held = (uint16_t)held;
    ch_pk_page = U32(STEP_PAGE);
    unsigned first = 0;
    while (!(held >> first & 1)) first++;
    ch_pk_mark = (uint8_t)(ch_pk_page + first < 64 ? step_chord(ch_pk_t, ch_pk_page + first, bank) : 0);
    unsigned want = ch_pk_mark ? ch_pk_mark : ch_pick;
    ch_pk_sel = 0;
    for (unsigned r = 0; r < ch_pk_n; r++)
        if (ch_pk_rows[r] + 1u == want) ch_pk_sel = (uint8_t)r;
    ch_pk_top = 0;
    pk_scroll();
    ch_pk_win = FN(WCREATE, int, int, int, int, int, void (*)(void))(PK_W, PK_H, PK_DX, 0, PK_CLASS, ch_pk_closed);
    if (!ch_pk_win) return;
    FN(LPUSH, const void *)(ch_pk_layer);
    ch_pk_pushed = 1;
    pk_draw();
}

/* UP and DOWN in the chooser (with their repeats): one row, the chord heard. */
void ch_pk_ud(unsigned key) {
    if (!ch_pk_win) { ch_pk_closed(); return; }
    if (key == 0x33) {
        if (!ch_pk_sel) return;
        ch_pk_sel--;
    } else {
        if (ch_pk_sel + 1u >= ch_pk_n) return;
        ch_pk_sel++;
    }
    pk_scroll();
    sound(&ch_bank[ch_pk_b][ch_pk_rows[ch_pk_sel]].v, 0);
    pk_draw();
}

/* YES: the chord on the steps held when the window opened. */
void ch_pk_yes(void) {
    if (!ch_pk_win) { ch_pk_closed(); return; }
    unsigned i = ch_pk_rows[ch_pk_sel], t = ch_pk_t;
    const ChVoicing *v = &ch_bank[ch_pk_b][i].v;
    for (unsigned k = 0; k < 16; k++)
        if (ch_pk_held >> k & 1 && ch_pk_page + k < 64) {
            lock_step(t, ch_pk_page + k, v);
            const uint8_t *st = strum_of(ch_pk_b, i);
            uint8_t nt[ST_NOTES], due[ST_NOTES];
            cap_step(U8(BANK) & 15, U8(UI_PATTERN) & 15, t, ch_pk_page + k, strum_plan(st, v, nt, due) ? st : 0, v);
        }
    U32(U32(BANK_RAM) + 0x9b332u) = 1;
    U32(EDITED) = 1;
    FN(LOCKS_DONE, void)();
    FN(TRACK_DONE, unsigned)(8 + t);
    ch_pick = (uint8_t)(i + 1);
    ch_current[t] = (uint8_t)(i + 1);
    ch_pk_close();
    FN(PAGE_DRAW, int)(-1);
}

/* Each display tick (ch_page_tick): ch_up_layer pushed while trig keys are
 * held on a MIDI track with no window of ours, popped when they are let go;
 * the chooser closed when the unit leaves MIDI mode or the bank changes. */
static void up_layer_tick(void) {
    if (ch_pk_win && (!U32(MIDI_MODE) || ch_pk_b != (U8(BANK) & 15))) ch_pk_close();
    unsigned want = U32(MIDI_MODE) && (U8(HELD) | U8(HELD + 1)) && !ch_win && !ch_pk_win
                    && !U32(U32(SETUP) + 8);
    if (want && !ch_up_pushed) {
        FN(LPUSH, const void *)(ch_up_layer);
        ch_up_pushed = 1;
    } else if (!want && ch_up_pushed) {
        FN(LPOP, const void *)(ch_up_layer);
        ch_up_pushed = 0;
    }
}

/* ---- R2: CHORDS FILES -- a bank's sixteen slots kept on the card ----
 * FILE on the page's top row, YES: a whole-screen window lists <Set>/AUDIO/CHORDS: its folders
 * (NAME/, YES or RIGHT opens one, LEFT goes back up, 4 deep) and its bank files (<name>.CHORDS).
 * YES on a file asks, YES again replaces the page's bank with the file's sixteen slots (NO keeps
 * them); FUNC + YES saves the page's bank under a name (the stock name editor; on a file's row, its
 * name). NO goes back to the page. A file: OZ CHORDS BANK1 and a newline, then the sixteen slots as
 * chords.work packs them (CH_SLOT_B bytes each); ch_unpack checks every slot, as on a load.
 * The listing borrows the stock browser's scan, its state kept and put back (as MULTI SETS). */
enum {
    DIRSCAN    = 0x4007f598u,   /* (path, table, ext, 0, 0) -> entries, 12 bytes each: name, is a folder */
    NAMEED     = 0x4007e664u,   /* (length, title, name, 1, done(confirmed)): the stock name editor */
    MKDIR_FN   = 0x46c8240au,   /* -> mkdir(path) */
    SET_PATH   = 0x100f8480u,   /* the Set's path */
    SCAN_STATE = 0x460e76acu,
};
enum { SCAN_STATE_LEN = 0x10154, SCAN_MAX = 1024, FW_MAX = 64, FW_NLEN = 32, FW_RLEN = 112, FW_PATH = 200,
       FW_DEPTH = 4, FW_ROWS = 7, FW_TOP = 9, FW_PITCH = 7, FW_FILE1 = 16 + CH_SLOTS * CH_SLOT_B,
       FW_FILE2 = FW_FILE1 + ST_BANK_B, FW_FILE = FW_FILE2 + ST_B,
       FW3_FILE2 = FW_FILE1 + CH_SLOTS * ST3_B, FW3_FILE = FW3_FILE2 + ST3_B,
       FW_OLD_D = CH_SLOTS * (CH_SLOT_B - CH_SLOT4_B) /* BANK1-6: four notes a slot */ };

static const char fw_ext_bank[] = ".CHORDS", fw_ext_one[] = ".CHORD";
/* V0: the window also lists single chords (YES on the page's chord name): <name>.CHORD, OZ CHORD 1
 * and a newline (16 bytes), then the slot as chords.work packs it (CH_SLOT_B) */
static DATA uint8_t fw_one;
static const char fw_magic1[16] = {'O', 'Z', ' ', 'C', 'H', 'O', 'R', 'D', ' ', '1', '\n', 0, 0, 0, 0, 0};
static const char *fw_ext(void) { return fw_one ? fw_ext_one : fw_ext_bank; }
/* BANK7 (V0): as BANK6, eight notes a slot. BANK6 (U0): as BANK5, OCT signed. BANK5 (T3): as BANK4, STRUM in six bytes. BANK4 (S10): as BANK3, LEN in ticks. BANK3 (S9): the slots, their STRUM, then the bank's global STRUM; BANK2 (R6) ended after the slots'
 * STRUM (its strummed slots load OWN); BANK1 (R2) had the slots only, and loads with every slot GLOBAL */
static const char fw_magic[16] = {'O', 'Z', ' ', 'C', 'H', 'O', 'R', 'D', 'S', ' ', 'B', 'A', 'N', 'K', '7', '\n'};
DATA uint32_t ch_fw_win;
DATA uint8_t  ch_fw_pushed;
static uint8_t fw_b, fw_func, fw_ask;
static unsigned fw_n, fw_sel, fw_top;
static const char *fw_note;
/* W0: in .data: read before the window first writes it, and the unit boots .bss nonzero (a junk folder: NO FILES YET) */
static DATA char fw_rel[FW_RLEN + 1];                /* the folder listed, under AUDIO/CHORDS ("" the top) */
static char fw_name[FW_MAX][FW_NLEN + 1];       /* the rows: folders first, then the files (no extension) */
static uint8_t fw_dir[FW_MAX];
static char fw_path[FW_PATH], fw_line[48], fw_ed[FW_NLEN + 1], fw_title[16];
static uint8_t fw_save[SCAN_STATE_LEN], fw_tab[SCAN_MAX * 12];
static uint8_t fw_all[CH_FILE_B], fw_buf[FW_FILE];
extern const uint8_t ch_fw_layer[];

static unsigned slen(const char *t) { unsigned n = 0; while (t[n]) n++; return n; }
static void scpy(char *d, const char *t, unsigned n) { unsigned i = 0; for (; i + 1 < n && t[i]; i++) d[i] = t[i]; d[i] = 0; }
static int seq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int upc(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
static void scat(char *d, const char *t, unsigned n) { unsigned l = slen(d); scpy(d + l, t, n - l); }

/* fw_path = <Set>/AUDIO/CHORDS[/<rel>][/<name>.CHORDS] */
static void fw_at(const char *name) {
    scpy(fw_path, (const char *)SET_PATH, FW_PATH);
    scat(fw_path, "/AUDIO/CHORDS", FW_PATH);
    if (fw_rel[0]) { scat(fw_path, "/", FW_PATH); scat(fw_path, fw_rel, FW_PATH); }
    if (name) { scat(fw_path, "/", FW_PATH); scat(fw_path, name, FW_PATH); scat(fw_path, fw_ext(), FW_PATH); }
}

static unsigned is_bank(const char *t) {
    const char *e = fw_ext();
    unsigned n = slen(t), m = slen(e);
    if (n <= m) return 0;
    for (unsigned i = 0; i < m; i++) if (upc(t[n - m + i]) != e[i]) return 0;
    return 1;
}

/* fw_rel's folders, then its bank files, into the rows; -1 the folder can't be read */
static int fw_scan(void) {
    uint8_t *st = (uint8_t *)SCAN_STATE;
    for (unsigned i = 0; i < SCAN_STATE_LEN; i++) fw_save[i] = st[i];
    fw_at(0);
    int n = (int)FN(DIRSCAN, const char *, void *, const char *, uint32_t, uint32_t)(fw_path, fw_tab, "", 0, 0);
    fw_n = 0;
    for (unsigned pass = 0; pass < 2 && n > 0; pass++)
        for (int i = 0; i < n && i < SCAN_MAX && fw_n < FW_MAX; i++) {
            const uint8_t *rec = fw_tab + i * 12;
            const char *nm = *(const char *const *)rec;
            unsigned d = *(const uint32_t *)(rec + 4) != 0;
            if (!nm || !nm[0] || nm[0] == '.' || d != !pass || slen(nm) > FW_NLEN) continue;
            if (!d && !is_bank(nm)) continue;
            scpy(fw_name[fw_n], nm, FW_NLEN + 1);
            if (!d) fw_name[fw_n][slen(nm) - slen(fw_ext())] = 0;
            fw_dir[fw_n++] = (uint8_t)d;
        }
    for (unsigned i = 0; i < SCAN_STATE_LEN; i++) st[i] = fw_save[i];
    return n < 0 ? -1 : (int)fw_n;
}

/* screen coordinates from the top, as MULTI's window; the surface counts y from the bottom */
static void fw_box(uint32_t s, int x1, int top, int x2, int bottom, int m) { fill(s, x1, 63 - bottom, x2, 63 - top, m); }
static void fw_put(uint32_t s, int x, int top, const char *t) { text(FONT, s, x, 59 - top, t); }
static const char *fw_fit(const char *t, int w) {
    unsigned n = 0;
    while (t[n] && n + 2 < sizeof fw_line) { fw_line[n] = (char)upc(t[n]); n++; }
    fw_line[n] = 0;
    while (n && width(FONT, fw_line) > w) fw_line[--n] = 0;
    return fw_line;
}
static const char *fw_leaf(const char *r) {
    const char *l = r;
    for (; *r; r++) if (*r == '/') l = r + 1;
    return l;
}

static void fw_draw(void) {
    if (!ch_fw_win) return;
    uint32_t s = ch_fw_win + 36;
    FN(CLEAR, uint32_t)(s);
    fw_box(s, 0, 0, 127, 63, 0);
    /* the title band: the folder (CHORDS FILES at the top) and the page's bank */
    char *p;
    if (fw_one) p = put_u(put_s(fw_title, "SLOT "), ch_slot + 1u);
    else { p = put_s(fw_title, "BANK "); *p++ = (char)('A' + fw_b); }
    *p = 0;
    int rw = width(FONT, fw_title);
    fw_put(s, 127 - rw, 1, fw_title);
    fw_put(s, 1, 1, fw_fit(fw_rel[0] ? fw_leaf(fw_rel) : fw_one ? "CHORD FILES" : "CHORDS FILES", 127 - rw - 5));
    fw_box(s, 0, 0, 127, 6, -1);
    if (!fw_n) fw_put(s, 6, FW_TOP, "NO FILES YET");
    for (unsigned r = 0; r < FW_ROWS && fw_top + r < fw_n; r++) {
        unsigned i = fw_top + r;
        int y = FW_TOP + FW_PITCH * (int)r;
        const char *nm = fw_fit(fw_name[i], 108);
        if (fw_dir[i]) { unsigned l = slen(fw_line); fw_line[l] = '/'; fw_line[l + 1] = 0; }
        fw_put(s, 6, y, nm);
        if (i == fw_sel) fw_box(s, 0, y - 1, 121, y + 5, -1);
    }
    if (fw_n > FW_ROWS) {
        int h = FW_PITCH * FW_ROWS, a = FW_TOP - 1 + h * (int)fw_top / (int)fw_n;
        int b = a + (h * FW_ROWS / (int)fw_n > 3 ? h * FW_ROWS / (int)fw_n : 3) - 1;
        fw_box(s, 124, FW_TOP - 1, 124, FW_TOP - 2 + h, 1);
        fw_box(s, 123, a, 125, b, 1);
    }
    if (fw_note) fw_put(s, 1, 58, fw_note);
    else {
        fw_put(s, 1, 58, "YES:LOAD  FUNC+YES:SAVE");
        fw_put(s, 127 - width(FONT, "NO:BACK"), 58, "NO:BACK");
    }
    fw_box(s, 0, 57, 127, 63, -1);
    U32(SCRDIRTY) = 1;
}

static void fw_say(const char *m) { fw_note = m; fw_draw(); }

static void fw_scroll(void) {
    if (fw_sel < fw_top) fw_top = fw_sel;
    else if (fw_sel >= fw_top + FW_ROWS) fw_top = fw_sel - (FW_ROWS - 1);
}

/* the rows again, the cursor on the row named sel (a file when file), else the first */
static void fw_list(const char *sel, unsigned file) {
    if (fw_scan() < 0) fw_n = 0;
    fw_sel = 0;
    fw_top = 0;
    for (unsigned i = 0; sel && i < fw_n; i++) if (fw_dir[i] == !file && seq(fw_name[i], sel)) fw_sel = i;
    fw_ask = 0;
    fw_scroll();
    fw_draw();
}

void ch_fw_closed(void) {
    ch_fw_win = 0;
    if (ch_fw_pushed) {
        ch_fw_pushed = 0;
        FN(LPOP, const void *)(ch_fw_layer);
    }
}

static int fw_create(void) {
    ch_fw_win = FN(WCREATE, int, int, int, int, int, void (*)(void))(PAGE_W, PAGE_H, PAGE_DX, 0, PAGE_CLASS, ch_fw_closed);
    if (!ch_fw_win) return 0;
    FN(LPUSH, const void *)(ch_fw_layer);
    ch_fw_pushed = 1;
    return 1;
}

/* back to the page, the cursor on FILE (on the chord's name, from CHORD FILES) */
static void fw_back(void) {
    if (ch_fw_win) FN(WDESTROY, uint32_t *)(&ch_fw_win);
    ch_fw_closed();
    ch_page_open();
    ch_menu = fw_one ? 5 : 1;
    page_draw();
}

static void fw_open(void) {
    fw_b = ch_win_b;
    fw_note = 0;
    fw_func = 0;
    page_close();
    if (!fw_create()) { ch_page_open(); return; }
    fw_list(0, 0);
}

/* the page's bank into file name in fw_rel; 0 failed */
static int fw_write(const char *name) {
    ch_pack((const ChSlot (*)[CH_SLOTS])ch_bank, fw_all);
    unsigned len = FW_FILE;
    if (fw_one) {
        for (unsigned i = 0; i < 16; i++) fw_buf[i] = (uint8_t)fw_magic1[i];
        copy_bytes(fw_buf + 16, fw_all + (fw_b * CH_SLOTS + ch_slot) * CH_SLOT_B, CH_SLOT_B);
        len = 16 + CH_SLOT_B;
    } else {
    for (unsigned i = 0; i < 16; i++) fw_buf[i] = (uint8_t)fw_magic[i];
    const uint8_t *src = fw_all + fw_b * CH_SLOTS * CH_SLOT_B;
    for (unsigned i = 0; i < CH_SLOTS * CH_SLOT_B; i++) fw_buf[16 + i] = src[i];
    copy_bytes(fw_buf + FW_FILE1, ch_strum[fw_b], ST_BANK_B);
    copy_bytes(fw_buf + FW_FILE2, ch_strum_g[fw_b], ST_B);
    }
    fw_at(name);
    if (ch_file_open(fw_path, "w") < 0) {
        static char dir[FW_PATH];
        scpy(dir, (const char *)SET_PATH, FW_PATH);
        scat(dir, "/AUDIO/CHORDS", FW_PATH);
        (*(int (**)(const char *))MKDIR_FN)(dir);           /* the first file */
        fw_at(name);
        if (ch_file_open(fw_path, "w") < 0) return 0;
    }
    int ok = ch_file_write(fw_buf, len) == 1;
    ch_file_close();
    return ok;
}

/* file name of fw_rel into the page's bank; 0 failed (the bank as it was) */
static int fw_read(const char *name) {
    fw_at(name);
    if (ch_file_open(fw_path, "r") < 0) return 0;
    int ok = ch_file_read(fw_buf, 16) == 1;
    if (fw_one) {                               /* one chord into the page's slot */
        for (unsigned i = 0; ok && i < 16; i++) ok = fw_buf[i] == (uint8_t)fw_magic1[i];
        ok = ok && ch_file_read(fw_buf + 16, CH_SLOT_B) == 1;
        ch_file_close();
        if (!ok) return 0;
        ch_pack((const ChSlot (*)[CH_SLOTS])ch_bank, fw_all);
        copy_bytes(fw_all + (fw_b * CH_SLOTS + ch_slot) * CH_SLOT_B, fw_buf + 16, CH_SLOT_B);
        ch_unpack(fw_all, ch_bank);
        return 1;
    }
    for (unsigned i = 0; ok && i < 14; i++) ok = fw_buf[i] == (uint8_t)fw_magic[i];
    ok = ok && fw_buf[15] == '\n';
    unsigned ver = ok ? fw_buf[14] - '0' : 0;
    unsigned old = ver < 7 ? FW_OLD_D : 0;
    ok = ok && ver >= 1 && ver <= 7
         && ch_file_read(fw_buf + 16, (ver >= 5 ? FW_FILE : ver >= 3 ? FW3_FILE : ver == 2 ? FW3_FILE2 : FW_FILE1) - 16 - old) == 1;
    ch_file_close();
    if (!ok) return 0;
    static ChSlot four[CH_SLOTS];
    if (old) {                                  /* four notes a slot: read, then the rest moved up */
        ch_unpack4(fw_buf + 16, CH_SLOTS, four);
        for (unsigned i = FW_FILE - old; i-- > 16 + CH_SLOTS * CH_SLOT4_B;) fw_buf[i + old] = fw_buf[i];
    }
    for (unsigned i = 0; i < CH_SLOTS; i++) {
        uint8_t *st = ch_strum[fw_b][i];
        if (ver >= 5) copy_bytes(st, fw_buf + FW_FILE1 + i * ST_B, ST_B);
        else if (ver >= 2) strum_from3(st, fw_buf + FW_FILE1 + i * ST3_B);
        else for (unsigned k = 0; k < ST_B; k++) st[k] = 0;
        strum_clean(st);
        if (ver == 2) strum_own_old(st);
        if (ver >= 2 && ver < 4) strum_len_old(st);
        if (ver == 5) strum_oct_old(st);
    }
    if (ver >= 3) {
        uint8_t *g = ch_strum_g[fw_b];
        if (ver >= 5) copy_bytes(g, fw_buf + FW_FILE2, ST_B);
        else strum_from3(g, fw_buf + FW3_FILE2);
        if (ver == 3) strum_len_old(g);
        g[ST_CRV] &= (uint8_t)~ST_OWN;
        strum_clean(g);
        if (ver == 5) strum_oct_old(g);
    }
    if (old) {
        for (unsigned i = 0; i < CH_SLOTS; i++) ch_bank[fw_b][i] = four[i];
        return 1;
    }
    ch_pack((const ChSlot (*)[CH_SLOTS])ch_bank, fw_all);
    uint8_t *dst = fw_all + fw_b * CH_SLOTS * CH_SLOT_B;
    for (unsigned i = 0; i < CH_SLOTS * CH_SLOT_B; i++) dst[i] = fw_buf[16 + i];
    ch_unpack(fw_all, ch_bank);
    return 1;
}

static unsigned fw_depth(void) {
    unsigned d = fw_rel[0] ? 1 : 0;
    for (const char *p = fw_rel; *p; p++) if (*p == '/') d++;
    return d;
}

static void fw_enter(unsigned i) {
    if (fw_depth() >= FW_DEPTH) { fw_say("FOLDERS GO 4 DEEP"); return; }
    if (slen(fw_rel) + 1 + slen(fw_name[i]) > FW_RLEN) { fw_say("PATH TOO LONG"); return; }
    if (fw_rel[0]) scat(fw_rel, "/", FW_RLEN + 1);
    scat(fw_rel, fw_name[i], FW_RLEN + 1);
    fw_note = 0;
    fw_list(0, 0);
}

static void fw_up(void) {
    static char was[FW_NLEN + 1];
    const char *lf = fw_leaf(fw_rel);
    scpy(was, lf, FW_NLEN + 1);
    if (lf == fw_rel) fw_rel[0] = 0; else fw_rel[lf - fw_rel - 1] = 0;
    fw_note = 0;
    fw_list(was, 0);
}

/* the name editor closed the window (class 6 gives way to it): it opens again, on the saved file */
static void fw_named(uint32_t confirmed) {
    static char nm[FW_NLEN + 1];
    const char *say = 0;
    unsigned n = 0;
    for (unsigned i = 0; confirmed && fw_ed[i] && n < 16; i++) {
        char c = fw_ed[i];
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = '_';
        nm[n++] = c;
    }
    while (n && nm[n - 1] == ' ') n--;
    nm[n] = 0;
    if (n) say = fw_write(nm) ? (fw_one ? "CHORD SAVED" : "BANK SAVED") : "CAN'T WRITE THE FILE";
    if (!ch_fw_win && !fw_create()) { ch_page_open(); return; }
    fw_note = 0;
    fw_list(n ? nm : 0, 1);
    if (say) fw_say(say);
}

/* ---- the window's keys (ch_fw_layer) ---- */
void ch_fw_ud(unsigned key) {
    if (!ch_fw_win) { ch_fw_closed(); return; }
    fw_note = 0;
    fw_ask = 0;
    if (key == 0x33) { if (!fw_sel) { fw_draw(); return; } fw_sel--; }
    else { if (fw_sel + 1u >= fw_n) { fw_draw(); return; } fw_sel++; }
    fw_scroll();
    fw_draw();
}

void ch_fw_enc(unsigned index, int delta) {
    (void)index;
    ch_fw_ud(delta < 0 ? 0x33 : 0x20);
}

void ch_fw_right(void) {
    if (!ch_fw_win) { ch_fw_closed(); return; }
    fw_ask = 0;
    if (fw_sel < fw_n && fw_dir[fw_sel]) fw_enter(fw_sel);
}

void ch_fw_left(void) {
    if (!ch_fw_win) { ch_fw_closed(); return; }
    fw_ask = 0;
    if (fw_rel[0]) fw_up();
}

/* X7 (Zach's rule for every window: NO steps back one screen): a folder -> the one above; the
 * top -> the page */
void ch_fw_no(void) {
    if (ch_fw_win && fw_ask) { fw_ask = 0; fw_say("KEPT"); return; }
    if (ch_fw_win && fw_rel[0]) { fw_ask = 0; fw_up(); return; }
    fw_back();
}

void ch_fw_yes(void) {
    if (!ch_fw_win) { ch_fw_closed(); return; }
    unsigned asked = fw_ask;
    fw_ask = 0;
    fw_note = 0;
    if (fw_func) {
        /* save: the stock name editor, on the file's name or the next free CHORDS n */
        if (fw_sel < fw_n && !fw_dir[fw_sel]) scpy(fw_ed, fw_name[fw_sel], 17);
        else
            for (unsigned k = 1; k < 100; k++) {
                *put_u(put_s(fw_ed, fw_one ? "CHORD " : "CHORDS "), k) = 0;
                unsigned j = 0;
                while (j < fw_n && (fw_dir[j] || !seq(fw_name[j], fw_ed))) j++;
                if (j == fw_n) break;
            }
        FN(NAMEED, uint32_t, const char *, char *, uint32_t, void (*)(uint32_t))(16, fw_one ? "CHORD NAME" : "BANK NAME",
                                                                                 fw_ed, 1, fw_named);
        return;
    }
    if (fw_sel >= fw_n) { fw_say(fw_one ? "FUNC+YES SAVES THE CHORD" : "FUNC+YES SAVES THE BANK"); return; }
    if (fw_dir[fw_sel]) { fw_enter(fw_sel); return; }
    if (!asked) { fw_ask = 1; fw_say(fw_one ? "YES: REPLACE THE SLOT  NO: KEEP" : "YES: REPLACE 16 SLOTS  NO: KEEP"); return; }
    if (!fw_read(fw_name[fw_sel])) { fw_say("CAN'T READ THE FILE"); return; }
    fw_back();
    if (fw_one) select_slot(ch_slot);
    FN(NOTIFY, const char *, unsigned)(fw_one ? "CHORD LOADED" : "BANK LOADED", 0x30);
}

void ch_fw_fyes(void) { fw_func = 1; ch_fw_yes(); fw_func = 0; }
void ch_fw_none(void) { if (!ch_fw_win) ch_fw_closed(); }

/* The page's arrows and YES (hooks.s CH_KEYS): UP onto the top row, LEFT / RIGHT along it, DOWN
 * back to the slots; YES on FILE opens CHORDS FILES. */
static void km_open(void);
static void sm_open(void);
void ch_menu_key(unsigned code) {
    if (!ch_win) { ch_win_closed(); return; }
    if (ch_km || ch_sm) return;
    /* V0: the notes row (4) between the slots (0) and the top row. V9: the top row is the chord's
     * name (5), FILE (1), KEY (2), STRUM (3); UP from the notes lands on the name. */
    unsigned n = slot()->v.n, last = n < CH_VOICES ? n + 1 : n;   /* the notes, one '+' */
    static const uint8_t left[6] = {0, 5, 1, 2, 4, 5}, right[6] = {0, 2, 3, 3, 4, 1};
    if (code == 0x33) { if (!ch_menu) { ch_menu = 4; ch_ncur = 1; } else if (ch_menu == 4) ch_menu = 5; }
    else if (code == 0x20) { if (ch_menu == 4) ch_menu = 0; else if (ch_menu) { ch_menu = 4; ch_ncur = 1; } }
    else if (code == 0x34) { if (ch_menu == 4) { if (ch_ncur > 1) ch_ncur--; } else ch_menu = left[ch_menu]; }
    else if (code == 0x21) { if (ch_menu == 4) { if (ch_ncur < last) ch_ncur++; } else ch_menu = right[ch_menu]; }
    else if (code == 0x31) {
        if (ch_menu == 4) {
            if (ch_ncur > n) note_add(slot());
            return;
        }
        if (ch_menu == 5) { fw_one = 1; fw_open(); return; }
        if (ch_menu == 1) { fw_one = 0; fw_open(); return; }
        if (ch_menu == 2) { km_open(); return; }
        if (ch_menu == 3) sm_open();
        return;
    }
    page_draw();
}

/* ---- R3: KEY's menu: the bank's KEY written into the slots, the sequenced trigs, or both ----
 * SLOTS: every chord of the page's bank moved KEY semitones (its notes, and its root and octave
 * with them), then KEY +0. SEQ TRIGS: every step of the page's MIDI track in the pattern edited
 * whose NOTE is locked gets that NOTE moved (NOT2-4 are offsets from it: the chord moves whole);
 * KEY stays. A chord or a step that would leave 0..127 is left as it is, and the toast counts it. */
extern const uint8_t ch_km_layer[];

static void km_shut(void) {
    ch_km = 0;
    if (ch_km_pushed) {
        ch_km_pushed = 0;
        FN(LPOP, const void *)(ch_km_layer);
    }
}

static void km_open(void) {
    if (!ch_key[ch_win_b]) { FN(NOTIFY, const char *, unsigned)("KEY IS +0", 0x30); return; }
    ch_km = 1;
    FN(LPUSH, const void *)(ch_km_layer);
    ch_km_pushed = 1;
    page_draw();
}

/* the bank's chords k semitones; the ones left out (past 0..127, or the octave's range) */
static unsigned commit_slots(unsigned b, int k) {
    unsigned left = 0;
    for (unsigned i = 0; i < CH_SLOTS; i++) {
        ChSlot *c = &ch_bank[b][i];
        if (!c->v.n) continue;
        int rn = (int)c->root + (int)c->oct * 12 + k;
        unsigned ok = rn >= 12 && rn / 12 <= CH_OCT_MAX - 1;
        for (unsigned v = 0; ok && v < c->v.n; v++) ok = (int)c->v.note[v] + k >= 0 && (int)c->v.note[v] + k <= 127;
        if (!ok) { left++; continue; }
        for (unsigned v = 0; v < c->v.n; v++) c->v.note[v] = (uint8_t)((int)c->v.note[v] + k);
        c->root = (uint8_t)(rn % 12);
        c->oct = (uint8_t)(rn / 12);
        c->degree = CH_NONE;
    }
    return left;
}

/* the page's track's locked NOTEs in the pattern edited, k semitones: (moved, left out) */
static void commit_trigs(unsigned t, int k, unsigned *moved, unsigned *left) {
    *moved = *left = 0;
    for (unsigned step = 0; step < 64; step++) {
        volatile uint8_t *ram = step_locks(U32(BANK_RAM), t, step), *cs1 = step_locks(CS1_PATTERNS, t, step);
        if (ram[0] == 0xff) continue;
        int n = (int)ram[0] + k;
        if (n < 0 || n > 127) { (*left)++; continue; }
        ram[0] = cs1[0] = (uint8_t)n;
        (*moved)++;
        /* V0: the step's record in CHORDS (its strum, its notes 5-8) moves with it */
        for (unsigned i = 0; i < CAP_N; i++) {
            uint8_t *c = ch_cap[i];
            if (c[CAP_BANK] != (U8(BANK) & 15) || c[CAP_PAT] != (U8(UI_PATTERN) & 15) || c[CAP_TRK] != t
                || c[CAP_STEP] != step) continue;
            c[CAP_NOTES] = (uint8_t)n;
            for (unsigned x = 0; x < 4; x++) {
                int m = c[CAP_X + x] <= 127 ? c[CAP_X + x] + k : -1;
                c[CAP_X + x] = m >= 0 && m <= 127 ? (uint8_t)m : 0xff;
            }
        }
    }
    if (!*moved) return;
    U32(U32(BANK_RAM) + 0x9b332u) = 1;          /* as the chooser's placement (ch_pk_yes) */
    U32(EDITED) = 1;
    FN(LOCKS_DONE, void)();
    FN(TRACK_DONE, unsigned)(8 + t);
}

static char km_msg[32];

void ch_km_ud(unsigned key) {
    if (!ch_win || !ch_km) { km_shut(); return; }
    if (key == 0x33) { if (ch_km > 1) ch_km--; }
    else if (ch_km < 3) ch_km++;
    page_draw();
}

void ch_km_enc(unsigned index, int delta) {
    (void)index;
    ch_km_ud(delta < 0 ? 0x33 : 0x20);
}

void ch_km_no(void) {
    km_shut();
    if (ch_win) page_draw();
}

void ch_km_yes(void) {
    if (!ch_win || !ch_km) { km_shut(); return; }
    unsigned row = ch_km, b = ch_win_b, sl = 0, moved = 0, tl = 0;
    int k = ch_key[b];
    km_shut();
    if (row != 2) sl = commit_slots(b, k);
    if (row != 1) commit_trigs(ch_win_t, k, &moved, &tl);
    if (row != 2) ch_key[b] = 0;
    char *p = km_msg;
    if (row != 2) p = put_s(p, sl ? "SLOTS, " : "SLOTS MOVED");
    if (row != 2 && sl) { p = put_u(p, sl); p = put_s(p, " LEFT"); }
    if (row == 3) p = put_s(p, ", ");
    if (row != 1) { p = put_u(p, moved); p = put_s(p, " TRIGS"); if (row == 2) p = put_s(p, " MOVED");
                  if (tl) { p = put_s(p, ", "); p = put_u(p, tl); p = put_s(p, " LEFT"); } }
    *p = 0;
    select_slot(ch_slot);
    page_draw();
    FN(NOTIFY, const char *, unsigned)(km_msg, 0x40);
}

void ch_km_none(void) { if (!ch_km) km_shut(); }

/* ---- R6: STRUM's panel: ALL (every slot's strum on or off), then the slot's MODE, LEN and CRV ----
 * UP / DOWN pick a row, an encoder (LEVEL too) or LEFT / RIGHT changes it (LEN one a step), YES or NO shuts it. */
extern const uint8_t ch_sm_layer[];

static void sm_shut(void) {
    ch_sm = 0;
    if (ch_sm_pushed) {
        ch_sm_pushed = 0;
        FN(LPOP, const void *)(ch_sm_layer);
    }
}

static void sm_open(void) {
    ch_sm = 3;                                  /* the cursor on MODE */
    FN(LPUSH, const void *)(ch_sm_layer);
    ch_sm_pushed = 1;
    page_draw();
}

void ch_sm_ud(unsigned key) {
    if (!ch_win || !ch_sm) { sm_shut(); return; }
    if (key == 0x33) { if (ch_sm > 1) ch_sm--; }
    else if (ch_sm < SM_ROWS) ch_sm++;
    page_draw();
}

void ch_sm_enc(unsigned index, int delta) {
    (void)index;
    if (!ch_win || !ch_sm) { sm_shut(); return; }
    uint8_t *own = ch_strum[ch_win_b][ch_slot];
    uint8_t *st = own[ST_CRV] & ST_OWN ? own : ch_strum_g[ch_win_b];
    if (ch_sm == 1) ch_strum_all = delta > 0;
    else if (ch_sm == 2) {
        /* OWN starts from the global, so the slot sounds the same until it is changed */
        if (delta > 0 && !(own[ST_CRV] & ST_OWN)) {
            copy_bytes(own, ch_strum_g[ch_win_b], ST_B);
            own[ST_CRV] |= ST_OWN;
        } else if (delta < 0) own[ST_CRV] &= (uint8_t)~ST_OWN;
    }
    else if (ch_sm == 3) st[ST_MODE] = (uint8_t)wrap(st[ST_MODE], delta, ST_MODES);
    else if (ch_sm == 4) st[ST_LEN] = (uint8_t)clampi(st[ST_LEN] + delta, 0, 127);
    else if (ch_sm == 5) st[ST_LENB] = (uint8_t)clampi(st[ST_LENB] + delta, 0, 127);
    else if (ch_sm == 6)
        st[ST_CRV] = (uint8_t)((st[ST_CRV] & ST_OWN) | wrap(st[ST_CRV] & ~ST_OWN, delta, ST_CRVS));
    else if (ch_sm == 7) st[ST_OCT] = (uint8_t)clampi((int8_t)st[ST_OCT] + delta, -ST_OCT_MAX, ST_OCT_MAX);
    else return;
    page_draw();
}

/* LEFT / RIGHT in the panel: the row's value one step down / up, as an encoder */
void ch_sm_lr(unsigned key) { ch_sm_enc(0, key == 0x34 ? -1 : 1); }

void ch_sm_close(void) {
    sm_shut();
    if (ch_win) page_draw();
}

void ch_sm_none(void) { if (!ch_sm) sm_shut(); }

/* X7 (Zach's rule for every window): SRC AMP LFO FX1 FX2 (0x22-0x26) in a CHORDS window (FILES,
 * KEY's menu, STRUM's panel, the chooser) close it and the page, and open their page (stock's page
 * key, as MULTI's mf_k_page). */
#define PAGE_KEY 0x4005578cu
void ch_any_page(unsigned key) {
    km_shut();
    sm_shut();
    if (ch_fw_win) FN(WDESTROY, uint32_t *)(&ch_fw_win);
    ch_fw_closed();
    ch_pk_close();
    page_close();
    FN(PAGE_KEY, unsigned, unsigned)(key, 1);
}

/* FUNC + YES on the page (hooks.s CH_FMAP): with the cursor on STRUM, ALL on or off. */
void ch_menu_fyes(void) {
    if (!ch_win) { ch_win_closed(); return; }
    if (ch_km || ch_sm || ch_menu != 3) return;
    ch_strum_all = !ch_strum_all;
    page_draw();
}
