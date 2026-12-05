/* SPDX-License-Identifier: GPL-3.0-only */
/* Real UI gestures and sequencer: cursor recording independent of playback. */
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

static void mode_gesture(void)
{
    btn_down(B_SEQ); frame();
    press(B_REC);
    btn_up(B_SEQ); frame();
}
int main(void)
{
    int bad = 0;
    ui_power_on();
    go_page(GR_ROLL);
    track_t *t = TSEL;
    t->p[P_VOICE] = V_POLY;
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = 16;
    seq_start();
    events_block(64);
    cursor_set(8);
    mode_gesture();
    bad += check("step live: SEQ + REC selects STEP REC without stopping", song.playing &&
        song.rec == 1 && step_record_mask == 1 && !transport_req && msg_is("STEP REC") && !ui.layer);
    uint32_t head = t->seq_idx;
    step_t old_head = t->step[head];
    key_down(7); frame();
    bad += check("step live: key writes chosen cursor, never playhead", t->step[8].n == 1 &&
        t->step[8].note[0] == kb_map(t,7) && ui.cursor == 8 && !memcmp(&old_head,&t->step[head],sizeof old_head));
    key_down(11); frame();
    bad += check("step live: poly chord accumulates on one step", t->step[8].n == 2 && ui.cursor == 8);
    key_up(7); frame();
    bad += check("step live: cursor waits for every held key", ui.cursor == 8);
    key_up(11); frame();
    bad += check("step live: release advances once with playback still running", ui.cursor == 9 && song.playing);
    uint32_t pos = t->seq_pos;
    events_block(64);
    bad += check("step live: playhead advances independently", t->seq_pos != pos && ui.cursor == 9 && !rec_on(t));
    input_on(t, 80, 100); input_off(t,80);
    bad += check("step live: MIDI input cannot live-write at playhead", !memcmp(&old_head,&t->step[head],sizeof old_head));
    uint32_t count = motion.count;
    motion_capture(t,P_PAN,10);
    bad += check("step live: knob moves cannot accidentally record playhead automation", motion.count == count);
    cursor_set(15);
    key_down(7); frame(); key_up(7); frame();
    bad += check("step live: release wraps inside pattern length", ui.cursor == 0 && t->step[15].n == 1);
    ui_prefs2 |= PREF_CHORD_ADD >> 16;
    cursor_set(10);
    key_down(7); frame(); key_up(7); frame();
    key_down(11); frame(); key_up(11); frame();
    bad += check("step live: ADD keeps cursor for one-finger chords", ui.cursor == 10 && t->step[10].n == 2);
    ui_prefs2 &= ~(PREF_CHORD_ADD >> 16);
    mode_gesture();
    bad += check("step live: same gesture chooses LIVE REC without restarting", song.playing && song.rec == 1 &&
        !step_record_mask && rec_on(t) && !transport_req && msg_is("LIVE REC"));
    cursor_set(12);
    key_down(9); frame(); key_up(9); frame();
    bad += check("step live: LIVE REC leaves cursor untouched and records at playhead", ui.cursor == 12 &&
        !t->step[12].n && t->step[t->seq_idx].n);
    press(B_REC);
    bad += check("step live: normal REC disarms", !song.rec && !step_record_mask && song.playing);
    mode_gesture();
    key_down(7); frame(); mode_gesture();
    bad += check("step live: mode change refuses held keys", step_record_mask == 1 && msg_is("RELEASE KEYS"));
    key_up(7); frame();
    frames(400);
    press(B_REC); press(B_REC);
    bad += check("step live: REC double-tap lock restores STEP mode and arming", ui.lock == LAYER_REC && song.rec == 1 && step_record_mask == 1 && !rec_on(t));
    press(B_REC); frames(400);
    track_select(1); cursor_set(4);
    key_down(7); frame(); key_up(7); frame();
    bad += check("step live: another unarmed track does not receive cursor notes", !trk[1].step[4].n && step_record_mask == 1);
    track_select(0);
    song.rec |= 2;
    bad += check("step live: another armed track still records live", !rec_on(t) && rec_on(&trk[1]));
    song.rec &= (uint8_t)~2u;
    chain.running = 1; mode_gesture();
    bad += check("step live: active SONG refuses mode changes", step_record_mask == 1 && msg_is("STOP SONG FIRST"));
    chain.running = 0;
    cin_bars = 1;
    seq_stop();
    press(B_PLAY); events_block(64);
    bad += check("step live: STEP-only arming skips live-record count-in", song.playing && !seq_counting() && step_record_mask == 1);
    cin_bars = 0;
    seq_stop();
    key_down(7); frame(); key_up(7); frame();
    bad += check("step live: STEP REC continues when transport stopped", t->step[ui.cursor ? ui.cursor-1 : 15].n && !song.playing);
    seq_start();
    bad += check("step live: PLAY retains explicit STEP REC", step_record_mask == 1 && !rec_on(t));

    /* Leaving STEP REC while stopped must transition into actual LIVE REC,
     * not merely change the label or leave the transport idle. */
    seq_stop();
    mode_gesture();
    bad += check("step live: STEP to LIVE requests transport from stop",
        !song.playing && !step_record_mask && song.rec == 1 && transport_req == 1);
    cin_bars = 0;
    events_block(64);
    bad += check("step live: STEP to LIVE starts and records at the playhead",
        song.playing && !step_record_mask && rec_on(t) && !transport_req);
    press(B_REC);
    bad += check("step live: REC disarms after STEP to LIVE transition",
        song.playing && !song.rec && !step_record_mask && !rec_on(t));

    /* ASH melodic grid: the 16 white keys edit the last LIVE note on the
     * selected 16-step page; black page keys remain navigation only. */
    seq_stop();
    t->p[P_SLEN] = 64;
    memset(t->step, 0, sizeof t->step);
    seq_set_last_note(t, 72);
    ui.bank = 1;
    uint32_t grid_key = 27;
    for (uint32_t k = 0; k < 27u; k++)
        if (!key_black(k) && key_place(k) == 0u) { grid_key = k; break; }
    bad += check("melodic grid: test finds first white step key", grid_key < 27u);
    if (grid_key < 27u) {
        melodic_grid_keys(1u << grid_key);
        bad += check("melodic grid: page 2 writes last LIVE note at step 16",
            t->step[16].n == 1 && t->step[16].note[0] == 72 && ui.cursor == 16);
        melodic_grid_keys(1u << grid_key);
        bad += check("melodic grid: pressing an active step removes that note",
            t->step[16].n == 0 && t->step[16].time == ST_REST);
        /* The playhead overlay must not cancel the selected-note LED when
         * both refer to the same step. */
        t->step[16].time = ST_NOTE;
        t->step[16].n = 1u;
        t->step[16].note[0] = 72u;
        uint8_t was_playing = song.playing;
        uint16_t old_seq_idx = t->seq_idx;
        song.playing = 1u;
        t->seq_idx = 16u;
        bad += check("melodic grid: selected note stays lit under playhead",
            (melodic_grid_leds() & (1u << grid_key)) != 0u);
        song.playing = was_playing;
        t->seq_idx = old_seq_idx;
    }
    /* All four melodic-grid pages are reachable; navigation wins over a
     * simultaneous white-key press and never edits the destination page. */
    {
        uint32_t pgdn = 27u, pgup = 27u;
        for (uint32_t k = 0; k < 27u; k++) {
            if (key_black(k) && key_place(k) == GK_PGDN) pgdn = k;
            if (key_black(k) && key_place(k) == GK_PGUP) pgup = k;
        }
        ui.bank = 0;
        bad += check("melodic grid: page navigation keys are mapped", pgdn < 27u && pgup < 27u);
        if (pgdn < 27u && pgup < 27u) {
            melodic_grid_keys(1u << pgup);
            bad += check("melodic grid: page 2 navigation", ui.bank == 1u && t->step[16].n == 1u && t->step[16].note[0] == 72u);
            melodic_grid_keys(1u << pgup);
            bad += check("melodic grid: page 3 navigation", ui.bank == 2u);
            melodic_grid_keys(1u << pgup);
            bad += check("melodic grid: page 4 navigation", ui.bank == 3u);
            melodic_grid_keys(1u << pgup);
            bad += check("melodic grid: page 4 wraps to page 1", ui.bank == 0u);
            melodic_grid_keys(1u << pgdn);
            bad += check("melodic grid: page down wraps to page 4", ui.bank == 3u);
            ui.bank = 1u;
            melodic_grid_keys((1u << pgdn) | (1u << grid_key));
            bad += check("melodic grid: page navigation has priority over simultaneous step press",
                ui.bank == 0u && !t->step[0].n);
            ui.bank = 1u;
            melodic_grid_keys((1u << pgdn) | (1u << pgup) | (1u << grid_key));
            bad += check("melodic grid: opposing page keys cancel without editing a step",
                ui.bank == 1u && t->step[16].n == 1u && t->step[16].note[0] == 72u);
            /* Three pages are the awkward modulo case: decrementing page 1
             * must wrap to page 3, not overflow through unsigned arithmetic. */
            t->p[P_SLEN] = 48;
            ui.bank = 0u;
            cursor_set(7);
            melodic_grid_keys(1u << pgdn);
            bad += check("melodic grid: three-page decrement wraps to page 3",
                ui.bank == 2u && ui.cursor == 39u);
            melodic_grid_keys(1u << pgup);
            bad += check("melodic grid: three-page increment returns to page 1",
                ui.bank == 0u && ui.cursor == 7u);
            t->p[P_SLEN] = 64;
        }
    }
    step_t damaged = {0};
    uint8_t safe_note[1] = {72};
    damaged.time = ST_NOTE;
    damaged.n = 255u;
    step_toggle(t, &damaged, safe_note, 1u);
    bad += check("melodic grid: malformed note count is bounded to four", damaged.n <= 4u);
    /* SONG must not start from a live-pattern STEP REC editing context. */
    step_record_mask = 1u;
    bad += check("song guard: STEP REC is detectable before preparing copied patterns", seq_step_recording());
    chain_defaults(&chain_config);
    chain_config.count = 1u;
    for (uint32_t k = 0; k < NTRK; k++)
        chain_config.row[0].slot[k] = CHAIN_SILENT;
    bad += check("song guard: SONG preparation refuses STEP REC before arming or requesting transport",
        chain_prepare() == 3u && !chain.armed && !transport_req);
    step_record_mask = 0u;
    bad += check("song guard: no STEP REC after disarming", !seq_step_recording());
    /* The reset primitive is complete even without a preceding transport stop. */
    step_record_mask = 1u;
    song.rec = 1u;
    for (uint32_t k = 0; k < NTRK; k++) {
        trk[k].rh_n = 2u;
        trk[k].rskip_n = 3u;
        trk[k].rh_ties = 1u;
    }
    seq_record_modes_reset();
    bad += check("record reset: clears arming and all four held-note buffers on its own",
        !step_record_mask && !song.rec &&
        !trk[0].rh_n && !trk[1].rh_n && !trk[2].rh_n && !trk[3].rh_n &&
        !trk[0].rskip_n && !trk[1].rskip_n && !trk[2].rskip_n && !trk[3].rskip_n &&
        !trk[0].rh_ties && !trk[1].rh_ties && !trk[2].rh_ties && !trk[3].rh_ties);
    /* Loading/creating a project must not inherit the previous project's REC arms. */
    step_record_mask = 1u;
    song.rec = 1u;
    bad += check("project transition: CLEAR ALL drops transient STEP and LIVE REC arms",
        project_new() == 0 && !step_record_mask && !song.rec && !song.playing);
    {
        project_t loaded;
        memcpy(&loaded, &proj_scratch, sizeof loaded); /* a valid image, as project_load passes to restore */
        step_record_mask = 1u;
        song.rec = 1u;
        for (uint32_t k = 0; k < NTRK; k++) {
            trk[k].rh_n = 2u;
            trk[k].rskip_n = 3u;
            trk[k].rh_ties = 1u;
        }
        bad += check("project transition: loading clears both REC arms and every held-note recording buffer",
            project_restore_runtime(&loaded) == 0 && !step_record_mask && !song.rec &&
            !trk[0].rh_n && !trk[1].rh_n && !trk[2].rh_n && !trk[3].rh_n &&
            !trk[0].rskip_n && !trk[1].rskip_n && !trk[2].rskip_n && !trk[3].rskip_n &&
            !trk[0].rh_ties && !trk[1].rh_ties && !trk[2].rh_ties && !trk[3].rh_ties);
    }
    puts(bad ? "STEP PLAY FAILED" : "step play test passed");
    return bad != 0;
}
