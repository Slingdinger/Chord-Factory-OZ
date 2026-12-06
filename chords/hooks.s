| CHORDS FACTORY -- the hand-written part of the unit: SCALES' scale and
| STORE's channel lookups, STORE's file calls, the atelier's input layer and
| the file buffers. generate.py appends this to the compiled chords.c +
| adapter.c. The page itself is opened, closed and ticked by PAGES
| (ch_page_shown / _open / _close / _tick, adapter.c).
        .text
        .include "remix.inc"            | HAVE_SCALES, CH_CLIENT (STORE's client id)
        .globl  ch_scale, ch_channel, ch_layer, ch_keyboard
        .globl  ch_file_path, ch_file_open, ch_file_read, ch_file_write, ch_file_close
        .globl  ch_file_crc, ch_file_refuse, ch_st_answer, ch_path, ch_path2, ch_fbuf, ch_fsaved

| int32_t ch_scale(unsigned t): SCALES' scale of MIDI track t as
| mask << 4 | tonic, or -1 (KEY OFF, or no SCALES in the remix). TURING's tm_scale.
ch_scale:
        .if     HAVE_SCALES
        move.l  4(%sp),%d0
        jsr     sc_track                | d0 = ID << 4 | tonic, -1 for KEY OFF
        tst.l   %d0
        bmi.s   9f
        move.l  %d0,-(%sp)
        lsr.l   #4,%d0
        jsr     sc_mask                 | d0 = the ID's mask, 0 for no such ID
        move.l  (%sp)+,%d1
        tst.l   %d0
        beq.s   8f
        lsl.l   #4,%d0
        andi.l  #15,%d1
        or.l    %d1,%d0
9:      rts
8:      moveq   #-1,%d0
        rts
        .else
        moveq   #-1,%d0
        rts
        .endif

| int32_t ch_keyboard(unsigned t, unsigned first, unsigned green): SCALES'
| sc_keyboard, the trig keys as a keyboard in the scale's colours with the
| green-masked keys green; 0 when nothing was drawn (KEY OFF, or no SCALES
| in the remix: adapter.c draws its own).
ch_keyboard:
        .if     HAVE_SCALES
        jmp     sc_keyboard
        .else
        moveq   #0,%d0
        rts
        .endif

| int32_t ch_channel(unsigned t): byte 0 of MIDI track t's SETUP (CHAN: 0
| off, else channel + 1) in the Part the pages edit, through STORE's Part
| service (it preserves every register but d0); -1 when STORE has none.
ch_channel:
        move.l  %d2,-(%sp)
        jsr     store_part_ui_context   | d0 = bank * 4 + Part, or -1
        tst.l   %d0
        bmi.s   1f
        move.l  %d0,%d1
        move.l  8(%sp),%d0              | the track
        moveq   #0,%d2                  | SETUP byte 0, CHAN
        jsr     store_part_midi_read
1:      move.l  (%sp)+,%d2
        rts

| ---- STORE's file calls in the C convention (modules/store/store.s: a0, a1,
| d0 in, d0 out, a2 = the context; each clobbers d0, d1, a0, a1), as TURING's.
ch_file_path:                           | (format, out)
        movea.l 4(%sp),%a0
        movea.l 8(%sp),%a1
        moveq   #0,%d0
        jmp     store_path
ch_file_open:                           | (path, mode) -> d0 < 0 failed
        move.l  %a2,-(%sp)
        movea.l 8(%sp),%a0
        movea.l 12(%sp),%a1
        lea     ch_ctx,%a2
        jsr     store_fopen
        movea.l (%sp)+,%a2
        rts
ch_file_read:                           | (buffer, length) -> 1 done
        move.l  %a2,-(%sp)
        movea.l 8(%sp),%a0
        move.l  12(%sp),%d0
        lea     ch_ctx,%a2
        jsr     store_fread
        movea.l (%sp)+,%a2
        rts
ch_file_write:
        move.l  %a2,-(%sp)
        movea.l 8(%sp),%a0
        move.l  12(%sp),%d0
        lea     ch_ctx,%a2
        jsr     store_fwrite
        movea.l (%sp)+,%a2
        rts
ch_file_close:
        move.l  %a2,-(%sp)
        lea     ch_ctx,%a2
        jsr     store_fclose
        movea.l (%sp)+,%a2
        rts
ch_file_crc:                            | (data, length) -> the CRC-32
        movea.l 4(%sp),%a0
        move.l  8(%sp),%d0
        moveq   #0,%d1
        jmp     store_crc32
ch_file_refuse:
        moveq   #CH_CLIENT,%d0
        moveq   #0,%d1
        jmp     store_refuse
ch_st_answer:                           | d0 = IGNORE / OVERWRITE / BACKUP
        move.l  %d0,-(%sp)
        jsr     ch_answer
        addq.l  #4,%sp
        rts

| ---- CHORDS, a trig mode of the MIDI tracks (FUNC + DOWN's list) ----------
|
| The MIDI list is TRACKS, CHROMATIC, CHORDS, QUICK MUTE: modes 0, 1, 2, 4
| (stock's is 0, 1, 4; mode 2 is SLOTS, which MIDI never had). Stock places
| the list's cursor at min(mode, rows - 1) (0x4007edb0), so CHORDS goes in
| row 2 and QUICK MUTE stays the last. In MIDI mode, mode 2's keys and LEDs
| are CHORDS'; in audio mode they stay SLOTS', except on a MULTI track (244):
| there mode 2 is CHORDS too, the chords of the MIDI track with its number
| (T1 plays M1's), sounding through MIDI ROUTING, and the list is the MIDI
| one, four rows (R1: the list's MIDI-mode tests jsr ch_on).
        .globl  ch_on
| ch_on: Z clear (bne) when CHORDS owns mode 2 -- MIDI mode, or audio mode on
| a MULTI track (machine 5). Keeps every register.
ch_on:
        lea     -8(%sp),%sp
        movem.l %d0/%a0,(%sp)
        moveq   #1,%d0
        tst.l   0x80000012
        bne.s   9f
        movea.l 0x46c82456,%a0
        moveq   #0,%d0
        move.b  0x100b14cf,%d0
        andi.l  #3,%d0
        mulu.w  #6322,%d0
        adda.l  %d0,%a0
        moveq   #0,%d0
        move.b  0x100b14cc,%d0
        andi.l  #7,%d0
        adda.l  %d0,%a0
        adda.l  #0x8eda2,%a0
        moveq   #5,%d0
        cmp.b   (%a0),%d0
        seq     %d0
        andi.l  #1,%d0
9:      tst.l   %d0
        movem.l (%sp),%d0/%a0
        lea     8(%sp),%sp
        rts

        .globl  ch_midimodes, ch_labels, ch_lbl_list, ch_lbl_bar, ch_mode_key, ch_mode_led
        .balign 4
ch_midimodes:
        .long   0, 1, 2, 4
| Stock's names (0x400beb72) with mode 2 CHORDS, read where ch_on says so.
ch_labels:
        .long   0x400b5f4b, 0x400b5366, ch_chords_name, 0x400b6cb9, 0x400b5376, 0x400b5381
ch_chords_name:
        .asciz  "CHORDS"
        .balign 2

| 0x400359fa, the list's drawer: `move.l #0x400beb72,%d6`, the names.
ch_lbl_list:
        move.l  #0x400beb72,%d6
        jsr     ch_on                   | MIDI mode, or a MULTI audio track (244)
        beq.s   1f
        move.l  #ch_labels,%d6
1:      jmp     0x40035a00

| 0x40036046, the mode's name drawn on the screen: `lea 0x400beb72,%a0`.
ch_lbl_bar:
        lea     0x400beb72,%a0
        jsr     ch_on
        beq.s   1f
        lea     ch_labels,%a0
1:      jmp     0x4003604c

| 0x40050294, the trig key handler's mode 2 (its jump table at 0x4005020a;
| a0 = the key, d2 = 1 pressed, 0 let go): in MIDI mode the key's chord, then stock's tail (the LEDs
| asked again); in audio mode SLOTS, as displaced.
ch_mode_key:
        jsr     ch_on
        beq.s   1f
        move.l  %d2,-(%sp)
        move.l  %a0,-(%sp)
        jsr     ch_chord_key
        addq.l  #8,%sp
        jmp     0x400502d4
1:      move.l  %d2,-(%sp)
        move.l  0x460d16f8,%d0
        jmp     0x4005029c

| 0x400441f6, the trig LED pass's mode 2: in MIDI mode the slots' LEDs, then
| where stock's SLOTS branch goes when it is done (0x400444f8).
ch_mode_led:
        jsr     ch_on
        beq.s   1f
        jsr     ch_leds
        jmp     0x400444f8
1:      mvz.b   0x100b14cc,%d0
        jmp     0x400441fc

| 0x40035f92, the trig mode box's header for mode 2 (SLOTS' page, 1-16): in
| MIDI mode CHORDS' count, n/16, then stock's end of the header.
        .globl  ch_box_head, ch_box_pic, ch_box_bar, ch_kbd_pass

| 0x40044006, the trig LED pass's trig mode test: with CHORDS' page open and
| FUNC held (the trig keys type notes), its keyboard (ch_kbd_leds), then the
| pass's common end, as the mode 2 branch (ch_mode_led); else stock's test.
ch_kbd_pass:
        tst.l   ch_win
        beq.s   1f
        tst.l   0x46c7dd26
        beq.s   1f
        jsr     ch_kbd_leds
        jmp     0x400444f8
1:      move.l  0x460d16f0,%d0
        jmp     0x4004400c
ch_box_head:
        jsr     ch_on
        beq.s   1f
        jsr     ch_box_header
        jmp     0x4003601a
1:      move.l  0x460d16f8,%d0
        jmp     0x40035f98

| 0x40044b74, the box's picture for mode 2 (SLOTS' cells): in MIDI mode
| CHORDS' (ch_box_picture), then the picture's common end.
ch_box_pic:
        jsr     ch_on
        beq.s   1f
        jsr     ch_box_picture
        jmp     0x400453e2
1:      pea     0xa
        pea     0x3d
        jmp     0x40044b7c

| 0x40045502, the box's sample bar for modes 2 / 3 (SLOTS, SLICES: the play
| position of the audio track's sample, x 61..117, y 8..9): in MIDI mode
| CHORDS has no sample, so none (on to the refresh's common end).
ch_box_bar:
        jsr     ch_on
        beq.s   1f
        jmp     0x400455f2
1:      pea     0x1
        pea     0x9
        jmp     0x4004550a

| TRIG + UP (adapter.c, ch_trig_up): ch_up_layer, pushed while trig keys are
| held on a MIDI track, takes UP's press; the chooser's window then pushes
| ch_pk_layer: UP / DOWN (with stock's repeat, as SCALES'), YES, NO. Key
| records as SCALES' (code, 0, press, 0, repeat, 0, 0, delay, rate).
        .globl  ch_up_layer, ch_pk_layer, ch_pk_icon
        .balign 4
ch_up_layer:
        .long   0, ch_up_keys, ch_no_encs, 0, 0, -1, -1
ch_up_keys:
        .byte   0x33, 0
        .long   ch_trig_up, 0, 0, 0, 0
        .word   0, 0
        .byte   0xff, 0
        .long   0, 0, 0, 0, 0
        .word   0, 0
ch_pk_layer:
        .long   0, ch_pk_keys, ch_no_encs, 0, 0, -1, -1
ch_pk_keys:
        .byte   0x33, 0                 | UP
        .long   ch_pk_ud, 0, ch_pk_ud, 0, 0
        .word   15, 5
        .byte   0x20, 0                 | DOWN
        .long   ch_pk_ud, 0, ch_pk_ud, 0, 0
        .word   15, 5
        .byte   0x31, 0                 | YES
        .long   ch_pk_yes, 0, 0, 0, 0
        .word   0, 0
        .byte   0x32, 0                 | NO
        .long   ch_pk_close, 0, 0, 0, 0
        .word   0, 0
| X7: SRC AMP LFO FX1 FX2 close it and open their page (adapter.c ch_any_page)
        .irp    k, 0x22, 0x23, 0x24, 0x25, 0x26
        .byte   \k, 0
        .long   ch_any_page, 0, 0, 0, 0
        .word   0, 0
        .endr
        .byte   0xff, 0
        .long   0, 0, 0, 0, 0
        .word   0, 0
ch_no_encs:
        .byte   0xff, 0
        .long   0, 0, 0, 0, 0
        .balign 4
| The title's icon: SCALES' keyboard (a stock icon record: 19 x 9, a long a
| column, the column in its top bits; the second plane all set, as stock's)
| with three of its white keys marked, a chord.
ch_pk_icon:
        .long   0x13, 0x09, 0x01, ch_pk_icon_p0, ch_pk_icon_p1
ch_pk_icon_p0:
        .long   0xff800000, 0x86800000, 0xfc800000, 0xff800000, 0xfc800000
        .long   0xfc800000, 0xff800000, 0xfc800000, 0x80800000, 0xff800000
        .long   0x86800000, 0xfc800000, 0xff800000, 0xfc800000, 0xfc800000
        .long   0xff800000, 0xfc800000, 0x86800000, 0xff800000
ch_pk_icon_p1:
        .rept   19
        .long   0xff800000
        .endr

| The trig keys: one stub per key for its press and its release, each passing
| its own code, so nothing hangs on the arguments stock's dispatcher passes.
        .irp    k, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
ch_kd_\k:
        pea     \k
        jsr     ch_key_down
        addq.l  #4,%sp
        rts
ch_ku_\k:
        pea     \k
        jsr     ch_key_up
        addq.l  #4,%sp
        rts
        .endr

| The atelier's input layer, as the stock ones: {0, keys, encoders, 0, 0, -1,
| -1}. Key records, 26 B: {code, 0, press, release, repeat, aux, 0, delay,
| rate}; encoder records, 22 B: {index, 0, handler, 16 B}. The sixteen trig
| keys choose a slot (FUNC: the keyboard), so the sequencer's trigs are not
| edited under the page; the six pushes are swallowed; LEVEL passes.
        .balign 4
ch_layer:
        .long   0, CH_KEYS, CH_ENCS, 0, 0, -1, -1
CH_KEYS:
        .irp    k, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15
        .byte   \k, 0
        .long   ch_kd_\k, ch_ku_\k, 0, 0, 0
        .word   0, 0
        .endr
        .irp    k, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d
        .byte   \k, 0
        .long   ch_page_push, 0, 0, 0, 0
        .word   0, 0
        .endr
| R2: UP, DOWN, LEFT, RIGHT and YES move along the page's top row and pick (ch_menu_key).
        .irp    k, 0x33, 0x20, 0x34, 0x21, 0x31
        .byte   \k, 0
        .long   ch_menu_key, 0, 0, 0, 0
        .word   0, 0
        .endr
| R6: FUNC keeps stock's press and release; its sub-map (FUNC held) has YES: STRUM's ALL.
        .byte   0x2d, 0
        .long   -1, -1, -1, CH_FMAP, 0
        .word   0, 0
        .byte   0xff, 0
        .space  24
        .balign 4
CH_FMAP:
        .long   0, CH_FKEYS, 0, 0, 0
CH_FKEYS:
        .byte   0x31, 0
        .long   ch_menu_fyes, 0, 0, 0, 0
        .word   0, 0
        .byte   0xff, 0
        .space  24
CH_ENCS:
        .irp    k, 0, 1, 2, 3, 4, 5
        .byte   \k, 0
        .long   ch_page_enc, 0, 0, 0, 0
        .endr
        .byte   0xff, 0
        .long   0, 0, 0, 0, 0

| R2: CHORDS FILES' layer (adapter.c ch_fw_*). UP / DOWN with stock's repeat, YES, NO, LEFT,
| RIGHT; the encoders scroll, their pushes are swallowed; FUNC keeps stock's press and release,
| its sub-map (FUNC held) has YES only: save.
        .globl  ch_fw_layer
        .balign 4
ch_fw_layer:
        .long   0, FW_KEYS, FW_ENCS, 0, 0, -1, -1
FW_KEYS:
        .irp    k, 0x33, 0x20
        .byte   \k, 0
        .long   ch_fw_ud, 0, ch_fw_ud, 0, 0
        .word   15, 5
        .endr
        .byte   0x2d, 0
        .long   -1, -1, -1, FW_FMAP, 0
        .word   0, 0
        .byte   0x31, 0
        .long   ch_fw_yes, 0, 0, 0, 0
        .word   0, 0
        .byte   0x32, 0
        .long   ch_fw_no, 0, 0, 0, 0
        .word   0, 0
        .irp    k, 0x22, 0x23, 0x24, 0x25, 0x26
        .byte   \k, 0
        .long   ch_any_page, 0, 0, 0, 0
        .word   0, 0
        .endr
        .byte   0x34, 0
        .long   ch_fw_left, 0, 0, 0, 0
        .word   0, 0
        .byte   0x21, 0
        .long   ch_fw_right, 0, 0, 0, 0
        .word   0, 0
        .irp    k, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d
        .byte   \k, 0
        .long   ch_fw_none, 0, 0, 0, 0
        .word   0, 0
        .endr
        .byte   0xff, 0
        .space  24
        .balign 4
FW_FMAP:
        .long   0, FW_FKEYS, 0, 0, 0
FW_FKEYS:
        .byte   0x31, 0
        .long   ch_fw_fyes, 0, 0, 0, 0
        .word   0, 0
        .byte   0xff, 0
        .space  24
FW_ENCS:
        .irp    k, 0, 1, 2, 3, 4, 5
        .byte   \k, 0
        .long   ch_fw_enc, 0, 0, 0, 0
        .endr
        .byte   0xff, 0
        .long   0, 0, 0, 0, 0

| R3: KEY's menu over the page (adapter.c ch_km_*): UP / DOWN (stock's repeat) and the encoders
| move, YES commits, NO shuts it; the encoders' pushes are swallowed. The trig keys reach the page.
        .globl  ch_km_layer
        .balign 4
ch_km_layer:
        .long   0, KM_KEYS, KM_ENCS, 0, 0, -1, -1
KM_KEYS:
        .irp    k, 0x33, 0x20
        .byte   \k, 0
        .long   ch_km_ud, 0, ch_km_ud, 0, 0
        .word   15, 5
        .endr
        .byte   0x31, 0
        .long   ch_km_yes, 0, 0, 0, 0
        .word   0, 0
        .byte   0x32, 0
        .long   ch_km_no, 0, 0, 0, 0
        .word   0, 0
        .irp    k, 0x22, 0x23, 0x24, 0x25, 0x26
        .byte   \k, 0
        .long   ch_any_page, 0, 0, 0, 0
        .word   0, 0
        .endr
        .irp    k, 0x34, 0x21, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d
        .byte   \k, 0
        .long   ch_km_none, 0, 0, 0, 0
        .word   0, 0
        .endr
        .byte   0xff, 0
        .space  24
KM_ENCS:
        .irp    k, 0, 1, 2, 3, 4, 5
        .byte   \k, 0
        .long   ch_km_enc, 0, 0, 0, 0
        .endr
        .byte   0xff, 0
        .long   0, 0, 0, 0, 0

| S10: LEVEL on the page while the cursor is on KEY (adapter.c kl_sync pushes it only then): KEY a
| semitone a detent. No keys: they reach the page's layer below.
        .globl  ch_kl_layer
        .balign 4
ch_kl_layer:
        .long   0, KL_KEYS, KL_ENCS, 0, 0, -1, -1
KL_KEYS:
        .byte   0xff, 0
        .space  24
KL_ENCS:
        .byte   6, 0
        .long   ch_key_lvl, 0, 0, 0, 0
        .byte   0xff, 0
        .long   0, 0, 0, 0, 0

| R6: STRUM's panel over the page (adapter.c ch_sm_*): UP / DOWN (stock's repeat) pick a row, the
| encoders (LEVEL too) and LEFT / RIGHT change it, YES and NO shut it; the encoders' pushes are swallowed. The trig keys reach
| the page (a slot chosen, the panel shows its strum).
        .globl  ch_sm_layer
        .balign 4
ch_sm_layer:
        .long   0, SM_KEYS, SM_ENCS, 0, 0, -1, -1
SM_KEYS:
        .irp    k, 0x33, 0x20
        .byte   \k, 0
        .long   ch_sm_ud, 0, ch_sm_ud, 0, 0
        .word   15, 5
        .endr
        .irp    k, 0x31, 0x32
        .byte   \k, 0
        .long   ch_sm_close, 0, 0, 0, 0
        .word   0, 0
        .endr
        .irp    k, 0x22, 0x23, 0x24, 0x25, 0x26
        .byte   \k, 0
        .long   ch_any_page, 0, 0, 0, 0
        .word   0, 0
        .endr
        .irp    k, 0x34, 0x21
        .byte   \k, 0
        .long   ch_sm_lr, 0, ch_sm_lr, 0, 0
        .word   15, 5
        .endr
        .irp    k, 0x38, 0x39, 0x3a, 0x3b, 0x3c, 0x3d
        .byte   \k, 0
        .long   ch_sm_none, 0, 0, 0, 0
        .word   0, 0
        .endr
        .byte   0xff, 0
        .space  24
SM_ENCS:
        .irp    k, 0, 1, 2, 3, 4, 5, 6
        .byte   \k, 0
        .long   ch_sm_enc, 0, 0, 0, 0
        .endr
        .byte   0xff, 0
        .long   0, 0, 0, 0, 0

| R6: the sequencer's tick, after its step notes (0x400a1eda, `move.l #4200,%d0`): STRUM's count
| and the notes due posted (adapter.c ch_seq_tick). An interrupt: every register kept.
        .globl  ch_seq_hook
ch_seq_hook:
        lea     -60(%sp),%sp
        movem.l %d0-%d7/%a0-%a6,(%sp)
        jsr     ch_seq_tick
        movem.l (%sp),%d0-%d7/%a0-%a6
        lea     60(%sp),%sp
        move.l  #4200,%d0
        rts

| V2: EVENTS' edit.copy_pre callback (registered in modules/events/manifest.py): d0 dst, d1 src, d2
| the length of the memcpy about to run. A C call: d0, d1, a0, a1 are the callee's (EVENTS restores
| its frame after). (edit.steps, the trig copy and paste, can't be had beside PLOCKS P2, which
| detours those routines itself.)
        .globl  ch_edw_copy_pre
ch_edw_copy_pre:
        move.l  %d2,-(%sp)
        move.l  %d1,-(%sp)
        move.l  %d0,-(%sp)
        jsr     ch_ed_copy_pre
        lea     12(%sp),%sp
        rts

| U8: no trig mode box on the main screen while CHORDS is the mode (the page and the trig LEDs
| show it). ch_box_gate at 0x40045826 (the box's draw: `tst.l 0x460d16f0`, `beq` after): Z set
| when no box. ch_box_mode at 0x40044932 (its picture's refresh: `move.l 0x460d16f0,%d0`, `beq`
| after): d0 the mode, 0 for CHORDS, Z as d0. Every other register kept.
        .globl  ch_box_gate, ch_box_mode, ch_box_d1
ch_box_gate:
        lea     -4(%sp),%sp
        movem.l %d0,(%sp)
        bsr.s   ch_box_mode
        movem.l (%sp),%d0               | movem keeps the flags
        lea     4(%sp),%sp              | lea too
        rts
ch_box_d1:
        lea     -4(%sp),%sp
        movem.l %d0,(%sp)
        bsr.s   ch_box_mode
        move.l  %d0,%d1                 | Z as d1
        movem.l (%sp),%d0
        lea     4(%sp),%sp
        rts
ch_box_mode:
        move.l  0x460d16f0,%d0
        beq.s   9f
        moveq   #2,%d0
        cmp.l   0x460d16f0,%d0
        bne.s   8f
        jsr     ch_on
        beq.s   8f
        moveq   #0,%d0                  | CHORDS: as no mode
        rts
8:      move.l  0x460d16f0,%d0
9:      rts

| T5: the sequencer's tick, its trig mask stored (0x400a1df8, `move.l %d0,0x46c78d6c`), just before
| stock sends the step notes (0x4009f794): STRUM's recorded steps (adapter.c ch_seq_trigs). The
| store is done here; every register kept. A jsr follows the span, so the flags are free.
        .globl  ch_trig_hook
ch_trig_hook:
        move.l  %d0,0x46c78d6c
        lea     -60(%sp),%sp
        movem.l %d0-%d7/%a0-%a6,(%sp)
        move.l  %d0,-(%sp)
        jsr     ch_seq_trigs
        addq.l  #4,%sp
        movem.l (%sp),%d0-%d7/%a0-%a6
        lea     60(%sp),%sp
        rts

| T6: the arp's step in stock's step sender (0x4009fa58: `move.l %d7,-(%sp)` / `jsr 0x40099ee4`,
| after `pea %fp@(-4)`; `addq.l #8,%sp` follows): the step called here, then its note handed to
| adapter.c ch_arp_step (STRUM driven by the ARP). The stack left as stock's two pushes (the copy
| of the return), d0 the step's answer, every other register kept.
        .globl  ch_arp_hook
ch_arp_hook:
        move.l  4(%sp),-(%sp)           | fp-4, stock's pea
        move.l  %d7,-(%sp)              | the track
        jsr     0x40099ee4
        addq.l  #8,%sp
        lea     -60(%sp),%sp
        movem.l %d0-%d7/%a0-%a6,(%sp)
        pea     -4(%fp)
        move.l  %d0,-(%sp)
        move.l  %d7,-(%sp)
        jsr     ch_arp_step
        lea     12(%sp),%sp
        movem.l (%sp),%d0-%d7/%a0-%a6
        lea     60(%sp),%sp
        move.l  (%sp),-(%sp)            | the return twice: stock's addq #8 takes it and fp-4
        rts

| int32_t ch_rsend(t, len, bytes): a recorded step's strummed note, sent as the sequencer's note-on
| site sends (MIDI ROUTING's rt_route with that site's return address, so a routed MIDI track plays
| its audio tracks), else, or when it keeps nothing, the stock sender 0x40010bc8. A weak reference.
        .weak   rt_route
        .globl  ch_rsend
ch_rsend:
        move.l  #rt_route,%d0
        beq.s   1f
        move.l  12(%sp),-(%sp)          | bytes
        move.l  12(%sp),-(%sp)          | len
        move.l  12(%sp),-(%sp)          | t
        pea     0x4009fbb2              | the step note-on site's return
        movea.l %d0,%a0
        jsr     (%a0)
        lea     16(%sp),%sp
        tst.l   %d0
        bne.s   2f
1:      move.l  12(%sp),-(%sp)          | bytes
        move.l  12(%sp),-(%sp)          | len
        jsr     0x40010bc8
        addq.l  #8,%sp
2:      rts

| The file's buffers, in the image (zero at boot, unlike .bss: TRAPS
| trap-dram-bss). STORE_CTX: the stock file object and its 4 KB buffer.
        .balign 4
ch_ctx:         .space  4120
ch_path:        .space  260
ch_path2:       .space  260
ch_fbuf:        .space  14452           | adapter.c WORK_B: the slots (ch_pack), 16 KEYs, STRUM, ALL, global STRUM, ch_cap (T3)
ch_fsaved:      .space  14452

| uint32_t ch_fsend(len, bytes): the page's MIDI send (the chord heard while a key is held or an edit
| sounds). With 303 FOLLOW in the remix, through its f3_page_send: a MIDI track that FOLLOWs plays its
| audio track (OctaZach 202); else the stock sender 0x40010bc8. A weak reference.
    .weak   f3_page_send
    .global ch_fsend
ch_fsend:
    move.l  #f3_page_send,%d0
    beq.s   1f
    movea.l %d0,%a0
    jmp     (%a0)
1:  jmp     0x40010bc8
