#ifndef ZVP_LUT_GRID_H
#define ZVP_LUT_GRID_H

#include "zvp_lut.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Full-screen filter picker: which tiles there are and where the cursor is.
 * No UI in here. Every list starts with "no filter" (slot 0).
 * ========================================================================== */

#define ZVP_LUT_GRID_COLS  4u
#define ZVP_LUT_GRID_ROWS  3u
#define ZVP_LUT_GRID_TILES (ZVP_LUT_GRID_COLS * ZVP_LUT_GRID_ROWS)

typedef struct zvp_lut_grid {
    uint8_t cat;                      /* zvp_lut_cat_e, FAV included */
    uint8_t count;
    uint8_t cursor;
    uint8_t top_row;                  /* first row on screen */
    uint8_t slots[ZVP_LUT_NUM_SLOTS]; /* slots[0] is always 0 */
} zvp_lut_grid_t;

/* Starts on the filter in use, in the list the user last picked it from. */
void zvp_lut_grid_open(zvp_lut_grid_t *g, const zvp_lut_ctx_t *lut);
void zvp_lut_grid_set_cat(zvp_lut_grid_t *g, const zvp_lut_ctx_t *lut, uint8_t cat);
bool zvp_lut_grid_cat_empty(const zvp_lut_ctx_t *lut, uint8_t cat);
/* Next or previous list that has filters, wrapping. */
void zvp_lut_grid_step_cat(zvp_lut_grid_t *g, const zvp_lut_ctx_t *lut, int dir);
/* Left and right run through the whole list; up and down keep the column. */
void zvp_lut_grid_move(zvp_lut_grid_t *g, int dx, int dy);
void zvp_lut_grid_scroll(zvp_lut_grid_t *g, int rows);
/* Slot shown on a tile, or -1 for an unused tile. */
int  zvp_lut_grid_tile_slot(const zvp_lut_grid_t *g, uint32_t tile);

#ifdef __cplusplus
}
#endif

#endif /* ZVP_LUT_GRID_H */
