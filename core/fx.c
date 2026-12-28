/* h1 - the shared effects: TONE (one knob, low-pass below the middle and high-pass above),
 * ECHO (tempo-synced ping-pong, run at half rate so 1.5 s fits in 64 KB) and SPACE (a small
 * comb/all-pass reverb). DRIVE, CRUSH, PHASER, CHORUS, WIDTH, TREMOLO, PAN and DUCK go with them, each
 * 0..100 and, at 0, not run at all (no work, the signal untouched). The pages COLOR, MOTION and SPACE
 * show them by role (ui.c). */
#include "internal.h"
#include "dsp.h"

#define ECHO_N 32768u
static int16_t echo_buf[ECHO_N] H1_POOL;
static uint32_t echo_w;
static f32 echo_t = 4000.0f, echo_lp, echo_ol, echo_or;
static f32 send_s, fb_s, wet_s, room_s;

#define NCOMB 4
#define NAP 2
static const uint16_t COMB_LEN[NCOMB] = {1116, 1188, 1277, 1356};
static const uint16_t AP_LEN[NAP] = {556, 441};
#define STEREO_SPREAD 23
#define REV_TOTAL ((1116 + 1188 + 1277 + 1356) * 2 + NCOMB * STEREO_SPREAD + (556 + 441) * 2 + NAP * STEREO_SPREAD)
static f32 rev_buf[REV_TOTAL] H1_POOL;
static f32 *comb_b[2][NCOMB], *ap_b[2][NAP];
static uint16_t comb_n[2][NCOMB], ap_n[2][NAP], comb_i[2][NCOMB], ap_i[2][NAP];
static f32 comb_f[2][NCOMB];

static f32 tone_s[2][2], tone_k = 1.0f;
static int tone_mode;
static f32 SRf = 44100.0f;

void fx_init(f32 sr)
{
    f32 *p = rev_buf;
    int c, i;
    SRf = sr;
    for (c = 0; c < 2; c++) {
        for (i = 0; i < NCOMB; i++) {
            comb_b[c][i] = p;
            comb_n[c][i] = (uint16_t)(COMB_LEN[i] + c * STEREO_SPREAD);
            p += comb_n[c][i];
        }
        for (i = 0; i < NAP; i++) {
            ap_b[c][i] = p;
            ap_n[c][i] = (uint16_t)(AP_LEN[i] + c * STEREO_SPREAD);
            p += ap_n[c][i];
        }
    }
}

/* The read position is worked out in whole samples first and only the fraction is a float:
 * echo_w counts up for as long as the unit is on, and (f32)echo_w - delay lost the fraction
 * after about 13 minutes, then whole samples, so the echo went grainy until a restart. */
static inline f32 echo_read(f32 delay)
{
    int32_t d = ifloor(delay);
    f32 fr = 1.0f - (delay - (f32)d), a, b;
    uint32_t i = echo_w - (uint32_t)d - 1u;      /* pos = echo_w - delay = i + fr */
    a = (f32)echo_buf[i & (ECHO_N - 1u)];
    b = (f32)echo_buf[(i + 1u) & (ECHO_N - 1u)];
    return (a + (b - a) * fr) * (1.0f / 32768.0f);
}


/* ---- DRIVE, CRUSH, PHASER, CHORUS, WIDTH, TREMOLO, PAN, DUCK --------------------------------
 * Every amount is smoothed once per control block (so a knob never steps) and what it drives is
 * ramped linearly across the block. At 0 the smoothed amount is snapped to exactly 0 and the effect
 * is not run: the signal goes through untouched and nothing costs. */
#define CH_N 1024u                               /* the chorus delay lines: 23 ms each at 44.1 kHz, 4 KB in all */
static int16_t ch_buf[2][CH_N] H1_POOL;
static uint32_t ch_w;
static f32 ch_ph, ch_d0[2], ch_wm, ch_fb;
static f32 ph_ph, ph_a0[2], ph_z[2][4], ph_y[2], ph_wm;
static f32 dr_g, dr_c, dr_m;
static f32 cr_ph, cr_hold[2], cr_pre[2], cr_post[2], cr_wm;
static f32 wd_lp, wd_z, wd_g, wd_q;
static f32 tr_ph, tr_g, pn_ph, pn_g[2];
static f32 dk_env, dk_g;
/* the smoothed amounts, 0..1: drive, chorus, phaser, crush (fx2's order), width, tremolo, pan, duck (fx3's) */
static f32 s_amt[8];
static uint8_t s_on[8];                          /* and whether each ran in the block before */

static inline f32 fx_smooth(int k, f32 target)
{
    f32 *s = &s_amt[k];
    *s += (target - *s) * 0.08f;
    if (target <= 0.0f && *s < 0.001f)
        *s = 0.0f;
    return *s;
}

/* DRIVE: tanh-like saturation (a rational, flat past +-3), with the gain made up for: the output is
 * scaled so a signal around 0.4 comes out as loud as it went in, so more drive is more harmonics and
 * sustain, not just more level. The wet comes in over the first fifth of the knob. */
static inline f32 drive_shape(f32 v)
{
    f32 t = v > 3.0f ? 3.0f : v < -3.0f ? -3.0f : v, t2 = t * t;
    return t * (27.0f + t2) / (27.0f + 9.0f * t2);
}

static void fx_drive(f32 *l, f32 *r, f32 s, int fresh)
{
    f32 g1 = 1.0f + 11.0f * s * s, c1 = 0.4f / drive_shape(0.4f * g1), m1 = s * 5.0f > 1.0f ? 1.0f : s * 5.0f;
    f32 dg, dc, dm;
    int n;
    if (fresh) {
        dr_g = 1.0f; dr_c = 1.0f; dr_m = 0.0f;
    }
    dg = (g1 - dr_g) * (1.0f / CTRL);
    dc = (c1 - dr_c) * (1.0f / CTRL);
    dm = (m1 - dr_m) * (1.0f / CTRL);
    for (n = 0; n < CTRL; n++) {
        f32 a = l[n], b = r[n];
        dr_g += dg; dr_c += dc; dr_m += dm;
        l[n] = a + (drive_shape(a * dr_g) * dr_c - a) * dr_m;
        r[n] = b + (drive_shape(b * dr_g) * dr_c - b) * dr_m;
    }
}

/* CRUSH: sample-rate reduction (a hold of 1 to 16 samples) and bit reduction (about 11 bits down to 3.5),
 * the input low-passed below the new Nyquist before the hold, so the fold-back is what a cheap sampler
 * makes of it and not harsh hash, and the stairs smoothed once more after it. */
static void fx_crush(f32 *l, f32 *r, f32 s, int fresh)
{
    f32 hold = 1.0f + 15.0f * s * s, inv = 1.0f / hold;
    f32 q = exp2fx(10.0f - 7.5f * s), iq = 1.0f / q;
    f32 kp = 1.0f - exp2fx(-H1_TAU * 0.45f * inv * 1.442695f), ko = 1.0f - exp2fx(-H1_TAU * 0.9f * inv * 1.442695f);
    f32 m1 = s * 5.0f > 1.0f ? 1.0f : s * 5.0f, dm;
    int n;
    if (fresh)
        cr_wm = 0.0f;
    dm = (m1 - cr_wm) * (1.0f / CTRL);
    for (n = 0; n < CTRL; n++) {
        f32 a = l[n], b = r[n];
        cr_pre[0] += (a - cr_pre[0]) * kp;
        cr_pre[1] += (b - cr_pre[1]) * kp;
        cr_ph += inv;
        if (cr_ph >= 1.0f) {
            cr_ph -= 1.0f;
            cr_hold[0] = (f32)ifloor(cr_pre[0] * q + 0.5f) * iq;
            cr_hold[1] = (f32)ifloor(cr_pre[1] * q + 0.5f) * iq;
        }
        cr_post[0] += (cr_hold[0] - cr_post[0]) * ko;
        cr_post[1] += (cr_hold[1] - cr_post[1]) * ko;
        cr_wm += dm;
        l[n] = a + (cr_post[0] - a) * cr_wm;
        r[n] = b + (cr_post[1] - b) * cr_wm;
    }
    for (n = 0; n < 2; n++) {                    /* in silence the two low-passes decay into denormals: flush them */
        if (cr_pre[n] > -1e-15f && cr_pre[n] < 1e-15f) cr_pre[n] = 0.0f;
        if (cr_post[n] > -1e-15f && cr_post[n] < 1e-15f) cr_post[n] = 0.0f;
    }
}

/* PHASER: four first-order all-passes a channel, swept 250 Hz to 3 kHz by a slow LFO (the right
 * channel a quarter turn behind), with feedback from the last stage into the first that grows with the knob. */
static void fx_phaser(f32 *l, f32 *r, f32 s, int fresh)
{
    f32 *c[2] = {l, r}, a1[2], da[2], fbk = 0.7f * s, wm1 = 0.5f * (s * 4.0f > 1.0f ? 1.0f : s * 4.0f), dwm;
    int n, k, i;
    ph_ph += (0.15f + 0.45f * s) * (f32)CTRL / SRf;
    ph_ph -= (f32)ifloor(ph_ph);
    for (k = 0; k < 2; k++) {
        f32 fc = 250.0f * exp2fx(3.6f * (0.5f + 0.5f * tsin(ph_ph + 0.25f * (f32)k)));
        f32 w = 3.14159265f * fc / SRf;
        a1[k] = (1.0f - w) / (1.0f + w);
    }
    if (fresh) {
        for (k = 0; k < 2; k++) {
            ph_a0[k] = a1[k];
            ph_y[k] = 0.0f;
            for (i = 0; i < 4; i++)
                ph_z[k][i] = 0.0f;
        }
        ph_wm = 0.0f;
    }
    for (k = 0; k < 2; k++)
        da[k] = (a1[k] - ph_a0[k]) * (1.0f / CTRL);
    dwm = (wm1 - ph_wm) * (1.0f / CTRL);
    for (n = 0; n < CTRL; n++) {
        ph_wm += dwm;
        for (k = 0; k < 2; k++) {
            f32 in = c[k][n], x = in + ph_y[k] * fbk + 1e-18f, y;
            ph_a0[k] += da[k];
            for (i = 0; i < 4; i++) {
                y = ph_a0[k] * x + ph_z[k][i];
                ph_z[k][i] = x - ph_a0[k] * y;
                x = y;
            }
            ph_y[k] = x;
            c[k][n] = in + (x - in) * ph_wm;
        }
    }
}

/* CHORUS: a short modulated delay a channel (int16 line, linear read), the two LFOs a quarter turn
 * apart. Up the knob the delay shortens (12 ms to 3 ms), the sweep slows and feedback comes in past
 * 40: it turns from a chorus into a flanger. */
static void fx_chorus(f32 *l, f32 *r, f32 s, int fresh)
{
    f32 *c[2] = {l, r}, d1[2], dd[2], centre = 12.0f - 9.0f * s * s, depth = 3.0f * (1.0f - 0.5f * s);
    f32 fb1 = s > 0.4f ? (s - 0.4f) : 0.0f, wm1 = 0.5f * (s * 4.0f > 1.0f ? 1.0f : s * 4.0f), dwm, dfb;
    int n, k, i;
    ch_ph += (0.9f - 0.6f * s * s) * (f32)CTRL / SRf;
    ch_ph -= (f32)ifloor(ch_ph);
    for (k = 0; k < 2; k++) {
        d1[k] = (centre + depth * tsin(ch_ph + 0.25f * (f32)k)) * 0.001f * SRf;
        if (d1[k] > (f32)(CH_N - 4u)) d1[k] = (f32)(CH_N - 4u);
        if (d1[k] < 2.0f) d1[k] = 2.0f;
    }
    if (fresh) {
        for (k = 0; k < 2; k++) {
            ch_d0[k] = d1[k];
            for (i = 0; i < (int)CH_N; i++)
                ch_buf[k][i] = 0;
        }
        ch_wm = 0.0f;
        ch_fb = 0.0f;
    }
    for (k = 0; k < 2; k++)
        dd[k] = (d1[k] - ch_d0[k]) * (1.0f / CTRL);
    dwm = (wm1 - ch_wm) * (1.0f / CTRL);
    dfb = (fb1 - ch_fb) * (1.0f / CTRL);
    for (n = 0; n < CTRL; n++) {
        ch_wm += dwm;
        ch_fb += dfb;
        for (k = 0; k < 2; k++) {
            f32 in = c[k][n], d, fr, a, b, y, w;
            int32_t di;
            uint32_t j;
            ch_d0[k] += dd[k];
            d = ch_d0[k];
            di = ifloor(d);
            fr = 1.0f - (d - (f32)di);
            j = ch_w - (uint32_t)di - 1u;
            a = (f32)ch_buf[k][j & (CH_N - 1u)];
            b = (f32)ch_buf[k][(j + 1u) & (CH_N - 1u)];
            y = (a + (b - a) * fr) * (1.0f / 32768.0f);
            w = (in + y * ch_fb) * 32768.0f;
            ch_buf[k][ch_w & (CH_N - 1u)] = (int16_t)(w > 32767.0f ? 32767.0f : w < -32768.0f ? -32768.0f : w);
            c[k][n] = in + (y - in) * ch_wm;
        }
        ch_w++;
    }
}

/* WIDTH: the difference between the channels is scaled up, and a little of the middle, above the bass
 * and turned in phase by an all-pass, is added to one side and taken from the other, so a mono sound
 * spreads too. What goes to one side leaves the other: the mono sum is unchanged. */
static void fx_width(f32 *l, f32 *r, f32 s, int fresh)
{
    f32 kh = 1.0f - exp2fx(-H1_TAU * 250.0f * 1.442695f / SRf), w = 3.14159265f * 900.0f / SRf;
    f32 c = (1.0f - w) / (1.0f + w), dg, dq;
    int n;
    if (fresh) {
        wd_lp = wd_z = wd_q = 0.0f;
        wd_g = 1.0f;
    }
    dg = (1.0f + s - wd_g) * (1.0f / CTRL);
    dq = (0.6f * s - wd_q) * (1.0f / CTRL);
    for (n = 0; n < CTRL; n++) {
        f32 m = (l[n] + r[n]) * 0.5f, side = (l[n] - r[n]) * 0.5f, x, y;
        wd_lp += (m - wd_lp) * kh;
        x = m - wd_lp;
        y = c * x + wd_z;
        wd_z = x - c * y;
        wd_g += dg; wd_q += dq;
        side = side * wd_g + y * wd_q;
        l[n] = m + side;
        r[n] = m - side;
    }
    if (wd_lp > -1e-15f && wd_lp < 1e-15f) wd_lp = 0.0f;   /* (silence: no denormals) */
    if (wd_z > -1e-15f && wd_z < 1e-15f) wd_z = 0.0f;
}

/* TREMOLO: the level dips once every eighth note, deeper up the knob. PAN: the sound goes from side to
 * side once every two beats, further up the knob. Both gains are worked out once a block and ramped
 * across it; both start at the top of their swing's quiet end (no change), so neither steps in. */
static void fx_tremolo(f32 *l, f32 *r, f32 s, f32 bpm, int fresh)
{
    f32 d;
    int n;
    if (fresh) {
        tr_ph = 0.0f;
        tr_g = 1.0f;
    }
    tr_ph += bpm * (2.0f / 60.0f) * (f32)CTRL / SRf;
    tr_ph -= (f32)ifloor(tr_ph);
    d = (1.0f - s * (0.5f - 0.5f * tsin(tr_ph + 0.25f)) - tr_g) * (1.0f / CTRL);
    for (n = 0; n < CTRL; n++) {
        tr_g += d;
        l[n] *= tr_g;
        r[n] *= tr_g;
    }
}

static void fx_pan(f32 *l, f32 *r, f32 s, f32 bpm, int fresh)
{
    f32 pos, dl, dr;
    int n;
    if (fresh) {
        pn_ph = 0.0f;
        pn_g[0] = pn_g[1] = 1.0f;
    }
    pn_ph += bpm * (0.5f / 60.0f) * (f32)CTRL / SRf;
    pn_ph -= (f32)ifloor(pn_ph);
    pos = 0.95f * s * tsin(pn_ph);
    dl = ((pos > 0.0f ? 1.0f - pos : 1.0f) - pn_g[0]) * (1.0f / CTRL);
    dr = ((pos < 0.0f ? 1.0f + pos : 1.0f) - pn_g[1]) * (1.0f / CTRL);
    for (n = 0; n < CTRL; n++) {
        pn_g[0] += dl;
        pn_g[1] += dr;
        l[n] *= pn_g[0];
        r[n] *= pn_g[1];
    }
}

/* DUCK: the gain of the echo's and the reverb's returns, from the level of the dry sound going into them:
 * a quick follower down, a slow one (about 0.2 s) back up, so the tail swells in as the notes stop. */
static f32 duck_gain(const f32 *l, const f32 *r, f32 s, int fresh)
{
    f32 peak = 0.0f;
    int n;
    if (fresh) {
        dk_env = 0.0f;
        dk_g = 1.0f;
    }
    for (n = 0; n < CTRL; n++)
        peak = maxf(peak, maxf(absf(l[n]), absf(r[n])));
    dk_env += (peak - dk_env) * (peak > dk_env ? 0.25f : 0.004f);
    if (dk_env < 1e-9f)
        dk_env = 0.0f;
    return 1.0f - 0.9f * s * sat((dk_env - 0.004f) * 6.0f);
}

static void fx_time(f32 *l, f32 *r, const InstParams *ip, f32 bpm);

/* One effect, if its smoothed amount (e_) is above zero; remembers whether it ran so it starts clean. */
#define FX_RUN(k, amount, call) do { f32 e_ = fx_smooth(k, (f32)(amount) * 0.01f); \
    if (e_ > 0.0f) { int fresh_ = !s_on[k]; call; s_on[k] = 1; } else s_on[k] = 0; } while (0)

/* The chain: DRIVE, CRUSH, TONE, PHASER, CHORUS, WIDTH, TREMOLO, PAN, ECHO, SPACE (DUCK on what those two
 * return). What makes harmonics or folds the
 * spectrum back (DRIVE, CRUSH) goes first, on the dry sound, and TONE comes after so a dark TONE also
 * tames what they made. The phase and delay modulation (PHASER, CHORUS) work on that finished tone and
 * ahead of the time effects, so ECHO repeats and SPACE reverberates the swept sound rather than
 * sweeping its own tail. The level and the place (WIDTH, TREMOLO, PAN) move the finished sound, WIDTH
 * first so it does not undo what PAN does. SPACE is last, as before. fx2: four amounts 0..100 (drive,
 * chorus, phaser, crush), fx3: four more (width, tremolo, pan, duck); 0 for none. */
void fx_block(f32 *l, f32 *r, const InstParams *ip, const uint8_t *fx2, const uint8_t *fx3, f32 bpm)
{
    f32 t;
    int n, c;

    static const uint8_t none[4];
    const uint8_t *f2 = fx2 ? fx2 : none, *f3 = fx3 ? fx3 : none;

    FX_RUN(0, f2[0], fx_drive(l, r, e_, fresh_));
    FX_RUN(3, f2[3], fx_crush(l, r, e_, fresh_));

    /* TONE */
    t = (f32)ip->fx[3] * 0.01f;
    if (t < 0.47f) {
        tone_mode = 1;
        tone_k = onepole_k(1.0f / (H1_TAU * 180.0f * exp2fx(t / 0.47f * 6.7f)), SRf);
    } else if (t > 0.53f) {
        tone_mode = 2;
        tone_k = onepole_k(1.0f / (H1_TAU * 20.0f * exp2fx((t - 0.53f) / 0.47f * 7.2f)), SRf);
    } else
        tone_mode = 0;
    if (tone_mode)
        for (n = 0; n < CTRL; n++) {
            f32 a = l[n], b = r[n];
            tone_s[0][0] += (a - tone_s[0][0]) * tone_k;
            tone_s[0][1] += (tone_s[0][0] - tone_s[0][1]) * tone_k;
            tone_s[1][0] += (b - tone_s[1][0]) * tone_k;
            tone_s[1][1] += (tone_s[1][0] - tone_s[1][1]) * tone_k;
            if (tone_mode == 1) {
                l[n] = tone_s[0][1];
                r[n] = tone_s[1][1];
            } else {
                l[n] = a - tone_s[0][1];
                r[n] = b - tone_s[1][1];
            }
        }
    else
        for (c = 0; c < 2; c++)
            tone_s[c][0] = tone_s[c][1] = (c ? r[CTRL - 1] : l[CTRL - 1]);

    FX_RUN(2, f2[2], fx_phaser(l, r, e_, fresh_));
    FX_RUN(1, f2[1], fx_chorus(l, r, e_, fresh_));
    FX_RUN(4, f3[0], fx_width(l, r, e_, fresh_));
    FX_RUN(5, f3[1], fx_tremolo(l, r, e_, bpm, fresh_));
    FX_RUN(6, f3[2], fx_pan(l, r, e_, bpm, fresh_));

    {   /* ECHO and SPACE; with DUCK, what they added is taken at a lower gain */
        f32 amt = fx_smooth(7, (f32)f3[3] * 0.01f);
        if (amt > 0.0f) {
            f32 dry[2][CTRL], to = duck_gain(l, r, amt, !s_on[7]), d = (to - dk_g) * (1.0f / CTRL);
            for (n = 0; n < CTRL; n++) {
                dry[0][n] = l[n];
                dry[1][n] = r[n];
            }
            fx_time(l, r, ip, bpm);
            for (n = 0; n < CTRL; n++) {
                dk_g += d;
                l[n] = dry[0][n] + (l[n] - dry[0][n]) * dk_g;
                r[n] = dry[1][n] + (r[n] - dry[1][n]) * dk_g;
            }
            s_on[7] = 1;
        } else {
            fx_time(l, r, ip, bpm);
            s_on[7] = 0;
        }
    }
}

static void fx_time(f32 *l, f32 *r, const InstParams *ip, f32 bpm)
{
    static const f32 DIV[8] = {0.125f, 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};   /* in beats */
    f32 x, send, fb, tgt, wet, room;
    int n, c, i;

    /* ECHO */
    x = (f32)ip->fx[0] * 0.01f;
    send = x * 0.85f;
    fb = x > 0.0f ? 0.22f + 0.56f * x : 0.0f;
    tgt = DIV[ip->fx[1] & 7] * 60.0f / bpm * SRf * 0.5f;
    while (tgt > 15800.0f)
        tgt *= 0.5f;
    if (tgt < 24.0f)
        tgt = 24.0f;
    for (n = 0; n < CTRL; n += 2) {
        f32 in, tl, tr, w;
        send_s += (send - send_s) * 0.02f;
        fb_s += (fb - fb_s) * 0.02f;
        echo_t += (tgt - echo_t) * 0.0012f;
        in = (l[n] + r[n] + l[n + 1] + r[n + 1]) * 0.25f * send_s;
        tl = echo_read(echo_t);
        tr = echo_read(echo_t * 2.0f);
        echo_lp += (tr * fb_s - echo_lp) * 0.42f;
        w = softclip(in + echo_lp) * 32767.0f;
        echo_buf[echo_w & (ECHO_N - 1u)] = (int16_t)w;
        echo_w++;
        l[n] += (echo_ol + tl) * 0.5f;
        r[n] += (echo_or + tr) * 0.5f;
        l[n + 1] += tl;
        r[n + 1] += tr;
        echo_ol = tl;
        echo_or = tr;
    }

    /* SPACE */
    x = (f32)ip->fx[2] * 0.01f;
    wet = x * (0.25f + 0.55f * x);
    room = 0.74f + 0.235f * x;
    if (x <= 0.0f && wet_s < 0.0005f)
        return;
    for (n = 0; n < CTRL; n++) {
        f32 in, o[2];
        wet_s += (wet - wet_s) * 0.002f;
        room_s += (room - room_s) * 0.002f;
        in = (l[n] + r[n]) * 0.03f + 1e-18f;
        for (c = 0; c < 2; c++) {
            f32 acc = 0.0f;
            for (i = 0; i < NCOMB; i++) {
                f32 *b = comb_b[c][i];
                uint16_t k = comb_i[c][i];
                f32 y = b[k];
                comb_f[c][i] = y * 0.68f + comb_f[c][i] * 0.32f;
                b[k] = in + comb_f[c][i] * room_s;
                if (++k >= comb_n[c][i]) k = 0;
                comb_i[c][i] = k;
                acc += y;
            }
            for (i = 0; i < NAP; i++) {
                f32 *b = ap_b[c][i];
                uint16_t k = ap_i[c][i];
                f32 y = b[k];
                b[k] = acc + y * 0.5f;
                acc = y - acc;
                if (++k >= ap_n[c][i]) k = 0;
                ap_i[c][i] = k;
            }
            o[c] = acc;
        }
        l[n] += o[0] * wet_s * 2.2f;
        r[n] += o[1] * wet_s * 2.2f;
    }
}
