#ifndef ZVP_LUT_GRID_H
#define ZVP_LUT_GRID_H

#include "zvp_lut.h"

#ifdef __cplusplus
extern "C" {
#endif

/* No film in this list? ZVP_LUT_CAT_FAV included. */
bool zvp_lut_grid_cat_empty(const zvp_lut_ctx_t *lut, uint8_t cat);

#ifdef __cplusplus
}
#endif

#endif /* ZVP_LUT_GRID_H */
