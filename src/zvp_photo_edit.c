#include "zvp_photo_edit.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(__arm__)
#include <sys/syscall.h>
#include <unistd.h>
#endif

#include "zvp_darkroom.h"
#include "zvp_double_exp.h"

#include "tjpgd.h"

#if defined(__arm__) && !defined(ZVP_HOST_TEST)
/* The camera has glibc 2.11.2: ask for the old versions, as zvp_double_exp.c does. */
__asm__(".symver pthread_create, pthread_create@GLIBC_2.4");
__asm__(".symver pthread_join, pthread_join@GLIBC_2.4");
__asm__(".symver pthread_attr_setstacksize, pthread_attr_setstacksize@GLIBC_2.4");
#endif

enum {
    PE_HEAD       = 128 * 1024,
    PE_READ       = 256 * 1024,
    PE_WRITE      = 512 * 1024,
    PE_POOL       = 16384,
    PE_FREE_MB    = 40,
    PE_BOX        = 5,
};

int zvp_pe_min(uint32_t item)
{
    return item >= ZVP_PE_GRAIN ? 0 : -10;
}

int zvp_pe_max(uint32_t item)
{
    return item == ZVP_PE_GRAIN_SIZE ? 2 : 10;
}

bool zvp_pe_changes(const zvp_pe_set_t *set)
{
    for (int i = 0; set && i < ZVP_PE_GRAIN_SIZE; ++i) {
        if (set->v[i] != 0) return true;
    }
    return false;
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static uint64_t now_us(void)
{
#if defined(__arm__) && defined(SYS_clock_gettime)
    int32_t t[2] = { 0, 0 }; /* direct: the toolchain's clock_gettime is __clock_gettime64@GLIBC_2.34 */
    (void)syscall(SYS_clock_gettime, CLOCK_MONOTONIC, t);
    return (uint64_t)(uint32_t)t[0] * 1000000u + (uint32_t)t[1] / 1000u;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
#endif
}

/* Own versions: a new toolchain would tie powf and friends to a C library newer
 * than the camera's. About five correct digits. */
static float pe_exp2(float x)
{
    if (x < -120.0f) return 0.0f;
    int n = (int)x;
    if ((float)n > x) --n;
    const float f = (x - (float)n) * 0.69314718f;
    union { uint32_t u; float f; } two = { (uint32_t)(n + 127) << 23 };
    return two.f * (1.0f + f * (1.0f + f * (0.5f + f * (1.0f / 6.0f + f * (1.0f / 24.0f +
                    f * (1.0f / 120.0f + f * (1.0f / 720.0f)))))));
}

static float pe_log2(float x)
{
    union { float f; uint32_t u; } v = { x };
    int n = (int)(v.u >> 23) - 127;
    v.u = (v.u & 0x7FFFFFu) | 0x3F800000u;
    if (v.f > 1.41421356f) {
        v.f *= 0.5f;
        ++n;
    }
    const float t = (v.f - 1.0f) / (v.f + 1.0f), q = t * t;
    return (float)n + t * 2.88539008f * (1.0f + q * (1.0f / 3.0f + q * (0.2f + q * (1.0f / 7.0f + q / 9.0f))));
}

static float pe_pow(float x, float p)
{
    return x <= 0.0f ? 0.0f : pe_exp2(p * pe_log2(x));
}

/* ============================================================================
 * Brightness map: a guided filter on a small copy. Light changes follow whole
 * areas, so lifting shadows does not flatten the detail inside them.
 * ========================================================================== */

/* Mean over a (2r+1) square, cut off at the borders. */
static void box_mean(const uint32_t *in, uint32_t *out, uint32_t *tmp, int w, int h)
{
    for (int y = 0; y < h; ++y) {
        const uint32_t *p = in + y * w;
        uint32_t sum = 0u;
        for (int x = 0; x < PE_BOX && x < w; ++x) sum += p[x];
        for (int x = 0; x < w; ++x) {
            if (x + PE_BOX < w) sum += p[x + PE_BOX];
            if (x - PE_BOX - 1 >= 0) sum -= p[x - PE_BOX - 1];
            tmp[y * w + x] = sum;
        }
    }
    for (int x = 0; x < w; ++x) {
        const int nx = clampi(x + PE_BOX, 0, w - 1) - clampi(x - PE_BOX, 0, w - 1) + 1;
        uint32_t sum = 0u;
        for (int y = 0; y < PE_BOX && y < h; ++y) sum += tmp[y * w + x];
        for (int y = 0; y < h; ++y) {
            if (y + PE_BOX < h) sum += tmp[(y + PE_BOX) * w + x];
            if (y - PE_BOX - 1 >= 0) sum -= tmp[(y - PE_BOX - 1) * w + x];
            const int ny = clampi(y + PE_BOX, 0, h - 1) - clampi(y - PE_BOX, 0, h - 1) + 1;
            out[y * w + x] = sum / (uint32_t)(nx * ny);
        }
    }
}

int zvp_pe_map_build(const uint8_t *rgb, int w, int h, zvp_pe_map_t *m)
{
    if (!rgb || !m || w < 2 || h < 2) return -EINVAL;
    m->w = w >= h ? ZVP_PE_MAP : clampi(w * ZVP_PE_MAP / h, 2, ZVP_PE_MAP);
    m->h = w >= h ? clampi(h * ZVP_PE_MAP / w, 2, ZVP_PE_MAP) : ZVP_PE_MAP;
    const int n = m->w * m->h;
    uint32_t *mem = (uint32_t *)malloc((size_t)n * 5u * sizeof(uint32_t));
    if (!mem) return -ENOMEM;
    uint32_t *luma = mem, *sq = mem + n, *mean = mem + 2 * n, *msq = mem + 3 * n, *tmp = mem + 4 * n;
    for (int j = 0; j < m->h; ++j) {
        const int y0 = j * h / m->h;
        const int y1 = clampi((j + 1) * h / m->h, y0 + 1, h);
        for (int i = 0; i < m->w; ++i) {
            const int x0 = i * w / m->w;
            const int x1 = clampi((i + 1) * w / m->w, x0 + 1, w);
            uint32_t sum = 0u;
            for (int y = y0; y < y1; ++y) {
                const uint8_t *p = rgb + ((size_t)y * (size_t)w + (size_t)x0) * 3u;
                for (int x = x0; x < x1; ++x, p += 3) sum += 77u * p[0] + 150u * p[1] + 29u * p[2];
            }
            const uint32_t v = (sum >> 4) / (uint32_t)((x1 - x0) * (y1 - y0)); /* level * 16 */
            luma[j * m->w + i] = v;
            sq[j * m->w + i] = v * v;
        }
    }
    box_mean(luma, mean, tmp, m->w, m->h);
    box_mean(sq, msq, tmp, m->w, m->h);
    for (int i = 0; i < n; ++i) {
        const uint32_t my = mean[i];
        const uint32_t var = msq[i] > my * my ? msq[i] - my * my : 0u;
        const uint32_t a = ((var >> 4) * 4096u) / ((var + 199753u) >> 4); /* 0.012 of full scale squared */
        luma[i] = a;
        sq[i] = (my * (4096u - a)) >> 12;
    }
    box_mean(luma, mean, tmp, m->w, m->h);
    box_mean(sq, msq, tmp, m->w, m->h);
    for (int i = 0; i < n; ++i) {
        m->a[i] = (uint16_t)mean[i];
        m->b[i] = (uint16_t)msq[i];
    }
    free(mem);
    return 0;
}

/* ============================================================================
 * Grain: random dots, softened to the size of the grain, minus their own coarse
 * part so that flat areas stay flat. 32 = one standard deviation.
 * ========================================================================== */

static void tile_soften(const int32_t *in, int32_t *out, int32_t *tmp, float sigma)
{
    const int r = (int)ceilf(sigma * 3.0f);
    int32_t k[32];
    float f[32], sum = 0.0f;
    for (int i = 0; i <= 2 * r; ++i) {
        f[i] = pe_exp2(-(float)((i - r) * (i - r)) * 0.72134752f / (sigma * sigma));
        sum += f[i];
    }
    for (int i = 0; i <= 2 * r; ++i) k[i] = (int32_t)(f[i] / sum * 4096.0f + 0.5f);
    const int mask = ZVP_PE_TILE - 1;
    for (int y = 0; y < ZVP_PE_TILE; ++y) {
        const int32_t *p = in + y * ZVP_PE_TILE;
        for (int x = 0; x < ZVP_PE_TILE; ++x) {
            int32_t v = 0;
            for (int i = -r; i <= r; ++i) v += k[i + r] * p[(x + i) & mask];
            tmp[y * ZVP_PE_TILE + x] = v >> 9;
        }
    }
    memset(out, 0, sizeof(int32_t) * ZVP_PE_TILE * ZVP_PE_TILE);
    for (int y = 0; y < ZVP_PE_TILE; ++y) {
        int32_t *o = out + y * ZVP_PE_TILE;
        for (int i = -r; i <= r; ++i) {
            const int32_t *p = tmp + ((y + i) & mask) * ZVP_PE_TILE;
            const int32_t c = k[i + r];
            for (int x = 0; x < ZVP_PE_TILE; ++x) o[x] += c * p[x];
        }
        for (int x = 0; x < ZVP_PE_TILE; ++x) o[x] >>= 12;
    }
}

int8_t *zvp_pe_tile_create(int size)
{
    static const float fine[3] = { 0.85f, 1.2f, 1.55f };
    static const float wide[3] = { 2.4f, 3.3f, 4.2f };
    const int n = ZVP_PE_TILE * ZVP_PE_TILE;
    size = clampi(size, 0, 2);
    int32_t *mem = (int32_t *)malloc((size_t)n * 4u * sizeof(int32_t));
    int8_t *tile = (int8_t *)malloc((size_t)n);
    if (!mem || !tile) {
        free(mem);
        free(tile);
        return NULL;
    }
    int32_t *noise = mem, *a = mem + n, *b = mem + 2 * n, *tmp = mem + 3 * n;
    uint32_t z = 12345u + (uint32_t)size;
    for (int i = 0; i < n; ++i) {
        int32_t v = 0;
        for (int k = 0; k < 4; ++k) {
            z ^= z << 13;
            z ^= z >> 17;
            z ^= z << 5;
            v += (int32_t)((z >> 4) & 4095u) - 2048;
        }
        noise[i] = v;
    }
    tile_soften(noise, a, tmp, fine[size]);
    tile_soften(noise, b, tmp, wide[size]);
    uint64_t sq = 0u;
    for (int i = 0; i < n; ++i) {
        a[i] -= (b[i] * 3) / 4;
        sq += (uint64_t)((int64_t)a[i] * a[i]);
    }
    const int32_t gain = (int32_t)(32.0f * 65536.0f / sqrtf((float)(sq / (uint64_t)n)));
    for (int i = 0; i < n; ++i) {
        tile[i] = (int8_t)clampi((int)(((int64_t)a[i] * gain + 32768) >> 16), -127, 127);
    }
    free(mem);
    return tile;
}

/* ============================================================================
 * One window of a picture
 * ========================================================================== */

#define PE_NODES_AREA 33 /* every 8 levels */
#define PE_NODES_VAL  65 /* every 4 levels */

static float smooth(float a, float b, float x)
{
    x = (x - a) / (b - a);
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    return x * x * (3.0f - 2.0f * x);
}

/* More light that rolls off towards white instead of clipping. */
static float lift(float x, float g)
{
    return x * g / (1.0f + x * (g - 1.0f));
}

static float to_linear(float c)
{
    return c <= 0.04045f ? c / 12.92f : pe_pow((c + 0.055f) / 1.055f, 2.4f);
}

static float to_screen(float x)
{
    if (x <= 0.0f) return 0.0f;
    if (x >= 1.0f) return 1.0f;
    return x <= 0.0031308f ? x * 12.92f : 1.055f * pe_pow(x, 1.0f / 2.4f) - 0.055f;
}

static int tone_build(zvp_pe_run_t *run)
{
    const float bright = run->set.v[ZVP_PE_BRIGHT] / 10.0f;
    const float high = run->set.v[ZVP_PE_HIGHLIGHTS] / 10.0f;
    const float shadow = run->set.v[ZVP_PE_SHADOWS] / 10.0f;
    const float contrast = run->set.v[ZVP_PE_CONTRAST] / 10.0f;
    const float warm = run->set.v[ZVP_PE_WARMTH] / 10.0f;
    run->planes = run->set.v[ZVP_PE_WARMTH] != 0 ? 3 : 1;
    run->table = (uint16_t *)malloc((size_t)run->planes * 65536u * sizeof(uint16_t));
    uint16_t(*node)[PE_NODES_VAL] = malloc(sizeof(uint16_t) * PE_NODES_AREA * PE_NODES_VAL);
    if (!run->table || !node) {
        free(node);
        return -ENOMEM;
    }
    float wb[3] = { pe_exp2(warm * 0.36f), pe_exp2(warm * 0.03f), pe_exp2(warm * -0.5f) };
    const float norm = 0.2126f * wb[0] + 0.7152f * wb[1] + 0.0722f * wb[2];
    const float g0 = pe_exp2(bright * 1.5f);
    float lin[PE_NODES_VAL];
    for (int i = 0; i < PE_NODES_VAL; ++i) lin[i] = to_linear((i * 4 > 255 ? 255 : i * 4) / 255.0f);

    for (int p = 0; p < run->planes; ++p) {
        for (int j = 0; j < PE_NODES_AREA; ++j) {
            const float area = to_screen(lift(to_linear((j * 8 > 255 ? 255 : j * 8) / 255.0f), g0));
            const float e = shadow * 1.5f * (1.0f - smooth(0.0f, 0.62f, area)) +
                            high * (high < 0.0f ? 0.95f : 1.2f) * smooth(0.35f, 1.0f, area);
            const float ge = pe_exp2(e);
            for (int i = 0; i < PE_NODES_VAL; ++i) {
                float v = lift(lin[i] * (run->planes == 3 ? wb[p] / norm : 1.0f), g0);
                v = to_screen(e > 0.0f ? lift(v, ge) : v * ge);
                v = contrast > 0.0f ? v + (v * v * (3.0f - 2.0f * v) - v) * contrast * 0.8f
                                    : 0.5f + (v - 0.5f) * (1.0f + 0.45f * contrast);
                node[j][i] = (uint16_t)(v * 4080.0f + 0.5f);
            }
        }
        uint16_t *t = run->table + (size_t)p * 65536u;
        for (int j = 0; j < 256; ++j) {
            /* The last node stands for 255, not 256. */
            const uint16_t *n0 = node[j >> 3], *n1 = node[(j >> 3) + 1];
            const int fj = j >= 248 ? (j - 248) * 8 / 7 : (j & 7);
            for (int i = 0; i < 256; ++i, ++t) {
                const int c = i >> 2;
                const int fi = i >= 252 ? (i - 252) * 4 / 3 : (i & 3);
                const int lo = n0[c] * (4 - fi) + n0[c + 1] * fi;
                const int hi = n1[c] * (4 - fi) + n1[c + 1] * fi;
                *t = (uint16_t)((lo * (8 - fj) + hi * fj + 16) >> 5);
            }
        }
    }
    free(node);
    return 0;
}

int zvp_pe_run_begin(zvp_pe_run_t *run, const zvp_pe_set_t *set, const zvp_pe_map_t *map,
                     const int8_t *tile, int pic_w, int pic_h, int scale8, int max_w)
{
    if (!run || !set || !map || pic_w < 1 || pic_h < 1 || max_w < 1) return -EINVAL;
    memset(run, 0, sizeof(*run));
    run->set = *set;
    run->map = map;
    run->pic_w = pic_w;
    run->pic_h = pic_h;
    run->scale8 = scale8 < 8 ? 8 : scale8;
    for (int i = ZVP_PE_BRIGHT; i <= ZVP_PE_WARMTH; ++i) run->tone = run->tone || set->v[i] != 0;
    if (run->tone && tone_build(run) != 0) goto no_mem;

    const int s = set->v[ZVP_PE_SHARPNESS];
    run->sharp = (s > 0 ? s * 41 : s * 22) * 8 / run->scale8;
    if (run->sharp != 0) {
        run->edge = (int16_t *)malloc(8161u * sizeof(int16_t));
        if (!run->edge) goto no_mem;
        for (int i = 0; i <= 8160; ++i) {
            const int d = i - 4080;
            const int ad = d < 0 ? -d : d;
            /* Sharpening leaves faint differences, mostly noise, nearly alone. */
            const int kept = s > 0 ? (d * ad) / (ad + 19) : d;
            run->edge[i] = (int16_t)(kept * run->sharp / 256);
        }
    }
    const int g = set->v[ZVP_PE_GRAIN];
    if (g > 0 && tile) {
        run->tile = tile;
        /* On a shrunk picture grain averages out. */
        const int px8 = 12 + 44 * clampi(set->v[ZVP_PE_GRAIN_SIZE], 0, 2) / 10;
        const int keep = run->scale8 > 8 ? clampi(px8 * 256 / run->scale8, 0, 256) : 256;
        for (int v = 0; v < 256; ++v) {
            const int mid = 77 + (717 * v / 255) * (255 - v) / 255; /* 0.3 + 2.8 v (1 - v) */
            run->amp[v] = (uint16_t)((g * 147 * mid / 256) * keep / 256);
        }
    }
    run->scratch_w = max_w + 4;
    run->scratch = (uint8_t *)malloc((size_t)run->scratch_w * 11u + 16u);
    if (!run->scratch) goto no_mem;
    return 0;
no_mem:
    zvp_pe_run_end(run);
    return -ENOMEM;
}

void zvp_pe_run_end(zvp_pe_run_t *run)
{
    if (!run) return;
    free(run->table);
    free(run->edge);
    free(run->scratch);
    memset(run, 0, sizeof(*run));
}

void zvp_pe_apply(zvp_pe_run_t *run, const uint8_t *src, int sx, int sy, int sw, int sh,
                  int x0, int y0, int w, int h, uint8_t *dst)
{
    if (!run || !run->scratch || !src || !dst || w < 1 || w + 4 > run->scratch_w) return;
    const zvp_pe_map_t *m = run->map;
    const int sw4 = run->scratch_w;
    uint8_t *line[5];
    int have[5];
    for (int i = 0; i < 5; ++i) {
        line[i] = run->scratch + i * sw4;
        have[i] = -1;
    }
    uint8_t *lo = run->scratch + 5 * sw4, *hi = run->scratch + 6 * sw4;
    uint16_t *col = (uint16_t *)(((uintptr_t)(run->scratch + 7 * sw4) + 3u) & ~(uintptr_t)3u);
    uint32_t row_a[ZVP_PE_MAP + 1], row_b[ZVP_PE_MAP + 1];
    const uint32_t step = ((uint32_t)m->w << 16) / (uint32_t)run->pic_w;
    const int preview = run->scale8 > 8;

    for (int j = 0; j < h; ++j) {
        const int y = y0 + j;
        const uint8_t *p = src + ((size_t)(y - sy) * (size_t)sw + (size_t)(x0 - sx)) * 3u;
        uint8_t *o = dst + (size_t)j * (size_t)w * 3u;
        const uint8_t *mid = NULL;

        if (run->sharp != 0) {
            const uint8_t *l[5];
            for (int k = 0; k < 5; ++k) { /* brightness of five rows, two extra pixels each side */
                const int yy = clampi(y + k - 2, sy, sy + sh - 1);
                const int slot = yy % 5;
                if (have[slot] != yy) {
                    have[slot] = yy;
                    const uint8_t *q = src + (size_t)(yy - sy) * (size_t)sw * 3u;
                    uint8_t *t = line[slot];
                    for (int i = -2; i < w + 2; ++i) {
                        const uint8_t *c = q + clampi(x0 + i - sx, 0, sw - 1) * 3;
                        *t++ = (uint8_t)((77u * c[0] + 150u * c[1] + 29u * c[2]) >> 8);
                    }
                }
                l[k] = line[slot];
            }
            mid = l[2];
            for (int i = 0; i < w + 4; ++i) {
                const uint8_t a = l[1][i], b = l[2][i], c = l[3][i];
                col[i] = (uint16_t)(15u * (l[0][i] + l[4][i]) + 61u * (a + c) + 104u * b);
                uint8_t mn = a < b ? a : b, mx = a < b ? b : a;
                lo[i] = c < mn ? c : mn;
                hi[i] = c > mx ? c : mx;
            }
        }
        uint32_t t = 0u;
        int cell = -1;
        int32_t a16 = 0, b16 = 0, da = 0, db = 0;
        if (run->tone) {
            int fy = (int)((((int64_t)y * 2 + 1) * m->h * 128) / run->pic_h) - 128;
            fy = clampi(fy, 0, (m->h - 1) * 256);
            const int iy = clampi(fy >> 8, 0, m->h - 2);
            fy -= iy << 8;
            const uint16_t *a0 = m->a + iy * m->w, *b0 = m->b + iy * m->w;
            for (int i = 0; i < m->w; ++i) {
                row_a[i] = (uint32_t)a0[i] * (uint32_t)(256 - fy) + (uint32_t)a0[i + m->w] * (uint32_t)fy;
                row_b[i] = (uint32_t)b0[i] * (uint32_t)(256 - fy) + (uint32_t)b0[i + m->w] * (uint32_t)fy;
            }
            row_a[m->w] = row_a[m->w - 1];
            row_b[m->w] = row_b[m->w - 1];
            t = (uint32_t)x0 * step + step / 2u;
        }
        const int8_t *grain = run->tile ? run->tile + ((preview ? y * 5 : y) & (ZVP_PE_TILE - 1)) * ZVP_PE_TILE : NULL;
        const uint32_t gx = preview ? (uint32_t)(y * 3) : 0u;

        for (int i = 0; i < w; ++i, p += 3, o += 3) {
            int r = p[0] << 4, g = p[1] << 4, b = p[2] << 4;
            if (run->tone) {
                /* half a cell to the left: values sit in the middle of their cell */
                const int32_t at = (int32_t)t - 32768;
                const int c = at < 0 ? 0 : at >> 16;
                if (c != cell) {
                    cell = c;
                    const int f = at < 0 ? 0 : (at & 0xFFFF);
                    da = (int32_t)(((int64_t)((int32_t)row_a[c + 1] - (int32_t)row_a[c]) * step) >> 16);
                    db = (int32_t)(((int64_t)((int32_t)row_b[c + 1] - (int32_t)row_b[c]) * step) >> 16);
                    a16 = (int32_t)row_a[c] + (int32_t)(((int64_t)((int32_t)row_a[c + 1] - (int32_t)row_a[c]) * f) >> 16);
                    b16 = (int32_t)row_b[c] + (int32_t)(((int64_t)((int32_t)row_b[c + 1] - (int32_t)row_b[c]) * f) >> 16);
                }
                const int luma = (77 * p[0] + 150 * p[1] + 29 * p[2]) >> 8;
                int area = (((a16 >> 8) * luma) + b16) >> 12;
                area = area < 0 ? 0 : (area > 255 ? 255 : area);
                const uint16_t *q = run->table + (size_t)area * 256u;
                r = q[p[0]];
                if (run->planes == 1) {
                    g = q[p[1]];
                    b = q[p[2]];
                } else {
                    g = q[65536 + p[1]];
                    b = q[131072 + p[2]];
                }
                if (at >= 0) {
                    a16 += da;
                    b16 += db;
                }
                t += step;
            }
            int add = 0;
            if (mid) {
                const uint32_t soft = (15u * (col[i] + (uint32_t)col[i + 4]) +
                                       61u * (col[i + 1] + (uint32_t)col[i + 3]) + 104u * col[i + 2]) >> 12;
                const int l16 = mid[i + 2] << 4;
                add = run->edge[l16 - (int)soft + 4080];
                if (run->sharp > 0 && add != 0) { /* edges may overshoot only a little */
                    int mn = lo[i + 1] < lo[i + 2] ? lo[i + 1] : lo[i + 2];
                    int mx = hi[i + 1] > hi[i + 2] ? hi[i + 1] : hi[i + 2];
                    if (lo[i + 3] < mn) mn = lo[i + 3];
                    if (hi[i + 3] > mx) mx = hi[i + 3];
                    if (l16 + add > (mx + 6) * 16) add = (mx + 6) * 16 - l16;
                    if (l16 + add < (mn - 6) * 16) add = (mn - 6) * 16 - l16;
                }
            }
            if (grain) {
                const int v = (77 * r + 150 * g + 29 * b) >> 12;
                const uint32_t x = preview ? (uint32_t)((x0 + i) * 7) + gx : (uint32_t)(x0 + i);
                add += (grain[x & (ZVP_PE_TILE - 1)] * run->amp[v]) >> 8;
            }
            add += 8;
            r = (r + add) >> 4;
            g = (g + add) >> 4;
            b = (b + add) >> 4;
            o[0] = (uint8_t)(r < 0 ? 0 : (r > 255 ? 255 : r));
            o[1] = (uint8_t)(g < 0 ? 0 : (g > 255 ? 255 : g));
            o[2] = (uint8_t)(b < 0 ? 0 : (b > 255 ? 255 : b));
        }
    }
}

/* ============================================================================
 * Reading a JPEG in pieces
 * ========================================================================== */

typedef struct pe_reader {
    zvp_pe_ctx_t *ctx;
    const char   *path;
    size_t        base;
    size_t        pos;
    size_t        len;
    size_t        at;
    uint8_t      *buf;
    uint64_t      us;
    /* Called with every decoded block, B G R order. 0 stops. */
    int         (*block)(void *user, const uint8_t *bgr, int x, int y, int w, int h);
    void         *user;
} pe_reader_t;

static bool pe_stopped(zvp_pe_ctx_t *ctx)
{
    return __atomic_load_n(&ctx->cancel, __ATOMIC_ACQUIRE) != 0;
}

static size_t pe_in(JDEC *jd, uint8_t *out, size_t n)
{
    pe_reader_t *r = (pe_reader_t *)jd->device;
    size_t done = 0u;
    while (done < n) {
        if (r->at == r->len) {
            if (pe_stopped(r->ctx)) return 0u;
            const uint64_t t = now_us();
            size_t got = 0u;
            const int rc = r->ctx->ops.read_range(r->path, r->base + r->pos, r->buf, PE_READ, &got);
            r->us += now_us() - t;
            if (rc != 0 || got == 0u) break;
            r->pos += got;
            r->len = got;
            r->at = 0u;
        }
        size_t take = r->len - r->at;
        if (take > n - done) take = n - done;
        if (out) memcpy(out + done, r->buf + r->at, take);
        r->at += take;
        done += take;
    }
    return done;
}

static int pe_out(JDEC *jd, void *bitmap, JRECT *rect)
{
    pe_reader_t *r = (pe_reader_t *)jd->device;
    return r->block(r->user, (const uint8_t *)bitmap, rect->left, rect->top,
                    rect->right - rect->left + 1, rect->bottom - rect->top + 1);
}

/* Prepares first, so size() can set things up. 1 from decode: stopped by block(). */
static int pe_decode(pe_reader_t *r, int scale, int (*size)(void *user, int w, int h))
{
    uint8_t *pool = (uint8_t *)malloc(PE_POOL);
    r->buf = (uint8_t *)malloc(PE_READ);
    int rc = -ENOMEM;
    if (pool && r->buf) {
        JDEC jd;
        rc = -EIO;
        if (jd_prepare(&jd, pe_in, pool, PE_POOL, r) == JDR_OK) {
            rc = size(r->user, jd.width >> scale, jd.height >> scale);
            if (rc == 0) {
                const JRESULT jr = jd_decomp(&jd, pe_out, (uint8_t)scale);
                rc = jr == JDR_OK ? 0 : (jr == JDR_INTR ? 1 : -EIO);
            }
        }
    }
    free(pool);
    free(r->buf);
    r->buf = NULL;
    return pe_stopped(r->ctx) ? -ECANCELED : rc;
}

static void copy_bgr(uint8_t *d, const uint8_t *s, int n)
{
    for (int i = 0; i < n; ++i, d += 3, s += 3) {
        d[0] = s[2];
        d[1] = s[1];
        d[2] = s[0];
    }
}

/* A window of the picture, or all of it. */
typedef struct pe_part {
    uint8_t *rgb;
    int x, y, w, h;
    int pic_w, pic_h;
    bool whole;
    bool last; /* the last block was there */
} pe_part_t;

static int part_size(void *user, int w, int h)
{
    pe_part_t *p = (pe_part_t *)user;
    p->pic_w = w;
    p->pic_h = h;
    if (!p->whole) return 0;
    if (w < 16 || h < 16 || (int64_t)w * h > 2000000) return -EINVAL;
    p->w = w;
    p->h = h;
    p->rgb = (uint8_t *)malloc((size_t)w * (size_t)h * 3u);
    return p->rgb ? 0 : -ENOMEM;
}

static int part_block(void *user, const uint8_t *bgr, int x, int y, int w, int h)
{
    pe_part_t *p = (pe_part_t *)user;
    const int x0 = x > p->x ? x : p->x;
    const int x1 = x + w < p->x + p->w ? x + w : p->x + p->w;
    if (x1 > x0) {
        for (int j = 0; j < h; ++j) {
            const int yy = y + j - p->y;
            if (yy < 0 || yy >= p->h) continue;
            copy_bgr(p->rgb + ((size_t)yy * (size_t)p->w + (size_t)(x0 - p->x)) * 3u,
                     bgr + ((size_t)j * (size_t)w + (size_t)(x0 - x)) * 3u, x1 - x0);
        }
        if (y + h >= p->y + p->h && x + w >= p->x + p->w) {
            p->last = true;
            return p->whole; /* nothing below is needed */
        }
    }
    return 1;
}

/* ============================================================================
 * Jobs (worker thread)
 * ========================================================================== */

static void pe_log(zvp_pe_ctx_t *ctx, const char *msg)
{
    if (ctx->ops.log_line) ctx->ops.log_line(msg);
}

static void pe_log_mem(zvp_pe_ctx_t *ctx, const char *what)
{
#if !defined(ZVP_HOST_TEST)
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return;
    unsigned long mem_free = 0ul, cached = 0ul, v = 0ul;
    char line[96];
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "MemFree: %lu", &v) == 1) mem_free = v;
        else if (sscanf(line, "Cached: %lu", &v) == 1) cached = v;
    }
    fclose(f);
    char msg[96];
    snprintf(msg, sizeof(msg), "[edit] mem %s free=%luK cached=%luK", what, mem_free, cached);
    pe_log(ctx, msg);
#else
    (void)ctx;
    (void)what;
#endif
}

#define MS(us) ((unsigned)((us) / 1000u))

static int job_open(zvp_pe_ctx_t *ctx)
{
    zvp_pe_photo_t *ph = ctx->photo;
    const uint64_t t0 = now_us();
    pe_log_mem(ctx, "open");
    zvp_dexp_jpeg_meta_t meta;
    uint8_t *head = (uint8_t *)malloc(PE_HEAD);
    if (!head) return -ENOMEM;
    size_t got = 0u;
    int rc = ctx->ops.read_range(ph->path, 0u, head, PE_HEAD, &got);
    if (rc != 0) rc = -EIO;
    else rc = zvp_dexp_parse_head(head, got, &meta);
    free(head);
    if (rc != 0) return rc;
    ph->w = meta.width;
    ph->h = meta.height;
    ph->orientation = meta.orientation >= 1 && meta.orientation <= 8 ? meta.orientation : 1;
    ph->app1_offset = meta.has_app1 ? meta.app1_offset : 0u;
    ph->app1_len = meta.has_app1 ? meta.app1_len : 0u;
    if (ph->w < 64 || ph->h < 64) return -EINVAL;
    const uint64_t t1 = now_us();

    /* The preview inside the file is quick; without a good one the photo itself. */
    pe_part_t part;
    const char *from = "preview";
    rc = -ENOENT;
    memset(&part, 0, sizeof(part));
    if (meta.has_preview && meta.preview_offset > 0u) {
        part.whole = true;
        pe_reader_t r = { .ctx = ctx, .path = ph->path, .base = meta.preview_offset, .block = part_block, .user = &part };
        rc = pe_decode(&r, 1, part_size);
        const int64_t d = (int64_t)part.w * ph->h - (int64_t)part.h * ph->w;
        /* Another shape means black bars. */
        if (rc == 0 && (!part.last || part.w < 480 || (d < 0 ? -d : d) * 50 > (int64_t)part.w * ph->h)) rc = -EINVAL;
        if (rc != 0) {
            free(part.rgb);
            part.rgb = NULL;
        }
    }
    if (rc != 0 && rc != -ECANCELED) {
        from = "photo";
        memset(&part, 0, sizeof(part));
        part.whole = true;
        const int scale = ph->w >= 4800 ? 3 : (ph->w >= 2400 ? 2 : (ph->w >= 1200 ? 1 : 0));
        pe_reader_t r = { .ctx = ctx, .path = ph->path, .block = part_block, .user = &part };
        rc = pe_decode(&r, scale, part_size);
        if (rc == 0 && !part.last) rc = -EIO;
    }
    if (rc != 0) {
        free(part.rgb);
        return rc > 0 ? -EIO : rc;
    }
    const uint64_t t2 = now_us();
    uint8_t *view = (uint8_t *)malloc((size_t)ZVP_PE_VIEW_W * ZVP_PE_VIEW_H * 3u);
    if (!view) rc = -ENOMEM;
    if (rc == 0) {
        rc = zvp_dr_fit_rgb(part.rgb, part.w, part.h, ph->orientation, view, ZVP_PE_VIEW_W, ZVP_PE_VIEW_H,
                            &ph->fit_x, &ph->fit_y, &ph->fit_w, &ph->fit_h);
    }
    if (rc == 0) {
        for (int y = 0; y < ph->fit_h; ++y) {
            memcpy(ph->fit + (size_t)y * (size_t)ph->fit_w * 3u,
                   view + ((size_t)(y + ph->fit_y) * ZVP_PE_VIEW_W + (size_t)ph->fit_x) * 3u, (size_t)ph->fit_w * 3u);
        }
        rc = zvp_pe_map_build(part.rgb, part.w, part.h, &ph->raw_map);
    }
    if (rc == 0) rc = zvp_pe_map_build(ph->fit, ph->fit_w, ph->fit_h, &ph->map);
    free(view);
    free(part.rgb);
    char msg[ZVP_PE_PATH_MAX + 128u];
    snprintf(msg, sizeof(msg), "[edit] opened %s %dx%d o=%d from=%s head=%ums picture=%ums prepare=%ums rc=%d",
             ph->path, ph->w, ph->h, ph->orientation, from, MS(t1 - t0), MS(t2 - t1), MS(now_us() - t2), rc);
    pe_log(ctx, msg);
    return rc;
}

/* The file's rectangle behind an upright one. */
static void upright_to_raw(int o, int w, int h, int x, int y, int cw, int ch, int out[4])
{
    const bool swap = o >= 5;
    int x0 = swap ? y : x, rw = swap ? ch : cw;
    int y0 = swap ? x : y, rh = swap ? cw : ch;
    if (o == 2 || o == 3 || o == 7 || o == 8) x0 = w - x0 - rw;
    if (o == 3 || o == 4 || o == 6 || o == 7) y0 = h - y0 - rh;
    out[0] = x0;
    out[1] = y0;
    out[2] = rw;
    out[3] = rh;
}

static int job_zoom(zvp_pe_ctx_t *ctx)
{
    zvp_pe_photo_t *ph = ctx->photo;
    const uint64_t t0 = now_us();
    const bool swap = ph->orientation >= 5;
    const int uw = swap ? ph->h : ph->w, uh = swap ? ph->w : ph->h;
    const int cw = uw < ZVP_PE_VIEW_W ? uw : ZVP_PE_VIEW_W;
    const int ch = uh < ZVP_PE_VIEW_H ? uh : ZVP_PE_VIEW_H;
    const int cx = clampi(ctx->zoom_x - cw / 2, 0, uw - cw);
    const int cy = clampi(ctx->zoom_y - ch / 2, 0, uh - ch);
    int raw[4];
    upright_to_raw(ph->orientation, ph->w, ph->h, cx, cy, cw, ch, raw);
    pe_part_t part;
    memset(&part, 0, sizeof(part));
    part.x = raw[0];
    part.y = raw[1];
    part.w = raw[2];
    part.h = raw[3];
    part.rgb = (uint8_t *)malloc((size_t)part.w * (size_t)part.h * 3u);
    if (!part.rgb) return -ENOMEM;
    pe_reader_t r = { .ctx = ctx, .path = ph->path, .block = part_block, .user = &part };
    int rc = pe_decode(&r, 0, part_size);
    if (rc >= 0) rc = part.last ? 0 : -EIO;
    if (rc == 0) {
        rc = zvp_dr_fit_rgb(part.rgb, part.w, part.h, ph->orientation, ph->crop, cw, ch, NULL, NULL, NULL, NULL);
    }
    free(part.rgb);
    if (rc == 0) {
        ph->crop_x = cx;
        ph->crop_y = cy;
        ph->crop_w = cw;
        ph->crop_h = ch;
        ph->crop_ok = true;
    }
    char msg[128];
    snprintf(msg, sizeof(msg), "[edit] 100%% at %d,%d: %ums (read %ums, %uK) rc=%d", cx, cy,
             MS(now_us() - t0), MS(r.us), (unsigned)(r.pos / 1024u), rc);
    pe_log(ctx, msg);
    return rc;
}

int zvp_pe_need_tile(zvp_pe_ctx_t *ctx, const zvp_pe_set_t *set)
{
    if (set->v[ZVP_PE_GRAIN] <= 0) return 0;
    const int size = set->v[ZVP_PE_GRAIN_SIZE];
    if (ctx->tile && ctx->tile_size == size) return 0;
    const uint64_t t = now_us();
    int8_t *fresh = zvp_pe_tile_create(size);
    if (!fresh) return -ENOMEM;
    free(ctx->tile);
    ctx->tile = fresh;
    ctx->tile_size = size;
    char msg[64];
    snprintf(msg, sizeof(msg), "[edit] grain size %d made in %ums", size, MS(now_us() - t));
    pe_log(ctx, msg);
    return 0;
}

/* ---- the small picture in the EXIF data, shown in lists ------------------------- */

static uint32_t tiff_get(const uint8_t *p, int n, bool le)
{
    uint32_t v = 0u;
    for (int i = 0; i < n; ++i) v |= (uint32_t)p[i] << (8 * (le ? i : n - 1 - i));
    return v;
}

static void exif_new_thumb(uint8_t *app1, size_t len, const uint8_t *rgb, int w, int h)
{
    if (!app1 || len < 14u || memcmp(app1, "Exif\0\0", 6u) != 0) return;
    uint8_t *t = app1 + 6;
    const size_t n = len - 6u;
    const bool le = t[0] == 'I';
    size_t ifd = tiff_get(t + 4, 4, le);
    if (ifd > n - 2u) return;
    size_t cnt = tiff_get(t + ifd, 2, le);
    if (ifd + 2u + cnt * 12u + 4u > n) return;
    ifd = tiff_get(t + ifd + 2u + cnt * 12u, 4, le);
    if (ifd == 0u || ifd > n - 2u) return;
    cnt = tiff_get(t + ifd, 2, le);
    if (ifd + 2u + cnt * 12u > n) return;
    size_t off = 0u, size = 0u;
    uint8_t *size_at = NULL;
    for (size_t i = 0u; i < cnt; ++i) {
        uint8_t *e = t + ifd + 2u + i * 12u;
        const uint32_t tag = tiff_get(e, 2, le);
        if (tag == 0x0201u) off = tiff_get(e + 8, 4, le);
        if (tag == 0x0202u && tiff_get(e + 2, 2, le) == 4u) {
            size_at = e + 8;
            size = tiff_get(e + 8, 4, le);
        }
    }
    if (!size_at || off == 0u || size < 256u || off > n || size > n - off) return;
    uint8_t *small = (uint8_t *)malloc(160u * 120u * 3u);
    if (!small) return;
    if (zvp_dr_fit_rgb(rgb, w, h, 1, small, 160, 120, NULL, NULL, NULL, NULL) == 0) {
        for (int q = 85; q >= 25; q -= 15) {
            uint8_t *jpg = NULL;
            size_t jl = 0u;
            if (zvp_dexp_encode_jpeg(small, 160, 120, q, 422, NULL, 0u, &jpg, &jl) != 0) break;
            if (jl <= size) { /* it must fit where the old one was */
                memcpy(t + off, jpg, jl);
                memset(t + off + jl, 0, size - jl);
                for (int i = 0; i < 4; ++i) size_at[i] = (uint8_t)(jl >> (8 * (le ? i : 3 - i)));
                free(jpg);
                break;
            }
            free(jpg);
        }
    }
    free(small);
}

/* ---- saving --------------------------------------------------------------------- */

typedef struct pe_save {
    zvp_pe_ctx_t *ctx;
    zvp_pe_run_t  run;
    zvp_dexp_enc_t *enc;
    const uint8_t *exif;
    size_t        exif_len;
    const char   *tmp;
    int           w, h;
    uint8_t      *rows;   /* decoded rows [top, top + count) */
    uint8_t      *out;
    int           cap;
    int           top;
    int           count;
    int           next;   /* first row not finished yet */
    size_t        written;
    int           rc;
    uint64_t      us_edit, us_enc, us_write;
} pe_save_t;

static int save_flush(pe_save_t *s, bool force)
{
    size_t n = 0u;
    const uint8_t *d = zvp_dexp_enc_data(s->enc, &n);
    if (n == 0u || (!force && n < PE_WRITE - 65536u)) return 0;
    const uint64_t t = now_us();
    const int rc = s->ctx->ops.append(NULL, s->tmp, NULL, 0u, d, n);
    s->us_write += now_us() - t;
    if (rc != 0) return rc;
    s->written += n;
    zvp_dexp_enc_drain(s->enc);
    return 0;
}

static int save_size(void *user, int w, int h)
{
    pe_save_t *s = (pe_save_t *)user;
    if (w != s->w || h != s->h) return -EINVAL;
    s->cap = 48;
    s->rows = (uint8_t *)malloc((size_t)w * (size_t)s->cap * 3u);
    s->out = (uint8_t *)malloc((size_t)w * 8u * 3u);
    s->enc = zvp_dexp_enc_begin(w, h, ZVP_PE_QUALITY, 422, s->exif, s->exif_len, PE_WRITE);
    return s->rows && s->out && s->enc ? 0 : -ENOMEM;
}

/* Finish every strip whose two rows below have arrived. */
static int save_strips(pe_save_t *s)
{
    const int end = s->top + s->count;
    while (s->next < s->h && (end >= s->next + 10 || end >= s->h)) {
        const int n = s->h - s->next < 8 ? s->h - s->next : 8;
        const uint64_t t0 = now_us();
        zvp_pe_apply(&s->run, s->rows, 0, s->top, s->w, s->count, 0, s->next, s->w, n, s->out);
        const uint64_t t1 = now_us();
        int rc = zvp_dexp_enc_rows(s->enc, s->out, n);
        s->us_edit += t1 - t0;
        s->us_enc += now_us() - t1;
        if (rc == 0) rc = save_flush(s, false);
        if (rc != 0) return rc;
        s->next += n;
    }
    const int keep_from = s->next - 2 > s->top ? s->next - 2 : s->top;
    const int drop = keep_from - s->top;
    if (drop > 0) {
        s->count = s->count > drop ? s->count - drop : 0;
        memmove(s->rows, s->rows + (size_t)drop * (size_t)s->w * 3u, (size_t)s->count * (size_t)s->w * 3u);
        s->top = keep_from;
    }
    __atomic_store_n(&s->ctx->progress, s->next * 100 / s->h, __ATOMIC_RELEASE);
    return 0;
}

static int save_block(void *user, const uint8_t *bgr, int x, int y, int w, int h)
{
    pe_save_t *s = (pe_save_t *)user;
    const int at = y - s->top;
    if (at < 0 || at + h > s->cap || x + w > s->w) {
        s->rc = -EINVAL;
        return 0;
    }
    for (int j = 0; j < h; ++j) {
        copy_bgr(s->rows + ((size_t)(at + j) * (size_t)s->w + (size_t)x) * 3u, bgr + (size_t)j * (size_t)w * 3u, w);
    }
    if (x + w < s->w) return 1;
    s->count = at + h;
    s->rc = save_strips(s);
    return s->rc == 0 && !pe_stopped(s->ctx);
}

/* "A:/DCIM/100MSDCF/ZV_03341.JPG" -> the same folder, "EDT03341", then "ED203341"...
 * Eight characters: small cards take no longer names. */
static int save_name(zvp_pe_ctx_t *ctx, const char *path, char *full, char *tmp, size_t cap, char stem[9])
{
    const char *base = strrchr(path, '/');
    const char *dot = strrchr(path, '.');
    if (!base || !dot || dot < base + 5) return -EINVAL;
    const int dir = (int)(base - path) + 1;
    char digits[6] = "00000";
    int n = 4;
    for (const char *c = dot - 1; c > base && n >= 0 && *c >= '0' && *c <= '9'; --c) digits[n--] = *c;
    for (int i = 1; i < 100; ++i) {
        char pre[4] = "EDT";
        if (i >= 10) snprintf(pre, sizeof(pre), "E%02d", i);
        else if (i > 1) snprintf(pre, sizeof(pre), "ED%d", i);
        snprintf(stem, 9u, "%s%s", pre, digits);
        if (snprintf(full, cap, "%.*s%s.JPG", dir, path, stem) >= (int)cap) return -ENAMETOOLONG;
        snprintf(tmp, cap, "%.*s%s.TMP", dir, path, stem);
        if (!ctx->ops.exists(full)) return 0;
    }
    return -EEXIST;
}

/* Whole and closed: right length, right first and last bytes. */
static bool file_is_whole(zvp_pe_ctx_t *ctx, const char *path, size_t len)
{
    uint8_t b[8];
    size_t got = 0u;
    if (ctx->ops.read_range(path, 0u, b, 2u, &got) != 0 || got != 2u || b[0] != 0xFFu || b[1] != 0xD8u) return false;
    return ctx->ops.read_range(path, len - 2u, b, sizeof(b), &got) == 0 && got == 2u && b[0] == 0xFFu && b[1] == 0xD9u;
}

static int save_finish(zvp_pe_ctx_t *ctx, const char *tmp, const char *full, size_t len)
{
    char msg[96];
    if (!file_is_whole(ctx, tmp, len)) return -EIO;
    int rc = ctx->ops.rename ? ctx->ops.rename(tmp, full) : -ENOSYS;
    snprintf(msg, sizeof(msg), "[edit] rename rc=%d (0x%08x)", rc, (unsigned)rc);
    pe_log(ctx, msg);
    if (rc == 0 && file_is_whole(ctx, full, len)) return 0;
    if (ctx->ops.exists(full) || !ctx->ops.exists(tmp)) return -EIO;

    /* No rename: copy it over. */
    uint8_t *buf = (uint8_t *)malloc(PE_READ);
    if (!buf) return -ENOMEM;
    rc = 0;
    for (size_t at = 0u; at < len && rc == 0;) {
        size_t got = 0u;
        rc = pe_stopped(ctx) ? -ECANCELED : ctx->ops.read_range(tmp, at, buf, PE_READ, &got);
        if (rc == 0 && got == 0u) rc = -EIO;
        if (rc == 0) rc = ctx->ops.append(NULL, full, NULL, 0u, buf, got);
        at += got;
    }
    free(buf);
    if (rc == 0 && !file_is_whole(ctx, full, len)) rc = -EIO;
    if (rc != 0) (void)ctx->ops.remove(full);
    return rc;
}

static int job_save(zvp_pe_ctx_t *ctx)
{
    zvp_pe_photo_t *ph = ctx->photo;
    const uint64_t t0 = now_us();
    char full[ZVP_PE_PATH_MAX], tmp[ZVP_PE_PATH_MAX], stem[9];
    pe_log_mem(ctx, "save");
    uint32_t mb = 0u;
    if (ctx->ops.free_mb && ctx->ops.free_mb(ph->path[0], &mb) == 0 && mb < PE_FREE_MB) return -ENOSPC;
    int rc = save_name(ctx, ph->path, full, tmp, sizeof(full), stem);
    if (rc != 0) return rc;
    if (ctx->ops.exists(tmp)) (void)ctx->ops.remove(tmp); /* left from a save that was cut off */
    if (ctx->ops.exists(tmp)) return -EEXIST;
    if ((rc = zvp_pe_need_tile(ctx, &ctx->save_set)) != 0) return rc;

    uint8_t *app1 = NULL, *exif = NULL;
    size_t exif_len = 0u;
    if (ph->app1_len >= 14u && ph->app1_len <= 65533u && (app1 = (uint8_t *)malloc(ph->app1_len)) != NULL) {
        size_t got = 0u;
        if (ctx->ops.read_range(ph->path, ph->app1_offset, app1, ph->app1_len, &got) != 0 || got != ph->app1_len) {
            free(app1);
            return -EIO;
        }
    }
    (void)zvp_dexp_exif_build_app1(app1, app1 ? ph->app1_len : 0u, (uint32_t)ph->w, (uint32_t)ph->h,
                                   "ZVE10-Plugin Edit", &exif, &exif_len);
    if (exif_len > 65533u && app1) { /* no room for the note: the camera's own data as it was */
        free(exif);
        exif = app1;
        exif_len = ph->app1_len;
        app1 = NULL;
    }
    free(app1);

    pe_save_t *s = (pe_save_t *)calloc(1u, sizeof(*s));
    if (!s) {
        free(exif);
        return -ENOMEM;
    }
    s->ctx = ctx;
    s->tmp = tmp;
    s->w = ph->w;
    s->h = ph->h;
    /* The list picture: the small copy of the screen, edited the same way. */
    if (exif && ph->orientation == 1) {
        uint8_t *view = (uint8_t *)malloc((size_t)ph->fit_w * (size_t)ph->fit_h * 3u);
        zvp_pe_set_t light = ctx->save_set;
        light.v[ZVP_PE_SHARPNESS] = light.v[ZVP_PE_GRAIN] = 0;
        if (view && zvp_pe_run_begin(&s->run, &light, &ph->map, NULL, ph->fit_w, ph->fit_h, 8, ph->fit_w) == 0) {
            zvp_pe_apply(&s->run, ph->fit, 0, 0, ph->fit_w, ph->fit_h, 0, 0, ph->fit_w, ph->fit_h, view);
            zvp_pe_run_end(&s->run);
            exif_new_thumb(exif, exif_len, view, ph->fit_w, ph->fit_h);
        }
        free(view);
    }
    s->exif = exif;
    s->exif_len = exif_len;
    rc = zvp_pe_run_begin(&s->run, &ctx->save_set, &ph->raw_map, ctx->tile, ph->w, ph->h, 8, ph->w);
    const uint64_t t1 = now_us();
    pe_reader_t r = { .ctx = ctx, .path = ph->path, .block = save_block, .user = s };
    if (rc == 0) rc = pe_decode(&r, 0, save_size);
    if (rc > 0) rc = s->rc != 0 ? s->rc : -EIO;
    if (rc == 0 && s->next != s->h) rc = -EIO;
    if (rc == 0) rc = save_flush(s, true);
    const uint64_t t2 = now_us();
    pe_log_mem(ctx, "written");
    if (rc == 0) rc = save_finish(ctx, tmp, full, s->written);
    if (ctx->ops.exists(tmp)) (void)ctx->ops.remove(tmp);
    if (rc == 0) snprintf(ctx->saved, sizeof(ctx->saved), "%s", stem);

    char msg[320];
    const uint64_t rest = r.us + s->us_edit + s->us_enc + s->us_write;
    snprintf(msg, sizeof(msg),
             "[edit] saved %s %uK total=%ums prepare=%ums read=%ums decode=%ums edit=%ums encode=%ums write=%ums finish=%ums set=%d,%d,%d,%d,%d,%d,%d,%d rc=%d",
             stem, (unsigned)(s->written / 1024u), MS(now_us() - t0), MS(t1 - t0), MS(r.us),
             MS(t2 - t1 > rest ? t2 - t1 - rest : 0u), MS(s->us_edit), MS(s->us_enc), MS(s->us_write),
             MS(now_us() - t2), ctx->save_set.v[0], ctx->save_set.v[1], ctx->save_set.v[2], ctx->save_set.v[3],
             ctx->save_set.v[4], ctx->save_set.v[5], ctx->save_set.v[6], ctx->save_set.v[7], rc);
    pe_log(ctx, msg);
    zvp_pe_run_end(&s->run);
    zvp_dexp_enc_free(s->enc);
    free(s->rows);
    free(s->out);
    free(s);
    free(exif);
    return rc;
}

static void *pe_worker(void *arg)
{
    zvp_pe_ctx_t *ctx = (zvp_pe_ctx_t *)arg;
    pthread_mutex_lock(&ctx->lock);
    while (!ctx->stop) {
        if (ctx->job == ZVP_PE_JOB_NONE) {
            pthread_cond_wait(&ctx->cond, &ctx->lock);
            continue;
        }
        const zvp_pe_job_t job = ctx->job;
        pthread_mutex_unlock(&ctx->lock);
        int rc = pe_stopped(ctx) ? -ECANCELED : 0;
        if (rc == 0) rc = job == ZVP_PE_JOB_OPEN ? job_open(ctx) : (job == ZVP_PE_JOB_ZOOM ? job_zoom(ctx) : job_save(ctx));
        if (rc != 0) {
            char msg[64];
            snprintf(msg, sizeof(msg), "[edit] job %d failed rc=%d (0x%08x)", (int)job, rc, (unsigned)rc);
            pe_log(ctx, msg);
        }
        pthread_mutex_lock(&ctx->lock);
        ctx->rc = rc;
        ctx->done = job;
        ctx->job = ZVP_PE_JOB_NONE;
    }
    pthread_mutex_unlock(&ctx->lock);
    return NULL;
}

/* ============================================================================
 * Screen side
 * ========================================================================== */

int zvp_pe_init(zvp_pe_ctx_t *ctx, const zvp_pe_ops_t *ops)
{
    if (!ctx || !ops) return -EINVAL;
    memset(ctx, 0, sizeof(*ctx));
    ctx->ops = *ops;
    if (pthread_mutex_init(&ctx->lock, NULL) != 0) return -ENOMEM;
    if (pthread_cond_init(&ctx->cond, NULL) != 0) {
        pthread_mutex_destroy(&ctx->lock);
        return -ENOMEM;
    }
    ctx->initialized = true;
    return 0;
}

bool zvp_pe_busy(zvp_pe_ctx_t *ctx)
{
    if (!ctx || !ctx->initialized) return false;
    pthread_mutex_lock(&ctx->lock);
    const bool busy = ctx->job != ZVP_PE_JOB_NONE;
    pthread_mutex_unlock(&ctx->lock);
    return busy;
}

void zvp_pe_cancel(zvp_pe_ctx_t *ctx)
{
    if (ctx && ctx->initialized) __atomic_store_n(&ctx->cancel, 1, __ATOMIC_RELEASE);
}

static void pe_free(zvp_pe_ctx_t *ctx)
{
    free(ctx->photo);
    free(ctx->tile);
    ctx->photo = NULL;
    ctx->tile = NULL;
}

void zvp_pe_shutdown(zvp_pe_ctx_t *ctx)
{
    if (!ctx || !ctx->initialized) return;
    zvp_pe_cancel(ctx);
    if (ctx->thread_on) {
        pthread_mutex_lock(&ctx->lock);
        ctx->stop = true;
        pthread_cond_broadcast(&ctx->cond);
        pthread_mutex_unlock(&ctx->lock);
        (void)pthread_join(ctx->thread, NULL);
    }
    pe_free(ctx);
    pthread_cond_destroy(&ctx->cond);
    pthread_mutex_destroy(&ctx->lock);
    memset(ctx, 0, sizeof(*ctx));
}

static int pe_start(zvp_pe_ctx_t *ctx, zvp_pe_job_t job)
{
    if (!ctx->thread_on) {
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        (void)pthread_attr_setstacksize(&attr, 256u * 1024u);
        const int rc = pthread_create(&ctx->thread, &attr, pe_worker, ctx);
        pthread_attr_destroy(&attr);
        if (rc != 0) return -rc;
        ctx->thread_on = true;
    }
    pthread_mutex_lock(&ctx->lock);
    const bool busy = ctx->job != ZVP_PE_JOB_NONE;
    if (!busy) {
        __atomic_store_n(&ctx->cancel, 0, __ATOMIC_RELEASE);
        __atomic_store_n(&ctx->progress, 0, __ATOMIC_RELEASE);
        ctx->done = ZVP_PE_JOB_NONE;
        ctx->job = job;
        pthread_cond_broadcast(&ctx->cond);
    }
    pthread_mutex_unlock(&ctx->lock);
    return busy ? -EBUSY : 0;
}

bool zvp_pe_jpeg_path(const char *opened, char *out, size_t cap)
{
    const size_t n = opened ? strlen(opened) : 0u;
    if (n < 12u || n >= cap || n >= ZVP_PE_PATH_MAX) return false;
    static const char ext[2][5] = { ".jpg", ".arw" };
    bool ok = false;
    for (int e = 0; e < 2; ++e) {
        bool same = true;
        for (int i = 0; i < 4; ++i) {
            const char c = opened[n - 4u + (size_t)i];
            same = same && (c >= 'A' && c <= 'Z' ? c + 32 : c) == ext[e][i];
        }
        ok = ok || same;
    }
    const char *dcim = strstr(opened, "DCIM");
    if (!ok || (!dcim && !strstr(opened, "dcim"))) return false; /* not the picture of a video */
    for (size_t i = 0u; i <= n; ++i) out[i] = opened[i] == '\\' ? '/' : opened[i]; /* Sony opens "A:\\DCIM\\..." */
    if (out[n - 1u] == 'W' || out[n - 1u] == 'w') memcpy(out + n - 4u, ".JPG", 4u);
    return true;
}

int zvp_pe_open(zvp_pe_ctx_t *ctx, const char *path)
{
    if (!ctx || !ctx->initialized || !path || strlen(path) >= ZVP_PE_PATH_MAX) return -EINVAL;
    if (zvp_pe_busy(ctx)) return -EBUSY;
    if (!ctx->photo) ctx->photo = (zvp_pe_photo_t *)malloc(sizeof(*ctx->photo));
    if (!ctx->photo) return -ENOMEM;
    memset(ctx->photo, 0, sizeof(*ctx->photo));
    snprintf(ctx->photo->path, sizeof(ctx->photo->path), "%s", path);
    ctx->saved[0] = '\0';
    const int rc = pe_start(ctx, ZVP_PE_JOB_OPEN);
    if (rc != 0) pe_free(ctx);
    ctx->open = rc == 0;
    return rc;
}

int zvp_pe_zoom(zvp_pe_ctx_t *ctx, int x, int y)
{
    if (!ctx || !ctx->open || !ctx->photo) return -EINVAL;
    if (zvp_pe_busy(ctx)) return -EBUSY;
    ctx->zoom_x = x;
    ctx->zoom_y = y;
    ctx->photo->crop_ok = false;
    return pe_start(ctx, ZVP_PE_JOB_ZOOM);
}

int zvp_pe_save(zvp_pe_ctx_t *ctx, const zvp_pe_set_t *set)
{
    if (!ctx || !ctx->open || !ctx->photo || !set) return -EINVAL;
    if (zvp_pe_busy(ctx)) return -EBUSY;
    ctx->save_set = *set;
    return pe_start(ctx, ZVP_PE_JOB_SAVE);
}

zvp_pe_job_t zvp_pe_take_done(zvp_pe_ctx_t *ctx, int *rc)
{
    if (!ctx || !ctx->initialized) return ZVP_PE_JOB_NONE;
    pthread_mutex_lock(&ctx->lock);
    const zvp_pe_job_t d = ctx->done;
    ctx->done = ZVP_PE_JOB_NONE;
    if (rc) *rc = ctx->rc;
    pthread_mutex_unlock(&ctx->lock);
    return d;
}

void zvp_pe_close(zvp_pe_ctx_t *ctx)
{
    if (!ctx || !ctx->initialized) return;
    ctx->open = false;
    pthread_mutex_lock(&ctx->lock);
    const bool stop = ctx->job == ZVP_PE_JOB_OPEN || ctx->job == ZVP_PE_JOB_ZOOM;
    pthread_mutex_unlock(&ctx->lock);
    if (stop) zvp_pe_cancel(ctx);
    zvp_pe_tick(ctx);
}

void zvp_pe_tick(zvp_pe_ctx_t *ctx)
{
    if (ctx && ctx->initialized && !ctx->open && ctx->photo && !zvp_pe_busy(ctx)) pe_free(ctx);
}
