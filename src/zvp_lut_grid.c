#include "zvp_lut_grid.h"

#include <string.h>

static uint32_t grid_slot_count(const zvp_lut_ctx_t *lut)
{
    return lut->num_slots < ZVP_LUT_NUM_SLOTS ? lut->num_slots : ZVP_LUT_NUM_SLOTS;
}

static bool grid_in_cat(const zvp_lut_ctx_t *lut, uint32_t slot, uint8_t cat)
{
    return cat == ZVP_LUT_CAT_FAV ? zvp_lut_is_favorite(lut, slot)
                                  : zvp_lut_slot_category(lut, slot) == cat;
}

bool zvp_lut_grid_cat_empty(const zvp_lut_ctx_t *lut, uint8_t cat)
{
    if (!lut) return true;
    for (uint32_t s = 1u; s < grid_slot_count(lut); ++s) {
        if (grid_in_cat(lut, s, cat)) return false;
    }
    return true;
}

static uint32_t grid_rows(const zvp_lut_grid_t *g)
{
    return ((uint32_t)g->count + ZVP_LUT_GRID_COLS - 1u) / ZVP_LUT_GRID_COLS;
}

static void grid_show_cursor(zvp_lut_grid_t *g)
{
    uint32_t row = g->cursor / ZVP_LUT_GRID_COLS;
    if (row < g->top_row) g->top_row = (uint8_t)row;
    if (row >= g->top_row + ZVP_LUT_GRID_ROWS) g->top_row = (uint8_t)(row + 1u - ZVP_LUT_GRID_ROWS);
}

void zvp_lut_grid_set_cat(zvp_lut_grid_t *g, const zvp_lut_ctx_t *lut, uint8_t cat)
{
    if (!g || !lut) return;
    memset(g, 0, sizeof(*g));
    g->cat = cat < ZVP_LUT_CAT_COUNT ? cat : (uint8_t)ZVP_LUT_CAT_SONY;
    g->count = 1u;
    for (uint32_t s = 1u; s < grid_slot_count(lut) && g->count < ZVP_LUT_NUM_SLOTS; ++s) {
        if (!grid_in_cat(lut, s, g->cat)) continue;
        if (s == lut->active_sel) g->cursor = g->count;
        g->slots[g->count++] = (uint8_t)s;
    }
    grid_show_cursor(g);
}

void zvp_lut_grid_open(zvp_lut_grid_t *g, const zvp_lut_ctx_t *lut)
{
    if (!g || !lut) return;
    uint8_t cat = ZVP_LUT_CAT_SONY;
    if (lut->active_sel > 0u && lut->active_sel < grid_slot_count(lut)) {
        cat = zvp_lut_browse_category(lut);
    } else if (!zvp_lut_grid_cat_empty(lut, ZVP_LUT_CAT_FAV)) {
        cat = ZVP_LUT_CAT_FAV;
    }
    zvp_lut_grid_set_cat(g, lut, cat);
    if (g->count == 1u) zvp_lut_grid_step_cat(g, lut, 1);
}

void zvp_lut_grid_step_cat(zvp_lut_grid_t *g, const zvp_lut_ctx_t *lut, int dir)
{
    if (!g || !lut || dir == 0) return;
    const uint32_t n = ZVP_LUT_CAT_COUNT;
    uint32_t cat = g->cat;
    for (uint32_t i = 1u; i < n; ++i) {
        cat = (cat + (dir > 0 ? 1u : n - 1u)) % n;
        if (!zvp_lut_grid_cat_empty(lut, (uint8_t)cat)) {
            zvp_lut_grid_set_cat(g, lut, (uint8_t)cat);
            return;
        }
    }
}

void zvp_lut_grid_move(zvp_lut_grid_t *g, int dx, int dy)
{
    if (!g || g->count == 0u) return;
    int at = (int)g->cursor;
    const int last = (int)g->count - 1;
    if (dx != 0) {
        at += dx > 0 ? 1 : -1;
        if (at < 0) at = last;
        if (at > last) at = 0;
    }
    if (dy > 0) {
        const int cols = (int)ZVP_LUT_GRID_COLS;
        if (at + cols <= last) at += cols;
        else if (at / cols < last / cols) at = last; /* the last row is shorter */
    } else if (dy < 0 && at >= (int)ZVP_LUT_GRID_COLS) {
        at -= (int)ZVP_LUT_GRID_COLS;
    }
    g->cursor = (uint8_t)at;
    grid_show_cursor(g);
}

void zvp_lut_grid_scroll(zvp_lut_grid_t *g, int rows)
{
    if (!g) return;
    const int max_top = grid_rows(g) > ZVP_LUT_GRID_ROWS ? (int)(grid_rows(g) - ZVP_LUT_GRID_ROWS) : 0;
    int top = (int)g->top_row + rows;
    if (top > max_top) top = max_top;
    if (top < 0) top = 0;
    /* Keep the cursor on screen, in its column. */
    int row = (int)(g->cursor / ZVP_LUT_GRID_COLS);
    const int col = (int)(g->cursor % ZVP_LUT_GRID_COLS);
    if (row < top) row = top;
    if (row >= top + (int)ZVP_LUT_GRID_ROWS) row = top + (int)ZVP_LUT_GRID_ROWS - 1;
    int at = row * (int)ZVP_LUT_GRID_COLS + col;
    if (at >= (int)g->count) at = (int)g->count - 1;
    g->cursor = (uint8_t)at;
    g->top_row = (uint8_t)top;
}

int zvp_lut_grid_tile_slot(const zvp_lut_grid_t *g, uint32_t tile)
{
    if (!g || tile >= ZVP_LUT_GRID_TILES) return -1;
    uint32_t i = (uint32_t)g->top_row * ZVP_LUT_GRID_COLS + tile;
    return i < g->count ? (int)g->slots[i] : -1;
}
