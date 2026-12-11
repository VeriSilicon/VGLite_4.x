/****************************************************************************
*
*    The MIT License (MIT)
*
*    Copyright (c) 2014 - 2026 Vivante Corporation
*
*    Permission is hereby granted, free of charge, to any person obtaining a
*    copy of this software and associated documentation files (the "Software"),
*    to deal in the Software without restriction, including without limitation
*    the rights to use, copy, modify, merge, publish, distribute, sublicense,
*    and/or sell copies of the Software, and to permit persons to whom the
*    Software is furnished to do so, subject to the following conditions:
*
*    The above copyright notice and this permission notice shall be included in
*    all copies or substantial portions of the Software.
*
*    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
*    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
*    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
*    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
*    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
*    FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
*    DEALINGS IN THE SOFTWARE.
*
*****************************************************************************/

#include "vg_lite_context.h"

#define VG_LITE_OPENVG_GROUP_IDX(f)   (((vg_lite_uint32_t)(f) & 0xC0U) >> 6)
#define VG_LITE_OPENVG_SUBIDX(f)      ((vg_lite_uint32_t)(f) & 0x3FU)
#define VG_LITE_VGLITE_SUBIDX(f)      ((vg_lite_uint32_t)(f) & 0x3FU)
#define VG_LITE_YUV_SUBIDX(f)         ((vg_lite_uint32_t)(f) & 0xFU)
#define VG_LITE_AL_SUBIDX(f)          ((vg_lite_uint32_t)(f) & 7U)
#define VG_LITE_INDEX_SUBIDX(f)       ((vg_lite_uint32_t)(f) & 3U)

/* Group 0: RGB{A,X} (no bits 6/7). */
static const vg_lite_format_desc_t vg_lite_openvg_format_desc_0[] = {
    [0]  = { OPENVG_sRGBX_8888,     32, 4, 1, 0x12, 0x16,  1 },
    [1]  = { OPENVG_sRGBA_8888,     32, 4, 1, 0x13, 0x17,  1 },
    [2]  = { OPENVG_sRGBA_8888_PRE, 32, 4, 1, 0x13, 0x17,  1 },
    [3]  = { OPENVG_sRGB_565,       16, 4, 1, 0x1,  0x5,   1 },
    [4]  = { OPENVG_sRGBA_5551,     16, 4, 1, 0x15, 0x14,  1 },
    [5]  = { OPENVG_sRGBA_4444,     16, 4, 1, 0x14, 0x13,  1 },
    [6]  = { OPENVG_sL_8,           8,  4, 1, 0x6,  0x0,   1 },
    [7]  = { OPENVG_lRGBX_8888,     32, 4, 1, 0x12, 0x16,  0 },
    [8]  = { OPENVG_lRGBA_8888,     32, 4, 1, 0x13, 0x17,  0 },
    [9]  = { OPENVG_lRGBA_8888_PRE, 32, 4, 1, 0x13, 0x17,  0 },
    [10] = { OPENVG_lL_8,           8,  4, 1, 0x6,  0x0,   0 },
    [11] = { OPENVG_A_8,            8,  4, 1, 0x0,  0x2,   0 },
    [12] = { OPENVG_BW_1,           4,  4, 1, 0xFF, 0x200, 0 },
    [13] = { OPENVG_A_1,            4,  4, 1, 0xFF, 0x1,   0 },
    [14] = { OPENVG_A_4,            4,  4, 1, 0xFF, 0x1,   0 },
    [15] = { OPENVG_sRGBX_8888_PRE, 32, 4, 1, 0x12, 0x16,  1 },
    [16] = { OPENVG_sRGB_565_PRE,   16, 4, 1, 0x1,  0x5,   1 },
    [17] = { OPENVG_sRGBA_5551_PRE, 16, 4, 1, 0x15, 0x14,  1 },
    [18] = { OPENVG_sRGBA_4444_PRE, 16, 4, 1, 0x14, 0x13,  1 },
    [19] = { OPENVG_lRGBX_8888_PRE, 32, 4, 1, 0x12, 0x16,  0 },
    [20] = { OPENVG_lRGB_565,       16, 4, 1, 0x1,  0x5,   0 },
    [21] = { OPENVG_lRGB_565_PRE,   16, 4, 1, 0x1,  0x5,   0 },
    [22] = { OPENVG_lRGBA_5551,     16, 4, 1, 0x15, 0x14,  0 },
    [23] = { OPENVG_lRGBA_5551_PRE, 16, 4, 1, 0x15, 0x14,  0 },
    [24] = { OPENVG_lRGBA_4444,     16, 4, 1, 0x14, 0x13,  0 },
    [25] = { OPENVG_lRGBA_4444_PRE, 16, 4, 1, 0x14, 0x13,  0 },
};

static const vg_lite_format_desc_t vg_lite_openvg_format_desc_1[] = {
    [0] = { OPENVG_sXRGB_8888,     32, 4, 1, 0x2, 0x6, 1 },
      [1] = { OPENVG_sARGB_8888,     32, 4, 1, 0x3, 0x7, 1 },
    [2] = { OPENVG_sARGB_8888_PRE, 32, 4, 1, 0x3, 0x7, 1 },
      [4] = { OPENVG_sARGB_1555,     16, 4, 1, 0x5, 0x4, 1 },
    [5] = { OPENVG_sARGB_4444,     16, 4, 1, 0x4, 0x3, 1 },
      [7] = { OPENVG_lXRGB_8888,     32, 4, 1, 0x2, 0x6, 0 },
    [8] = { OPENVG_lARGB_8888,     32, 4, 1, 0x3, 0x7, 0 },
      [9] = { OPENVG_lARGB_8888_PRE, 32, 4, 1, 0x3, 0x7, 0 },
};

static const vg_lite_format_desc_t vg_lite_openvg_format_desc_2[] = {
    [0] = { OPENVG_sBGRX_8888,     32, 4, 1, 0x32, 0x36, 1 },
      [1] = { OPENVG_sBGRA_8888,     32, 4, 1, 0x33, 0x37, 1 },
    [2] = { OPENVG_sBGRA_8888_PRE, 32, 4, 1, 0x33, 0x37, 1 },
      [3] = { OPENVG_sBGR_565,       16, 4, 1, 0x21, 0x25, 1 },
    [4] = { OPENVG_sBGRA_5551,     16, 4, 1, 0x35, 0x34, 1 },
      [5] = { OPENVG_sBGRA_4444,     16, 4, 1, 0x34, 0x33, 1 },
    [7] = { OPENVG_lBGRX_8888,     32, 4, 1, 0x32, 0x36, 0 },
      [8] = { OPENVG_lBGRA_8888,     32, 4, 1, 0x33, 0x37, 0 },
    [9] = { OPENVG_lBGRA_8888_PRE, 32, 4, 1, 0x33, 0x37, 0 },
};

static const vg_lite_format_desc_t vg_lite_openvg_format_desc_3[] = {
    [0] = { OPENVG_sXBGR_8888,     32, 4, 1, 0x22, 0x26, 1 },
      [1] = { OPENVG_sABGR_8888,     32, 4, 1, 0x23, 0x27, 1 },
    [2] = { OPENVG_sABGR_8888_PRE, 32, 4, 1, 0x23, 0x27, 1 },
      [4] = { OPENVG_sABGR_1555,     16, 4, 1, 0x25, 0x24, 1 },
    [5] = { OPENVG_sABGR_4444,     16, 4, 1, 0x24, 0x23, 1 },
      [7] = { OPENVG_lXBGR_8888,     32, 4, 1, 0x22, 0x26, 0 },
    [8] = { OPENVG_lABGR_8888,     32, 4, 1, 0x23, 0x27, 0 },
      [9] = { OPENVG_lABGR_8888_PRE, 32, 4, 1, 0x23, 0x27, 0 },
};

static const vg_lite_format_desc_t vg_lite_vglite_format_desc[] = {
    [0]  = { VG_LITE_RGBA8888,          32, 4, 1, 0x23, 0x27,       0 },
    [1]  = { VG_LITE_BGRA8888,          32, 4, 1, 0x3,  0x7,        0 },
    [2]  = { VG_LITE_RGBX8888,          32, 4, 1, 0x22, 0x26,       0 },
    [3]  = { VG_LITE_BGRX8888,          32, 4, 1, 0x2,  0x6,        0 },
    [4]  = { VG_LITE_RGB565,            16, 4, 1, 0x21, 0x25,       0 },
    [5]  = { VG_LITE_BGR565,            16, 4, 1, 0x1,  0x5,        0 },
    [6]  = { VG_LITE_RGBA4444,          16, 4, 1, 0x24, 0x23,       0 },
    [7]  = { VG_LITE_BGRA4444,          16, 4, 1, 0x4,  0x3,        0 },
    [8]  = { VG_LITE_BGRA5551,          16, 4, 1, 0x5,  0x4,        0 },
    [9]  = { VG_LITE_RGBA2222,          8,  4, 1, 0x27, 0xA20,      0 },
    [10] = { VG_LITE_BGRA2222,          8,  4, 1, 0x7,  0xA00,      0 },
    [11] = { VG_LITE_ABGR2222,          8,  4, 1, 0x17, 0xA10,      0 },
    [12] = { VG_LITE_ARGB2222,          8,  4, 1, 0x37, 0xA30,      0 },
    [13] = { VG_LITE_ABGR4444,          16, 4, 1, 0x14, 0x13,       0 },
    [14] = { VG_LITE_ARGB4444,          16, 4, 1, 0x34, 0x33,       0 },
    [15] = { VG_LITE_ABGR1555,          16, 4, 1, 0x15, 0x14,       0 },
    [16] = { VG_LITE_RGBA5551,          16, 4, 1, 0x25, 0x24,       0 },
    [17] = { VG_LITE_ARGB1555,          16, 4, 1, 0x35, 0x34,       0 },
    [18] = { VG_LITE_ABGR8888,          32, 4, 1, 0x13, 0x17,       0 },
    [19] = { VG_LITE_ARGB8888,          32, 4, 1, 0x33, 0x37,       0 },
    [20] = { VG_LITE_XBGR8888,          32, 4, 1, 0x12, 0x16,       0 },
    [21] = { VG_LITE_XRGB8888,          32, 4, 1, 0x32, 0x36,       0 },
    [22] = { VG_LITE_RGB888,            24, 4, 1, 0x29, 0x20000020, 0 },
    [23] = { VG_LITE_BGR888,            24, 4, 1, 0x09, 0x20000000, 0 },
    [24] = { VG_LITE_ABGR8565,          24, 4, 1, 0x1A, 0x40000010, 0 },
    [25] = { VG_LITE_BGRA5658,          24, 4, 1, 0x0A, 0x40000000, 0 },
    [26] = { VG_LITE_ARGB8565,          24, 4, 1, 0x3A, 0x40000030, 0 },
    [27] = { VG_LITE_RGBA5658,          24, 4, 1, 0x2A, 0x40000020, 0 },
    [28] = { VG_LITE_ABGR8565_PLANAR,   16, 4, 2, 0x1C, 0x60000010, 0 },
    [29] = { VG_LITE_BGRA5658_PLANAR,   16, 4, 2, 0x0C, 0x60000000, 0 },
    [30] = { VG_LITE_ARGB8565_PLANAR,   16, 4, 2, 0x3C, 0x60000030, 0 },
    [31] = { VG_LITE_RGBA5658_PLANAR,   16, 4, 2, 0x2C, 0x60000020, 0 },
#if gcFEATURE_VG_RGB8_ETC2_EAC
    [32] = { VG_LITE_RGBA8888_ETC2_EAC, 8,  4, 1, 0xFF, 0xE07,      0 },
#else
    [32] = { VG_LITE_RGBA8888_ETC2_EAC, 8, 4, 1, 0xFF, 0xE00, 0 },
#endif
    [33] = { VG_LITE_RGB888_ETC2_EAC,   4,  4, 1, 0xFF, 0x20000E00, 0 },
};

static const vg_lite_format_desc_t vg_lite_index_format_desc[] = {
    [0] = { VG_LITE_INDEX_1, 1, 8, 1, 0xFF, 0x200, 0 },
    [1] = { VG_LITE_INDEX_2, 2, 8, 1, 0xFF, 0x400, 0 },
    [2] = { VG_LITE_INDEX_4, 4, 8, 1, 0xFF, 0x600, 0 },
    [3] = { VG_LITE_INDEX_8, 8, 1, 1, 0xFF, 0x800, 0 },
};

static const vg_lite_format_desc_t vg_lite_yuv_format_desc[] = {
    /* [0] unused: VG_LITE_YUYV aliases VG_LITE_YUY2 at sub-index 1. */
    [1] = { VG_LITE_YUY2,  16, 4, 1, 0x8,  0x8,     0 },
    [2] = { VG_LITE_ANV12, 32, 4, 2, 0xE,  0xE,     0 },
    [3] = { VG_LITE_AYUY2, 16, 4, 1, 0xF,  0xF,     0 },
    [4] = { VG_LITE_NV12,  8,  4, 2, 0xB,  0xB,     0 },
    [5] = { VG_LITE_YV12,  8,  4, 3, 0xFF, 0x9,     0 },
    [6] = { VG_LITE_YV24,  8,  4, 3, 0xFF, 0xD,     0 },
    [7] = { VG_LITE_YV16,  8,  4, 3, 0xFF, 0xC,     0 },
    [8] = { VG_LITE_NV16,  8,  4, 2, 0xFF, 0xA,     0 },
    [9] = { VG_LITE_NV24,  8,  4, 2, 0xFF, 0x8000D, 0 },
    /* Packed 422, 16-bit pair swap: YUY2 (Y0 U Y1 V, 0x8) -> UYVY (U Y0 V Y1, 0x28). */
    [10] = { VG_LITE_UYVY,  16, 4, 1, 0xFF, 0xC00,   0 },
};

static const vg_lite_format_desc_t vg_lite_al_format_desc[] = {
    [0] = { VG_LITE_A1,   1,  4, 1, 0x401, 0x80003, 0 },
      [1] = { VG_LITE_A2,   2,  4, 1, 0x402, 0x80001, 0 },
    [2] = { VG_LITE_A4,   4,  4, 1, 0x403, 0x1,     0 },
      [3] = { VG_LITE_A8,   8,  4, 1, 0x0,   0x2,     0 },
    [4] = { VG_LITE_A8L8, 16, 4, 1, 0x400, 0x80002, 0 },
      [5] = { VG_LITE_L8,   8,  4, 1, 0x6,   0x0,     0 },
    [6] = { VG_LITE_L4,   4,  4, 1, 0xFF,  0x80000, 0 },
};

static const vg_lite_format_desc_t* const vg_lite_openvg_format_desc[] = {
    vg_lite_openvg_format_desc_0,
    vg_lite_openvg_format_desc_1,
    vg_lite_openvg_format_desc_2,
    vg_lite_openvg_format_desc_3,
};

static const vg_lite_uint32_t vg_lite_openvg_format_desc_count[] = {
    COUNTOF(vg_lite_openvg_format_desc_0),
    COUNTOF(vg_lite_openvg_format_desc_1),
    COUNTOF(vg_lite_openvg_format_desc_2),
    COUNTOF(vg_lite_openvg_format_desc_3),
};

const vg_lite_format_desc_t* query_format_desc(vg_lite_buffer_format_t format)
{
    const vg_lite_format_desc_t* desc = NULL;
    vg_lite_uint32_t             f    = (vg_lite_uint32_t)format;
    vg_lite_uint32_t             subidx;

    if (f & 0x400U) {
        subidx = VG_LITE_VGLITE_SUBIDX(f);
        if (subidx < COUNTOF(vg_lite_vglite_format_desc)) {
            desc = &vg_lite_vglite_format_desc[subidx];
        }
    }
    else if (f & 0x2000U) {
        subidx = VG_LITE_AL_SUBIDX(f);
        if (subidx < COUNTOF(vg_lite_al_format_desc)) {
            desc = &vg_lite_al_format_desc[subidx];
        }
    }
    else if (f & 0x800U) {
        subidx = VG_LITE_INDEX_SUBIDX(f);
        if (subidx < COUNTOF(vg_lite_index_format_desc)) {
            desc = &vg_lite_index_format_desc[subidx];
        }
    }
    else if (f & 0x1000U) {
        subidx = VG_LITE_YUV_SUBIDX(f);
        if (subidx < COUNTOF(vg_lite_yuv_format_desc)) {
            desc = &vg_lite_yuv_format_desc[subidx];
        }
    }
    else {
        vg_lite_uint32_t group = VG_LITE_OPENVG_GROUP_IDX(f);

        subidx = VG_LITE_OPENVG_SUBIDX(f);
        if (subidx < vg_lite_openvg_format_desc_count[group]) {
            desc = &vg_lite_openvg_format_desc[group][subidx];
        }
    }

    return (desc == NULL || desc->format != format) ? NULL : desc;
}

vg_lite_uint32_t query_format_bpp(vg_lite_buffer_format_t format)
{
    const vg_lite_format_desc_t* desc = query_format_desc(format);
    return desc ? desc->bpp : VG_LITE_FORMAT_BPP_DEFAULT;
}

vg_lite_float_t query_format_bytes_per_pixel(vg_lite_buffer_format_t format)
{
    return query_format_bpp(format) / 8.0f;
}

vg_lite_uint32_t query_format_plane_num(vg_lite_buffer_format_t format)
{
    const vg_lite_format_desc_t* desc = query_format_desc(format);
    return desc ? desc->plane_num : 0U;
}

vg_lite_bool_t query_format_has_gamma(vg_lite_buffer_format_t format)
{
    vg_lite_uint32_t             f = (vg_lite_uint32_t)format;
    const vg_lite_format_desc_t* desc;

    /* Original gamma path only distinguishes OpenVG linear (l*) formats. */
    if (f & (0x400U | 0x800U | 0x1000U | 0x2000U))
        return VGL_TRUE;

    desc = query_format_desc(format);
    return desc ? desc->has_gamma : VGL_TRUE;
}

vg_lite_uint8_t query_is_packed_yuv_format(vg_lite_buffer_format_t format)
{
    return (query_format_plane_num(format) == 1U && ((vg_lite_uint32_t)format & 0x1000U)) ? 1U : 0U;
}

vg_lite_uint8_t query_is_planar_yuv_format(vg_lite_buffer_format_t format)
{
    return (query_format_plane_num(format) >= 2U && ((vg_lite_uint32_t)format & 0x1000U)) ? 1U : 0U;
}

vg_lite_uint32_t query_format_align(vg_lite_buffer_format_t format)
{
    const vg_lite_format_desc_t* desc = query_format_desc(format);
    return desc ? desc->align : VG_LITE_FORMAT_ALIGN_DEFAULT;
}

vg_lite_uint32_t convert_target_format(vg_lite_buffer_format_t format)
{
    const vg_lite_format_desc_t* desc = query_format_desc(format);
    return desc ? desc->hw_target : VG_LITE_HW_FORMAT_TARGET_INVALID;
}

vg_lite_uint32_t convert_source_format(vg_lite_buffer_format_t format)
{
    const vg_lite_format_desc_t* desc = query_format_desc(format);
    return desc ? desc->hw_source : VG_LITE_FORMAT_HW_SOURCE_DEFAULT;
}
