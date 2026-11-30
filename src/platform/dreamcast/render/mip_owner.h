#pragma once

// The mipmaps of a texture page, an atlas: each texel of a level is made only
// from texels of one texture, so a far texture takes no colour from its
// neighbours on the page (seams) nor from the empty space round it (a black
// rim). Shared by the game (pvr.c, pages made at load) and texvq (the disc's
// VQ pages).

#include <stdint.h>

#define DC_MIP_PAGE 256

// Marks the texels a texture covers as its own (own: its number plus one),
// from its corners in 1/256 of a texel of the page.
static inline void DC_Mip_Own(
    uint16_t *const owner, const uint16_t own, const uint16_t *const u,
    const uint16_t *const v, const int32_t corners)
{
    int32_t x0 = DC_MIP_PAGE;
    int32_t y0 = DC_MIP_PAGE;
    int32_t x1 = -1;
    int32_t y1 = -1;
    for (int32_t j = 0; j < corners; j++) {
        const int32_t x = u[j] >> 8;
        const int32_t y = v[j] >> 8;
        x0 = x < x0 ? x : x0;
        y0 = y < y0 ? y : y0;
        x1 = x > x1 ? x : x1;
        y1 = y > y1 ? y : y1;
    }
    x1 = x1 < DC_MIP_PAGE - 1 ? x1 : DC_MIP_PAGE - 1;
    y1 = y1 < DC_MIP_PAGE - 1 ? y1 : DC_MIP_PAGE - 1;
    for (int32_t y = y0; y <= y1; y++) {
        for (int32_t x = x0; x <= x1; x++) {
            owner[y * DC_MIP_PAGE + x] = own;
        }
    }
}

// The texel (x, y) of the half of a level of size x size: the texture most of
// its four belong to (one over none), written to dst (half x half); returns
// which of the four (bit k: (0,0), (1,0), (0,1), (1,1)) make it. Without
// owners (null), all four.
static inline uint32_t DC_Mip_Pick(
    uint16_t *const dst, const uint16_t *const src, const int32_t size,
    const int32_t x, const int32_t y)
{
    if (!src) {
        return 0xF;
    }
    const uint16_t o[4] = {
        src[2 * y * size + 2 * x],
        src[2 * y * size + 2 * x + 1],
        src[(2 * y + 1) * size + 2 * x],
        src[(2 * y + 1) * size + 2 * x + 1],
    };
    int32_t best = 0;
    int32_t best_score = -1;
    for (int32_t i = 0; i < 4; i++) {
        int32_t score = o[i] != 0 ? 8 : 0;
        for (int32_t j = 0; j < 4; j++) {
            score += o[j] == o[i];
        }
        if (score > best_score) {
            best_score = score;
            best = i;
        }
    }
    uint32_t mask = 0;
    for (int32_t j = 0; j < 4; j++) {
        mask |= (uint32_t)(o[j] == o[best]) << j;
    }
    dst[y * (size / 2) + x] = o[best];
    return mask;
}
