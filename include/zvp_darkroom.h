#ifndef ZVP_DARKROOM_H
#define ZVP_DARKROOM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "zvp_lut.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Playback darkroom: puts a film look on a JPEG that was already taken.
 *
 * The camera applies a look between the sensor and the JPEG. Here the finished
 * JPEG is first taken back through the stock colour steps (calibrated model in
 * docs/zve10_calibrated_response.json), then forward through the look's steps.
 * Both are folded into one 33x33x33 colour cube, so a photo only needs integer
 * table lookups. Photos already shot with a look get the new one on top.
 *
 * This file has no camera or UI dependencies and allocates no memory.
 * ========================================================================== */

#define ZVP_DR_N        33u
#define ZVP_DR_NODES    (ZVP_DR_N * ZVP_DR_N * ZVP_DR_N)
#define ZVP_DR_ONE      64  /* cube values are 0..255 in 1/64 steps */

/* The stock part of the maths. Same for every look: build once. */
typedef struct zvp_dr_base {
    float linear[ZVP_DR_NODES][3];   /* signal before the look's matrix */
    float residual[ZVP_DR_NODES][3]; /* what the stock round trip loses */
} zvp_dr_base_t;

typedef struct zvp_dr_cube {
    int16_t v[ZVP_DR_NODES][3]; /* [r][g][b] */
} zvp_dr_cube_t;

void zvp_dr_base_build(zvp_dr_base_t *base);

/* pkt == NULL gives the untouched photo. strength_pct is 0..100. */
void zvp_dr_cube_build(const zvp_dr_base_t *base,
                       const zvp_lut_slot_packet_t *pkt,
                       int strength_pct,
                       zvp_dr_cube_t *out);

/* dst may be the same buffer as src. RGB888. */
void zvp_dr_cube_apply(const zvp_dr_cube_t *cube,
                       const uint8_t *src, uint8_t *dst, size_t pixels);

/* The same maths for a short list of colours, for small sample pictures: no cube
 * and no big tables. undo fills lin and res once; look then gives each colour
 * as the film would show it (pkt == NULL: unchanged). */
void zvp_dr_colors_undo(const uint8_t *rgb, uint32_t n, float (*lin)[3], float (*res)[3]);
void zvp_dr_colors_look(const zvp_lut_slot_packet_t *pkt, const uint8_t *rgb, uint32_t n,
                        const float (*lin)[3], const float (*res)[3], uint8_t *out);

/* Shrink (area average) and turn upright into a gw x gh RGB888 buffer, centred
 * on black. out_* may be NULL and give the picture's rectangle. */
int zvp_dr_fit_rgb(const uint8_t *rgb, int w, int h, int orientation,
                   uint8_t *out, int gw, int gh,
                   int *out_x, int *out_y, int *out_w, int *out_h);

/* The camera's overlay has 4 bits per colour. Ordered dither to exact 4-bit
 * steps, opaque ARGB8888, so the later conversion cannot add banding. */
void zvp_dr_dither_argb(const uint8_t *rgb, uint32_t *argb, int w, int h);

/* ---- one darkroom visit: which film, how strong, what is on screen -------- */

#define ZVP_DR_VIEW_W   640
#define ZVP_DR_VIEW_H   424  /* the 56 px strip under it never covers the photo */
#define ZVP_DR_VIEW_PX  ((size_t)ZVP_DR_VIEW_W * (size_t)ZVP_DR_VIEW_H)

typedef struct zvp_dr_session {
    const zvp_lut_ctx_t *lut;
    /* Working memory, all owned by the caller. */
    zvp_dr_base_t *base;
    zvp_dr_cube_t *cube;
    uint8_t  *photo; /* untouched, ZVP_DR_VIEW_PX * 3 */
    uint8_t  *work;  /* ZVP_DR_VIEW_PX * 3 */
    uint32_t *screen;/* ZVP_DR_VIEW_PX */

    uint32_t slot;         /* film, 0 = none available */
    uint8_t  list;         /* zvp_lut_cat_e being browsed, FAV included */
    uint8_t  strength_pct; /* 10..100 */
    bool     show_original;
    bool     hints;        /* key help, until the first key */
    uint32_t generation;   /* bumped whenever screen changes */
    char     note[64];     /* one-line message, "" = none */
} zvp_dr_session_t;

/* rgb is any size; it is shrunk into the view. Picks a first film. */
int  zvp_dr_session_open(zvp_dr_session_t *s, const uint8_t *rgb, int w, int h, int orientation);
void zvp_dr_session_step_film(zvp_dr_session_t *s, int dir);  /* stays in the list, wraps */
void zvp_dr_session_step_list(zvp_dr_session_t *s, int dir);  /* next brand that has films */
void zvp_dr_session_step_strength(zvp_dr_session_t *s, int dir);
void zvp_dr_session_toggle_original(zvp_dr_session_t *s);
void zvp_dr_session_position(const zvp_dr_session_t *s, uint32_t *pos, uint32_t *count);
const char *zvp_dr_list_name(uint8_t list);
/* The film as the user has tuned it. False when no film is available. */
bool zvp_dr_session_packet(const zvp_dr_session_t *s, zvp_lut_slot_packet_t *out);
/* "ZV_03341.JPG" + "Classic Chrome" -> "ZV_03341_CLASSIC-CHROME.JPG" */
void zvp_dr_copy_name(const char *photo_path, const char *film, char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* ZVP_DARKROOM_H */
