/* Renders the site's front page pictures from the core itself:
 *   app/site/img/splash.png   the firmware's splash, FRAMES frames 80 ms apart, COLS to a row (240 x 240 each)
 *   app/site/img/title.png    DESIRE in the firmware's stroke lettering
 *   app/site/img/h-*.png      the section headings, the same way
 * Each is one colour with the picture's ink as its alpha, so it sits on any background.
 * Build and run from the repository root (any C99 compiler, no libraries):
 *   cc -std=c99 -O2 -Icore core/[a-z]*.c tools/site_images.c -lm -o build/site_images && build/site_images
 * then python3 tools/png_squeeze.py app/site/img/[a-z]*.png
 * (this writes stored, uncompressed PNGs; the squeeze compresses them). */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "h1.h"
#include "gfx.h"

#define FRAMES 40                /* 3.2 s: the whole splash. app/site/index.html has the same three numbers */
#define COLS 8
#define STEP 5                   /* every fifth 16 ms frame */

static const uint8_t ACCENT[3] = {0xFF, 0xB0, 0x8A}, CREAM[3] = {0xF6, 0xEA, 0xD9}, DARK[3] = {0x12, 0x0A, 0x0C};
static uint32_t crc_t[256];

static uint32_t crc(const uint8_t *p, size_t n)
{
    uint32_t c = ~0u;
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
    put32(f, crc(b, n + 4));
    free(b);
}

/* w x h intensities as an RGBA PNG in one ink, deflate in stored blocks. The alpha is the firmware's own lift of the
 * intensity (ui.c build_palette), in 16 levels, which compresses well */
static void save(const char *path, const uint8_t *px, int w, int h, const uint8_t ink[3])
{
    size_t raw = (size_t)h * ((size_t)w * 4 + 1), nb = (raw + 65534) / 65535, o, n;
    uint8_t *r = malloc(raw), *z = malloc(2 + raw + nb * 5 + 4), *p = r, *q = z;
    uint8_t ih[13] = {0, 0, 0, 0, 0, 0, 0, 0, 8, 6, 0, 0, 0};
    uint32_t a = 1, b = 0;
    int x, y;
    FILE *f;
    ih[2] = (uint8_t)(w >> 8); ih[3] = (uint8_t)w; ih[6] = (uint8_t)(h >> 8); ih[7] = (uint8_t)h;
    for (y = 0; y < h; y++) {
        *p++ = 0;
        for (x = 0; x < w; x++) {
            f32 i = (f32)px[y * w + x] * (1.0f / 255.0f), v = lerpf(i, sqrtfx(i), 0.3f);
            *p++ = ink[0];
            *p++ = ink[1];
            *p++ = ink[2];
            *p++ = (uint8_t)((int)(v * 15.0f + 0.5f) * 17);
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

/* one word in the firmware's lettering, cut to its ink with a pixel around it */
static void word(const char *name, const char *s, f32 size, f32 stroke, const uint8_t ink[3])
{
    static uint8_t out[FB_W * FB_H];
    char path[256];
    int x, y, x0 = FB_W, y0 = FB_H, x1 = 0, y1 = 0, w, h;
    g_clear();
    g_mode(G_MAX);
    g_dim(1.0f);
    g_origin(0.0f, 0.0f);
    g_text(120.0f, 80.0f, s, size, stroke, 1.0f, 1);
    for (y = 0; y < FB_H; y++)
        for (x = 0; x < FB_W; x++)
            if (g_fb[y * FB_W + x]) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    x0--; y0--; x1++; y1++;
    w = x1 - x0 + 1;
    h = y1 - y0 + 1;
    for (y = 0; y < h; y++)
        memcpy(out + y * w, g_fb + (y0 + y) * FB_W + x0, (size_t)w);
    snprintf(path, sizeof path, "app/site/img/%s.png", name);
    save(path, out, w, h, ink);
    printf("%s: %d x %d\n", path, w, h);
}

int main(void)
{
    static uint8_t sheet[FRAMES * FB_W * FB_H];
    const int sw = COLS * FB_W, sh = (FRAMES / COLS) * FB_H;
    uint32_t now = 0;
    int i, k, y;
    for (i = 0; i < 256; i++) {
        uint32_t c = (uint32_t)i;
        for (k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crc_t[i] = c;
    }
    h1_init(44100);
    for (i = 0; i < FRAMES; i++) {
        for (k = 0; k < STEP; k++) h1_frame(now += 16);
        for (y = 0; y < FB_H; y++)
            memcpy(sheet + ((i / COLS) * FB_H + y) * sw + (i % COLS) * FB_W, h1_framebuffer() + y * FB_W, FB_W);
    }
    save("app/site/img/splash.png", sheet, sw, sh, ACCENT);
    printf("app/site/img/splash.png: %d x %d, %d frames\n", sw, sh, FRAMES);
    word("title", "DESIRE", 30.0f, 4.0f, CREAM);
    word("h-play", "PLAY", 16.0f, 2.4f, ACCENT);
    word("h-sounds", "SOUNDS", 16.0f, 2.4f, ACCENT);
    word("h-controls", "CONTROLS", 16.0f, 2.4f, DARK);
    word("h-credits", "CREDITS", 16.0f, 2.4f, ACCENT);
    return 0;
}
