#include "zvp_darkroom.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "zvp_darkroom_calib.h"

#define DR_EC_MAX   65500.0f
#define DR_LIN_MAX  8192.0f
#define DR_KNOTS    97u

typedef struct dr_curve {
    float x[DR_KNOTS];
    float y[DR_KNOTS];
} dr_curve_t;

typedef struct dr_grid {
    float d[405][3]; /* [Y][Cb][Cr], already scaled by the blend amounts */
} dr_grid_t;

static float dr_clamp(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* ---- the camera's colour steps ------------------------------------------ */

static void dr_rgb_to_ycc(const float rgb[3], float ycc[3])
{
    ycc[0] = 0.299f * rgb[0] + 0.587f * rgb[1] + 0.114f * rgb[2];
    ycc[1] = -0.168736f * rgb[0] - 0.331264f * rgb[1] + 0.5f * rgb[2];
    ycc[2] = 0.5f * rgb[0] - 0.418688f * rgb[1] - 0.081312f * rgb[2];
}

static void dr_ycc_to_rgb(const float ycc[3], float rgb[3])
{
    rgb[0] = ycc[0] + 1.402f * ycc[2];
    rgb[1] = ycc[0] - 0.344136f * ycc[1] - 0.714136f * ycc[2];
    rgb[2] = ycc[0] + 1.772f * ycc[1];
}

/* 96 tone curve points over 9 segments; each segment has 1 << exp points. */
static void dr_curve_init(dr_curve_t *c, const uint32_t y96[96], const uint8_t exps[9])
{
    uint32_t n = 0u;
    c->x[0] = 0.0f;
    c->y[0] = 0.0f;
    for (uint32_t s = 0u; s < 9u; ++s) {
        uint32_t cnt = 1u << (exps[s] & 7u);
        float step = (float)g_zvp_stock_ec_seg_width[s] / (float)cnt;
        for (uint32_t j = 1u; j <= cnt && n < 96u; ++j) {
            n++;
            c->x[n] = (float)g_zvp_stock_ec_seg_start[s] + (float)j * step;
            c->y[n] = (float)y96[n - 1u];
        }
    }
    while (n < 96u) { /* malformed exponents: stay flat rather than read junk */
        n++;
        c->x[n] = c->x[n - 1u] + 1.0f;
        c->y[n] = c->y[n - 1u];
    }
}

static float dr_interp(const float *xs, const float *ys, float x)
{
    uint32_t lo = 0u, hi = DR_KNOTS - 1u;
    if (x <= xs[0]) return ys[0];
    if (x >= xs[hi]) return ys[hi];
    while (hi - lo > 1u) {
        uint32_t mid = (lo + hi) >> 1;
        if (xs[mid] <= x) lo = mid;
        else hi = mid;
    }
    float span = xs[hi] - xs[lo];
    return span > 0.0f ? ys[lo] + (ys[hi] - ys[lo]) * ((x - xs[lo]) / span) : ys[lo];
}

/* The grid's colour axes are not even: these two tables convert to and fro. */
static float dr_nl_inv(float c)
{
    float a = (c < 0.0f ? -c : c) * 4.0f;
    if (a >= 512.0f) a = 512.0f;
    int i = (int)a;
    if (i > 511) i = 511;
    float v = (float)k_dr_nl_inv[i] +
              ((float)k_dr_nl_inv[i + 1] - (float)k_dr_nl_inv[i]) * (a - (float)i);
    return c < 0.0f ? -v : v;
}

static float dr_nl_fwd(float c)
{
    float a = c < 0.0f ? -c : c;
    if (a >= 128.0f) a = 128.0f;
    int i = (int)a;
    if (i > 127) i = 127;
    float v = ((float)k_dr_nl_fwd[i] +
               ((float)k_dr_nl_fwd[i + 1] - (float)k_dr_nl_fwd[i]) * (a - (float)i)) * 0.25f;
    return c < 0.0f ? -v : v;
}

static void dr_axis(float u, int cells, int *i, float *f)
{
    u = dr_clamp(u, 0.0f, (float)cells);
    *i = (int)u;
    if (*i > cells - 1) *i = cells - 1;
    *f = u - (float)*i;
}

static void dr_grid_eval(const dr_grid_t *g, const float in[3], float out[3])
{
    float cb = dr_nl_inv(in[1]);
    float cr = dr_nl_inv(in[2]);
    int iy, ib, ir;
    float fy, fb, fr;
    float d[3] = {0.0f, 0.0f, 0.0f};
    dr_axis(in[0] / 64.0f, 4, &iy, &fy);
    dr_axis((cb + 128.0f) / 32.0f, 8, &ib, &fb);
    dr_axis((cr + 128.0f) / 32.0f, 8, &ir, &fr);
    for (int k = 0; k < 8; ++k) {
        float w = ((k & 4) ? fy : 1.0f - fy) * ((k & 2) ? fb : 1.0f - fb) *
                  ((k & 1) ? fr : 1.0f - fr);
        const float *n = g->d[(iy + (k >> 2)) * 81 + (ib + ((k >> 1) & 1)) * 9 + ir + (k & 1)];
        d[0] += w * n[0];
        d[1] += w * n[1];
        d[2] += w * n[2];
    }
    out[0] = dr_clamp(in[0] + d[0], 0.0f, 255.0f);
    out[1] = dr_nl_fwd(cb + d[1] * 0.75f);
    out[2] = dr_nl_fwd(cr + d[2] * 0.75f);
}

static void dr_coef8(const int16_t c[8], const float in[3], float out[3])
{
    float cb = in[1] + (float)(in[2] >= 0.0f ? c[0] : c[2]) / ZVP_DR_DENOM_CR2CB * in[2];
    float cr = in[2] + (float)(in[1] >= 0.0f ? c[3] : c[1]) / ZVP_DR_DENOM_CB2CR * in[1];
    out[0] = in[0];
    out[1] = cb * (float)(cb < 0.0f ? c[5] : c[7]) / 64.0f;
    out[2] = cr * (float)(cr >= 0.0f ? c[4] : c[6]) / 64.0f;
}

static void dr_coef8_undo(const int16_t c[8], const float in[3], float out[3])
{
    float cb = in[1] / ((float)(in[1] < 0.0f ? c[5] : c[7]) / 64.0f);
    float cr = in[2] / ((float)(in[2] >= 0.0f ? c[4] : c[6]) / 64.0f);
    out[0] = in[0];
    out[1] = 0.0f;
    out[2] = 0.0f;
    /* The mixing amounts depend on the signs we are solving for: try all four. */
    for (int q = 0; q < 4; ++q) {
        bool bp = (q & 1) != 0;
        bool rp = (q & 2) != 0;
        float kb = (float)(rp ? c[0] : c[2]) / ZVP_DR_DENOM_CR2CB;
        float kr = (float)(bp ? c[3] : c[1]) / ZVP_DR_DENOM_CB2CR;
        float det = 1.0f - kb * kr;
        float b = (cb - kb * cr) / det;
        float r = (cr - kr * cb) / det;
        if ((bp ? b >= -1e-4f : b < 1e-4f) && (rp ? r >= -1e-4f : r < 1e-4f)) {
            out[1] = b;
            out[2] = r;
        }
    }
}

/* ---- small matrix helpers ------------------------------------------------ */

static void dr_mat_mul(const float a[9], const float b[9], float out[9])
{
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            out[r * 3 + c] = a[r * 3] * b[c] + a[r * 3 + 1] * b[3 + c] + a[r * 3 + 2] * b[6 + c];
        }
    }
}

static void dr_mat_inv(const float m[9], float out[9])
{
    float c0 = m[4] * m[8] - m[5] * m[7];
    float c1 = m[5] * m[6] - m[3] * m[8];
    float c2 = m[3] * m[7] - m[4] * m[6];
    float d = 1.0f / (m[0] * c0 + m[1] * c1 + m[2] * c2);
    out[0] = c0 * d;
    out[1] = (m[2] * m[7] - m[1] * m[8]) * d;
    out[2] = (m[1] * m[5] - m[2] * m[4]) * d;
    out[3] = c1 * d;
    out[4] = (m[0] * m[8] - m[2] * m[6]) * d;
    out[5] = (m[2] * m[3] - m[0] * m[5]) * d;
    out[6] = c2 * d;
    out[7] = (m[1] * m[6] - m[0] * m[7]) * d;
    out[8] = (m[0] * m[4] - m[1] * m[3]) * d;
}

/* ---- one whole trip through the camera ----------------------------------- */

typedef struct dr_look {
    float m[9];
    dr_curve_t ec;
    int16_t coef[8];
    dr_grid_t grid;
    bool use_grid;
} dr_look_t;

static void dr_stock_curve(dr_curve_t *c)
{
    uint8_t exps[9];
    for (uint32_t i = 0u; i < 9u; ++i) exps[i] = (uint8_t)g_zvp_stock_ec_gamma_sub1[96u + i];
    dr_curve_init(c, g_zvp_stock_ec_gamma_sub1, exps);
}

static void dr_stock_grid(dr_grid_t *g)
{
    for (uint32_t i = 0u; i < 405u; ++i) {
        for (uint32_t k = 0u; k < 3u; ++k) g->d[i][k] = (float)k_dr_stock_grid[i][k];
    }
}

static void dr_look_stock(dr_look_t *l)
{
    memset(l, 0, sizeof(*l));
    l->m[0] = l->m[4] = l->m[8] = 1.0f;
    dr_stock_curve(&l->ec);
    memcpy(l->coef, k_dr_stock_coef8, sizeof(l->coef));
    dr_stock_grid(&l->grid);
    l->use_grid = true;
}

static int dr_s7(uint32_t v)
{
    v &= 0x7Fu;
    return v >= 64u ? (int)v - 128 : (int)v;
}

static void dr_look_from_packet(const zvp_lut_slot_packet_t *p, dr_look_t *l)
{
    dr_look_stock(l);
    if ((p->ch_mask & ZVP_COLOR_CH_MATRIX) != 0u) {
        float cmd[9], rel[9], tinv[9], tmp[9];
        for (int i = 0; i < 9; ++i) cmd[i] = (float)p->photo_matrix[i] / 1024.0f;
        if ((p->flags & ZVP_COLOR_FLAG_MATRIX_MUL) != 0u) {
            memcpy(rel, cmd, sizeof(rel));
        } else {
            float st[9], sti[9];
            for (int i = 0; i < 9; ++i) st[i] = (float)k_dr_stock_mat_q10[i] / 1024.0f;
            dr_mat_inv(st, sti);
            dr_mat_mul(cmd, sti, rel);
        }
        dr_mat_inv(k_dr_space_t, tinv);
        dr_mat_mul(k_dr_space_t, rel, tmp);
        dr_mat_mul(tmp, tinv, l->m);
    }
    if ((p->ch_mask & ZVP_COLOR_CH_GAMMA96) != 0u) {
        dr_curve_init(&l->ec, p->ec_sub1_y96, p->ec_sub1_exps);
    }
    if ((p->ch_mask & ZVP_COLOR_CH_COEF8) != 0u) {
        memcpy(l->coef, p->photo_coef, sizeof(l->coef));
    }
    if ((p->ch_mask & ZVP_COLOR_CH_LUT3D) != 0u) {
        /* The camera reads a blend of 0 as full strength (32). */
        float by = (float)(p->lut_blend_y ? p->lut_blend_y : 32u) / 32.0f;
        float bc = (float)(p->lut_blend_c ? p->lut_blend_c : 32u) / 32.0f;
        for (uint32_t i = 0u; i < 405u; ++i) {
            uint32_t w = p->grid1620[g_zvp_stock_lut3d_perm[i]];
            l->grid.d[i][0] = (float)dr_s7(w >> 16) * by;
            l->grid.d[i][1] = (float)dr_s7(w >> 8) * bc;
            l->grid.d[i][2] = (float)dr_s7(w) * bc;
        }
    }
}

static void dr_forward(const dr_look_t *l, const float lin[3], float rgb[3])
{
    float e[3], a[3], b[3];
    for (int r = 0; r < 3; ++r) {
        float v = l->m[r * 3] * lin[0] + l->m[r * 3 + 1] * lin[1] + l->m[r * 3 + 2] * lin[2];
        e[r] = dr_interp(l->ec.x, l->ec.y, dr_clamp(v, 0.0f, DR_LIN_MAX)) * (255.0f / DR_EC_MAX);
    }
    dr_rgb_to_ycc(e, a);
    dr_coef8(l->coef, a, b);
    if (l->use_grid) dr_grid_eval(&l->grid, b, a);
    else memcpy(a, b, sizeof(a));
    dr_ycc_to_rgb(a, rgb);
    for (int i = 0; i < 3; ++i) rgb[i] = dr_clamp(rgb[i], 0.0f, 255.0f);
}

static float dr_node(uint32_t i)
{
    return (float)i * (255.0f / (float)(ZVP_DR_N - 1u));
}

/* The stock curve is flat above this point, so a blown channel could have
 * been any brighter value. Use the least: more would turn blown skin or
 * sky into a false colour under looks that tame highlights. */
static float dr_white(const dr_look_t *st)
{
    for (uint32_t i = 0u; i < DR_KNOTS; ++i) {
        if (st->ec.y[i] >= DR_EC_MAX) return st->ec.x[i];
    }
    return DR_LIN_MAX;
}

/* One colour of a finished photo back to the signal before the look. */
static void dr_undo(const dr_look_t *st, float white, const float in[3], float lin[3], float res[3])
{
    float want[3], c[3], t[3], e[3];
    dr_rgb_to_ycc(in, want);
    memcpy(c, want, sizeof(c));
    for (int it = 0; it < 10; ++it) {
        dr_grid_eval(&st->grid, c, t);
        for (int k = 0; k < 3; ++k) c[k] = want[k] - (t[k] - c[k]);
    }
    dr_coef8_undo(st->coef, c, t);
    dr_ycc_to_rgb(t, e);
    for (int k = 0; k < 3; ++k) {
        float y = dr_clamp(e[k], 0.0f, 255.0f) * (DR_EC_MAX / 255.0f);
        float x = dr_interp(st->ec.y, st->ec.x, y);
        lin[k] = x > white ? white : x;
    }
    dr_forward(st, lin, t);
    for (int k = 0; k < 3; ++k) res[k] = in[k] - t[k];
}

/* And forward again through a film. */
static void dr_redo(const dr_look_t *l, bool mono, const float lin[3], const float res[3], float out[3])
{
    float r[3] = {res[0], res[1], res[2]};
    dr_forward(l, lin, out);
    if (mono) { /* a colour error must not tint a black and white look */
        r[0] = r[1] = r[2] = 0.299f * r[0] + 0.587f * r[1] + 0.114f * r[2];
    }
    for (int k = 0; k < 3; ++k) out[k] += r[k];
}

void zvp_dr_base_build(zvp_dr_base_t *base)
{
    if (!base) return;
    dr_look_t st;
    dr_look_stock(&st);
    const float white = dr_white(&st);
    uint32_t n = 0u;
    for (uint32_t r = 0u; r < ZVP_DR_N; ++r) {
        for (uint32_t g = 0u; g < ZVP_DR_N; ++g) {
            for (uint32_t b = 0u; b < ZVP_DR_N; ++b, ++n) {
                const float in[3] = {dr_node(r), dr_node(g), dr_node(b)};
                dr_undo(&st, white, in, base->linear[n], base->residual[n]);
            }
        }
    }
}

void zvp_dr_colors_undo(const uint8_t *rgb, uint32_t n, float (*lin)[3], float (*res)[3])
{
    if (!rgb || !lin || !res) return;
    dr_look_t st;
    dr_look_stock(&st);
    const float white = dr_white(&st);
    for (uint32_t i = 0u; i < n; ++i, rgb += 3) {
        const float in[3] = {(float)rgb[0], (float)rgb[1], (float)rgb[2]};
        dr_undo(&st, white, in, lin[i], res[i]);
    }
}

void zvp_dr_colors_look(const zvp_lut_slot_packet_t *pkt, const uint8_t *rgb, uint32_t n,
                        const float (*lin)[3], const float (*res)[3], uint8_t *out)
{
    if (!rgb || !lin || !res || !out) return;
    if (!pkt) {
        memcpy(out, rgb, (size_t)n * 3u);
        return;
    }
    dr_look_t l;
    dr_look_from_packet(pkt, &l);
    const bool mono = zvp_lut_look_is_monochrome(NULL, pkt->photo_matrix);
    for (uint32_t i = 0u; i < n; ++i, out += 3) {
        float v[3];
        dr_redo(&l, mono, lin[i], res[i], v);
        for (int k = 0; k < 3; ++k) out[k] = (uint8_t)(dr_clamp(v[k], 0.0f, 255.0f) + 0.5f);
    }
}

void zvp_dr_cube_build(const zvp_dr_base_t *base, const zvp_lut_slot_packet_t *pkt,
                       int strength_pct, zvp_dr_cube_t *out)
{
    if (!out) return;
    dr_look_t l;
    float s = pkt && base ? dr_clamp((float)strength_pct, 0.0f, 100.0f) / 100.0f : 0.0f;
    bool mono = false;
    if (s > 0.0f) {
        dr_look_from_packet(pkt, &l);
        mono = zvp_lut_look_is_monochrome(NULL, pkt->photo_matrix);
    }
    uint32_t n = 0u;
    for (uint32_t r = 0u; r < ZVP_DR_N; ++r) {
        for (uint32_t g = 0u; g < ZVP_DR_N; ++g) {
            for (uint32_t b = 0u; b < ZVP_DR_N; ++b, ++n) {
                const float in[3] = {dr_node(r), dr_node(g), dr_node(b)};
                float v[3] = {in[0], in[1], in[2]};
                if (s > 0.0f) {
                    dr_redo(&l, mono, base->linear[n], base->residual[n], v);
                    for (int k = 0; k < 3; ++k) v[k] = in[k] + (v[k] - in[k]) * s;
                }
                for (int k = 0; k < 3; ++k) {
                    out->v[n][k] = (int16_t)(dr_clamp(v[k], 0.0f, 255.0f) * (float)ZVP_DR_ONE + 0.5f);
                }
            }
        }
    }
}

/* ---- pixels ---------------------------------------------------------------- */

void zvp_dr_cube_apply(const zvp_dr_cube_t *cube, const uint8_t *src, uint8_t *dst, size_t pixels)
{
    if (!cube || !src || !dst) return;
    uint16_t base[256]; /* node index */
    uint16_t frac[256]; /* 0..256 towards the next node */
    for (uint32_t i = 0u; i < 256u; ++i) {
        uint32_t p = (i * (ZVP_DR_N - 1u) * 256u + 127u) / 255u;
        uint32_t c = p >> 8;
        if (c > ZVP_DR_N - 2u) c = ZVP_DR_N - 2u;
        base[i] = (uint16_t)c;
        frac[i] = (uint16_t)(p - (c << 8));
    }
    const int sr = (int)(ZVP_DR_N * ZVP_DR_N);
    const int sg = (int)ZVP_DR_N;
    const int sb = 1;
    uint32_t last = 0xFFFFFFFFu;
    uint8_t o[3] = {0u, 0u, 0u};
    for (size_t i = 0u; i < pixels; ++i, src += 3, dst += 3) {
        uint32_t key = ((uint32_t)src[0] << 16) | ((uint32_t)src[1] << 8) | src[2];
        if (key != last) {
            last = key;
            int fr = frac[src[0]], fg = frac[src[1]], fb = frac[src[2]];
            const int16_t *p0 = cube->v[(int)base[src[0]] * sr + (int)base[src[1]] * sg + base[src[2]]];
            /* Tetrahedral: walk the cell's axes from largest to smallest fraction. */
            int f1, f2, f3, a, b;
            if (fr >= fg) {
                if (fg >= fb)      { f1 = fr; f2 = fg; f3 = fb; a = sr; b = sr + sg; }
                else if (fr >= fb) { f1 = fr; f2 = fb; f3 = fg; a = sr; b = sr + sb; }
                else               { f1 = fb; f2 = fr; f3 = fg; a = sb; b = sb + sr; }
            } else {
                if (fr >= fb)      { f1 = fg; f2 = fr; f3 = fb; a = sg; b = sg + sr; }
                else if (fg >= fb) { f1 = fg; f2 = fb; f3 = fr; a = sg; b = sg + sb; }
                else               { f1 = fb; f2 = fg; f3 = fr; a = sb; b = sb + sg; }
            }
            const int16_t *p1 = p0 + a * 3;
            const int16_t *p2 = p0 + b * 3;
            const int16_t *p3 = p0 + (sr + sg + sb) * 3;
            for (int k = 0; k < 3; ++k) {
                int v = p0[k] * (256 - f1) + p1[k] * (f1 - f2) + p2[k] * (f2 - f3) + p3[k] * f3;
                v = (v + 128 * ZVP_DR_ONE) / (256 * ZVP_DR_ONE);
                o[k] = (uint8_t)(v > 255 ? 255 : v);
            }
        }
        dst[0] = o[0];
        dst[1] = o[1];
        dst[2] = o[2];
    }
}

int zvp_dr_fit_rgb(const uint8_t *rgb, int w, int h, int orientation,
                   uint8_t *out, int gw, int gh,
                   int *out_x, int *out_y, int *out_w, int *out_h)
{
    if (!rgb || !out || w <= 0 || h <= 0 || gw <= 0 || gh <= 0) return -EINVAL;
    if (orientation < 1 || orientation > 8) orientation = 1;
    bool swap = orientation >= 5;
    int ow = swap ? h : w;
    int oh = swap ? w : h;
    int dw, dh;
    if ((int64_t)ow * gh > (int64_t)oh * gw) {
        dw = gw;
        dh = (int)(((int64_t)oh * gw + ow / 2) / ow);
    } else {
        dh = gh;
        dw = (int)(((int64_t)ow * gh + oh / 2) / oh);
    }
    dw = dw < 1 ? 1 : (dw > gw ? gw : dw);
    dh = dh < 1 ? 1 : (dh > gh ? gh : dh);
    int ox = (gw - dw) / 2, oy = (gh - dh) / 2;
    memset(out, 0, (size_t)gw * (size_t)gh * 3u);

    /* Where upright (0,0), one step right and one step down land in the file. */
    bool fx = orientation == 2 || orientation == 3 || orientation == 7 || orientation == 8;
    bool fy = orientation == 3 || orientation == 4 || orientation == 6 || orientation == 7;
    for (int y = 0; y < dh; ++y) {
        int v0 = (int)((int64_t)y * oh / dh);
        int v1 = (int)((int64_t)(y + 1) * oh / dh);
        if (v1 <= v0) v1 = v0 + 1;
        uint8_t *dp = out + ((size_t)(oy + y) * (size_t)gw + (size_t)ox) * 3u;
        for (int x = 0; x < dw; ++x, dp += 3) {
            int u0 = (int)((int64_t)x * ow / dw);
            int u1 = (int)((int64_t)(x + 1) * ow / dw);
            if (u1 <= u0) u1 = u0 + 1;
            /* Upright box [u0,u1)x[v0,v1) as a box in the stored picture. */
            int x0 = swap ? v0 : u0, x1 = swap ? v1 : u1;
            int y0 = swap ? u0 : v0, y1 = swap ? u1 : v1;
            if (fx) { int t = w - x1; x1 = w - x0; x0 = t; }
            if (fy) { int t = h - y1; y1 = h - y0; y0 = t; }
            uint32_t sum[3] = {0u, 0u, 0u};
            uint32_t cnt = (uint32_t)(x1 - x0) * (uint32_t)(y1 - y0);
            for (int sy = y0; sy < y1; ++sy) {
                const uint8_t *sp = rgb + ((size_t)sy * (size_t)w + (size_t)x0) * 3u;
                for (int sx = x0; sx < x1; ++sx, sp += 3) {
                    sum[0] += sp[0];
                    sum[1] += sp[1];
                    sum[2] += sp[2];
                }
            }
            for (int k = 0; k < 3; ++k) dp[k] = (uint8_t)((sum[k] + cnt / 2u) / cnt);
        }
    }
    if (out_x) *out_x = ox;
    if (out_y) *out_y = oy;
    if (out_w) *out_w = dw;
    if (out_h) *out_h = dh;
    return 0;
}

void zvp_dr_dither_argb(const uint8_t *rgb, uint32_t *argb, int w, int h)
{
    static const uint8_t bayer[8][8] = {
        { 0, 32,  8, 40,  2, 34, 10, 42}, {48, 16, 56, 24, 50, 18, 58, 26},
        {12, 44,  4, 36, 14, 46,  6, 38}, {60, 28, 52, 20, 62, 30, 54, 22},
        { 3, 35, 11, 43,  1, 33,  9, 41}, {51, 19, 59, 27, 49, 17, 57, 25},
        {15, 47,  7, 39, 13, 45,  5, 37}, {63, 31, 55, 23, 61, 29, 53, 21}};
    if (!rgb || !argb) return;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x, rgb += 3, ++argb) {
            /* v/17 + threshold in [0,1): black stays 0 and white stays 15. */
            uint32_t t = ((uint32_t)bayer[y & 7][x & 7] * 2u + 1u) * 17u;
            uint32_t r = ((uint32_t)rgb[0] * 128u + t) / (17u * 128u);
            uint32_t g = ((uint32_t)rgb[1] * 128u + t) / (17u * 128u);
            uint32_t b = ((uint32_t)rgb[2] * 128u + t) / (17u * 128u);
            *argb = 0xFF000000u | (r * 0x110000u) | (g * 0x1100u) | (b * 0x11u);
        }
    }
}

/* ---- session ---------------------------------------------------------------- */

static bool dr_in_list(const zvp_lut_ctx_t *lut, uint32_t slot, uint8_t list)
{
    if (slot == 0u || slot >= lut->num_slots || slot >= ZVP_LUT_NUM_SLOTS) return false;
    return list == ZVP_LUT_CAT_FAV ? zvp_lut_is_favorite(lut, slot)
                                   : zvp_lut_slot_category(lut, slot) == list;
}

/* First film after `from` in the list, wrapping; may return `from` itself. */
static uint32_t dr_next_in_list(const zvp_lut_ctx_t *lut, uint32_t from, int dir, uint8_t list)
{
    uint32_t n = lut->num_slots < ZVP_LUT_NUM_SLOTS ? lut->num_slots : ZVP_LUT_NUM_SLOTS;
    if (n < 2u) return 0u;
    uint32_t cur = from < n ? from : 0u;
    for (uint32_t i = 0u; i < n; ++i) {
        cur = (cur + (dir > 0 ? 1u : n - 1u)) % n;
        if (dr_in_list(lut, cur, list)) return cur;
    }
    return 0u;
}

bool zvp_dr_session_packet(const zvp_dr_session_t *s, zvp_lut_slot_packet_t *out)
{
    zvp_lut_slot_packet_t raw;
    if (!s || !s->lut || !out || s->slot == 0u ||
        !zvp_lut_get_base_slot_packet(s->lut, s->slot, &raw)) {
        return false;
    }
    zvp_lut_apply_adjust_ext_to_packet(&raw, s->lut->adjust[s->slot],
                                       &s->lut->ext_adjust[s->slot], out);
    return true;
}

static void dr_session_paint(zvp_dr_session_t *s, bool film_changed)
{
    const uint8_t *src = s->photo;
    if (film_changed) {
        zvp_lut_slot_packet_t pkt;
        bool ok = zvp_dr_session_packet(s, &pkt);
        zvp_dr_cube_build(s->base, ok ? &pkt : NULL, s->strength_pct, s->cube);
        zvp_dr_cube_apply(s->cube, s->photo, s->work, ZVP_DR_VIEW_PX);
    }
    if (!s->show_original) src = s->work;
    zvp_dr_dither_argb(src, s->screen, ZVP_DR_VIEW_W, ZVP_DR_VIEW_H);
    s->generation++;
}

/* Every key hides the help and any message, and leaves the original view. */
static void dr_session_touch(zvp_dr_session_t *s)
{
    s->hints = false;
    s->note[0] = '\0';
    s->show_original = false;
}

int zvp_dr_session_open(zvp_dr_session_t *s, const uint8_t *rgb, int w, int h, int orientation)
{
    if (!s || !s->lut || !s->base || !s->cube || !s->photo || !s->work || !s->screen) return -EINVAL;
    int rc = zvp_dr_fit_rgb(rgb, w, h, orientation, s->photo, ZVP_DR_VIEW_W, ZVP_DR_VIEW_H,
                            NULL, NULL, NULL, NULL);
    if (rc != 0) return rc;
    zvp_dr_base_build(s->base);
    if (s->strength_pct < 10u || s->strength_pct > 100u) s->strength_pct = 100u;
    /* Keep the film from the last visit; else a favourite; else the first there is. */
    if (!dr_in_list(s->lut, s->slot, s->list)) {
        s->slot = 0u;
        for (uint8_t l = 0u; l < ZVP_LUT_CAT_COUNT && s->slot == 0u; ++l) {
            s->list = l;
            s->slot = dr_next_in_list(s->lut, 0u, 1, l);
        }
    }
    s->show_original = false;
    s->hints = true;
    s->note[0] = '\0';
    dr_session_paint(s, true);
    return 0;
}

void zvp_dr_session_step_film(zvp_dr_session_t *s, int dir)
{
    if (!s || dir == 0) return;
    dr_session_touch(s);
    s->slot = dr_next_in_list(s->lut, s->slot, dir, s->list);
    dr_session_paint(s, true);
}

void zvp_dr_session_step_list(zvp_dr_session_t *s, int dir)
{
    if (!s || dir == 0) return;
    dr_session_touch(s);
    for (uint32_t i = 0u; i < ZVP_LUT_CAT_COUNT; ++i) {
        s->list = (uint8_t)((s->list + (dir > 0 ? 1u : ZVP_LUT_CAT_COUNT - 1u)) % ZVP_LUT_CAT_COUNT);
        uint32_t first = dr_next_in_list(s->lut, 0u, 1, s->list);
        if (first != 0u) {
            s->slot = first;
            break;
        }
    }
    dr_session_paint(s, true);
}

void zvp_dr_session_step_strength(zvp_dr_session_t *s, int dir)
{
    if (!s || dir == 0) return;
    dr_session_touch(s);
    int v = (int)s->strength_pct + (dir > 0 ? 10 : -10);
    s->strength_pct = (uint8_t)(v < 10 ? 10 : (v > 100 ? 100 : v));
    dr_session_paint(s, true);
}

void zvp_dr_session_toggle_original(zvp_dr_session_t *s)
{
    if (!s) return;
    bool was = s->show_original;
    dr_session_touch(s);
    s->show_original = !was;
    dr_session_paint(s, false);
}

void zvp_dr_session_position(const zvp_dr_session_t *s, uint32_t *pos, uint32_t *count)
{
    uint32_t p = 0u, c = 0u;
    if (s && s->lut) {
        for (uint32_t i = 1u; i < s->lut->num_slots && i < ZVP_LUT_NUM_SLOTS; ++i) {
            if (!dr_in_list(s->lut, i, s->list)) continue;
            c++;
            if (i == s->slot) p = c;
        }
    }
    if (pos) *pos = p;
    if (count) *count = c;
}

const char *zvp_dr_list_name(uint8_t list)
{
    static const char *const names[ZVP_LUT_CAT_COUNT] = {
        "Favourites", "Sony", "Fuji", "Ricoh", "Lumix", "Hasselblad / Leica", "Cinema", "Other"};
    return list < ZVP_LUT_CAT_COUNT ? names[list] : "";
}

void zvp_dr_copy_name(const char *photo_path, const char *film, char *out, size_t cap)
{
    if (!out || cap == 0u) return;
    const char *base = photo_path ? photo_path : "";
    for (const char *p = base; *p; ++p) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }
    const char *dot = strrchr(base, '.');
    int stem = dot ? (int)(dot - base) : (int)strlen(base);
    char tag[24];
    size_t n = 0u;
    for (const char *p = film ? film : ""; *p && n + 1u < sizeof(tag); ++p) {
        char c = *p;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        bool ok = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (ok) tag[n++] = c;
        else if (n > 0u && tag[n - 1u] != '-') tag[n++] = '-';
    }
    while (n > 0u && tag[n - 1u] == '-') n--;
    tag[n] = '\0';
    snprintf(out, cap, "%.*s_%s.JPG", stem > 40 ? 40 : stem, base, n ? tag : "FILM");
}
