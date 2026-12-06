#include "paddy_qr.h"

#include <stdlib.h>
#include <string.h>

#define MAXV 10

static const int ECC_PER_BLOCK[MAXV] = {10, 16, 26, 18, 24, 16, 18, 22, 22, 26};
static const int NUM_BLOCKS[MAXV] = {1, 1, 1, 2, 2, 4, 4, 4, 5, 5};

static int raw_modules(int ver) {
    int r = (16 * ver + 128) * ver + 64;
    if (ver >= 2) {
        int na = ver / 7 + 2;
        r -= (25 * na - 10) * na - 55;
        if (ver >= 7) r -= 36;
    }
    return r;
}

static int data_codewords(int ver) { return raw_modules(ver) / 8 - ECC_PER_BLOCK[ver - 1] * NUM_BLOCKS[ver - 1]; }

static uint8_t gf_mul(int x, int y) {
    int z = 0;
    for (int i = 7; i >= 0; i--) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return (uint8_t)z;
}

static void rs_divisor(int degree, uint8_t *res) {
    memset(res, 0, (size_t)degree);
    res[degree - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < degree; i++) {
        for (int j = 0; j < degree; j++) {
            res[j] = gf_mul(res[j], root);
            if (j + 1 < degree) res[j] ^= res[j + 1];
        }
        root = gf_mul(root, 0x02);
    }
}

static void rs_remainder(const uint8_t *data, int n, const uint8_t *divisor, int degree, uint8_t *out) {
    memset(out, 0, (size_t)degree);
    for (int i = 0; i < n; i++) {
        uint8_t factor = data[i] ^ out[0];
        memmove(out, out + 1, (size_t)degree - 1);
        out[degree - 1] = 0;
        for (int k = 0; k < degree; k++) out[k] ^= gf_mul(divisor[k], factor);
    }
}

typedef struct { uint8_t *b; int n; } bits_t;
static void put(bits_t *s, unsigned val, int len) {
    for (int i = len - 1; i >= 0; i--) s->b[s->n++] = (uint8_t)((val >> i) & 1);
}

static int bit(unsigned x, int i) { return (x >> i) & 1; }

typedef struct {
    int size;
    uint8_t *m;  /* dark */
    uint8_t *fn; /* function module */
} grid_t;

static void set_fn(grid_t *g, int x, int y, int dark) {
    if (x < 0 || y < 0 || x >= g->size || y >= g->size) return;
    g->m[y * g->size + x] = (uint8_t)dark;
    g->fn[y * g->size + x] = 1;
}

static void draw_format(grid_t *g, int mask) {
    int size = g->size;
    unsigned data = (unsigned)mask; /* error correction level M is 00 */
    unsigned rem = data;
    for (int k = 0; k < 10; k++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
    unsigned bits = ((data << 10) | rem) ^ 0x5412;
    for (int k = 0; k <= 5; k++) set_fn(g, 8, k, bit(bits, k));
    set_fn(g, 8, 7, bit(bits, 6));
    set_fn(g, 8, 8, bit(bits, 7));
    set_fn(g, 7, 8, bit(bits, 8));
    for (int k = 9; k < 15; k++) set_fn(g, 14 - k, 8, bit(bits, k));
    for (int k = 0; k < 8; k++) set_fn(g, size - 1 - k, 8, bit(bits, k));
    for (int k = 8; k < 15; k++) set_fn(g, 8, size - 15 + k, bit(bits, k));
    set_fn(g, 8, size - 8, 1);
}

static void apply_mask(grid_t *g, int mask) {
    int size = g->size;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            int inv;
            switch (mask) {
            case 0: inv = (x + y) % 2 == 0; break;
            case 1: inv = y % 2 == 0; break;
            case 2: inv = x % 3 == 0; break;
            case 3: inv = (x + y) % 3 == 0; break;
            case 4: inv = (x / 3 + y / 2) % 2 == 0; break;
            case 5: inv = x * y % 2 + x * y % 3 == 0; break;
            case 6: inv = (x * y % 2 + x * y % 3) % 2 == 0; break;
            default: inv = ((x + y) % 2 + x * y % 3) % 2 == 0;
            }
            if (!g->fn[y * size + x] && inv) g->m[y * size + x] ^= 1;
        }
}

static int penalty(const grid_t *g) {
    int size = g->size, score = 0;
    const uint8_t *m = g->m;
    for (int dir = 0; dir < 2; dir++) {
#define AT(a, b) (dir ? m[(b) * size + (a)] : m[(a) * size + (b)])
        for (int a = 0; a < size; a++) {
            int run = 1;
            for (int b = 1; b < size; b++) {
                if (AT(a, b) == AT(a, b - 1)) {
                    run++;
                    if (run == 5) score += 3;
                    else if (run > 5) score++;
                } else {
                    run = 1;
                }
            }
            for (int b = 0; b + 11 <= size; b++) { /* 1:1:3:1:1 with four light modules on one side */
                unsigned v = 0;
                for (int i = 0; i < 11; i++) v = (v << 1) | (unsigned)AT(a, b + i);
                if (v == 0x5D0 /* 10111010000 */ || v == 0x05D /* 00001011101 */) score += 40;
            }
        }
#undef AT
    }
    int dark = 0;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            if (m[y * size + x]) dark++;
            if (x + 1 < size && y + 1 < size && m[y * size + x] == m[y * size + x + 1] && m[y * size + x] == m[(y + 1) * size + x] &&
                m[y * size + x] == m[(y + 1) * size + x + 1])
                score += 3;
        }
    int total = size * size, d = dark * 20 - total * 10;
    if (d < 0) d = -d;
    score += ((d + total - 1) / total - 1) * 10; /* ceil(|dark*20 - total*10| / total) - 1, times 10 */
    return score;
}

/* The big arrays live in one heap block, not on the stack: the LVGL task has only 7 KB of stack and these need about 7 KB. */
typedef struct { uint8_t fnbuf[PADDY_QR_MAX_SIZE * PADDY_QR_MAX_SIZE], bitbuf[2600], data[400], cw[400], blocks[5][80]; } qr_work_t;
static int qr_encode(const char *text, uint8_t *modules, qr_work_t *W);

int paddy_qr_encode(const char *text, uint8_t *modules) {
    qr_work_t *w = malloc(sizeof *w);
    if (!w) return 0;
    int r = qr_encode(text, modules, w);
    free(w);
    return r;
}

static int qr_encode(const char *text, uint8_t *modules, qr_work_t *W) {
    size_t len = text ? strlen(text) : 0;
    if (len == 0) return 0;
    int ver = 1;
    while (ver <= MAXV) {
        int need = 4 + (ver < 10 ? 8 : 16) + (int)len * 8;
        if (need <= data_codewords(ver) * 8) break;
        ver++;
    }
    if (ver > MAXV) return 0;
    int size = ver * 4 + 17;
    uint8_t *fnbuf = W->fnbuf;
    memset(modules, 0, (size_t)size * size);
    memset(fnbuf, 0, (size_t)size * size);
    grid_t g = {size, modules, fnbuf};

    for (int i = 0; i < size; i++) {
        set_fn(&g, 6, i, i % 2 == 0);
        set_fn(&g, i, 6, i % 2 == 0);
    }
    int fc[3][2] = {{3, 3}, {size - 4, 3}, {3, size - 4}};
    for (int f = 0; f < 3; f++)
        for (int dy = -4; dy <= 4; dy++)
            for (int dx = -4; dx <= 4; dx++) {
                int d = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
                set_fn(&g, fc[f][0] + dx, fc[f][1] + dy, d != 2 && d != 4);
            }
    int ap[8], na = 0;
    if (ver > 1) {
        int n = ver / 7 + 2, step = ((ver * 4 + 4) / (n * 2 - 2) + ((ver * 4 + 4) % (n * 2 - 2) ? 1 : 0)) * 2;
        /* positions: 6, then size-7 going down by step, in increasing order */
        ap[na++] = 6;
        int pos[8], np = 0;
        for (int i = 1, p = size - 7; i < n; i++, p -= step) pos[np++] = p;
        for (int i = np - 1; i >= 0; i--) ap[na++] = pos[i];
    }
    for (int i = 0; i < na; i++)
        for (int j = 0; j < na; j++) {
            if ((i == 0 && j == 0) || (i == 0 && j == na - 1) || (i == na - 1 && j == 0)) continue;
            for (int dy = -2; dy <= 2; dy++)
                for (int dx = -2; dx <= 2; dx++) {
                    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
                    set_fn(&g, ap[i] + dx, ap[j] + dy, (ax > ay ? ax : ay) != 1);
                }
        }
    draw_format(&g, 0);
    if (ver >= 7) {
        unsigned rem = (unsigned)ver;
        for (int i = 0; i < 12; i++) rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        unsigned vb = ((unsigned)ver << 12) | rem;
        for (int i = 0; i < 18; i++) {
            int a = size - 11 + i % 3, b = i / 3;
            set_fn(&g, a, b, bit(vb, i));
            set_fn(&g, b, a, bit(vb, i));
        }
    }

    /* the data bits */
    uint8_t *bitbuf = W->bitbuf, *data = W->data, *cw = W->cw;
    bits_t s = {bitbuf, 0};
    put(&s, 4, 4);
    put(&s, (unsigned)len, ver < 10 ? 8 : 16);
    for (size_t i = 0; i < len; i++) put(&s, (uint8_t)text[i], 8);
    int cap = data_codewords(ver) * 8;
    int t = cap - s.n < 4 ? cap - s.n : 4;
    put(&s, 0, t);
    put(&s, 0, (8 - s.n % 8) % 8);
    for (unsigned pad = 0xEC; s.n < cap; pad ^= 0xEC ^ 0x11) put(&s, pad, 8);
    int ndata = s.n / 8;
    for (int i = 0; i < ndata; i++) {
        int v = 0;
        for (int j = 0; j < 8; j++) v = (v << 1) | bitbuf[i * 8 + j];
        data[i] = (uint8_t)v;
    }

    /* error correction, interleaved */
    int nb = NUM_BLOCKS[ver - 1], ecc_len = ECC_PER_BLOCK[ver - 1], raw = raw_modules(ver) / 8;
    int num_short = nb - raw % nb, short_len = raw / nb;
    uint8_t divisor[32];
    rs_divisor(ecc_len, divisor);
    uint8_t (*blocks)[80] = W->blocks;
    int blen[5], k = 0;
    for (int i = 0; i < nb; i++) {
        int dn = short_len - ecc_len + (i < num_short ? 0 : 1);
        uint8_t ecc[32];
        rs_remainder(data + k, dn, divisor, ecc_len, ecc);
        memcpy(blocks[i], data + k, (size_t)dn);
        k += dn;
        int at = dn;
        if (i < num_short) blocks[i][at++] = 0;
        memcpy(blocks[i] + at, ecc, (size_t)ecc_len);
        blen[i] = at + ecc_len;
    }
    int ncw = 0;
    for (int i = 0; i < blen[0]; i++)
        for (int j = 0; j < nb; j++)
            if (i != short_len - ecc_len || j >= num_short) cw[ncw++] = blocks[j][i];

    /* place them in the zigzag */
    int n = 0;
    for (int right = size - 1; right >= 1; right -= 2) {
        if (right == 6) right = 5;
        for (int vert = 0; vert < size; vert++)
            for (int j = 0; j < 2; j++) {
                int x = right - j, up = ((right + 1) & 2) == 0, yy = up ? size - 1 - vert : vert;
                if (!fnbuf[yy * size + x] && n < ncw * 8) {
                    modules[yy * size + x] = (uint8_t)bit(cw[n >> 3], 7 - (n & 7));
                    n++;
                }
            }
    }

    int best = 0, best_score = 1 << 30;
    for (int mask = 0; mask < 8; mask++) {
        apply_mask(&g, mask);
        draw_format(&g, mask);
        int sc = penalty(&g);
        if (sc < best_score) { best_score = sc; best = mask; }
        apply_mask(&g, mask);
    }
    apply_mask(&g, best);
    draw_format(&g, best);
    return size;
}
