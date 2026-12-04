/* CHANGE: Djo, "DECIDE" (2022). The picture is the cover: a silhouetted figure holds out a Magic 8 Ball, window
 * out, on a neon Tron-like grid (generic shapes, no lettering). The sound emulates the gear the record is
 * documented to use, each algorithm one piece of it, named for the track whose character it takes. All of it
 * is synthesized here; nothing is sampled.
 *
 * Gear, with source and confidence (Sound On Sound, "Inside Track: Djo - End Of Beginning", Adam Thein):
 *   verified   "mostly about plug-ins in Ableton"; "soft synths by Arturia and u-he, like Diva and Repro";
 *              End Of Beginning: a Roland Juno-106 overdubbed for the lead, "a layer of an early '80s Moog
 *              Rogue", a Roland D-50 in the verses "with a synth vocal sound", Arturia's Prophet VS soft synth
 *              in the chorus, Melodyne tuning, 14 chorus vocal layers.
 *   weak       a Casio MT-65 (Equipboard, citing Spotify credits for DECIDE): one preset tone, RUNNER, and
 *              only a guess at what it sounded like (square-ish, 3-bit steps, delayed vibrato).
 *   inferred   Exclaim's "vocoder / robot voice and Auto-Tune" names no unit: CLIMAX stacks hard-tuned layers.
 * Approximations: a chorus here is detuned copies drifting with two slow LFOs, not a delay line; the Moog and
 * u-he filters are two cascaded state-variable stages (24 dB, resonant) into a soft clipper, not circuit models.
 *
 *   K1 SPREAD  chorus / ensemble / layer / VCO2 detune   the halo's edge gets jagged
 *   K2 SNAP    Melodyne retune: 0 = a human scoop and vibrato, 1 = the pitch zips onto the semitone
 *   K3 CUTOFF  filter cutoff (formant shift on the vocal ones)   neon glow of halo and ball
 *   K4 MOD     the gear's own depth, see below                   the halo loses sides
 *
 * CHANGE   u-he Diva: two drifting VA saws, ladder-ish filter that falls, falsetto sine; MOD = drift + falsetto
 * CLIMAX   Melodyne / Auto-Tune: six stacked saws (vocal layers) through two walking vowel formants; MOD = walk
 * HALFLIF  Prophet VS: four single-cycle waves crossfaded on a slow X/Y path, filter opening; MOD = path rate
 * GOFORIT  u-he Repro (Prophet-5): osc B poly-mods osc A pitch and the cutoff, arpeggio; MOD = poly-mod amount
 * RUNNER   Casio MT-65 (weak): square + pulse preset, 3-bit steps, delayed vibrato; MOD = vibrato depth
 * GLOOM    Moog Rogue: saw + detuned pulse + sub, a fat resonant ladder with a falling cutoff, a glide up
 *          from below; MOD = filter envelope amount
 * ONANDON  Roland D-50 synth vocal (LA): a short noisy PCM-like attack over a formant "choir" loop with
 *          chorus; MOD = attack amount
 * ENDBEGN  "End Of Beginning" stack: Juno-106 lead (DCO saw + PWM pulse + sub, chorus), a Rogue layer
 *          gliding in an octave down, a Prophet VS vector layer; MOD = how much of Rogue and VS is in
 */
#include "internal.h"
#include "dsp.h"

/* ---- sound ------------------------------------------------------------------------------ */
/*                       CHANGE  CLIMAX  HALFLIF GOFORIT RUNNER  GLOOM   ONANDON ENDBEGN */
static const f32 LV[8] = {0.58f, 1.80f, 0.82f, 0.64f, 0.65f, 0.41f, 1.15f, 0.65f};   /* level */
static const f32 DR[8] = {1.8f, 1.0f, 1.0f, 1.2f, 0.9f, 2.0f, 0.9f, 1.4f};           /* drive */
static const f32 CT[8] = {5.6f, 5.4f, 6.2f, 5.6f, 6.0f, 4.6f, 5.2f, 5.8f};           /* cutoff, octaves over 20 Hz */
static const f32 FE[8] = {1.4f, 0.0f, -1.6f, 1.2f, 0.0f, 2.0f, 0.0f, 1.2f};          /* filter envelope, octaves */
static const f32 FD[8] = {3.0f, 1.0f, 0.5f, 6.0f, 1.0f, 4.0f, 1.0f, 2.5f};           /* ... its rate, 1/s */
static const f32 QQ[8] = {1.2f, 1.0f, 0.9f, 1.7f, 0.7f, 2.2f, 1.0f, 1.5f};           /* resonance */
static const f32 ARP[4] = {0.0f, 3.0f, 7.0f, 12.0f};
static const f32 VOW[6] = {700.0f, 1220.0f, 400.0f, 1900.0f, 320.0f, 870.0f};        /* F1, F2 of a, e, o-ish */

/* Prophet VS: four single-cycle waves (sine, saw, square, a bright organ) weighted by the vector */
static inline f32 vwave(const f32 *w, f32 ph, f32 dt)
{
    return w[0] * tsin(ph) + w[1] * 0.7f * saw_bl(ph, dt) + w[2] * 0.6f * pulse_bl(ph, dt, 0.5f) +
           w[3] * (0.6f * tsin(ph) + 0.35f * tsin(ph * 3.0f) + 0.25f * tsin(ph * 5.0f));
}

static void change_block(const Blk *b) { (void)b; }

static void change_note(Voice *v, const Blk *b)
{
    (void)b;
    if (!v->u[0]) v->u[0] = 0xDEC1DE01u + v->idx * 2663u;
    if (v->env < 0.001f) {
        int i;
        for (i = 0; i < 14; i++)
            v->s[i] = 0.0f;
        for (i = 0; i < 6; i++)
            v->ph[i] = rng_f(&v->u[0]);
    }
}

static void change_render(Voice *v, const Blk *b, f32 *out, int n)
{
    int algo = b->algo & 7, i, j, k;
    f32 sp = b->k[0], sn = b->k[1], gl = b->k[2], md = b->k[3], age = v->age, vl = (f32)v->vel * (1.0f / 127.0f);
    f32 pitch, d, tau, cdt, ra, rb, cl = 0.15f + 0.85f * sp, inc[6], p[6], w[4], drv = DR[algo], lv = LV[algo];
    f32 dm = 0.0f;
    Svf fa, fb, f1, f2;

    /* Melodyne: the sung note starts off pitch and is pulled in over a time that SNAP shortens to nothing;
     * what is left of the glide and the wobble is then snapped to the semitone, harder with SNAP */
    tau = 0.004f + 0.35f * (1.0f - sn) * (1.0f - sn);
    pitch = v->pitch + (v->r1 < 0.5f ? -1.0f : 1.0f) * (0.6f + 1.4f * v->r2) * exp2fx(-age * 1.4427f / tau) +
            0.35f * (1.0f - sn) * sat(age * 2.0f) * tsin(age * 5.5f + v->r2);
    if (algo == 3) pitch += ARP[((int)(age * 13.0f)) & 3];
    if (algo == 5 || algo == 7) pitch -= 5.0f * exp2fx(-age * 7.0f);       /* the Rogue's glide */
    pitch += sn * ((f32)ifloor(pitch + 0.5f) - pitch) + b->bend;
    if (algo == 4) pitch += 0.5f * md * sat(age * 3.0f - 0.6f) * tsin(age * 5.5f);   /* delayed vibrato */
    d = minf(mtof(pitch) * b->isr, 0.3f);
    cdt = 0.002f + 0.014f * sp;                  /* a chorus: copies drifting either side on two slow LFOs */
    ra = 1.0f + cdt * (1.0f + 0.4f * tsin(age * 0.55f + v->r1));
    rb = 1.0f - cdt * (1.0f + 0.4f * tsin(age * 0.83f + v->r2));
    if (algo == 0)                               /* Diva: each oscillator drifts on its own random walk */
        for (k = 0; k < 4; k++)
            v->s[8 + k] = v->s[8 + k] * 0.97f + 0.12f * rng_s(&v->u[0]);
    for (k = 0; k < 6; k++) { inc[k] = d; p[k] = v->ph[k]; }
    switch (algo) {
    case 0:
        dm = 0.0006f + 0.01f * md;
        inc[0] = d * (1.0f + dm * v->s[8]); inc[1] = d * (1.0058f + dm * v->s[9]);
        inc[2] = d * ra * (1.0f + dm * v->s[10]); inc[3] = d * rb * (1.0f + dm * v->s[11]); inc[4] = d * 2.0f; break;
    case 1:
        inc[1] = d * (1.0f + cdt); inc[2] = d * (1.0f - cdt); inc[3] = d * (1.0f + 1.9f * cdt); inc[4] = d * (1.0f - 1.9f * cdt);
        inc[5] = d * (1.0f + 2.8f * cdt); break;
    case 2: inc[1] = d * ra; inc[2] = d * 0.5f; break;
    case 3: inc[1] = d * 1.004f; inc[2] = d * 2.0f; inc[3] = d * ra; break;
    case 4: inc[1] = d * 2.0f; inc[2] = d * ra; break;
    case 5: inc[1] = d * (1.0f + 0.0035f + 0.012f * sp); inc[2] = d * 0.5f; break;
    case 6: inc[1] = d * ra; inc[2] = d * rb; inc[3] = d * 2.0f; break;
    default: inc[2] = d * 0.5f; inc[4] = d * ra; inc[5] = d * ra; break;
    }

    for (j = 0; j < n; j += 16) {                /* the slow things move once every 16 samples */
        f32 t = age + (f32)j * b->isr, fo = CT[algo] + 3.0f * gl + 0.5f * vl + (pitch - 60.0f) * (1.0f / 36.0f);
        f32 pm = 0.15f + md, fx = FE[algo] * exp2fx(-t * FD[algo]);
        int m = imin(16, n - j), fm = algo == 1 || algo == 6;
        if (algo == 5) fx *= 0.4f + 1.6f * md;
        if (algo == 3) fx += pm * 2.0f * (4.0f * absf(p[2] - 0.5f) - 1.0f);        /* osc B moves the cutoff */
        fo += fx;
        svf_set(&fa, 20.0f * exp2fx(fo), QQ[algo], b->isr);
        svf_set(&fb, 20.0f * exp2fx(fo), 0.7f, b->isr);
        if (algo == 2 || algo == 7) {            /* the vector's path: X and Y wander, the four corners mix */
            f32 rt = algo == 2 ? 0.08f + 0.9f * md : 0.35f, X = 0.5f + 0.5f * tsin(t * rt + v->r1),
                Y = 0.5f + 0.5f * tsin(t * rt * 0.73f + v->r2 + 0.25f);
            w[0] = (1.0f - X) * (1.0f - Y); w[1] = X * (1.0f - Y); w[2] = (1.0f - X) * Y; w[3] = X * Y;
        }
        if (fm) {                                /* two vowel formants: CLIMAX walks, the D-50's choir breathes a-o */
            f32 u = algo == 1 ? t * (0.4f + 3.0f * md) : 0.0f, fr = algo == 1 ? fractf(u) : 0.5f + 0.5f * tsin(t * 0.15f + v->r1),
                sh = 0.7f + 0.6f * gl;
            int i0 = algo == 1 ? ((int)u) % 3 : 0, i1 = algo == 1 ? (i0 + 1) % 3 : 2;
            svf_set(&f1, lerpf(VOW[i0 * 2], VOW[i1 * 2], fr) * sh, 5.0f, b->isr);
            svf_set(&f2, lerpf(VOW[i0 * 2 + 1], VOW[i1 * 2 + 1], fr) * sh, 5.0f, b->isr);
        }
        for (i = 0; i < m; i++) {
            f32 x, lo, bp, y, nz = noise_s(&v->u[0]);
            switch (algo) {
            case 0: x = (saw_bl(p[0], inc[0]) + saw_bl(p[1], inc[1])) * 0.4f + (saw_bl(p[2], inc[2]) + saw_bl(p[3], inc[3])) * 0.4f * cl +
                        tsin(p[4]) * 0.5f * md; break;
            case 1: x = saw_bl(p[0], inc[0]) * 0.3f + (saw_bl(p[1], inc[1]) + saw_bl(p[2], inc[2]) + saw_bl(p[3], inc[3]) +
                        saw_bl(p[4], inc[4]) + saw_bl(p[5], inc[5])) * 0.14f * cl; break;
            case 2: x = vwave(w, p[0], inc[0]) * 0.7f + vwave(w, p[1], inc[1]) * 0.6f * cl + 0.2f * tsin(p[2]); break;
            case 3: {
                f32 ob = 4.0f * absf(p[2] - 0.5f) - 1.0f;
                inc[0] = d * (1.0f + 0.35f * pm * ob);
                x = saw_bl(p[0], inc[0]) * 0.45f + pulse_bl(p[1], inc[1], 0.3f + 0.2f * ob) * 0.4f + saw_bl(p[3], inc[3]) * 0.3f * cl;
                break;
            }
            case 4: x = pulse_bl(p[0], inc[0], 0.12f + 0.3f * md) * 0.5f + pulse_bl(p[1], inc[1], 0.5f) * 0.3f + pulse_bl(p[2], inc[2], 0.25f) * 0.4f * cl; break;
            case 5: x = saw_bl(p[0], inc[0]) * 0.55f + pulse_bl(p[1], inc[1], 0.4f) * 0.45f + 0.4f * tsin(p[2]); break;
            case 6: x = (saw_bl(p[0], inc[0]) + (saw_bl(p[1], inc[1]) + saw_bl(p[2], inc[2])) * cl) * 0.3f +
                        (nz * 0.7f + pulse_bl(p[3], inc[3], 0.3f)) * exp2fx(-t * 45.0f) * (0.3f + 1.5f * md); break;
            default: {
                f32 wr = 0.15f + 0.6f * md, wv = 0.1f + 0.9f * md;
                x = saw_bl(p[0], inc[0]) * 0.4f + pulse_bl(p[1], inc[1], 0.5f + 0.35f * tsin(t * 0.8f)) * 0.3f + saw_bl(p[5], inc[5]) * 0.3f * cl +
                    pulse_bl(p[2], inc[2], 0.5f) * 0.15f + saw_bl(p[2], inc[2]) * wr * 0.5f +
                    (vwave(w, p[3], inc[3]) + vwave(w, p[4], inc[4]) * cl) * wv * 0.4f;
                break;
            }
            }
            SVF_TICK(fa, &v->s[0], x, lo, bp);
            SVF_TICK(fb, &v->s[2], lo, lo, bp);
            y = lo;
            if (fm) {
                f32 l2, b2, l3, b3;
                SVF_TICK(f1, &v->s[4], x, l2, b2);
                SVF_TICK(f2, &v->s[6], x, l3, b3);
                y = 0.35f * lo + (b2 + 0.7f * b3) * f1.k * 2.0f;
            }
            y = softclip(y * drv) * (0.9f + 0.1f / (drv + 0.5f));
            if (algo == 4) y = (f32)ifloor(y * 4.0f + 0.5f) * 0.25f;         /* the MT-65's few DAC steps */
            out[j + i] = y * lv;
            for (k = 0; k < 6; k++) { p[k] += inc[k]; if (p[k] >= 1.0f) p[k] -= 1.0f; }
        }
    }
    for (k = 0; k < 6; k++) v->ph[k] = p[k];
}

/* ---- picture ---------------------------------------------------------------------------- */
#define HY 146.0f                                /* the horizon */
#define HX 112.0f                                /* the halo's centre */
#define HYC 104.0f
#define BX 172.0f                                /* the 8 ball */
#define BY 108.0f
static f32 jag[24], pc[10], pop, popv, fa_, fv_, ft_, ray, lev_s;
static int inited, hits;
static uint32_t seen_n;

/* the neon halo behind the figure: n sides, edge pushed by FUZZ */
static APART void halo(int n, f32 fz, f32 gl, f32 a)
{
    f32 pts[48], r;
    int i;
    for (i = 0; i < n; i++) {
        r = 48.0f * (1.0f + 0.25f * fz * (jag[i] - 0.5f) * 2.0f);
        pts[i * 2] = HX + r * cos_turns((f32)i / (f32)n);
        pts[i * 2 + 1] = HYC + r * sin_turns((f32)i / (f32)n);
    }
    g_disc(HX, HYC, 46.0f, (0.3f + 0.3f * gl) * a);
    g_poly(pts, n, 1, 1.5f, (0.75f + 0.25f * gl) * a);
    g_ellipse(HX, HYC, 41.0f, 41.0f, 1.2f, (0.2f + 0.25f * gl) * a);
}

/* a perspective floor: lines go to the vanishing point on the horizon, the rest slide towards us in steps */
static APART void grid(f32 t, f32 a)
{
    int i;
    f32 off = (f32)(int)(t * 3.0f) * (1.0f / 24.0f);
    g_line(0.0f, HY, 240.0f, HY, 1.4f, 0.8f * a);
    for (i = -4; i <= 4; i++)
        g_line(HX + (f32)i * 6.0f, HY, HX + (f32)i * 50.0f, 244.0f, 1.1f, 0.4f * a);
    for (i = 0; i < 6; i++) {
        f32 p = fractf(off + (f32)i * (1.0f / 6.0f));
        g_line(0.0f, HY + 98.0f * p * p, 240.0f, HY + 98.0f * p * p, 1.1f, (0.2f + 0.45f * p) * a);
    }
}

/* the silhouette, cut out of whatever is behind it, and the ball it holds out */
static APART void figure(f32 gl, f32 a)
{
    static const f32 coat[] = {86, 200, 94, 118, 104, 104, 116, 104, 126, 118, 134, 200};
    int i;
    f32 by = BY + pop * 2.0f;
    g_mode(G_PAINT);
    g_disc(110.0f, 90.0f, 9.5f, 0.0f);
    g_fill(coat, 6, 0.0f);
    g_line(122.0f, 118.0f, 154.0f, 110.0f, 6.0f, 0.0f);
    g_mode(G_MAX);
    g_glow(BX, by, 30.0f, (0.2f + 0.3f * gl + 0.3f * sat(ray)) * a);
    g_disc(BX, by, 16.0f, 0.14f * a);
    g_ring(BX, by, 16.0f, 1.6f, 0.9f * a);
    g_disc(BX - 7.0f, by - 8.0f, 2.0f, 0.6f * a);
    g_ring(BX, by, 7.5f, 1.3f, 0.9f * a);
    {
        f32 tr[6];
        for (i = 0; i < 3; i++) {
            tr[i * 2] = BX + 5.0f * cos_turns(fa_ + 0.25f + (f32)i * (1.0f / 3.0f));
            tr[i * 2 + 1] = by + 5.0f * sin_turns(fa_ + 0.25f + (f32)i * (1.0f / 3.0f));
        }
        g_fill(tr, 3, 0.85f * a);
    }
    g_line(122.0f, 118.0f, 154.0f, 110.0f, 1.0f, 0.0f);
}

static SMALL void change_draw(const Vis *vis)
{
    int algo = (vis->algo_t < 0.5f ? vis->algo_prev : vis->algo) & 7, i, n;
    f32 dt = vis->dt, t = vis->t, fz = vis->k[0], sn = vis->k[1], gl = vis->k[2], cr = vis->k[3];
    f32 a = 0.3f + 0.7f * absf(2.0f * vis->algo_t - 1.0f), lev;
    uint32_t *rg = vis->rng;

    if (vis->fresh || !inited) {
        inited = 1; seen_n = vis->notes; hits = 0; ray = 0.0f; fa_ = fv_ = ft_ = 0.0f;
        for (i = 0; i < 24; i++) jag[i] = rng_f(rg);
        for (i = 0; i < 10; i++) pc[i] = 0.5f;
    }
    lev_s += (vis->level - lev_s) * minf(1.0f, dt * 8.0f);
    lev = sat(lev_s * 2.0f);
    if (vis->notes != seen_n) {
        seen_n = vis->notes; popv += 1.6f; ray = 1.0f; ft_ += 0.5f; hits++;
        for (i = 0; i < 24; i++) jag[i] = rng_f(rg);
        for (i = 9; i > 0; i--) pc[i] = pc[i - 1];
        pc[0] = fractf(vis->last_pitch * (1.0f / 12.0f));
    }
    spring_z(&pop, &popv, 0.0f, 18.0f, 0.3f, dt);
    spring_z(&fa_, &fv_, ft_, 6.0f + 16.0f * sn, 0.35f, dt);
    ray = maxf(0.0f, ray - dt * 1.2f);
    n = iclamp(24 - (int)(cr * 19.0f), 5, 24);

    halo(n, fz, gl, 1.0f);
    grid(t, 1.0f);
    figure(gl, 1.0f);
    switch (algo) {
    case 0:                                      /* rays burst out of the halo on a note */
        if (ray > 0.02f)
            for (i = 0; i < 8; i++) {
                f32 an = (f32)i * 0.125f + 0.0625f, r0 = 54.0f, r1 = 54.0f + 16.0f * ray;
                g_line(HX + r0 * cos_turns(an), HYC + r0 * sin_turns(an), HX + r1 * cos_turns(an), HYC + r1 * sin_turns(an), 1.3f, 0.7f * ray * a);
            }
        break;
    case 1:                                      /* vocoder bars */
        for (i = 0; i < 8; i++) {
            f32 h = (f32)((int)(4.0f + 26.0f * lev * sat(0.5f + 0.5f * tsin(t * 3.0f + (f32)i * 0.19f))) & ~3);
            g_rect(168.0f + 8.0f * (f32)i, 236.0f - h, 6.0f, h, 0.7f * a);
        }
        break;
    case 2:                                      /* rain */
        for (i = 0; i < 14; i++) {
            f32 p = fractf(t * 0.9f + (f32)i * 0.37f), x = fractf((f32)i * 0.618034f) * 240.0f;
            g_line(x, p * 244.0f - 6.0f, x - 3.0f, p * 244.0f + 4.0f, 1.0f, 0.3f * a);
        }
        break;
    case 3:                                      /* a boss bar that loses a segment a note */
        g_poly((const f32[]){40.0f, 12.0f, 200.0f, 12.0f, 200.0f, 24.0f, 40.0f, 24.0f}, 4, 1, 1.3f, 0.6f * a);
        for (i = 0; i < 12 - hits % 13; i++) g_rect(43.0f + 13.0f * (f32)i, 15.0f, 11.0f, 6.0f, 0.8f * a);
        break;
    case 4: {                                    /* invaders marching in two steps */
        int sp2 = ((int)(t * 2.0f)) & 1;
        for (i = 0; i < 5; i++) {
            f32 x = 50.0f + 28.0f * (f32)i + 6.0f * (f32)sp2;
            g_rect(x, 16.0f, 12.0f, 6.0f, 0.75f * a);
            g_rect(x + 2.0f, 12.0f, 8.0f, 4.0f, 0.75f * a);
            g_rect(x + (sp2 ? 0.0f : 2.0f), 22.0f, 3.0f, 4.0f, 0.75f * a);
            g_rect(x + (sp2 ? 9.0f : 7.0f), 22.0f, 3.0f, 4.0f, 0.75f * a);
        }
        break;
    }
    case 5:                                      /* the bass shocks the floor */
        if (ray > 0.02f) {
            f32 rr = 20.0f + (1.0f - ray) * 110.0f;
            g_ellipse(HX, 196.0f, rr, rr * 0.25f, 1.5f, 0.8f * ray * a);
        }
        break;
    case 6:                                      /* stars */
        for (i = 0; i < 10; i++) {
            f32 x = fractf((f32)i * 0.7548777f + 0.1f) * 230.0f + 5.0f, y = 8.0f + fractf((f32)i * 0.5698403f) * 40.0f;
            g_disc(x, y, 1.0f + (f32)(((int)(t * 2.0f) + i) & 3) * 0.4f, 0.8f * a);
        }
        break;
    default:                                     /* the auto-tune staircase: every note snaps to a line */
        for (i = 0; i < 5; i++) g_line(20.0f, 14.0f + 8.0f * (f32)i, 220.0f, 14.0f + 8.0f * (f32)i, 1.0f, 0.2f * a);
        {
            f32 pts[40];
            for (i = 0; i < 10; i++) {
                f32 y = 14.0f + 8.0f * (f32)(int)(pc[9 - i] * 4.99f);
                pts[i * 4] = 20.0f + 20.0f * (f32)i;
                pts[i * 4 + 1] = y;
                pts[i * 4 + 2] = 40.0f + 20.0f * (f32)i;
                pts[i * 4 + 3] = y;
            }
            g_poly(pts, 20, 0, 1.6f, 0.85f * a);
        }
        break;
    }
}

const InstDef inst_change = {
    "CHANGE",
    {40, 225, 255},
    {"SPREAD", "SNAP", "CUTOFF", "MOD"},
    {"CHANGE", "CLIMAX", "HALFLIF", "GOFORIT", "RUNNER", "GLOOM", "ONANDON", "ENDBEGN"},
    {{50, 50, 20, 15}, 0, {0, 50, 100, 80}, {0, 55, 0, 0}, {0, 3, 18, 50}, {0, 3, 1, 60}, {0, 0, 0}},
    0.27f,
    change_block, change_note, change_render, 0, change_draw,
};
