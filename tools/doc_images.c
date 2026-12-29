/* Renders the README's pictures from the core itself, so they are the real firmware:
 *   docs/img/desire/<instrument>.png   every instrument, a chord just played (240 x 240)
 *   docs/img/page.png                  a settings page (COLOR, the first effects page)
 *   docs/img/hud.png                   the home screen with the knob strip pinned (EDIT)
 * Build and run from the repository root (any C99 compiler, no libraries):
 *   cc -std=c99 -O2 -Icore core/[a-z]*.c tools/doc_images.c -lm -o build/doc_images && build/doc_images
 * then python3 tools/png_squeeze.py docs/img/desire/[a-z]*.png docs/img/page.png docs/img/hud.png
 * (this writes stored, uncompressed PNGs; the squeeze compresses them). */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "h1.h"

static uint32_t crc_t[256], now;

static uint32_t crc(const uint8_t *p, size_t n, uint32_t c)
{
    c = ~c;
    while (n--) c = crc_t[(c ^ *p++) & 255] ^ (c >> 8);
    return ~c;
}

static void put32(FILE *f, uint32_t v)
{
    uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
    fwrite(b, 1, 4, f);
}

static void chunk(FILE *f, const char *t, const uint8_t *d, uint32_t n)
{
    uint8_t *b = malloc(n + 4);
    memcpy(b, t, 4);
    if (n) memcpy(b + 4, d, n);
    put32(f, n);
    fwrite(b, 1, n + 4, f);
    put32(f, crc(b, n + 4, 0));
    free(b);
}

/* the frame as an RGB PNG, deflate in stored blocks */
static void save(const char *path)
{
    const uint8_t *fb = h1_framebuffer();
    const uint16_t *pal = h1_palette();
    size_t raw = 240 * (240 * 3 + 1), nb = (raw + 65534) / 65535, o, n;
    uint8_t *r = malloc(raw), *z = malloc(2 + raw + nb * 5 + 4), *p = r, *q = z;
    uint8_t ih[13] = {0, 0, 0, 240, 0, 0, 0, 240, 8, 2, 0, 0, 0};
    uint32_t a = 1, b = 0;
    int x, y;
    FILE *f;
    for (y = 0; y < 240; y++) {
        *p++ = 0;
        for (x = 0; x < 240; x++) {
            uint16_t c = pal[fb[y * 240 + x]];
            *p++ = (uint8_t)(((c >> 11) & 31) * 255 / 31);
            *p++ = (uint8_t)(((c >> 5) & 63) * 255 / 63);
            *p++ = (uint8_t)((c & 31) * 255 / 31);
        }
    }
    *q++ = 0x78;
    *q++ = 1;
    for (o = 0; o < raw; o += n) {
        n = raw - o > 65535 ? 65535 : raw - o;
        *q++ = (uint8_t)(o + n >= raw);
        *q++ = (uint8_t)(n & 255);
        *q++ = (uint8_t)(n >> 8);
        *q++ = (uint8_t)(~n & 255);
        *q++ = (uint8_t)((~n >> 8) & 255);
        memcpy(q, r + o, n);
        q += n;
    }
    for (o = 0; o < raw; o++) {
        a = (a + r[o]) % 65521;
        b = (b + a) % 65521;
    }
    q[0] = (uint8_t)(b >> 8); q[1] = (uint8_t)b; q[2] = (uint8_t)(a >> 8); q[3] = (uint8_t)a;
    q += 4;
    f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    chunk(f, "IHDR", ih, 13);
    chunk(f, "IDAT", z, (uint32_t)(q - z));
    chunk(f, "IEND", NULL, 0);
    fclose(f);
    free(r);
    free(z);
}

static void go(int ms)
{
    uint32_t end = now + (uint32_t)ms;
    while (now < end) h1_frame(now += 16);
}

static void tap(int btn) { h1_button(btn, 1); go(60); h1_button(btn, 0); go(60); }

static void chord(void)
{
    h1_key(0, 1); h1_key(4, 1); h1_key(7, 1);
    go(450);
    h1_key(0, 0); h1_key(4, 0); h1_key(7, 0);
    go(250);
}

int main(void)
{
    char path[256], name[32];
    int i, k;
    for (i = 0; i < 256; i++) {
        uint32_t c = (uint32_t)i;
        for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_t[i] = c;
    }
    h1_init(44100);
    h1_battery(2);                               /* two bars of three: the pictures show the battery as on an FM-1 */
    go(4000);                                    /* past the splash */
    for (i = 0; i < h1_instrument_count(); i++) {
        const char *s = h1_instrument_name(i);
        h1_encoder(H1_ENC_PRESET, i - h1_instrument());
        go(1300);                                /* past the name */
        chord();
        for (k = 0; s[k] && k < 31; k++) name[k] = (char)(s[k] >= 'A' && s[k] <= 'Z' ? s[k] + 32 : s[k]);
        name[k] = 0;
        snprintf(path, sizeof path, "docs/img/desire/%s.png", name);
        save(path);
    }
    h1_encoder(H1_ENC_PRESET, 0 - h1_instrument());
    go(1300);
    tap(H1_BTN_EDIT);                            /* the knob strip, pinned */
    chord();
    save("docs/img/hud.png");
    tap(H1_BTN_EDIT);
    tap(H1_BTN_FX);                              /* a settings page */
    go(600);
    save("docs/img/page.png");
    return 0;
}
