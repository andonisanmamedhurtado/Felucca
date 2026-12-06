/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* SAMPLE's PIANO (1.5: the full piano of 1.0 .. 1.1.5 again) on the Mac (same sources as the firmware, through
 * hostsim.c; run_tests.sh):
 *   build/host/sample_test PIANO_HD DEMO_DIR
 * 1. PIANO (SET 0; 1 and 4 its aliases) is the 5-zone one-shot set of 1.0 .. 1.1.5 (22,050 Hz, roots 36 .. 84, 0.75 s;
 *    1.2 .. 1.4.1 had a reduced 2-zone one): SAMPLE plays the right zone, at the note's pitch (YIN on the render)
 *    over the keyboard, for 0.75 s at a root; GRAIN's SRC 0 plays it. Renders into DEMO_DIR.
 * 2. SLICE's PIANO is SAMPLE PIANO's middle C zone itself again (no copy; 1.2 .. 1.4.1 kept one of its own).
 * 3. PIANO HD (PIANO_HD.hdr / .bin: gen_samples.py --user-slot PIANO "PIANO HD", the file 1.2 offered for the old
 *    piano): a user who installed it keeps it; in USR1 it is valid and renders bit for bit as SET 0 at every key.
 * (Bit identity with 1.1.5.1 itself: tests/golden.txt's SAMPLE / GRAIN PIANO renders are 1.1.5.1's hashes.) */
#include <stdint.h>
static uint32_t host_slots[3u * 0x14000u / 4u];          /* USR1..3, as the flash at 0xA0000 */
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails;
static void check(const char *what, int ok)
{
    printf("sample: %-88s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}

static voice_t *voice_of(track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].note == note)
            return &t->v[i];
    return 0;
}

#define SECS 2u
static int32_t buf[FS * SECS];
/* track 1 on engine eng, SET / SRC src (the engine's preset 0 otherwise, sends off), note held SECS s -> buf;
 * *ended_at the first sample after which the voice had stopped (one-shot end), 0 = still on; *zone the voice's zone */
static void render(uint32_t eng, int16_t src, uint32_t note, uint32_t *ended_at, int32_t *zone)
{
    track_t *t = &trk[0];
    voice_t *v;
    uint32_t i, k, n = 0;
    host_tracks_init();
    host_preset(t, eng, 0);
    t->p[P_E0] = src;
    for (i = 0; i < 4u; i++)
        t->p[P_DIST + i] = 0;
    t->p[P_ATK] = 0;
    t->p[P_DEC] = 127;
    t->p[P_SUS] = 127;
    t->p[P_REL] = 10;
    trk_note_on(t, note, 100);
    v = voice_of(t, note);
    if (zone)
        *zone = v ? v->s[eng == ENGI_SAMPLE ? 4 : 0] : -1;
    if (ended_at)
        *ended_at = 0;
    for (k = 0; k < FS * SECS / CTL; k++) {
        int32_t o[2 * CTL];
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++)
            buf[n++] = o[2 * i];
        if (ended_at && !*ended_at && v && (!v->active || v->s[6]))
            *ended_at = n;
    }
    trk_note_off(t, note);
    for (k = 0; k < FS / 2u / CTL; k++) {                 /* the release: nothing left sounding */
        int32_t o[2 * CTL];
        mix_block(o, CTL);
    }
}

/* render(ENGI_SAMPLE, src, note) in a forked child, from this process's state; its buf -> dst (shared memory) */
static void render_child(int16_t src, uint32_t note, int32_t *dst)
{
    pid_t pid = fork();
    if (pid == 0) {
        render(ENGI_SAMPLE, src, note, 0, 0);
        memcpy(dst, buf, sizeof buf);
        _exit(0);
    }
    if (pid > 0)
        waitpid(pid, 0, 0);
}

/* YIN (cumulative mean normalised difference, threshold 0.15, parabolic) on n samples of buf from a */
static double yin_hz(uint32_t a, uint32_t n, double lo_hz, double hi_hz)
{
    static double d[4096];
    uint32_t tmin = (uint32_t)(FS / hi_hz), tmax = (uint32_t)(FS / lo_hz), t, i, best = 0;
    double sum = 0.0;
    if (tmax >= 4096u)
        tmax = 4095u;
    d[0] = 1.0;
    for (t = 1; t <= tmax; t++) {
        double s = 0.0;
        for (i = 0; i < n; i++) {
            double x = (double)buf[a + i] - (double)buf[a + i + t];
            s += x * x;
        }
        sum += s;
        d[t] = sum > 0.0 ? s * t / sum : 1.0;
    }
    for (t = tmin; t < tmax; t++)
        if (d[t] < 0.15) {
            while (t + 1u < tmax && d[t + 1u] < d[t])
                t++;
            best = t;
            break;
        }
    if (!best) {
        double m = 1e9;
        for (t = tmin; t < tmax; t++)
            if (d[t] < m)
                m = d[t], best = t;
    }
    if (best > 1u && best + 1u < 4096u) {
        double y0 = d[best - 1u], y1 = d[best], y2 = d[best + 1u], den = y0 - 2.0 * y1 + y2;
        return FS / (best + (den != 0.0 ? 0.5 * (y0 - y2) / den : 0.0));
    }
    return 0.0;
}

static double rms(uint32_t a, uint32_t b)
{
    double s = 0.0;
    uint32_t i;
    for (i = a; i < b; i++)
        s += (double)buf[i] * buf[i];
    return b > a ? sqrt(s / (b - a)) : 0.0;
}

static void wav_out(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    uint32_t i;
    snprintf(path, sizeof path, "%s/%s.wav", dir, name);
    if (!(f = fopen(path, "wb")))
        return;
    wav_hdr(f, FS * SECS);
    for (i = 0; i < FS * SECS; i++)
        wav_put(f, buf[i], buf[i]);
    fclose(f);
}

static long load(const char *path, void *dst, long max)
{
    FILE *f = fopen(path, "rb");
    long n;
    if (!f)
        return -1;
    n = (long)fread(dst, 1, (size_t)max, f);
    fclose(f);
    return n;
}

/* the note's pitch from buf (0.2 s on), within 15 cents */
static int pitch_ok(const char *what, uint32_t note)
{
    char m[160];
    double want = 440.0 * pow(2.0, ((double)note - 69.0) / 12.0), hz = yin_hz(FS / 5u, 4096u, want / 1.6, want * 1.6);
    int ok = hz > 0.0 && fabs(1200.0 * log2(hz / want)) < 15.0;
    snprintf(m, sizeof m, "%s: note %u at its pitch (%.1f Hz, want %.1f, %+.0f ct)", what, note, hz, want,
             hz > 0.0 ? 1200.0 * log2(hz / want) : 0.0);
    check(m, ok);
    return ok;
}

/* A stale/corrupt per-voice zone must end safely before any zone-table dereference. */
static int invalid_zone_guard(uint32_t zi)
{
    track_t *t = &trk[0];
    voice_t *v;
    int32_t o[2 * CTL];
    host_tracks_init();
    host_preset(t, ENGI_SAMPLE, 0);
    t->p[P_E0] = 0;
    t->p[P_ATK] = 0;
    t->p[P_SUS] = 127;
    trk_note_on(t, 60, 100);
    v = voice_of(t, 60);
    if (!v)
        return 0;
    v->s[4] = (int32_t)zi;
    mix_block(o, CTL);
    return !v->active;
}

/* Exhaustively compare the production bitwise quantiser with mathematical floor
 * quantisation for every signed 16-bit PCM value and every supported BITS shift. */
static int quantizer_exhaustive(void)
{
    int32_t x;
    uint32_t sh;
    for (sh = 0; sh <= 12u; sh++) {
        int32_t q = (int32_t)(1u << sh);
        for (x = -32768; x < 32768; x++) {
            int32_t want = x >= 0 ? (x / q) * q : -(((-x + q - 1) / q) * q);
            if (sample_quantize(x, sh) != want)
                return 0;
        }
    }
    return 1;
}

/* Compare the branchless production IMA nibble update against the original
 * conditional reference over every step index/code and boundary predictors. */
static int decoder_nibble_exhaustive(void)
{
    static const int32_t pred[] = {-32768, -30000, -1, 0, 1, 30000, 32767};
    uint32_t idx, code, k;
    for (idx = 0; idx <= 88u; idx++)
        for (code = 0; code < 16u; code++)
            for (k = 0; k < sizeof pred / sizeof pred[0]; k++) {
                voice_t v = {0};
                int32_t step = IMA_STEP[idx], vd = step >> 3;
                int32_t wantp, wanti = (int32_t)idx;
                if (code & 4u)
                    vd += step;
                if (code & 2u)
                    vd += step >> 1;
                if (code & 1u)
                    vd += step >> 2;
                wantp = clamp(pred[k] + ((code & 8u) ? -vd : vd), -32768, 32767);
                wanti = clamp(wanti + IMA_IDX[code & 7u], 0, 88);
                v.s[0] = pred[k];
                v.s[1] = (int32_t)idx;
                sample_decode_code(&v, code);
                if (v.s[0] != wantp || v.s[1] != wanti)
                    return 0;
            }
    return 1;
}

/* Compare SAMPLE's paired high-pitch advance against the original one-nibble
 * loop, including one-shot ends and ADPCM loop-point state restoration. */
static int decoder_pair_equivalence(void)
{
    static const uint32_t rates[] = {32768u, 65536u, 98304u, 131072u, 196608u, 262144u, 393216u};
    static const uint32_t starts[] = {0u, 28u, 29u, 30u, 31u};
    uint32_t a, b, c, d;
    const smp_zone_t *base = &SMP_ZONES[SMP_SETS[0].z0 + 2u];
    for (a = 0; a < 2u; a++) {
        smp_zone_t z = *base;
        if (a) {
            z.looped = 1u;
            z.ls = 8u;
            z.le = 31u;
            z.pred = -1234;
            z.idx = 37u;
        }
        for (b = 0; b < sizeof starts / sizeof starts[0]; b++)
            for (c = 0; c < sizeof rates / sizeof rates[0]; c++) {
                voice_t fast = {0}, scalar = {0};
                fast.ph[0] = scalar.ph[0] = a ? starts[b] : (starts[b] ? z.n - starts[b] : 0u);
                fast.ph[1] = scalar.ph[1] = 0u;
                fast.s[0] = scalar.s[0] = 1200;
                fast.s[1] = scalar.s[1] = 24;
                fast.s[2] = scalar.s[2] = -500;
                fast.s[3] = scalar.s[3] = 700;
                for (d = 0; d < 256u; d++) {
                    uint32_t ff = fast.ph[1] + rates[c], sf = scalar.ph[1] + rates[c];
                    fast.ph[1] = ff;
                    scalar.ph[1] = sf;
                    while (ff >= 131072u && fast.ph[0] < z.n && z.n - fast.ph[0] >= 2u) {
                        ff -= 131072u;
                        fast.s[2] = fast.s[3];
                        fast.s[3] = sample_next(&z, &fast, 1);
                        fast.s[2] = fast.s[3];
                        fast.s[3] = sample_next(&z, &fast, 1);
                    }
                    while (ff >= 65536u) {
                        ff -= 65536u;
                        fast.s[2] = fast.s[3];
                        if (fast.ph[0] >= z.n) {
                            fast.s[6] = 1;
                            fast.s[3] = 0;
                            if (ff >= 65536u) {
                                fast.s[2] = 0;
                                ff &= 65535u;
                            }
                            break;
                        }
                        fast.s[3] = sample_next(&z, &fast, 1);
                    }
                    while (sf >= 65536u) {
                        sf -= 65536u;
                        scalar.s[2] = scalar.s[3];
                        if (scalar.ph[0] >= z.n) {
                            scalar.s[6] = 1;
                            scalar.s[3] = 0;
                            if (sf >= 65536u) {
                                scalar.s[2] = 0;
                                sf &= 65535u;
                            }
                            break;
                        }
                        scalar.s[3] = sample_next(&z, &scalar, 1);
                    }
                    fast.ph[1] = ff;
                    scalar.ph[1] = sf;
                    if (memcmp(&fast.ph[0], &scalar.ph[0], sizeof fast.ph[0] + sizeof fast.ph[1]) ||
                        memcmp(fast.s, scalar.s, sizeof fast.s))
                        return 0;
                    if (fast.s[6])
                        break;
                }
            }
    }
    return 1;
}

int main(int argc, char **argv)
{
    static const uint8_t NOTES[] = {36, 45, 48, 55, 59, 60, 64, 69, 72, 79, 84, 96};
    const char *dir = argc > 2 ? argv[2] : "build/sample_demo";
    char path[512], m[160];
    uint32_t i, ended;
    int32_t zone, zone2;
    if (argc < 2) {
        printf("usage: sample_test PIANO_HD_PREFIX [DEMO_DIR]\n");
        return 2;
    }

    check("SAMPLE BITS: bitwise quantiser matches floor reference for all signed 16-bit PCM values and shifts 0..12",
          quantizer_exhaustive());
    check("SAMPLE ADPCM: branchless nibble decoder matches the conditional reference for all 89 step indices, 16 codes and predictor boundaries",
          decoder_nibble_exhaustive());
    check("SAMPLE ADPCM: paired high-pitch advance is state-identical to scalar decoding at one-shot and loop boundaries",
          decoder_pair_equivalence());

    /* 1: PIANO, the 5 zones of 1.0 .. 1.1.5 */
    {
        static const uint8_t ROOT[5] = {36, 48, 60, 72, 84}, LO[5] = {0, 43, 55, 67, 79}, HI[5] = {42, 54, 66, 78, 127};
        const smp_set_t *s = &SMP_SETS[0];
        const smp_zone_t *z = &SMP_ZONES[s->z0];
        uint32_t bytes = 0, ok = s->nz == 5u;
        check("PIANO: legacy aliases, FLUTE / SAX, USR1..3 and all 19 ASH SAMPLE profiles",
              SMP_NSETS == 5u && str_eq(SMP_SETS[0].name, "PIANO") && SMP_SETS[1].z0 == s->z0 && SMP_SETS[4].z0 == s->z0 &&
              SMP_SETS[1].nz == s->nz && SMP_SETS[4].nz == s->nz && str_eq(SMP_SETS[2].name, "FLUTE") &&
              str_eq(SMP_SETS[3].name, "SAX") && str_eq(SMP_ALL_NAMES[5], "USR1") && ENG_SAMPLE.edit[0].max == 7 &&
              ENG_SAMPLE.npresets == 24u && str_eq(ENG_SAMPLE.presets[4].name, "PIANO") &&
              str_eq(ENG_SAMPLE.presets[5].name, "ASH PIANO") && str_eq(ENG_SAMPLE.presets[11].name, "SAX GRAIN") &&
              str_eq(ENG_SAMPLE.presets[12].name, "TRIBE HIT") &&
              str_eq(ENG_SAMPLE.presets[13].name, "SUB PIANO") &&
              str_eq(ENG_SAMPLE.presets[14].name, "FLUTE RITUAL") &&
              str_eq(ENG_SAMPLE.presets[15].name, "SUB SAX") &&
              str_eq(ENG_SAMPLE.presets[16].name, "RITUAL SAX") &&
              str_eq(ENG_SAMPLE.presets[17].name, "SUB CHANT") &&
              str_eq(ENG_SAMPLE.presets[18].name, "SUB PIANO EDGE") &&
              str_eq(ENG_SAMPLE.presets[19].name, "PIANO GLASS") &&
              str_eq(ENG_SAMPLE.presets[20].name, "FLUTE DUST") &&
              str_eq(ENG_SAMPLE.presets[21].name, "FLUTE CUT") &&
              str_eq(ENG_SAMPLE.presets[22].name, "SAX IRON") &&
              str_eq(ENG_SAMPLE.presets[23].name, "SAX SHADOW"));
        for (i = 0; ok && i < 5u; i++) {
            bytes += (z[i].n + 1u) / 2u;
            ok &= z[i].rate == 32768u && z[i].root16 == ROOT[i] * 16u && z[i].lo == LO[i] && z[i].hi == HI[i] &&
                  !z[i].looped && z[i].n == 16537u;
        }
        snprintf(m, sizeof m, "PIANO: 5 one-shot zones at 22,050 Hz, roots 36 48 60 72 84, 0.75 s (%u B ADPCM, as 1.1.5)",
                 bytes);
        check(m, ok && bytes == 41345u);
        render(ENGI_SAMPLE, 0, 54, 0, &zone);
        render(ENGI_SAMPLE, 0, 55, 0, &zone2);
        check("PIANO: note 54 plays the zone of root 48, 55 the zone of root 60 (a split)",
              zone == (int32_t)s->z0 + 1 && zone2 == (int32_t)s->z0 + 2);
        for (i = 0; i < sizeof NOTES; i++) {
            render(ENGI_SAMPLE, 0, NOTES[i], 0, 0);
            pitch_ok("PIANO", NOTES[i]);
            snprintf(path, sizeof path, "piano_%02u", NOTES[i]);
            wav_out(dir, path);
        }
        render(ENGI_SAMPLE, 0, 60, &ended, 0);
        snprintf(m, sizeof m, "PIANO: a root plays 0.75 s, faded out (ends %.3f s; RMS %.0f at 0.2 s, %.0f in its last 20 ms)",
                 (double)ended / FS, rms(FS / 5u, FS / 4u), rms(FS * 73u / 100u, FS * 75u / 100u));
        check(m, ended > FS * 74u / 100u && ended < FS * 77u / 100u && rms(FS * 77u / 100u, FS * SECS) < 2.0 &&
                 rms(FS * 73u / 100u, FS * 75u / 100u) < 0.05 * rms(FS / 5u, FS / 4u));
        render(8u, 0, 60, 0, &zone);
        check("PIANO: GRAIN SRC 0 takes its zones (the middle C zone for note 60, not the sine)",
              zone == 2 && rms(FS / 2u, FS) > 100.0);
    }

    /* 2: SLICE's PIANO, SAMPLE PIANO's middle C zone itself */
    check("SLICE PIANO: SAMPLE PIANO's middle C zone itself (16537 samples at 22,050 Hz, no copy)",
          SLC_PIANO.len == 16537u && SLC_PIANO.rate == 32768u && SLC_PIANO.seg[0].off == SMP_ZONES[2].off &&
          SLC_PIANO.len == SMP_ZONES[2].n);

    /* 3: PIANO HD (1.2's file of the old piano), from a user slot: as SET 0, bit for bit */
    snprintf(path, sizeof path, "%s.hdr", argv[1]);
    if (load(path, host_slots, SMP_USER_DATA) != (long)sizeof(smp_user_hdr_t)) {
        printf("sample: no %s (gen_samples.py --user-slot PIANO \"PIANO HD\" ...)\n", path);
        return 1;
    }
    snprintf(path, sizeof path, "%s.bin", argv[1]);
    if (load(path, (uint8_t *)host_slots + SMP_USER_DATA, SMP_USER_SIZE - SMP_USER_DATA) <= 0)
        return 1;
    smp_user_scan(0);
    {
        /* both from the same state (a fork each: the mix keeps state from render to render) */
        int32_t *ref = mmap(0, 2u * sizeof buf, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0), *usr = ref + FS * SECS;
        const smp_zone_t *z = &usr_zone[0][2];
        uint32_t same = 0;
        check("PIANO HD: USR1 holds 5 zones (roots 36 .. 84, 22,050 Hz, 0.75 s), 41 KB of a 79.5 KB slot",
              usr_nz[0] == 5u && usr_zone[0][0].root16 == 36 * 16 && usr_zone[0][4].root16 == 84 * 16 &&
              z->root16 == 60 * 16 && z->rate == 32768u && z->n == 16537u);
        if (ref == MAP_FAILED)
            return 1;
        for (i = 0; i < sizeof NOTES; i++) {
            render_child(0, NOTES[i], ref);
            render_child((int16_t)SMP_NSETS, NOTES[i], usr);
            memcpy(buf, usr, sizeof buf);
            same += !memcmp(ref, usr, sizeof buf) && rms(0, FS / 2u) > 100.0;
            snprintf(path, sizeof path, "piano_hd_%02u", NOTES[i]);
            wav_out(dir, path);
        }
        snprintf(m, sizeof m, "PIANO HD in USR1 (installed under 1.2 .. 1.4.1) plays as SET 0, bit for bit (%u of %u keys)",
                 same, (uint32_t)sizeof NOTES);
        check(m, same == sizeof NOTES);
    }
    /* 4: a user slot is accepted atomically and can recover after a bad header or zone.
     * Keep a copy of the known-good legacy piano image: these are boot/upload rescans, not audio edits. */
    {
        smp_user_hdr_t saved = *(const smp_user_hdr_t *)host_slots;
        uint32_t k;
        ((smp_user_hdr_t *)host_slots)->version = 2u;
        smp_user_scan(0);
        check("USR1: unsupported header version rejects the whole slot",
              !usr_nz[0] && smp_set_missing(SMP_NSETS) && !usr_zone[0][0].n && !usr_zone[0][15].n);
        render(ENGI_SAMPLE, (int16_t)SMP_NSETS, 60, 0, &zone);
        check("USR1: missing-slot fallback remains audible and pitched", rms(FS / 5u, FS / 4u) > 100.0 &&
              pitch_ok("missing-slot sine fallback", 60));
        *(smp_user_hdr_t *)host_slots = saved;
        ((smp_user_hdr_t *)host_slots)->zone[2].off = saved.data_len + 1u;
        smp_user_scan(0);
        {
            int empty = !usr_nz[0] && smp_set_missing(SMP_NSETS);
            for (k = 0; k < 16u; k++)
                empty &= !usr_zone[0][k].n;
            check("USR1: one out-of-range zone rejects all zones (no partially trusted bank)", empty);
        }
        *(smp_user_hdr_t *)host_slots = saved;
        ((smp_user_hdr_t *)host_slots)->zone[2].off = UINT32_MAX;
        smp_user_scan(0);
        check("USR1: maximum corrupt zone offset rejects the entire slot before address rebasing",
              !usr_nz[0] && smp_set_missing(SMP_NSETS) && !usr_zone[0][0].n && !usr_zone[0][15].n);
        *(smp_user_hdr_t *)host_slots = saved;
        ((smp_user_hdr_t *)host_slots)->zone[0].hi = 128u;
        smp_user_scan(0);
        check("USR1: a key range above MIDI note 127 rejects the whole slot",
              !usr_nz[0] && smp_set_missing(SMP_NSETS) && !usr_zone[0][0].n);
        *(smp_user_hdr_t *)host_slots = saved;
        ((smp_user_hdr_t *)host_slots)->zone[0].looped = 2u;
        smp_user_scan(0);
        check("USR1: a non-boolean loop flag rejects the whole slot",
              !usr_nz[0] && smp_set_missing(SMP_NSETS) && !usr_zone[0][0].n);
        *(smp_user_hdr_t *)host_slots = saved;
        smp_user_scan(0);
        check("USR1: restoring a valid header/data image recovers all five zones",
              usr_nz[0] == 5u && usr_zone[0][0].n == 16537u && usr_zone[0][4].n == 16537u &&
              !smp_set_missing(SMP_NSETS));
        render(ENGI_SAMPLE, (int16_t)SMP_NSETS, 60, 0, &zone);
        check("USR1: recovered slot selects its middle-C zone again", zone == 0x8000 + 2);
    }
    check("SAMPLE: corrupt built-in zone index ends the voice without an out-of-bounds read",
          invalid_zone_guard(0x7FFFu));
    check("SAMPLE: corrupt user-slot index ends the voice without an out-of-bounds read",
          invalid_zone_guard(0x8000u | (3u << 5)));
    check("SAMPLE: reserved high bits cannot alias a valid user zone",
          invalid_zone_guard(0x18000u));
    check("SAMPLE: reserved low bits cannot alias a valid user zone",
          invalid_zone_guard(0x8010u));
    printf("sample: %s\n", fails ? "FAILED" : "all checks ok");
    return fails != 0;
}
