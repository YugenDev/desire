/* The three effects pages (COLOR, MOTION, SPACE) and the four effects they added: WIDTH, TREMOLO, PAN and
 * DUCK, on the core alone. Run by tests/run_tests.sh.
 *
 *   effects     each new one changes the sound when up; at 0 (and after being turned back down) the signal
 *               comes out bit for bit as it went in; no denormals after a silence; no clicks on a jump
 *   navigation  FX cycles COLOR, MOTION, SPACE, home; titles, control names, storage; SELECT reaches all three
 *   state       version 11; version 10 and 9 states load with the new effects off; FX ALL; resets */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"
#include "../core/dsp.h"

void fx_init(f32 sr);
void fx_block(f32 *l, f32 *r, const InstParams *ip, const uint8_t *fx2, const uint8_t *fx3, f32 bpm);

static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static uint32_t ms;
static void go(int msec)
{
    static int32_t out[512];
    int blocks = msec * 441 / 2560 + 1, i;
    for (i = 0; i < blocks; i++) {
        h1_render(out, 256);
        if (i % 3 == 0)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(40); h1_button(b, 0); go(40); }

static long tpos;
static void source(f32 *l, f32 *r, int mono)
{
    int n;
    for (n = 0; n < CTRL; n++, tpos++) {
        f32 t = (f32)tpos / 44100.0f;
        l[n] = 0.30f * sinf(6.2831853f * 220.0f * t) + 0.12f * sinf(6.2831853f * 1730.0f * t);
        r[n] = mono ? l[n] : 0.28f * sinf(6.2831853f * 330.0f * t) + 0.10f * sinf(6.2831853f * 2410.0f * t);
    }
}

typedef struct Run {
    f32 dmax;                    /* the largest difference from the input */
    double wet;                  /* rms of what was added to the input */
    double side;                 /* rms of (l - r) */
} Run;

static Run run(const InstParams *ip, const uint8_t *fx3, int blocks, int mono)
{
    Run x = {0.0f, 0.0, 0.0};
    f32 l[CTRL], r[CTRL], a[CTRL], b[CTRL];
    int k, n;
    for (k = 0; k < blocks; k++) {
        source(a, b, mono);
        memcpy(l, a, sizeof l);
        memcpy(r, b, sizeof r);
        fx_block(l, r, ip, 0, fx3, 120.0f);
        for (n = 0; n < CTRL; n++) {
            f32 d = fabsf(l[n] - a[n]), e = fabsf(r[n] - b[n]);
            if (!(d <= 4.0f) || !(e <= 4.0f)) { x.dmax = 1e9f; return x; }     /* NaN or runaway */
            if (d > x.dmax) x.dmax = d;
            if (e > x.dmax) x.dmax = e;
            x.wet += (double)d * d + (double)e * e;
            x.side += (double)(l[n] - r[n]) * (l[n] - r[n]);
        }
    }
    x.wet = sqrt(x.wet / (2.0 * CTRL * blocks));
    x.side = sqrt(x.side / (CTRL * blocks));
    return x;
}

static const char *const NAME[4] = {"WIDTH", "TREMOLO", "PAN", "DUCK"};

static void effects(void)
{
    InstParams ip;
    uint8_t f3[4] = {0, 0, 0, 0};
    char what[96];
    int k;
    memset(&ip, 0, sizeof ip);
    ip.fx[3] = 50;                               /* TONE in the middle: off; ECHO and SPACE off */
    dsp_init();
    fx_init(44100.0f);
    CHECK(run(&ip, f3, 100, 0).dmax == 0.0f, "the new effects at 0: the signal passes untouched");
    CHECK(run(&ip, 0, 100, 0).dmax == 0.0f, "no table at all: the same");
    for (k = 0; k < 3; k++) {                    /* WIDTH, TREMOLO, PAN work on the signal itself */
        Run x;
        f3[k] = 100;
        x = run(&ip, f3, 1500, 0);
        sprintf(what, "%s at 100 changes the sound and stays finite", NAME[k]);
        CHECK(x.dmax > 0.02f && x.dmax < 2.0f, what);
        f3[k] = 0;
        run(&ip, f3, 400, 0);
        sprintf(what, "%s turned back to 0: the signal passes untouched again", NAME[k]);
        CHECK(run(&ip, f3, 40, 0).dmax == 0.0f, what);
    }
    f3[0] = 100;
    CHECK(run(&ip, f3, 400, 1).side > 0.03, "WIDTH spreads even a mono sound");
    {   /* and keeps the mono sum: nothing is lost on one speaker */
        f32 l[CTRL], r[CTRL], a[CTRL], b[CTRL];
        double err = 0.0;
        int n, j;
        for (j = 0; j < 200; j++) {
            source(a, b, 0);
            memcpy(l, a, sizeof l);
            memcpy(r, b, sizeof r);
            fx_block(l, r, &ip, 0, f3, 120.0f);
            for (n = 0; n < CTRL; n++) {
                double d = fabs((double)l[n] + r[n] - a[n] - b[n]);
                if (d > err) err = d;
            }
        }
        CHECK(err < 1e-5, "WIDTH leaves the mono sum as it was");
    }
    f3[0] = 0;
    run(&ip, f3, 400, 0);
    {   /* DUCK: the echo and reverb returns go down while there is a dry sound, the dry sound does not */
        double off, on;
        ip.fx[0] = 80; ip.fx[1] = 3; ip.fx[2] = 80;
        run(&ip, f3, 4000, 0);
        off = run(&ip, f3, 2000, 0).wet;
        f3[3] = 100;
        run(&ip, f3, 1000, 0);
        on = run(&ip, f3, 2000, 0).wet;
        CHECK(off > 0.02, "echo and space are heard");
        CHECK(on < off * 0.35, "DUCK at 100 ducks them under the dry sound");
        {   /* the notes stop: the tail comes back up */
            f32 l[CTRL], r[CTRL];
            double e = 0.0;
            int n, j;
            for (j = 0; j < 1200; j++) {
                for (n = 0; n < CTRL; n++) l[n] = r[n] = 0.0f;
                fx_block(l, r, &ip, 0, f3, 120.0f);
                if (j >= 600)
                    for (n = 0; n < CTRL; n++) e += (double)l[n] * l[n] + (double)r[n] * r[n];
            }
            CHECK(sqrt(e / (2.0 * CTRL * 600)) > 0.005, "and lets the tail back when the notes stop");
        }
        ip.fx[0] = ip.fx[2] = 0;
        f3[3] = 0;
        run(&ip, f3, 30000, 0);                  /* (the tails die) */
    }
    {   /* after a burst, a long silence: no effect may leave denormals behind */
        static const uint8_t AMT[3] = {50, 73, 100};
        int e, a, k2, n, den;
        for (e = 0; e < 4; e++)
            for (a = 0; a < 3; a++) {
                f32 l[CTRL], r[CTRL];
                memset(f3, 0, sizeof f3);
                f3[e] = AMT[a];
                ip.fx[0] = ip.fx[2] = e == 3 ? 40 : 0;
                run(&ip, f3, 100, 0);
                den = 0;
                for (k2 = 0; k2 < 6000; k2++) {
                    for (n = 0; n < CTRL; n++) l[n] = r[n] = 0.0f;
                    fx_block(l, r, &ip, 0, f3, 120.0f);
                    if (k2 >= 5900)
                        for (n = 0; n < CTRL; n++) {
                            if (l[n] != 0.0f && fabsf(l[n]) < 1.17549435e-38f) den++;
                            if (r[n] != 0.0f && fabsf(r[n]) < 1.17549435e-38f) den++;
                        }
                }
                sprintf(what, "%s at %d leaves no denormals in silence", NAME[e], AMT[a]);
                CHECK(den == 0, what);
            }
        ip.fx[0] = ip.fx[2] = 0;
    }
    /* a value thrown from end to end: the output never steps (a 110 Hz sine moves 0.0063 a sample) */
    for (k = 0; k < 4; k++) {
        f32 l[CTRL], r[CTRL], was_l = 0.0f, was_r = 0.0f, step = 0.0f;
        long t = 0;
        int j, n;
        memset(f3, 0, sizeof f3);
        ip.fx[0] = ip.fx[2] = k == 3 ? 60 : 0;
        for (j = 0; j < 12000; j++) {
            f3[k] = j / 700 % 2 ? 100 : 0;
            for (n = 0; n < CTRL; n++, t++)
                l[n] = r[n] = 0.4f * sinf(6.2831853f * 110.0f * (f32)t / 44100.0f);
            fx_block(l, r, &ip, 0, f3, 120.0f);
            for (n = 0; n < CTRL; n++) {
                if (j > 4000) {
                    step = fmaxf(step, fabsf(l[n] - was_l));
                    step = fmaxf(step, fabsf(r[n] - was_r));
                }
                was_l = l[n];
                was_r = r[n];
            }
        }
        sprintf(what, "%s thrown about makes no click (largest step %.4f)", NAME[k], (double)step);
        CHECK(step < 0.03f, what);
        memset(f3, 0, sizeof f3);
        ip.fx[0] = ip.fx[2] = 0;
        run(&ip, f3, 30000, 0);
    }
}

static const char *title(void)
{
    const char *tx = "";
    h1_control(H1_ENC_SELECT, 0, 0, 0, &tx);
    return tx;
}
static void names(const char *a, const char *b, const char *c, const char *d, const char *what)
{
    const char *want[4] = {a, b, c, d};
    int k, ok = 1;
    for (k = 0; k < 4; k++) {
        const char *nm = "";
        h1_control(H1_ENC_K1 + k, 0, 0, &nm, 0);
        ok &= !strcmp(nm, want[k]);
    }
    CHECK(ok, what);
}
static int lit(void) { return (int)(h1_button_leds() >> H1_BTN_FX & 1u); }

static void navigation(void)
{
    int i, m;
    h1_init(44100);
    go(200);
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_FX && !strcmp(title(), "COLOR") && lit(), "FX from home opens COLOR");
    names("DRIVE", "CRUSH", "TONE", "WIDTH", "COLOR's four");
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_FX2 && !strcmp(title(), "MOTION") && lit(), "FX again: MOTION");
    names("CHORUS", "PHASER", "TREMOLO", "PAN", "MOTION's four");
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_FX3 && !strcmp(title(), "SPACE") && lit(), "FX again: SPACE");
    names("ECHO", "TIME", "SPACE", "DUCK", "SPACE's four");
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_HOME && !lit(), "FX once more: home");
    tap(H1_BTN_FX);
    tap(H1_BTN_FX);
    tap(H1_BTN_FX);
    tap(H1_BTN_SEL);
    CHECK(h1_page() == PG_KEYS, "from SPACE, another page's button goes to that page");
    tap(H1_BTN_FX);
    CHECK(h1_page() == PG_FX, "FX from another page opens COLOR");
    h1_encoder(H1_ENC_SELECT, -1);
    CHECK(h1_page() == PG_FX3, "SELECT back from COLOR: SPACE");
    h1_encoder(H1_ENC_SELECT, -1);
    CHECK(h1_page() == PG_FX2, "then MOTION");
    h1_encoder(H1_ENC_SELECT, 1);
    h1_encoder(H1_ENC_SELECT, 1);
    CHECK(h1_page() == PG_FX, "and on, round to COLOR");
    for (m = 0, i = 0; i < NPAGE - 1; i++) {
        h1_encoder(H1_ENC_SELECT, 1);
        m += h1_page() == PG_FX || h1_page() == PG_FX2 || h1_page() == PG_FX3;
    }
    CHECK(m == 3, "a turn of SELECT visits each of the three once");
    tap(H1_BTN_HOME);

    /* the knobs: the old bytes keep their meaning, the new ones are fx3's */
    tap(H1_BTN_FX);
    for (i = 0; i < 4; i++) h1_control_set(H1_ENC_K1 + i, 11 + i);
    CHECK(st.fx2[0][0] == 11 && st.fx2[0][3] == 12 && st.ip[0].fx[3] == 13 && st.fx3[0][0] == 14, "COLOR writes DRIVE, CRUSH, TONE, WIDTH");
    tap(H1_BTN_FX);
    for (i = 0; i < 4; i++) h1_control_set(H1_ENC_K1 + i, 21 + i);
    CHECK(st.fx2[0][1] == 21 && st.fx2[0][2] == 22 && st.fx3[0][1] == 23 && st.fx3[0][2] == 24, "MOTION writes CHORUS, PHASER, TREMOLO, PAN");
    tap(H1_BTN_FX);
    h1_control_set(H1_ENC_K1, 31);
    h1_control_set(H1_ENC_K2, 5);
    h1_control_set(H1_ENC_K3, 33);
    h1_control_set(H1_ENC_K4, 34);
    CHECK(st.ip[0].fx[0] == 31 && st.ip[0].fx[1] == 5 && st.ip[0].fx[2] == 33 && st.fx3[0][3] == 34, "SPACE writes ECHO, TIME, SPACE, DUCK");
    CHECK(st.fx3[1][3] == 0, "and the next instrument has its own");
    tap(H1_BTN_HOME);
}

static int sum3(void)
{
    int i, j, s = 0;
    for (i = 0; i < NSLOT; i++)
        for (j = 0; j < 4; j++)
            s += st.fx3[i][j];
    return s;
}

static void state(void)
{
    static uint8_t blob[sizeof(H1State)], full[sizeof(H1State)];
    uint32_t size;
    const uint8_t *p;
    int i, j;
    h1_init(44100);
    CHECK(sum3() == 0, "a new state has the new effects off");
    st.ip[3].fx[0] = 37;
    st.fx2[3][1] = 55;
    st.knob[2][1][3] = 66;
    for (i = 0; i < NSLOT; i++)
        for (j = 0; j < 4; j++)
            st.fx3[i][j] = (uint8_t)(i * 4 + j + 1);
    p = (const uint8_t *)h1_state(&size);
    CHECK(size == 3824u && offsetof(H1State, fx3) == 3740u, "a version 11 state is 3824 bytes, fx3 at the end");
    CHECK(p[offsetof(H1State, version)] == 11, "and says so");
    memcpy(full, p, size);

    h1_init(44100);
    CHECK(h1_state_load(full, size) == 0 && st.fx3[0][0] == 1 && st.fx3[3][2] == 15 && st.fx3[NSLOT - 1][3] == NSLOT * 4
          && st.fx2[3][1] == 55 && st.ip[3].fx[0] == 37, "a version 11 state round-trips");

    memcpy(blob, full, 3740u);                   /* a version 10 state: what is before fx3, version 10 */
    blob[offsetof(H1State, version)] = 10;
    CHECK(h1_state_load(blob, 3740u) == 0, "a version 10 state loads");
    CHECK(st.version == 11 && sum3() == 0 && st.fx2[3][1] == 55 && st.ip[3].fx[0] == 37 && st.knob[2][1][3] == 66,
          "new effects off, the rest as saved");
    h1_init(44100);
    for (i = 0; i < NSLOT; i++) st.fx3[i][1] = 90;
    blob[offsetof(H1State, version)] = 9;
    CHECK(h1_state_load(blob, 3656u) == 0, "a version 9 state loads");
    for (i = 0, j = 0; i < NSLOT * 4; i++)
        j |= ((const uint8_t *)st.fx2)[i];
    CHECK(sum3() == 0 && j == 0 && st.ip[3].fx[0] == 37 && st.knob[2][1][3] == 66, "FX2 and the new ones off");
    blob[offsetof(H1State, version)] = 11;
    CHECK(h1_state_load(blob, 3740u) != 0, "a version 11 byte on version 10's size is refused");

    full[offsetof(H1State, fx3) + 5] = 250;
    CHECK(h1_state_load(full, size) == 0 && st.fx3[1][1] == 100, "a value out of range is clamped");

    h1_init(44100);                              /* FX ALL, from each page */
    opt[OPT_FX] = 1;
    tap(H1_BTN_FX);
    h1_control_set(H1_ENC_K4, 40);               /* WIDTH */
    CHECK(st.fx3[0][0] == 40 && st.fx3[7][0] == 40 && st.fx3[NINST - 1][0] == 40, "FX ALL: WIDTH everywhere");
    tap(H1_BTN_FX);
    h1_control_set(H1_ENC_K3, 41);               /* TREMOLO */
    CHECK(st.fx3[NINST - 1][1] == 41, "FX ALL: TREMOLO everywhere");
    tap(H1_BTN_FX);
    h1_control_set(H1_ENC_K4, 42);               /* DUCK */
    CHECK(st.fx3[NINST - 1][3] == 42 && st.fx3[NINST - 1][0] == 40, "FX ALL: DUCK everywhere");
    opt[OPT_FX] = 0;
    tap(H1_BTN_HOME);

    h1_button(H1_BTN_SAVE, 1);                   /* held two seconds: the instrument in hand */
    go(2500);
    h1_button(H1_BTN_SAVE, 0);
    go(100);
    CHECK(st.fx3[0][0] == 0 && st.fx3[0][3] == 0 && st.fx3[1][0] == 40, "a reset instrument has the new effects off, the others keep theirs");
    h1_button(H1_BTN_SAVE, 1);                   /* four: all of them */
    go(4600);
    h1_button(H1_BTN_SAVE, 0);
    go(100);
    CHECK(sum3() == 0, "ALL RESET clears them everywhere");
}

/* every size but version 11's own is refused for a version 11 state (the verifier's probe) */
static void sizes(void)
{
    static uint8_t full[4608];
    uint32_t n, j;
    int bad = 0;
    h1_init(44100);
    memcpy(full, h1_state(&n), n);
    for (j = 0; j <= 4600u; j++)
        if (j != (uint32_t)sizeof(H1State) && h1_state_load(full, j) == 0)
            bad++;
    CHECK(n == 3824u && bad == 0, "a version 11 state loads only at its own size");
}

int main(void)
{
    effects();
    navigation();
    state();
    sizes();
    if (fails) {
        printf("fx3: %d of %d checks FAILED\n", fails, checks);
        return 1;
    }
    printf("fx3: %d checks passed\n", checks);
    return 0;
}
