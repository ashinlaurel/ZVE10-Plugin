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
