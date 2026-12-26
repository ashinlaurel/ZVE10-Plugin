#include "zvp_safety_shutter.h"
#include "zvp_i18n.h"

#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(zvp_safety_shm_t) == 32u,
               "zvp_safety_shm_t 必须严格等于单条 32B Cortex-A5 D-Cache 缓存行");
_Static_assert(sizeof(zvp_safety_still_stat_t) == 32u,
               "zvp_safety_still_stat_t 必须严格等于单条 32B Cortex-A5 D-Cache 缓存行");

/* 拍照精细快门速度档位表（从 1/4s 到 1/4000s，含 1/3 档与常见速度） */
static const zvp_safety_speed_item_t k_speed_table[] = {
    { 1u,    4u, "1/4"    }, /* 0 */
    { 1u,    8u, "1/8"    }, /* 1 */
    { 1u,   10u, "1/10"   }, /* 2 */
    { 1u,   15u, "1/15"   }, /* 3 */
    { 1u,   20u, "1/20"   }, /* 4 */
    { 1u,   25u, "1/25"   }, /* 5 */
    { 1u,   30u, "1/30"   }, /* 6 */
    { 1u,   40u, "1/40"   }, /* 7 */
    { 1u,   50u, "1/50"   }, /* 8 */
    { 1u,   60u, "1/60"   }, /* 9  (默认视频最低快门) */
    { 1u,   80u, "1/80"   }, /* 10 */
    { 1u,  100u, "1/100"  }, /* 11 */
    { 1u,  120u, "1/120"  }, /* 12 */
    { 1u,  125u, "1/125"  }, /* 13 (默认稳拍档) */
    { 1u,  160u, "1/160"  }, /* 14 */
    { 1u,  200u, "1/200"  }, /* 15 */
    { 1u,  250u, "1/250"  }, /* 16 */
    { 1u,  320u, "1/320"  }, /* 17 */
    { 1u,  400u, "1/400"  }, /* 18 */
    { 1u,  500u, "1/500"  }, /* 19 (默认抓拍档) */
    { 1u,  640u, "1/640"  }, /* 20 */
    { 1u,  800u, "1/800"  }, /* 21 */
    { 1u, 1000u, "1/1000" }, /* 22 */
    { 1u, 1250u, "1/1250" }, /* 23 */
    { 1u, 1600u, "1/1600" }, /* 24 */
    { 1u, 2000u, "1/2000" }, /* 25 */
    { 1u, 2500u, "1/2500" }, /* 26 */
    { 1u, 3200u, "1/3200" }, /* 27 */
    { 1u, 4000u, "1/4000" }  /* 28 */
};

#define ZVP_SAFETY_SPEED_COUNT (sizeof(k_speed_table) / sizeof(k_speed_table[0]))
#define ZVP_SAFETY_DEFAULT_STEADY_IDX  13u /* 1/125 */
#define ZVP_SAFETY_DEFAULT_ACTION_IDX  19u /* 1/500 */

/* 无触点手动镜头预设焦距表 (mm) */
static const uint16_t k_manual_focal_table[] = {
    8u, 10u, 12u, 14u, 16u, 18u, 20u, 24u, 28u, 35u, 40u,
    50u, 56u, 75u, 85u, 105u, 135u, 150u, 200u, 300u, 400u
};
#define ZVP_SAFETY_FOCAL_COUNT (sizeof(k_manual_focal_table) / sizeof(k_manual_focal_table[0]))
#define ZVP_SAFETY_DEFAULT_FOCAL_IDX 11u /* 50mm */

/* 索尼原厂 5 档自适应安全快门倍率表 (x100，对应 -2 / -1 / 0 / +1 / +2 档: 0.25x..4.0x) */
static const uint16_t k_mult_x100_table[] = {
    25u, 50u, 100u, 200u, 400u
};
#define ZVP_SAFETY_MULT_COUNT (sizeof(k_mult_x100_table) / sizeof(k_mult_x100_table[0]))
#define ZVP_SAFETY_DEFAULT_MULT_IDX 2u /* 标准 1.0x */

/* Still stub, assembled from tools/safety_still_stub.S (the source is commented line by line).
 *
 * Why these fields (static disassembly of av-cam.bin 2.02/2.03):
 *   - [EC_ctx+0x2e0] tells stills (0, 4) from movie / S&Q (1..3). 0x744 is the shutter drive
 *     mode and 0x37c the strobe mode; neither says which exposure mode is set.
 *   - [EC_ctx+0x500..0x50a] is "ISO AUTO Min. SS". It is SOFT: it only says where Auto ISO
 *     starts to rise. Once ISO is at its maximum the program line goes on to slower speeds.
 *   - [EC_ctx+0x4bc] is the slowest shutter allowed at all (Q8.8 Tv, 0 = no limit). The setup
 *     function writes it at 0x63bc923c on every frame, before our hook, so whatever we raise
 *     is gone by itself in the next frame. 0x63b9d4cc turns it into the lower Tv limit of the
 *     program line: at the ISO maximum the shutter stays and the picture gets darker.
 *   - [EC_ctx+0x2d8] is the exposure mode (0 P, 1 A, 2 S, 3 M) and [EC_ctx+0x35c] the ISO
 *     setting (0 = AUTO). The hard limit is for A with Auto ISO only: in S and M the shutter
 *     is the photographer's, and with a fixed ISO it is the only thing left to expose with.
 *   - The AE state is one fixed structure at 0x6448af6c (passed by 0x63c08290 to every AE step).
 *     Its +0x134 is the exposure error in stops, set at 0x63ba2b82: scene minus what the limits
 *     (+0x72, +0x74), or in M the settings, can expose. We only read it, for the meter.
 */
static const uint8_t k_safety_stub_bin[208] = {
    0x70u, 0xB5u, 0x0Cu, 0x46u, 0x2Eu, 0x4Bu, 0x98u, 0x47u, 0x2Eu, 0x4Du, 0x07u, 0xEEu, 0x36u, 0x5Fu, 0xBFu, 0xF3u,
    0x4Fu, 0x8Fu, 0xB4u, 0xF8u, 0x0Au, 0x65u, 0xD4u, 0xF8u, 0xE0u, 0x32u, 0x28u, 0x68u, 0x2Bu, 0x49u, 0x88u, 0x42u,
    0x23u, 0xD1u, 0x59u, 0x1Eu, 0x02u, 0x29u, 0x20u, 0xD9u, 0x68u, 0x68u, 0x10u, 0xF0u, 0x02u, 0x0Fu, 0x1Cu, 0xD0u,
    0xA9u, 0x89u, 0xD1u, 0xB1u, 0x00u, 0x22u, 0xC4u, 0xF8u, 0x00u, 0x25u, 0x2Au, 0x69u, 0xC4u, 0xF8u, 0x04u, 0x25u,
    0x6Au, 0x69u, 0xA4u, 0xF8u, 0x08u, 0x25u, 0xA4u, 0xF8u, 0x0Au, 0x15u, 0x10u, 0xF0u, 0x04u, 0x0Fu, 0x0Cu, 0xD0u,
    0xD4u, 0xF8u, 0xD8u, 0x22u, 0x01u, 0x2Au, 0x08u, 0xD1u, 0xD4u, 0xF8u, 0x5Cu, 0x23u, 0x2Au, 0xB9u, 0xB4u, 0xF8u,
    0xBCu, 0x24u, 0x8Au, 0x42u, 0x01u, 0xD2u, 0xA4u, 0xF8u, 0xBCu, 0x14u, 0x05u, 0xF1u, 0x20u, 0x00u, 0x01u, 0x68u,
    0x01u, 0x31u, 0x01u, 0x60u, 0x86u, 0x80u, 0xB4u, 0xF8u, 0x0Au, 0x25u, 0xC2u, 0x80u, 0x94u, 0xF8u, 0x7Cu, 0x13u,
    0x94u, 0xF8u, 0x44u, 0x27u, 0x01u, 0x72u, 0x42u, 0x72u, 0x83u, 0x72u, 0x94u, 0xF8u, 0xD8u, 0x12u, 0xC1u, 0x72u,
    0xB4u, 0xF8u, 0xBCu, 0x14u, 0x81u, 0x81u, 0xB4u, 0xF8u, 0x5Cu, 0x13u, 0xC1u, 0x81u, 0x0Au, 0x4Au, 0xB2u, 0xF8u,
    0x34u, 0x11u, 0x01u, 0x82u, 0xB2u, 0xF8u, 0x32u, 0x11u, 0x41u, 0x82u, 0xB2u, 0xF8u, 0x72u, 0x10u, 0x81u, 0x82u,
    0xB2u, 0xF8u, 0x74u, 0x10u, 0xC1u, 0x82u, 0x07u, 0xEEu, 0x3Au, 0x0Fu, 0xBFu, 0xF3u, 0x4Fu, 0x8Fu, 0x70u, 0xBDu,
    0xDDu, 0x3Fu, 0xBDu, 0x63u, 0x00u, 0xA0u, 0x72u, 0x64u, 0x6Cu, 0xAFu, 0x48u, 0x64u, 0x53u, 0x53u, 0x56u, 0x5Au
};
_Static_assert(sizeof(k_safety_stub_bin) <= ZVP_SAFETY_CODE_MAX,
               "Still stub does not fit its slot");

typedef struct zvp_safety_bl_site {
    uint32_t pa;
    uint8_t  orig[4];
    uint8_t  patch[4];
} zvp_safety_bl_site_t;

static const zvp_safety_bl_site_t k_still_site = {
    ZVP_SAFETY_SITE_STILL_BL_PA,
    { 0x0Au, 0xF0u, 0x33u, 0xFDu }, /* bl #0x63bd3fdc @ 0x63BC9572 */
    { 0x61u, 0xF3u, 0x45u, 0xDDu }  /* bl #0x6472b000 @ 0x63BC9572 */
};

static void safety_log(const zvp_safety_shutter_ctx_t *ctx, const char *msg)
{
    if (ctx && ctx->ops.log_msg && msg) {
        ctx->ops.log_msg(msg);
    }
}

/* 纯整数 Q8.8 log2 计算：给定正有理数 p/q >= 1，返回 round(256 * log2(p/q)) */
static uint32_t ratio_log2_q8(uint64_t p, uint64_t q)
{
    if (q == 0ULL || p <= q) {
        return 0u;
    }
    uint32_t int_part = 0u;
    uint64_t rem = p;
    while ((rem >> 1) >= q) {
        q <<= 1;
        int_part++;
    }
    /* 将 (p / q) 归一化到 [1.0, 2.0) 的 16-bit 定点数 x (1.0 == 1<<15) */
    uint64_t x = (rem << 15) / q;
    if (x < (1ULL << 15)) {
        x = (1ULL << 15);
    }
    uint32_t frac9 = 0u;
    for (int i = 0; i < 9; ++i) {
        x = (x * x) >> 15;
        frac9 <<= 1;
        if (x >= (1ULL << 16)) {
            x >>= 1;
            frac9 |= 1u;
        }
    }
    return ((int_part << 9) + frac9 + 1u) >> 1;
}

uint32_t zvp_safety_frac_to_tv(uint32_t numer, uint32_t denom)
{
    if (numer == 0u) {
        numer = 1u;
    }
    if (denom == 0u) {
        denom = 1u;
    }
    if (denom >= numer) {
        uint32_t delta = ratio_log2_q8((uint64_t)denom, (uint64_t)numer);
        uint32_t tv = 0x1000u + delta;
        if (tv > 0x2100u) {
            tv = 0x2100u;
        }
        return tv;
    }
    uint32_t delta = ratio_log2_q8((uint64_t)numer, (uint64_t)denom);
    uint32_t tv = (delta < 0x1000u) ? (0x1000u - delta) : 0x0B00u;
    if (tv < 0x0B00u) {
        tv = 0x0B00u;
    }
    return tv;
}

size_t zvp_safety_speed_count(void)
{
    return ZVP_SAFETY_SPEED_COUNT;
}

const zvp_safety_speed_item_t *zvp_safety_speed_at(size_t idx)
{
    if (idx >= ZVP_SAFETY_SPEED_COUNT) {
        idx = ZVP_SAFETY_DEFAULT_STEADY_IDX;
    }
    return &k_speed_table[idx];
}

size_t zvp_safety_focal_count(void)
{
    return ZVP_SAFETY_FOCAL_COUNT;
}

uint16_t zvp_safety_focal_at(size_t idx)
{
    if (idx >= ZVP_SAFETY_FOCAL_COUNT) {
        idx = ZVP_SAFETY_DEFAULT_FOCAL_IDX;
    }
    return k_manual_focal_table[idx];
}

size_t zvp_safety_mult_count(void)
{
    return ZVP_SAFETY_MULT_COUNT;
}

uint8_t zvp_safety_mult_x10_at(size_t idx)
{
    if (idx >= ZVP_SAFETY_MULT_COUNT) {
        idx = ZVP_SAFETY_DEFAULT_MULT_IDX;
    }
    return (uint8_t)((k_mult_x100_table[idx] + 5u) / 10u);
}

uint16_t zvp_safety_mult_x100_at(size_t idx)
{
    if (idx >= ZVP_SAFETY_MULT_COUNT) {
        idx = ZVP_SAFETY_DEFAULT_MULT_IDX;
    }
    return k_mult_x100_table[idx];
}

const char *zvp_safety_mult_label(size_t idx, int lang)
{
    if (idx >= ZVP_SAFETY_MULT_COUNT) {
        idx = ZVP_SAFETY_DEFAULT_MULT_IDX;
    }
    static const char *const k_lbl[5][6] = {
        /* 0:EN          1:ZH          2:VI          3:JA           4:TH             5:ID */
        { "Slower 0.25x", "最慢 0.25x", "Rất chậm",   "低速 0.25x",  "ช้าสุด 0.25x",  "Lambat 0.25x" },
        { "Slow 0.5x",    "较慢 0.5x",  "Chậm 0.5x",  "やや遅 0.5x", "ช้า 0.5x",      "Pelan 0.5x"   },
        { "Standard 1x",  "标准 1.0x",  "Chuẩn 1x",   "標準 1.0x",   "มาตรฐาน 1x",    "Standar 1x"   },
        { "Fast 2x",      "较快 2.0x",  "Nhanh 2x",   "やや速 2.0x", "เร็ว 2x",       "Cepat 2x"     },
        { "Faster 4x",    "最快 4.0x",  "Rất nhanh",  "高速 4.0x",   "เร็วสุด 4x",    "Tercepat 4x"  },
    };
    int li = (lang >= 0 && lang <= 5) ? lang : 1;
    return k_lbl[idx][li];
}

static uint16_t safety_rd_le16(const uint8_t *p)
{
    uint16_t v = 0u;
    memcpy(&v, p, sizeof(v));
    return v;
}

static uint32_t safety_rd_le32(const uint8_t *p)
{
    uint32_t v = 0u;
    memcpy(&v, p, sizeof(v));
    return v;
}

static bool verify_oril_v4(const zvp_safety_platform_ops_t *ops)
{
    if (!ops || !ops->phys_read) {
        return false;
    }
    uint8_t hdr[0xC0];
    memset(hdr, 0, sizeof(hdr));
    if (ops->phys_read(ZVP_SAFETY_AVCAM_PA_BASE, hdr, sizeof(hdr)) != 0) {
        return false;
    }
    return safety_rd_le32(hdr + 0x00u) == ZVP_SAFETY_ORIL_MAGIC_0 &&
           safety_rd_le32(hdr + 0x04u) == ZVP_SAFETY_ORIL_MAGIC_1 &&
           safety_rd_le32(hdr + 0x08u) == ZVP_SAFETY_ORIL_VERSION &&
           safety_rd_le32(hdr + 0xB8u) == ZVP_SAFETY_ORIL_DATA_VA &&
           safety_rd_le32(hdr + 0xBCu) == ZVP_SAFETY_ORIL_DATA_SZ;
}

/* 对不超过 256B 的物理区间执行严格 4 字节对齐 RMW 写入并回读核验，防止 /dev/mem O_SYNC 非对齐写撕裂 */
static int safe_phys_write_chunk(const zvp_safety_platform_ops_t *ops,
                                 uint32_t pa,
                                 const uint8_t *buf,
                                 size_t len)
{
    uint32_t start_word = pa & ~3u;
    uint32_t end_word   = (pa + (uint32_t)len + 3u) & ~3u;
    size_t span         = (size_t)(end_word - start_word);
    if (span > 256u) {
        return -2;
    }
    uint8_t staging[256];
    if (ops->phys_read(start_word, staging, span) != 0) {
        return -3;
    }
    memcpy(staging + (pa - start_word), buf, len);

    for (size_t off = 0u; off < span; off += 4u) {
        if (ops->phys_write(start_word + (uint32_t)off, staging + off, 4u) != 0) {
            return -4;
        }
    }
    uint8_t verify_buf[256];
    if (ops->phys_read(pa, verify_buf, len) != 0) {
        return -5;
    }
    if (memcmp(verify_buf, buf, len) != 0) {
        return -6;
    }
    return 0;
}

/* 对任意长度物理地址执行 <=256B 分块循环 RMW 写入与逐块回读校验（不占用大栈帧） */
static int safe_phys_write_aligned(const zvp_safety_platform_ops_t *ops,
                                   uint32_t pa,
                                   const uint8_t *buf,
                                   size_t len)
{
    if (!ops || !ops->phys_read || !ops->phys_write || !buf || len == 0u) {
        return -1;
    }
    size_t off = 0u;
    while (off < len) {
        uint32_t cur_pa   = pa + (uint32_t)off;
        uint32_t head_pad = cur_pa & 3u;
        size_t max_chunk  = 256u - (size_t)head_pad;
        if (max_chunk > 4u) {
            max_chunk &= ~3u;
        }
        size_t rem   = len - off;
        size_t chunk = (rem < max_chunk) ? rem : max_chunk;
        int rc = safe_phys_write_chunk(ops, cur_pa, buf + off, chunk);
        if (rc != 0) {
            return rc;
        }
        off += chunk;
    }
    return 0;
}

static int preflight_site(const zvp_safety_platform_ops_t *ops,
                          const zvp_safety_bl_site_t *site)
{
    uint8_t cur[4];
    if (!ops || !ops->phys_read || !site) {
        return -1;
    }
    if (ops->phys_read(site->pa, cur, 4u) != 0) {
        return -1;
    }
    if (memcmp(cur, site->orig, 4u) != 0 && memcmp(cur, site->patch, 4u) != 0) {
        /* 非原厂也非已安装补丁字节，立即拒绝修改保护固件安全 */
        return -2;
    }
    return 0;
}

static int ensure_site_state(const zvp_safety_platform_ops_t *ops,
                             const zvp_safety_bl_site_t *site,
                             bool enable)
{
    uint8_t cur[4];
    if (!ops || !ops->phys_read || !site) {
        return -1;
    }
    if (ops->phys_read(site->pa, cur, 4u) != 0) {
        return -1;
    }
    const uint8_t *want = enable ? site->patch : site->orig;
    if (memcmp(cur, want, 4u) == 0) {
        return 0;
    }
    if (memcmp(cur, site->orig, 4u) != 0 && memcmp(cur, site->patch, 4u) != 0) {
        return -2;
    }
    return safe_phys_write_aligned(ops, site->pa, want, 4u);
}

/* 永久禁止写入全局无差别 DRAM 调试覆写（PA 0x04528D06 mode_en 保持 0），避免把拍照快门灌入视频曲线；
 * 仅用于清零残留调试覆写字段。拍照/视频 [EC_ctx+0x500/+0x50a] 由 Still Stub 按 [r4,#0x2e0] 严格分流写入。 */
static int write_ae_data_override(const zvp_safety_shutter_ctx_t *ctx, bool enable)
{
    (void)enable;
    if (!ctx || !ctx->ops.phys_read || !ctx->ops.phys_write) {
        return -1;
    }
    uint8_t mode_en = 0u;
    uint8_t mode_val = 0u;
    uint32_t denom = 0u;
    uint16_t numer = 0u;

    int rc = safe_phys_write_aligned(&ctx->ops, ZVP_SAFETY_AE_OVR_MODE_EN_PA, &mode_en, 1u);
    if (rc != 0) {
        return rc;
    }
    (void)safe_phys_write_aligned(&ctx->ops, ZVP_SAFETY_AE_OVR_DENOM_PA, (const uint8_t *)&denom, 4u);
    (void)safe_phys_write_aligned(&ctx->ops, ZVP_SAFETY_AE_OVR_NUMER_PA, (const uint8_t *)&numer, 2u);
    (void)safe_phys_write_aligned(&ctx->ops, ZVP_SAFETY_AE_OVR_MODE_VAL_PA, &mode_val, 1u);
    return 0;
}

static int write_shm_state(zvp_safety_shutter_ctx_t *ctx, uint32_t flags)
{
    zvp_safety_shm_t shm;
    memset(&shm, 0, sizeof(shm));

    if (flags == 0u) {
        /* 禁用：先清 flags (+0x04) 确保 CPU1 立即停止生效，再清其余字段 */
        if (ctx->ops.phys_write(ZVP_SAFETY_SHM_PA + 4u,
                                ((const uint8_t *)&shm) + 4u, 4u) != 0) {
            return -1;
        }
        for (size_t off = 0u; off < sizeof(shm); off += 4u) {
            if (off == 4u) {
                continue;
            }
            if (ctx->ops.phys_write(ZVP_SAFETY_SHM_PA + (uint32_t)off,
                                    ((const uint8_t *)&shm) + off, 4u) != 0) {
                return -1;
            }
        }
        ctx->active_flags = 0u;
        return 0;
    }

    /* 启用/更新：先写全部数据字段与 magic，最后写 flags (+0x04) 作为提交屏障 */
    shm.magic       = ZVP_SAFETY_SHM_MAGIC;
    shm.flags       = flags;
    shm.still_tv    = ctx->eff_still_tv;
    shm.still_denom = ctx->eff_still_denom;
    shm.still_numer = ctx->eff_still_numer;
    ctx->shm_seq++;
    shm.seq         = ctx->shm_seq;

    for (size_t off = 0u; off < sizeof(shm); off += 4u) {
        if (off == 4u) {
            continue;
        }
        if (ctx->ops.phys_write(ZVP_SAFETY_SHM_PA + (uint32_t)off,
                                ((const uint8_t *)&shm) + off, 4u) != 0) {
            return -1;
        }
    }
    if (ctx->ops.phys_write(ZVP_SAFETY_SHM_PA + 4u,
                            ((const uint8_t *)&shm) + 4u, 4u) != 0) {
        return -1;
    }
    ctx->active_flags = flags;
    return 0;
}

static int safety_clear_stub_stats(zvp_safety_shutter_ctx_t *ctx)
{
    uint8_t zeros[32];
    memset(zeros, 0, sizeof(zeros));
    for (size_t off = 0u; off < sizeof(zeros); off += 4u) {
        if (ctx->ops.phys_write(ZVP_SAFETY_STILL_STAT_PA + (uint32_t)off, zeros + off, 4u) != 0) {
            return -1;
        }
    }
    ctx->still_stat_seen      = false;
    ctx->last_still_hits      = 0u;
    ctx->last_still_r0        = 0u;
    ctx->last_still_r1        = 0u;
    ctx->last_still_mode      = 0u;
    ctx->last_still_orig_tv   = 0u;
    ctx->last_still_out_tv    = 0u;
    ctx->last_still_exp       = 0u;
    ctx->last_still_slow_tv   = 0u;
    ctx->last_still_iso       = 0u;
    ctx->last_still_log_flags = 0u;
    return 0;
}

static void safety_poll_stub_stats(zvp_safety_shutter_ctx_t *ctx)
{
    if (!ctx || !ctx->hooks_installed || !ctx->ops.phys_read) {
        return;
    }
    uint8_t sb[32];
    if (ctx->ops.phys_read(ZVP_SAFETY_STILL_STAT_PA, sb, sizeof(sb)) == 0) {
        uint32_t hits = safety_rd_le32(sb + 0x00u);
        uint16_t orig = safety_rd_le16(sb + 0x04u);
        uint16_t out  = safety_rd_le16(sb + 0x06u);
        uint8_t  r0   = sb[0x08u];
        uint8_t  r1   = sb[0x09u];
        uint8_t  mode = sb[0x0Au];
        uint8_t  exp  = sb[0x0Bu];
        uint16_t slow = safety_rd_le16(sb + 0x0Cu);
        uint16_t iso  = safety_rd_le16(sb + 0x0Eu);
        /* 仅在首次 hits > 0（含由 0 变非 0）、或 mode/r0/r1/orig/out/active_flags 变化时记录日志，避免仅因 hits 自增持续刷盘 */
        bool first_nonzero = (hits > 0u) && (!ctx->still_stat_seen || ctx->last_still_hits == 0u);
        bool field_changed = ctx->still_stat_seen && (hits > 0u || ctx->last_still_hits > 0u) &&
                             (r0   != ctx->last_still_r0      ||
                              r1   != ctx->last_still_r1      ||
                              mode != ctx->last_still_mode    ||
                              orig != ctx->last_still_orig_tv ||
                              out  != ctx->last_still_out_tv  ||
                              exp  != ctx->last_still_exp     ||
                              slow != ctx->last_still_slow_tv ||
                              iso  != ctx->last_still_iso     ||
                              ctx->active_flags != ctx->last_still_log_flags);
        ctx->last_still_hits      = hits;
        ctx->last_still_r0        = r0;
        ctx->last_still_r1        = r1;
        ctx->last_still_mode      = mode;
        ctx->last_still_orig_tv   = orig;
        ctx->last_still_out_tv    = out;
        ctx->last_still_exp       = exp;
        ctx->last_still_slow_tv   = slow;
        ctx->last_still_iso       = iso;
        ctx->last_still_log_flags = ctx->active_flags;
        if (hits > 0u) {
            ctx->still_stat_seen = true;
        }
        if ((first_nonzero || field_changed) && ctx->ops.log_msg) {
            char lbuf[200];
            snprintf(lbuf, sizeof(lbuf),
                     "[safety] still stub stat: hits=%u mode=%u r0=%u r1=%u orig=0x%04X out=0x%04X exp=%u iso=0x%X slowest=0x%04X (flags=0x%X target=%u/%u tv=0x%04X)",
                     (unsigned)hits, (unsigned)mode, (unsigned)r0, (unsigned)r1,
                     (unsigned)orig, (unsigned)out,
                     (unsigned)exp, (unsigned)iso, (unsigned)slow,
                     (unsigned)ctx->active_flags,
                     (unsigned)ctx->eff_still_numer, (unsigned)ctx->eff_still_denom,
                     (unsigned)ctx->eff_still_tv);
            safety_log(ctx, lbuf);
        }
    }
}

void zvp_safety_init(zvp_safety_shutter_ctx_t *ctx,
                     const zvp_safety_platform_ops_t *ops)
{
    if (!ctx) {
        return;
    }
    zvp_safety_platform_ops_t local_ops;
    if (ops) {
        local_ops = *ops;
    } else {
        memset(&local_ops, 0, sizeof(local_ops));
    }
    memset(ctx, 0, sizeof(*ctx));
    ctx->ops = local_ops;
    ctx->preset           = ZVP_SAFETY_PRESET_OFF;
    ctx->steady_speed_idx = ZVP_SAFETY_DEFAULT_STEADY_IDX;
    ctx->action_speed_idx = ZVP_SAFETY_DEFAULT_ACTION_IDX;
    ctx->manual_focal_idx = ZVP_SAFETY_DEFAULT_FOCAL_IDX;
    ctx->mult_idx         = ZVP_SAFETY_DEFAULT_MULT_IDX;
    ctx->crop_15x         = true;
    ctx->hard_limit       = true;
    ctx->hotkey           = ZVP_SAFETY_HK_OFF;
    ctx->initialized      = true;
    zvp_safety_recompute(ctx);
}

void zvp_safety_recompute(zvp_safety_shutter_ctx_t *ctx)
{
    if (!ctx) {
        return;
    }
    if ((uint32_t)ctx->preset >= (uint32_t)ZVP_SAFETY_PRESET_COUNT) {
        ctx->preset = ZVP_SAFETY_PRESET_OFF;
    }
    if (ctx->steady_speed_idx >= ZVP_SAFETY_SPEED_COUNT) {
        ctx->steady_speed_idx = ZVP_SAFETY_DEFAULT_STEADY_IDX;
    }
    if (ctx->action_speed_idx >= ZVP_SAFETY_SPEED_COUNT) {
        ctx->action_speed_idx = ZVP_SAFETY_DEFAULT_ACTION_IDX;
    }
    if (ctx->manual_focal_idx >= ZVP_SAFETY_FOCAL_COUNT) {
        ctx->manual_focal_idx = ZVP_SAFETY_DEFAULT_FOCAL_IDX;
    }
    if (ctx->mult_idx >= ZVP_SAFETY_MULT_COUNT) {
        ctx->mult_idx = ZVP_SAFETY_DEFAULT_MULT_IDX;
    }

    /* 采样当前镜头焦距（若有电子触点则用实时焦距，否则标记为手动镜头） */
    if (ctx->ops.read_lens_focal) {
        uint32_t fx10 = 0u;
        bool has_elec = false;
        if (ctx->ops.read_lens_focal(&fx10, &has_elec) == 0 && has_elec && fx10 > 0u) {
            ctx->has_electronic_lens = true;
            ctx->live_focal_x10 = fx10;
        } else {
            ctx->has_electronic_lens = false;
            ctx->live_focal_x10 = 0u;
        }
    }

    /* 1. 计算拍照有效安全快门 */
    if (ctx->preset == ZVP_SAFETY_PRESET_OFF) {
        ctx->eff_still_numer = 1u;
        ctx->eff_still_denom = 60u;
        ctx->eff_still_tv    = 0u;
    } else if (ctx->preset == ZVP_SAFETY_PRESET_AUTO_LENS) {
        uint32_t base_fx10 = ctx->has_electronic_lens
                                 ? ctx->live_focal_x10
                                 : ((uint32_t)k_manual_focal_table[ctx->manual_focal_idx] * 10u);
        uint32_t mult_x100 = (uint32_t)k_mult_x100_table[ctx->mult_idx];
        uint32_t crop_x10 = ctx->crop_15x ? 15u : 10u;
        /* denominator = ceil(base_fx10 * mult_x100 * crop_x10 / 10000) */
        uint64_t scaled = (uint64_t)base_fx10 * (uint64_t)mult_x100 * (uint64_t)crop_x10;
        uint32_t denom = (uint32_t)((scaled + 9999ULL) / 10000ULL);
        if (denom < 4u) {
            denom = 4u;
        }
        if (denom > 4000u) {
            denom = 4000u;
        }
        ctx->eff_still_numer = 1u;
        ctx->eff_still_denom = denom;
        ctx->eff_still_tv    = zvp_safety_frac_to_tv(1u, denom);
    } else {
        uint8_t idx = (ctx->preset == ZVP_SAFETY_PRESET_ACTION)
                          ? ctx->action_speed_idx
                          : ctx->steady_speed_idx;
        ctx->eff_still_numer = k_speed_table[idx].numer;
        ctx->eff_still_denom = k_speed_table[idx].denom;
        ctx->eff_still_tv    = zvp_safety_frac_to_tv(ctx->eff_still_numer, ctx->eff_still_denom);
    }
}

int zvp_safety_apply(zvp_safety_shutter_ctx_t *ctx)
{
    if (!ctx) {
        return -1;
    }
    zvp_safety_recompute(ctx);

    uint32_t want_flags = 0u;
    if (ctx->preset != ZVP_SAFETY_PRESET_OFF && ctx->eff_still_tv != 0u) {
        want_flags |= ZVP_SAFETY_FLAG_STILL_ACT;
        if (ctx->hard_limit) {
            want_flags |= ZVP_SAFETY_FLAG_HARD;
        }
    }
    if (ctx->meter) {
        want_flags |= ZVP_SAFETY_FLAG_METER;
    }

    if (!ctx->ops.phys_read || !ctx->ops.phys_write) {
        ctx->active_flags = want_flags;
        snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                 "%s", ZVP_TR("未挂载物理桥接 (仅模拟状态)", "No phys ops (dry state)", "Chưa gắn phys ops", "物理ブリッジなし (模擬状態)", "ไม่มี phys ops (จำลอง)", "Tanpa phys ops (simulasi)"));
        ctx->last_rc = 0;
        return 0;
    }

    if (!verify_oril_v4(&ctx->ops)) {
        snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                 "%s", ZVP_TR("固件 ORIL v4 头校验未通过", "ORIL v4 check failed", "Lỗi kiểm tra ORIL v4", "FW ORIL v4 検証失敗", "ตรวจสอบ ORIL v4 ไม่ผ่าน", "Cek ORIL v4 gagal"));
        ctx->last_rc = -2;
        return -2;
    }

    if (want_flags == 0u) {
        /* 正常切为 OFF：清零拍照 DRAM 覆盖与 SHM flags，保持已安装的 BL 持久驻留以避免反复拆装引发 I-Cache 不一致；
         * 仅 zvp_safety_shutdown() 时才卸载双通道 BL。 */
        (void)write_ae_data_override(ctx, false);
        if (ctx->hooks_installed) {
            if (write_shm_state(ctx, 0u) != 0) {
                snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                         "%s", ZVP_TR("写入安全快门 SHM 失败", "SHM write failed", "Lỗi ghi SHM", "安全SS SHM 書込失敗", "เขียน SHM พลาด", "Gagal tulis SHM"));
                ctx->last_rc = -4;
                return -4;
            }
            safety_poll_stub_stats(ctx);
        } else {
            ctx->active_flags = 0u;
        }
        snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                 "%s", ZVP_TR("已关闭 · 原厂逻辑", "OFF · Stock AE", "Tắt · AE gốc", "切 · 純正AE制御", "ปิด · AE เดิม", "OFF · AE Bawaan"));
        ctx->last_rc = 0;
        return 0;
    }

    /* 安装挂钩前先原子预检 Still (1 处) BL 位点，字节不符则零写入拒绝 */
    if (!ctx->hooks_installed) {
        if (preflight_site(&ctx->ops, &k_still_site) != 0) {
            snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                     "%s", ZVP_TR("拍照挂钩 preflight 失败", "Still preflight failed", "Lỗi preflight ảnh", "静止画フック preflight 失敗", "ตรวจ preflight ภาพนิ่งพลาด", "Preflight foto gagal"));
            ctx->last_rc = -6;
            return -6;
        }
        /* 首次装 Stub 前先将 32B 遥测行清零 */
        if (safety_clear_stub_stats(ctx) != 0) {
            snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                     "%s", ZVP_TR("清零遥测区失败", "Stat clear failed", "Lỗi xóa stat", "テレメトリ初期化失敗", "ล้างค่า stat พลาด", "Gagal hapus telemetri"));
            ctx->last_rc = -9;
            return -9;
        }
    }

    /* 先写 SHM 并确保全局 DRAM 覆盖处于清零态，再装 Stub 与 BL，确保 CPU1 首帧分流读取即为完整配置 */
    if (write_shm_state(ctx, want_flags) != 0) {
        snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                 "%s", ZVP_TR("写入安全快门 SHM 失败", "SHM write failed", "Lỗi ghi SHM", "安全SS SHM 書込失敗", "เขียน SHM พลาด", "Gagal tulis SHM"));
        ctx->last_rc = -4;
        return -4;
    }
    int ovr_rc = write_ae_data_override(ctx, false);
    if (ovr_rc != 0) {
        snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                 ZVP_TR("写入安全快门 DRAM 覆盖失败 (%d)", "AE DRAM override failed (%d)", "Lỗi ghi AE DRAM (%d)", "安全SS DRAM 上書失敗 (%d)", "เขียน AE DRAM พลาด (%d)", "Gagal tulis DRAM AE (%d)"),
                 ovr_rc);
        ctx->last_rc = -8;
        return -8;
    }

    if (!ctx->hooks_installed) {
        if (safe_phys_write_aligned(&ctx->ops, ZVP_SAFETY_CODE_PA,
                                    k_safety_stub_bin, sizeof(k_safety_stub_bin)) != 0) {
            snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                     "%s", ZVP_TR("写入 RTOS Stub 失败", "Stub write failed", "Lỗi ghi Stub", "RTOS Stub 書込失敗", "เขียน RTOS Stub พลาด", "Gagal tulis Stub"));
            ctx->last_rc = -5;
            return -5;
        }

        int rc_s = ensure_site_state(&ctx->ops, &k_still_site, true);
        if (rc_s != 0) {
            (void)write_ae_data_override(ctx, false);
            (void)write_shm_state(ctx, 0u);
            snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                     ZVP_TR("拍照挂钩失败 (%d)", "Still hook failed (%d)", "Lỗi hook ảnh (%d)", "静止画フック失敗 (%d)", "ติด hook ภาพนิ่งพลาด (%d)", "Hook foto gagal (%d)"), rc_s);
            ctx->last_rc = -6;
            return -6;
        }
        ctx->hooks_installed = true;
        safety_log(ctx, "[safety] 拍照安全快门挂钩已就绪 (Still@0x63BC9572)");
    }

    safety_poll_stub_stats(ctx);
    if ((want_flags & ZVP_SAFETY_FLAG_STILL_ACT) != 0u) {
        snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                 "S:%u/%us",
                 (unsigned)ctx->eff_still_numer,
                 (unsigned)ctx->eff_still_denom);
    } else {
        snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                 "%s", ZVP_TR("已关闭 · 原厂逻辑", "OFF · Stock AE", "Tắt · AE gốc", "切 · 純正AE制御", "ปิด · AE เดิม", "OFF · AE Bawaan"));
    }
    ctx->last_rc = 0;
    return 0;
}

int zvp_safety_read_stat(const zvp_safety_shutter_ctx_t *ctx, zvp_safety_still_stat_t *out)
{
    if (!ctx || !out || !ctx->hooks_installed || !ctx->ops.phys_read) {
        return -1;
    }
    return ctx->ops.phys_read(ZVP_SAFETY_STILL_STAT_PA, out, sizeof(*out));
}

bool zvp_safety_poll_lens(zvp_safety_shutter_ctx_t *ctx)
{
    if (!ctx || !ctx->initialized) {
        return false;
    }
    uint32_t prev_fx10 = ctx->live_focal_x10;
    bool prev_elec = ctx->has_electronic_lens;
    uint32_t prev_tv = ctx->eff_still_tv;
    uint32_t prev_denom = ctx->eff_still_denom;

    bool changed_lens = false;
    bool changed_tv = false;
    if (ctx->ops.read_lens_focal) {
        zvp_safety_recompute(ctx);
        changed_lens = (ctx->has_electronic_lens != prev_elec) ||
                       (ctx->live_focal_x10 != prev_fx10);
        changed_tv   = (ctx->preset == ZVP_SAFETY_PRESET_AUTO_LENS) &&
                       ((ctx->eff_still_tv != prev_tv) || (ctx->eff_still_denom != prev_denom));
        if (changed_tv && ctx->hooks_installed && ctx->ops.phys_write) {
            (void)write_shm_state(ctx, ctx->active_flags);
        }
    }

    safety_poll_stub_stats(ctx);

    if ((ctx->active_flags & ZVP_SAFETY_FLAG_STILL_ACT) != 0u && ctx->ops.phys_read && ctx->ops.log_msg) {
        static uint32_t s_last_ae_us = 0u;
        static uint16_t s_last_ae_tv = 0u;
        static uint32_t s_ae_diag_cnt = 0u;
        uint8_t out_buf[8];
        if (ctx->ops.phys_read(ZVP_SAFETY_AE_OUT_STAT_PA, out_buf, sizeof(out_buf)) == 0) {
            uint32_t ae_us = safety_rd_le32(out_buf);
            uint16_t ae_tv = (uint16_t)(out_buf[4] | ((uint16_t)out_buf[5] << 8));
            if (s_ae_diag_cnt == 0u || ae_us != s_last_ae_us || ae_tv != s_last_ae_tv) {
                s_last_ae_us = ae_us;
                s_last_ae_tv = ae_tv;
                if (s_ae_diag_cnt < 12u) {
                    s_ae_diag_cnt++;
                    char lbuf[96];
                    snprintf(lbuf, sizeof(lbuf),
                             "[safety] ae out readback: us=%u tv=0x%04X (target=%u/%u tv=0x%04X)",
                             (unsigned)ae_us, (unsigned)ae_tv,
                             (unsigned)ctx->eff_still_numer, (unsigned)ctx->eff_still_denom,
                             (unsigned)ctx->eff_still_tv);
                    safety_log(ctx, lbuf);
                }
            }
        }
    }
    return changed_lens || changed_tv;
}

int zvp_safety_cycle_preset(zvp_safety_shutter_ctx_t *ctx)
{
    if (!ctx) {
        return -1;
    }
    uint32_t next = ((uint32_t)ctx->preset + 1u) % (uint32_t)ZVP_SAFETY_PRESET_COUNT;
    ctx->preset = (zvp_safety_preset_t)next;
    return zvp_safety_apply(ctx);
}

int zvp_safety_shutdown(zvp_safety_shutter_ctx_t *ctx)
{
    if (!ctx || !ctx->initialized) {
        return 0;
    }
    ctx->preset = ZVP_SAFETY_PRESET_OFF;
    int rc = zvp_safety_apply(ctx);
    if (ctx->hooks_installed && ctx->ops.phys_read && ctx->ops.phys_write) {
        int rc_s = ensure_site_state(&ctx->ops, &k_still_site, false);
        if (rc_s != 0) {
            snprintf(ctx->status_msg, sizeof(ctx->status_msg),
                     ZVP_TR("还原失败 s=%d", "Restore err s=%d", "Lỗi khôi phục %d", "復元エラー s=%d", "คืนค่าพลาด s=%d", "Gagal pulih s=%d"),
                     rc_s);
            ctx->last_rc = -3;
            return -3;
        }
        ctx->hooks_installed = false;
    }
    return rc;
}

const char *zvp_safety_preset_label(zvp_safety_preset_t p, int lang)
{
    int li = (lang >= 0 && lang <= 5) ? lang : 1;
    static const char *const k_pre[4][6] = {
        { "OFF",       "关闭",     "Tắt",          "切",         "ปิด",        "OFF"       },
        { "Auto Lens", "焦距联动", "Theo tiêu cự", "焦点連動",   "ตามทางยาว",  "Oto Lensa" },
        { "Steady",    "稳拍防抖", "Ổn định",      "手ブレ防止", "กันสั่น",     "Stabil"    },
        { "Action",    "高速抓拍", "Tốc cao",      "動体高速",   "แอ็กชัน",     "Aksi"      },
    };
    uint32_t pi = ((uint32_t)p < 4u) ? (uint32_t)p : 0u;
    return k_pre[pi][li];
}

const char *zvp_safety_hotkey_label(zvp_safety_hotkey_t hk, int lang)
{
    int li = (lang >= 0 && lang <= 5) ? lang : 1;
    static const char *const k_hk[4][6] = {
        { "Menu / Lever", "仅菜单/拨杆",   "Menu / Cần",  "メニュー/レバー", "เมนู / ก้านซูม", "Menu / Tuas" },
        { "DEL (Shoot)",  "DEL短按(拍摄)", "DEL (Chụp)",  "DEL短押し(撮影)", "DEL สั้น (ถ่าย)", "DEL (Foto)"  },
        { "Hold DEL",     "DEL长按(0.5s)", "Giữ DEL",     "DEL長押し(0.5s)", "กด DEL ค้าง",    "Tahan DEL"   },
        { "Double FN",    "双击 FN 键",    "Nhấn đúp FN", "FN 2回押し",      "กด FN สองครั้ง", "2x FN"       },
    };
    if ((uint32_t)hk >= 4u) {
        return "--";
    }
    return k_hk[(uint32_t)hk][li];
}
