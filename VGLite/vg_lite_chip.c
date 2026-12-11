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

#include "vg_lite_chip.h"

static vg_lite_float_t offsetTable[7] = { 0, 0.000575f, -0.000575f, 0.0001f, -0.0001f, 0.0000375f, -0.0000375f };

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
vg_lite_uint8_t GetIndex(vg_lite_uint32_t RotationStep, vg_lite_uint32_t ScaleValue)
{
    vg_lite_uint8_t index = 0;
    switch (RotationStep) {
    case 0:  // rotate 0
        switch (ScaleValue) {
        case 10:
        case 15:
        case 25:
        case 30:
        case 70:
        case 75:
            index = 1;
            break;
        case 45:
        case 50:
        case 60:
        case 65:
        case 550:
            index = 3;
            break;
        case 55:
        case 250:
        case 350:
            index = 4;
            break;
        case 85:
        case 90:
        case 95:
        case 150:
        case 450:
        case 650:
        case 750:
        case 850:
        case 950:
            index = 5;
            break;
        case 125:
            index = 2;
            break;
        default:
            index = 0;
            break;
        }
        break;
    case 2:  // rotate 90
        switch (ScaleValue) {
        case 10:
            index = 2;
            break;
        case 15:
        case 25:
        case 30:
        case 45:
        case 75:
        case 85:
        case 90:
        case 95:
        case 150:
        case 250:
        case 350:
        case 450:
        case 550:
        case 850:
            index = 5;
            break;
        case 35:
        case 750:
            index = 4;
            break;
        case 50:
            index = 1;
            break;
        case 55:
        case 60:
        case 65:
        case 70:
            index = 3;
            break;
        default:
            index = 0;
            break;
        }
        break;
    case 3:  // rotate 135
        switch (ScaleValue) {
        case 10:
        case 15:
        case 20:
        case 35:
        case 45:
        case 50:
        case 60:
        case 75:
            index = 2;
            break;
        case 85:
        case 90:
        case 100:
        case 400:
        case 450:
        case 500:
        case 550:
        case 850:
            index = 4;
            break;
        default:
            index = 0;
            break;
        }
        break;
    case 4:  // rotate 180
        switch (ScaleValue) {
        case 10:
        case 15:
        case 25:
        case 30:
        case 35:
        case 50:
            index = 1;
            break;
        case 45:
        case 55:
        case 65:
        case 70:
        case 75:
        case 85:
        case 90:
        case 95:
        case 150:
        case 250:
        case 350:
        case 450:
        case 550:
        case 650:
        case 750:
        case 850:
        case 950:
            index = 5;
            break;
        default:
            index = 0;
            break;
        }
        break;
    case 5:  // rotate 225
        switch (ScaleValue) {
        case 10:
        case 15:
        case 20:
        case 30:
        case 35:
        case 40:
        case 45:
        case 55:
        case 60:
        case 90:
            index = 6;
            break;
        default:
            index = 0;
            break;
        }
        break;
    case 6:  // rotate 270
        switch (ScaleValue) {
        case 10:
        case 25:
        case 30:
        case 35:
        case 45:
        case 55:
        case 60:
        case 65:
        case 70:
        case 75:
        case 80:
        case 85:
        case 90:
        case 95:
        case 150:
        case 350:
        case 450:
        case 550:
        case 650:
        case 750:
        case 850:
        case 950:
            index = 5;
            break;
        default:
            index = 0;
            break;
        }
        break;
    case 7:  // rotate 315
        switch (ScaleValue) {
        case 20:
        case 25:
        case 30:
        case 35:
        case 40:
        case 45:
        case 50:
        case 55:
        case 60:
        case 65:
        case 70:
        case 80:
        case 85:
        case 90:
        case 95:
        case 350:
        case 550:
        case 900:
            index = 5;
            break;
        default:
            index = 0;
            break;
        }
        break;
    default:
        index = 0;
        break;
    }
    return index;
}
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

#if (CHIPID == 0x255)
extern vg_lite_error_t set_interpolation_steps(vg_lite_int32_t s_width, vg_lite_int32_t s_height,
                                               vg_lite_matrix_t* matrix, vg_lite_uint8_t push_states,
                                               vg_lite_float_t** steps);
#endif /* (CHIPID==0x255) */

#if (CHIPID == 0x355)
vg_lite_error_t chip_check_target_format(vg_lite_buffer_format_t format)
{
    if (format == VG_LITE_L8 || format == VG_LITE_UYVY || format == VG_LITE_BGRA2222 || format == VG_LITE_RGBA2222
        || format == VG_LITE_ABGR2222 || format == VG_LITE_ARGB2222) {
        printf("Target format: 0x%x is not supported.\n", format);
        return VG_LITE_NOT_SUPPORT;
    }

    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t chip_check_target_format(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}
#endif

vg_lite_error_t check_draw_pattern_source_format(vg_lite_buffer_format_t format)
{
    if (format == VG_LITE_A1 || format == VG_LITE_A2 || format == VG_LITE_A4 || format == VG_LITE_A8
        || format == VG_LITE_A8L8 || format == VG_LITE_L4) {
        return VG_LITE_NOT_SUPPORT;
    }
    return VG_LITE_SUCCESS;
}

#if gcFEATURE_VG_NEW_FACTOR
vg_lite_error_t feature_check_lvgl_blend_mode(vg_lite_blend_t blend)
{
    (vg_lite_void) blend;
    return VG_LITE_SUCCESS;
}
#elif gcFEATURE_VG_LVGL_SUPPORT
vg_lite_error_t feature_check_lvgl_blend_mode(vg_lite_blend_t blend)
{
    return (blend == VG_LITE_BLEND_DIFFERENCE_LVGL) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_lvgl_blend_mode(vg_lite_blend_t blend)
{
    if (blend == VG_LITE_BLEND_NORMAL_LVGL && gcFEATURE_VG_SRC_PREMULTIPLIED) {
        return VG_LITE_SUCCESS;
    }
    return is_lvgl_blend_mode(blend) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if !gcFEATURE_VG_NEW_FACTOR

typedef struct
{
    vg_lite_float_t r, g, b, a;
} lvgl_sw_color_t;

static vg_lite_int32_t lvgl_sw_color_to_int(vg_lite_float_t c, vg_lite_int32_t maxc)
{
    return MIN(MAX((vg_lite_int32_t)floor((vg_lite_double_t)(c * (vg_lite_float_t)maxc + 0.5f)), 0), maxc);
}

static vg_lite_float_t lvgl_sw_int_to_color(vg_lite_uint32_t i, vg_lite_uint32_t maxi)
{
    return (vg_lite_float_t)(i & maxi) / (vg_lite_float_t)maxi;
}

static lvgl_sw_color_t lvgl_sw_read_pixel(vg_lite_buffer_t* src, vg_lite_int32_t x, vg_lite_int32_t y)
{
    vg_lite_uint32_t p = 0;
    lvgl_sw_color_t  c;
    vg_lite_uint8_t* scanline = (vg_lite_uint8_t*)src->memory + y * src->stride;

    vg_lite_uint8_t bitsPerPixel = 0;
    vg_lite_int32_t rb           = 0;
    vg_lite_int32_t gb           = 0;
    vg_lite_int32_t bb           = 0;
    vg_lite_int32_t ab           = 0;
    vg_lite_int32_t rs           = 0;
    vg_lite_int32_t gs           = 0;
    vg_lite_int32_t bs           = 0;
    vg_lite_int32_t as           = 0;
    switch (src->format) {
    case VG_LITE_A8:
    case VG_LITE_L8:
        ab           = 8;
        bitsPerPixel = 8;
        break;
    case VG_LITE_ABGR4444:
        rs           = 12;
        gs           = 8;
        bs           = 4;
        as           = 0;
        rb           = 4;
        gb           = 4;
        bb           = 4;
        ab           = 4;
        bitsPerPixel = 16;
        break;
    case VG_LITE_ARGB4444:
        bs           = 12;
        gs           = 8;
        rs           = 4;
        as           = 0;
        rb           = 4;
        gb           = 4;
        bb           = 4;
        ab           = 4;
        bitsPerPixel = 16;
        break;
    case VG_LITE_RGBA4444:
        as           = 12;
        bs           = 8;
        gs           = 4;
        rs           = 0;
        rb           = 4;
        gb           = 4;
        bb           = 4;
        ab           = 4;
        bitsPerPixel = 16;
        break;
    case VG_LITE_BGRA4444:
        as           = 12;
        rs           = 8;
        gs           = 4;
        bs           = 0;
        rb           = 4;
        gb           = 4;
        bb           = 4;
        ab           = 4;
        bitsPerPixel = 16;
        break;
    case VG_LITE_RGB565:
        rs           = 0;
        gs           = 5;
        bs           = 11;
        as           = 0;
        rb           = 5;
        gb           = 6;
        bb           = 5;
        ab           = 0;
        bitsPerPixel = 16;
        break;
    case VG_LITE_BGR565:
        rs           = 11;
        gs           = 5;
        bs           = 0;
        as           = 0;
        rb           = 5;
        gb           = 6;
        bb           = 5;
        ab           = 0;
        bitsPerPixel = 16;
        break;
    case VG_LITE_ABGR8888:
    case VG_LITE_XBGR8888:
        rs           = 24;
        gs           = 16;
        bs           = 8;
        as           = 0;
        rb           = 8;
        gb           = 8;
        bb           = 8;
        ab           = 8;
        bitsPerPixel = 32;
        break;
    case VG_LITE_ARGB8888:
    case VG_LITE_XRGB8888:
        rs           = 8;
        gs           = 16;
        bs           = 24;
        as           = 0;
        rb           = 8;
        gb           = 8;
        bb           = 8;
        ab           = 8;
        bitsPerPixel = 32;
        break;
    case VG_LITE_RGBA8888:
    case VG_LITE_RGBX8888:
        rs           = 0;
        gs           = 8;
        bs           = 16;
        as           = 24;
        rb           = 8;
        gb           = 8;
        bb           = 8;
        ab           = 8;
        bitsPerPixel = 32;
        break;
    case VG_LITE_BGRA8888:
    case VG_LITE_BGRX8888:
        rs           = 16;
        gs           = 8;
        bs           = 0;
        as           = 24;
        rb           = 8;
        gb           = 8;
        bb           = 8;
        ab           = 8;
        bitsPerPixel = 32;
        break;
    case VG_LITE_ABGR1555:
        rs           = 11;
        gs           = 6;
        bs           = 1;
        as           = 0;
        rb           = 5;
        gb           = 5;
        bb           = 5;
        ab           = 1;
        bitsPerPixel = 16;
        break;
    case VG_LITE_RGBA5551:
        rs           = 0;
        gs           = 5;
        bs           = 10;
        as           = 15;
        rb           = 5;
        gb           = 5;
        bb           = 5;
        ab           = 1;
        bitsPerPixel = 16;
        break;
    case VG_LITE_ARGB1555:
        rs           = 1;
        gs           = 6;
        bs           = 11;
        as           = 0;
        rb           = 5;
        gb           = 5;
        bb           = 5;
        ab           = 1;
        bitsPerPixel = 16;
        break;
    case VG_LITE_BGRA5551:
        rs           = 10;
        gs           = 5;
        bs           = 0;
        as           = 15;
        rb           = 5;
        gb           = 5;
        bb           = 5;
        ab           = 1;
        bitsPerPixel = 16;
        break;
    case VG_LITE_BGRA2222:
        rs           = 4;
        gs           = 2;
        bs           = 0;
        as           = 6;
        rb           = 2;
        gb           = 2;
        bb           = 2;
        ab           = 2;
        bitsPerPixel = 8;
        break;
    case VG_LITE_RGBA2222:
        rs           = 0;
        gs           = 2;
        bs           = 4;
        as           = 6;
        rb           = 2;
        gb           = 2;
        bb           = 2;
        ab           = 2;
        bitsPerPixel = 8;
        break;
    case VG_LITE_ABGR2222:
        rs           = 6;
        gs           = 4;
        bs           = 2;
        as           = 0;
        rb           = 2;
        gb           = 2;
        bb           = 2;
        ab           = 2;
        bitsPerPixel = 8;
        break;
    case VG_LITE_ARGB2222:
        rs           = 2;
        gs           = 4;
        bs           = 6;
        as           = 0;
        rb           = 2;
        gb           = 2;
        bb           = 2;
        ab           = 2;
        bitsPerPixel = 8;
        break;
    default:
        break;
    }

    switch (bitsPerPixel) {
    case 32: {
        vg_lite_uint32_t* s = (((vg_lite_uint32_t*)scanline) + x);
        p                   = (vg_lite_uint32_t)*s;
        break;
    }

    case 16: {
        uint16_t* s = ((uint16_t*)scanline) + x;
        p           = (vg_lite_uint32_t)*s;
        break;
    }

    case 8: {
        vg_lite_uint8_t* s = ((vg_lite_uint8_t*)scanline) + x;
        p                  = (vg_lite_uint32_t)*s;
        break;
    }
    case 4: {
        vg_lite_uint8_t* s = ((vg_lite_uint8_t*)scanline) + (x >> 1);
        p                  = (vg_lite_uint32_t)(*s >> ((x & 1) << 2)) & 0xf;
        break;
    }
    case 2: {
        vg_lite_uint8_t* s = ((vg_lite_uint8_t*)scanline) + (x >> 2);
        p                  = (vg_lite_uint32_t)(*s >> ((x & 3) << 1)) & 0x3;
        break;
    }
    default: {
        vg_lite_uint8_t* s = ((vg_lite_uint8_t*)scanline) + (x >> 3);
        p                  = (vg_lite_uint32_t)(*s >> (x & 7)) & 0x1;
        break;
    }
    }

    // rgba
    c.r = rb ? lvgl_sw_int_to_color(p >> rs, (1 << rb) - 1) : (vg_lite_float_t)1.0f;
    c.g = gb ? lvgl_sw_int_to_color(p >> gs, (1 << gb) - 1) : (vg_lite_float_t)1.0f;
    c.b = bb ? lvgl_sw_int_to_color(p >> bs, (1 << bb) - 1) : (vg_lite_float_t)1.0f;
    c.a = ab ? lvgl_sw_int_to_color(p >> as, (1 << ab) - 1) : (vg_lite_float_t)1.0f;

    return c;
}

static vg_lite_void lvgl_sw_write_pixel(vg_lite_buffer_t* temp, vg_lite_int32_t x, vg_lite_int32_t y, lvgl_sw_color_t* c)
{
    vg_lite_uint8_t bitsPerPixel = 0;
    vg_lite_int32_t rb           = 0;
    vg_lite_int32_t gb           = 0;
    vg_lite_int32_t bb           = 0;
    vg_lite_int32_t ab           = 0;
    vg_lite_int32_t rs           = 0;
    vg_lite_int32_t gs           = 0;
    vg_lite_int32_t bs           = 0;
    vg_lite_int32_t as           = 0;
    switch (temp->format) {
    case VG_LITE_A8:
    case VG_LITE_L8:
        ab           = 8;
        bitsPerPixel = 8;
        break;
    case VG_LITE_ABGR4444:
        rs           = 12;
        gs           = 8;
        bs           = 4;
        as           = 0;
        rb           = 4;
        gb           = 4;
        bb           = 4;
        ab           = 4;
        bitsPerPixel = 16;
        break;
    case VG_LITE_ARGB4444:
        bs           = 12;
        gs           = 8;
        rs           = 4;
        as           = 0;
        rb           = 4;
        gb           = 4;
        bb           = 4;
        ab           = 4;
        bitsPerPixel = 16;
        break;
    case VG_LITE_RGBA4444:
        as           = 12;
        bs           = 8;
        gs           = 4;
        rs           = 0;
        rb           = 4;
        gb           = 4;
        bb           = 4;
        ab           = 4;
        bitsPerPixel = 16;
        break;
    case VG_LITE_BGRA4444:
        as           = 12;
        rs           = 8;
        gs           = 4;
        bs           = 0;
        rb           = 4;
        gb           = 4;
        bb           = 4;
        ab           = 4;
        bitsPerPixel = 16;
        break;
    case VG_LITE_RGB565:
        rs           = 0;
        gs           = 5;
        bs           = 11;
        as           = 0;
        rb           = 5;
        gb           = 6;
        bb           = 5;
        ab           = 0;
        bitsPerPixel = 16;
        break;
    case VG_LITE_BGR565:
        rs           = 11;
        gs           = 5;
        bs           = 0;
        as           = 0;
        rb           = 5;
        gb           = 6;
        bb           = 5;
        ab           = 0;
        bitsPerPixel = 16;
        break;
    case VG_LITE_ABGR8888:
    case VG_LITE_XBGR8888:
        rs           = 24;
        gs           = 16;
        bs           = 8;
        as           = 0;
        rb           = 8;
        gb           = 8;
        bb           = 8;
        ab           = 8;
        bitsPerPixel = 32;
        break;
    case VG_LITE_ARGB8888:
    case VG_LITE_XRGB8888:
        rs           = 8;
        gs           = 16;
        bs           = 24;
        as           = 0;
        rb           = 8;
        gb           = 8;
        bb           = 8;
        ab           = 8;
        bitsPerPixel = 32;
        break;
    case VG_LITE_RGBA8888:
    case VG_LITE_RGBX8888:
        rs           = 0;
        gs           = 8;
        bs           = 16;
        as           = 24;
        rb           = 8;
        gb           = 8;
        bb           = 8;
        ab           = 8;
        bitsPerPixel = 32;
        break;
    case VG_LITE_BGRA8888:
    case VG_LITE_BGRX8888:
        rs           = 16;
        gs           = 8;
        bs           = 0;
        as           = 24;
        rb           = 8;
        gb           = 8;
        bb           = 8;
        ab           = 8;
        bitsPerPixel = 32;
        break;
    case VG_LITE_ABGR1555:
        rs           = 11;
        gs           = 6;
        bs           = 1;
        as           = 0;
        rb           = 5;
        gb           = 5;
        bb           = 5;
        ab           = 1;
        bitsPerPixel = 16;
        break;
    case VG_LITE_RGBA5551:
        rs           = 0;
        gs           = 5;
        bs           = 10;
        as           = 15;
        rb           = 5;
        gb           = 5;
        bb           = 5;
        ab           = 1;
        bitsPerPixel = 16;
        break;
    case VG_LITE_ARGB1555:
        rs           = 1;
        gs           = 6;
        bs           = 11;
        as           = 0;
        rb           = 5;
        gb           = 5;
        bb           = 5;
        ab           = 1;
        bitsPerPixel = 16;
        break;
    case VG_LITE_BGRA5551:
        rs           = 10;
        gs           = 5;
        bs           = 0;
        as           = 15;
        rb           = 5;
        gb           = 5;
        bb           = 5;
        ab           = 1;
        bitsPerPixel = 16;
        break;
    case VG_LITE_BGRA2222:
        rs           = 4;
        gs           = 2;
        bs           = 0;
        as           = 6;
        rb           = 2;
        gb           = 2;
        bb           = 2;
        ab           = 2;
        bitsPerPixel = 8;
        break;
    case VG_LITE_RGBA2222:
        rs           = 0;
        gs           = 2;
        bs           = 4;
        as           = 6;
        rb           = 2;
        gb           = 2;
        bb           = 2;
        ab           = 2;
        bitsPerPixel = 8;
        break;
    case VG_LITE_ABGR2222:
        rs           = 6;
        gs           = 4;
        bs           = 2;
        as           = 0;
        rb           = 2;
        gb           = 2;
        bb           = 2;
        ab           = 2;
        bitsPerPixel = 8;
        break;
    case VG_LITE_ARGB2222:
        rs           = 2;
        gs           = 4;
        bs           = 6;
        as           = 0;
        rb           = 2;
        gb           = 2;
        bb           = 2;
        ab           = 2;
        bitsPerPixel = 8;
        break;
    default:
        break;
    }

    vg_lite_uint32_t cr = rb ? lvgl_sw_color_to_int(c->r, (1 << rb) - 1) : 0;
    vg_lite_uint32_t cg = gb ? lvgl_sw_color_to_int(c->g, (1 << gb) - 1) : 0;
    vg_lite_uint32_t cb = bb ? lvgl_sw_color_to_int(c->b, (1 << bb) - 1) : 0;
    vg_lite_uint32_t ca = ab ? lvgl_sw_color_to_int(c->a, (1 << ab) - 1) : 0;

    vg_lite_uint32_t p        = (cr << rs) | (cg << gs) | (cb << bs) | (ca << as);
    vg_lite_char*    scanline = (vg_lite_char*)temp->memory + y * temp->stride;
    switch (bitsPerPixel) {
    case 32: {
        vg_lite_uint32_t* s = ((vg_lite_uint32_t*)scanline) + x;
        *s                  = (vg_lite_uint32_t)p;
        break;
    }

    case 16: {
        uint16_t* s = ((uint16_t*)scanline) + x;
        *s          = (uint16_t)p;
        break;
    }

    case 8: {
        vg_lite_char* s = ((vg_lite_char*)scanline) + x;
        *s              = (vg_lite_char)p;
        break;
    }
    case 4: {
        vg_lite_char* s = ((vg_lite_char*)scanline) + (x >> 1);
        *s              = (vg_lite_char)((p << ((x & 1) << 2)) | ((vg_lite_uint32_t)*s & ~(0xf << ((x & 1) << 2))));
        break;
    }

    case 2: {
        vg_lite_char* s = ((vg_lite_char*)scanline) + (x >> 2);
        *s              = (vg_lite_char)((p << ((x & 3) << 1)) | ((vg_lite_uint32_t)*s & ~(0x3 << ((x & 3) << 1))));
        break;
    }

    default: {
        break;
    }
    }
}

vg_lite_void setup_lvgl_image(vg_lite_buffer_t* dst, vg_lite_buffer_t* src, vg_lite_buffer_t* lvgl_buf,
                              vg_lite_blend_t operation)
{
    lvgl_sw_color_t c_src = { 0 }, c_dst = { 0 }, c_temp = { 0 };
    /* copy source region to tmp dst */
    for (vg_lite_int32_t j = 0; j < src->height; j++) {
        for (vg_lite_int32_t i = 0; i < src->width; i++) {
            c_src = lvgl_sw_read_pixel(src, i, j);
            c_dst = lvgl_sw_read_pixel(dst, i, j);

            switch (operation) {
            case VG_LITE_BLEND_NORMAL_LVGL:
                c_temp.a = c_src.a;
                c_temp.r = c_src.a * c_src.r;
                c_temp.g = c_src.a * c_src.g;
                c_temp.b = c_src.a * c_src.b;
                break;
            case VG_LITE_BLEND_ADDITIVE_LVGL:
                c_temp.a = c_src.a;
                c_temp.r = (c_src.r + c_dst.r) * c_src.a;
                c_temp.g = (c_src.g + c_dst.g) * c_src.a;
                c_temp.b = (c_src.b + c_dst.b) * c_src.a;
                break;
            case VG_LITE_BLEND_SUBTRACT_LVGL:
                c_temp.a = c_src.a;
                c_temp.r = c_src.r < c_dst.r ? (c_dst.r - c_src.r) * c_src.a : 0;
                c_temp.g = c_src.g < c_dst.g ? (c_dst.g - c_src.g) * c_src.a : 0;
                c_temp.b = c_src.b < c_dst.b ? (c_dst.b - c_src.b) * c_src.a : 0;
                break;
            case VG_LITE_BLEND_MULTIPLY_LVGL:
                c_temp.a = c_src.a;
                c_temp.r = c_src.r * c_dst.r * c_src.a;
                c_temp.g = c_src.g * c_dst.g * c_src.a;
                c_temp.b = c_src.b * c_dst.b * c_src.a;
                break;
            case VG_LITE_BLEND_DIFFERENCE_LVGL:
                c_temp.a = c_src.a;
                c_temp.r = c_src.r < c_dst.r ? (c_dst.r - c_src.r) * c_src.a : (c_src.r - c_dst.r) * c_src.a;
                c_temp.g = c_src.g < c_dst.g ? (c_dst.g - c_src.g) * c_src.a : (c_src.g - c_dst.g) * c_src.a;
                c_temp.b = c_src.b < c_dst.b ? (c_dst.b - c_src.b) * c_src.a : (c_src.b - c_dst.b) * c_src.a;
                break;
            default:
                break;
            }
            if (lvgl_buf) {
                lvgl_sw_write_pixel(lvgl_buf, i, j, &c_temp);
            }
#if !gcFEATURE_VG_GLOBAL_ALPHA
            c_dst.a = 1.0;
            lvgl_sw_write_pixel(dst, i, j, &c_dst);
#endif
        }
    }
    return;
}

#endif

#if !gcFEATURE_VG_IM_REPEAT_REFLECT
vg_lite_error_t feature_check_grad_spread_mode(vg_lite_gradient_spreadmode_t spread_mode)
{
    if (spread_mode == VG_LITE_GRADIENT_SPREAD_REPEAT || spread_mode == VG_LITE_GRADIENT_SPREAD_REFLECT) {
        return VG_LITE_NOT_SUPPORT;
    }
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_grad_spread_mode(vg_lite_gradient_spreadmode_t spread_mode)
{
    (vg_lite_void) spread_mode;
    return VG_LITE_SUCCESS;
}
#endif

#if (CHIPID == 0x255)
vg_lite_void chip_adjust_src_premultiply_enable(vg_lite_uint32_t* src_premultiply_enable)
{
    if (src_premultiply_enable != NULL) {
        *src_premultiply_enable = 0x00000000;
    }
}
#else
vg_lite_void chip_adjust_src_premultiply_enable(vg_lite_uint32_t* src_premultiply_enable)
{
    (vg_lite_void) src_premultiply_enable;
}
#endif

#if (CHIPID == 0x355 || CHIPID == 0x255)
vg_lite_uint32_t chip_get_mirror_mode(vg_lite_orientation_t mirror_orient)
{
    return (mirror_orient == VG_LITE_ORIENTATION_TOP_BOTTOM) ? (1U << 16) : 0U;
}
#else
vg_lite_uint32_t chip_get_mirror_mode(vg_lite_orientation_t mirror_orient)
{
    return (mirror_orient == VG_LITE_ORIENTATION_BOTTOM_TOP) ? (1U << 16) : 0U;
}
#endif

#if (CHIPID == 0x355)
vg_lite_uint32_t chip_patch_close_command(vg_lite_uint8_t curr_cmd, vg_lite_uint8_t next_cmd, vg_lite_int32_t data_size,
                                          vg_lite_uint8_t* path_data, vg_lite_uint32_t* offset)
{
    vg_lite_uint32_t handled = 0;

    if (curr_cmd == VLC_OP_CLOSE && (next_cmd == VLC_OP_MOVE || next_cmd == VLC_OP_MOVE_REL)) {
        if (data_size == 1) {
            *(path_data + *offset) = curr_cmd;
            handled                = 1;
        }
        else if (data_size == 2) {
            *(vg_lite_uint16_t*)(path_data + *offset) = 0x0101;
            handled                                   = 1;
        }
        else if (data_size == 4) {
            *(vg_lite_uint32_t*)(path_data + *offset) = 0x01010101;
            handled                                   = 1;
        }

        if (handled) {
            *offset += (vg_lite_uint32_t)data_size;
        }
    }

    return handled;
}
#else
vg_lite_uint32_t chip_patch_close_command(vg_lite_uint8_t curr_cmd, vg_lite_uint8_t next_cmd, vg_lite_int32_t data_size,
                                          vg_lite_uint8_t* path_data, vg_lite_uint32_t* offset)
{
    (vg_lite_void) curr_cmd;
    (vg_lite_void) next_cmd;
    (vg_lite_void) data_size;
    (vg_lite_void) path_data;
    (vg_lite_void) offset;
    return 0;
}
#endif

#if (CHIPID == 0x255)
vg_lite_void chip_adjust_interpolation_rounding(const vg_lite_matrix_t* matrix, const vg_lite_rectangle_t* bounding_box,
                                                const vg_lite_matrix_t* inverse_matrix, const vg_lite_float_t* xs,
                                                const vg_lite_float_t* ys, vg_lite_float_t* dx, vg_lite_float_t* dy)
{
#define ERR_LIMIT 0.0000610351562f
    if (matrix == NULL || bounding_box == NULL || inverse_matrix == NULL || xs == NULL || ys == NULL || dx == NULL
        || dy == NULL) {
        return;
    }

    /* Check if matrix has rotation or perspective transformations. */
    if (matrix->m[0][1] != 0.0f || matrix->m[1][0] != 0.0f || matrix->m[2][0] != 0.0f || matrix->m[2][1] != 0.0f
        || matrix->m[2][2] != 1.0f) {
        if (xs[0] != 0.0f && -ERR_LIMIT < xs[0] && xs[0] < ERR_LIMIT) {
            *dx = 0.5f * (2 * bounding_box->x + bounding_box->width) * inverse_matrix->m[0][0];
        }
        else if (ys[0] != 0.0f && -ERR_LIMIT < ys[0] && ys[0] < ERR_LIMIT) {
            *dx = 0.5f * (2 * bounding_box->y + bounding_box->height) * inverse_matrix->m[0][1];
        }
        if (xs[1] != 0.0f && -ERR_LIMIT < xs[1] && xs[1] < ERR_LIMIT) {
            *dy = 0.5f * (2 * bounding_box->x + bounding_box->width) * inverse_matrix->m[1][0];
        }
        else if (ys[1] != 0.0f && -ERR_LIMIT < ys[1] && ys[1] < ERR_LIMIT) {
            *dy = 0.5f * (2 * bounding_box->y + bounding_box->height) * inverse_matrix->m[1][1];
        }
    }
#undef ERR_LIMIT
}
#else
vg_lite_void chip_adjust_interpolation_rounding(const vg_lite_matrix_t* matrix, const vg_lite_rectangle_t* bounding_box,
                                                const vg_lite_matrix_t* inverse_matrix, const vg_lite_float_t* xs,
                                                const vg_lite_float_t* ys, vg_lite_float_t* dx, vg_lite_float_t* dy)
{
    (vg_lite_void) matrix;
    (vg_lite_void) bounding_box;
    (vg_lite_void) inverse_matrix;
    (vg_lite_void) xs;
    (vg_lite_void) ys;
    (vg_lite_void) dx;
    (vg_lite_void) dy;
}
#endif

#if (CHIPID == 0x355)
vg_lite_void chip_setup_tessellation_buffer_layout(vg_lite_context_t* context, vg_lite_uint32_t* tessellation_size)
{
    vg_lite_uint32_t width;
    if (context == NULL || tessellation_size == NULL) {
        return;
    }

    width                        = (context->tessbuf.tess_w_h & 0xFFFF);
    context->tessbuf.tess_stride = VG_LITE_ALIGN(width * 8, 64);

    /* Each bit in the L1 cache represents 64 bytes of tessellation data. */
    context->tessbuf.L1_size = VG_LITE_ALIGN(VG_LITE_ALIGN(context->tessbuf.tessbuf_size / 64, 64) / 8, 64);
    /* Each bit in the L2 cache represents 32 bytes of L1 data. */
    context->tessbuf.L2_size = VG_LITE_ALIGN(VG_LITE_ALIGN(context->tessbuf.L1_size / 32, 64) / 8, 64);
    *tessellation_size       = context->tessbuf.L2_size;
}
#elif (CHIPID == 0x255)
vg_lite_void chip_setup_tessellation_buffer_layout(vg_lite_context_t* context, vg_lite_uint32_t* tessellation_size)
{
    vg_lite_uint32_t width;
    if (context == NULL || tessellation_size == NULL) {
        return;
    }

    width                        = (context->tessbuf.tess_w_h & 0xFFFF);
    context->tessbuf.tess_stride = VG_LITE_ALIGN(width * 8, 64);

    /* Each bit in the L1 cache represents 64 bytes of tessellation data. */
    context->tessbuf.L1_size = VG_LITE_ALIGN(VG_LITE_ALIGN(context->tessbuf.tessbuf_size / 64, 64) / 8, 64);
    *tessellation_size       = context->tessbuf.L1_size;
}
#else
vg_lite_void chip_setup_tessellation_buffer_layout(vg_lite_context_t* context, vg_lite_uint32_t* tessellation_size)
{
    (vg_lite_void) context;
    (vg_lite_void) tessellation_size;
}
#endif

#if (CHIPID == 0x355 || CHIPID == 0x255)
vg_lite_error_t chip_program_tessellation(vg_lite_context_t* context)
{
    vg_lite_error_t  error             = VG_LITE_SUCCESS;
    vg_lite_uint32_t tessellation_size = 0;

    chip_setup_tessellation_buffer_layout(context, &tessellation_size);

    context->tessbuf.L1_phyaddr = context->tessbuf.physical_addr + context->tessbuf.tessbuf_size;
    context->tessbuf.L2_phyaddr = context->tessbuf.L1_phyaddr + context->tessbuf.L1_size;
    context->tessbuf.L1_logical = context->tessbuf.logical_addr + context->tessbuf.tessbuf_size;
    context->tessbuf.L2_logical = context->tessbuf.L1_logical + context->tessbuf.L1_size;

    /* Program tessellation buffer: input for VG module. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A30, context->tessbuf.physical_addr)); /* Tessellation buffer address. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A31,
                                    context->tessbuf.L1_phyaddr)); /* L1 address of tessellation buffer. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A32,
                                    context->tessbuf.L2_phyaddr)); /* L2 address of tessellation buffer. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A33, context->tessbuf.tess_stride));

    /* Program tessellation control: for TS module. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A35, context->tessbuf.physical_addr));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A36, context->tessbuf.L1_phyaddr));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A37, context->tessbuf.L2_phyaddr));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A38, context->tessbuf.tess_stride));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A3A, context->tessbuf.tess_w_h));

#if (REVISION == 0x1217 && (CID == 0x407 || CID == 0x408))
    VG_LITE_RETURN_ERROR(push_state(context, 0x0AB1, context->tessbuf.tess_stride));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0AB2, context->tessbuf.tess_stride));
#endif

    VG_LITE_RETURN_ERROR(push_state(context, 0x0A3D, tessellation_size / 64));

    return error;
}
#else
vg_lite_error_t chip_program_tessellation(vg_lite_context_t* context)
{
    vg_lite_error_t  error             = VG_LITE_SUCCESS;
    vg_lite_uint32_t tessellation_size = context->tessbuf.tessbuf_size;

    /* Program tessellation control: for TS module. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A35, context->tessbuf.physical_addr));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0AC8, tessellation_size));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0ACB, context->tessbuf.physical_addr + tessellation_size));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0ACC, context->tessbuf.countbuf_size));

    return error;
}
#endif

#if gcFEATURE_VG_RECTANGLE_TILED_OUT
static vg_lite_error_t vg_rec_tile_set(vg_lite_char support, vg_lite_buffer_t* target, vg_lite_buffer_t* source,
                                       vg_lite_matrix_t* matrix, vg_lite_uint32_t* tile_setting,
                                       vg_lite_uint32_t* stripe_mode)
{
    if (support) {
        if ((source->tiled == VG_LITE_TILED) || (((matrix->angle - 49.0) >= 0.0f) && ((matrix->angle - 133.0) <= 0.0f))
            || (((matrix->angle - 229.0) >= 0.0f) && ((matrix->angle - 313.0) <= 0.0f))
            || (target->tiled == VG_LITE_TILED
                && (target->screen_copy == 1 || target->compress_mode != VG_LITE_DEC_DISABLE))) {
            *tile_setting = 0x40;
            *stripe_mode  = 0x20000000;
        }
    }
    else if (target->tiled == VG_LITE_TILED) {
        *tile_setting = 0x40;
        *stripe_mode  = 0x20000000;
    }
    return VG_LITE_SUCCESS;
}
#else
static vg_lite_error_t vg_rec_tile_set(vg_lite_char support, vg_lite_buffer_t* target, vg_lite_buffer_t* source,
                                       vg_lite_matrix_t* matrix, vg_lite_uint32_t* tile_setting,
                                       vg_lite_uint32_t* stripe_mode)
{
    (vg_lite_void) source;
    (vg_lite_void) matrix;
    (vg_lite_void) tile_setting;
    (vg_lite_void) stripe_mode;
    if (!support && (target->tiled == VG_LITE_TILED)) {
        return VG_LITE_NOT_SUPPORT;
    }
    return VG_LITE_SUCCESS;
}
#endif

static vg_lite_char query_rec_tile_dif_support(vg_lite_buffer_t* target, vg_lite_buffer_t* source)
{
    vg_lite_char support = 1;
#if !gcFEATURE_VG_SCREEN_COPY_FIX_DISABLE
    if ((source->compress_mode || target->compress_mode) && target->screen_copy)
        support = 0;
#endif
#if gcFEATURE_VG_TILED_LIMIT == 3
    vg_lite_uint32_t bpp = query_format_bpp(target->format);
    if (target->address % 64 != 0) {
        support = 0;
    }
    if (bpp != 24) {
        if (target->stride % 64 != 0) {
            support = 0;
        }
    }
    else {
        if (target->stride % 48 != 0) {
            support = 0;
        }
    }
#endif
    return support;
}

vg_lite_error_t chip_set_rec_tile(vg_lite_buffer_t* target, vg_lite_buffer_t* source, vg_lite_matrix_t* matrix,
                                  vg_lite_uint32_t* tile_setting, vg_lite_uint32_t* stripe_mode)
{
    vg_lite_char support;
#if !gcFEATURE_VG_PE_PREFETCH && (CHIPID != 0x555)
#if !gcFEATURE_VG_TILE_PE_LINEAR
    support = 0;
#else
    support = (vg_lite_char)((target->tiled == VG_LITE_LINEAR) && query_rec_tile_dif_support(target, source));
#endif
#else
    support = (vg_lite_char)query_rec_tile_dif_support(target, source);
#endif
    return vg_rec_tile_set(support, target, source, matrix, tile_setting, stripe_mode);
}

vg_lite_error_t vg_tes_tile_set(vg_lite_char support, vg_lite_buffer_t* target, vg_lite_uint32_t* tile_setting)
{
    if (support) {
#if gcFEATURE_VG_TESSELLATION_TILED_OUT
        *tile_setting = (target->tiled != VG_LITE_LINEAR) ? 0x40 : 0;
#endif
    }
    else {
        if (target->tiled == VG_LITE_TILED) {
#if gcFEATURE_VG_TESSELLATION_TILED_OUT
            *tile_setting = 0x40;
#else
            return VG_LITE_NOT_SUPPORT;
#endif
        }
    }
    return VG_LITE_SUCCESS;
}

static vg_lite_char query_tes_tile_dif_support(vg_lite_buffer_t* target)
{
    vg_lite_char support = 1;
#if gcFEATURE_VG_TILED_LIMIT == 3
    if (target->address % 64 != 0) {
        support = 0;
    }
    if (query_format_bpp(target->format) != 24) {
        if (target->stride % 64 != 0) {
            support = 0;
        }
    }
    else {
        if (target->stride % 48 != 0) {
            support = 0;
        }
    }
#endif
    return support;
}

vg_lite_error_t chip_set_tes_tile(vg_lite_buffer_t* target, vg_lite_uint32_t* tile_setting)
{
    vg_lite_char support;
#if !gcFEATURE_VG_PE_PREFETCH && (CHIPID != 0x555)
#if !gcFEATURE_VG_TILE_PE_LINEAR
    support = 0;
#else
    support = (vg_lite_char)((target->tiled == VG_LITE_LINEAR) && query_tes_tile_dif_support(target));
#endif
#else
    support = (vg_lite_char)query_tes_tile_dif_support(target);
#endif

    return vg_tes_tile_set(support, target, tile_setting);
}

vg_lite_void set_interpolation_update_csteps(vg_lite_float_t c_step[3], vg_lite_float_t offset0, vg_lite_float_t offset1)
{
    c_step[0] = c_step[0] + offset0;
    c_step[1] = c_step[1] + offset1;
}

#if (CHIPID == 0x255)
vg_lite_int32_t chip_process_blit_boundary_point(vg_lite_uint32_t rect_x, vg_lite_uint32_t rect_y,
                                                 vg_lite_uint32_t rect_w)
{
    vg_lite_int32_t ret = rect_w;
#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW && gcFEATURE_VG_BOUNDARY_FILTER_BYPASS && gcFEATURE_VG_16PIXELS_ALIGNED
    if (tem_rect_w && rect_x == 0 && rect_y == 0) {
        ret = (rect_w + 15) & ~15;
    }
#endif
    return ret;
}
#else
vg_lite_int32_t chip_process_blit_boundary_point(vg_lite_uint32_t rect_x, vg_lite_uint32_t rect_y,
                                                 vg_lite_uint32_t rect_w)
{
    return rect_w;
}
#endif

#if (CHIPID == 0x255)
vg_lite_error_t chip_calculate_blit_image_steps(vg_lite_int32_t width, vg_lite_int32_t height, vg_lite_filter_t filter,
                                                vg_lite_matrix_t* matrix, vg_lite_matrix_t* inverse_matrix,
                                                vg_lite_float_t x_step[3], vg_lite_float_t y_step[3],
                                                vg_lite_float_t c_step[3], vg_lite_uint8_t enable_sw_pre_opt)
{
    vg_lite_float_t* steps[3];
    vg_lite_error_t  error = VG_LITE_SUCCESS;

    steps[0] = x_step;
    steps[1] = y_step;
    steps[2] = c_step;

    VG_LITE_RETURN_ERROR(set_interpolation_steps(width, height, matrix, 0, steps));
    set_interpolation_update_csteps(c_step, offsetTable[0], offsetTable[0]);

    return error;
}
#else

vg_lite_error_t chip_calculate_blit_image_steps(vg_lite_int32_t width, vg_lite_int32_t height, vg_lite_filter_t filter,
                                                vg_lite_matrix_t* matrix, vg_lite_matrix_t* inverse_matrix,
                                                vg_lite_float_t x_step[3], vg_lite_float_t y_step[3],
                                                vg_lite_float_t c_step[3], vg_lite_uint8_t enable_sw_pre_opt)
{
    /* Compute step values. */
    calculate_step_value(filter, inverse_matrix, width, height, x_step, y_step, c_step);

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW && gcFEATURE_VG_BOUNDARY_FILTER_BYPASS
    if (enable_sw_pre_opt) {
        if (matrix->scaleX > 0.5 || matrix->scaleY > 0.5) {
            x_step[0] = inverse_matrix->m[0][0] / width;
            x_step[1] = inverse_matrix->m[1][0] / height;
            x_step[2] = inverse_matrix->m[2][0];
            y_step[0] = inverse_matrix->m[0][1] / width;
            y_step[1] = inverse_matrix->m[1][1] / height;
            y_step[2] = inverse_matrix->m[2][1];
            if (filter == VG_LITE_FILTER_POINT) {
                /* Compute interpolation steps. */
                c_step[0] =
                    (0.5f * (inverse_matrix->m[0][0] + inverse_matrix->m[0][1]) + inverse_matrix->m[0][2]) / width;
                c_step[1] =
                    (0.5f * (inverse_matrix->m[1][0] + inverse_matrix->m[1][1]) + inverse_matrix->m[1][2]) / height;
                c_step[2] = (0.5f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[2][2]);
            }
            else {
                /* Shift the linear sampling points to center of pixels to avoid pixel offset issue */
                c_step[0] = inverse_matrix->m[0][2] / width;
                c_step[1] = inverse_matrix->m[1][2] / height;
                c_step[2] = inverse_matrix->m[2][2];
            }
        }
    }
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    /* Update C offset */
    if (enable_sw_pre_opt && filter == VG_LITE_FILTER_POINT) {
        vg_lite_uint8_t  indexC0 = 0;
        vg_lite_uint8_t  indexC1 = 0;
        vg_lite_uint32_t temp0   = (vg_lite_uint32_t)(matrix->angle / 45);
        vg_lite_uint32_t temp1   = (vg_lite_uint32_t)(matrix->scaleX * 100);
        vg_lite_uint32_t temp2   = (vg_lite_uint32_t)(matrix->scaleY * 100);
        indexC0                  = GetIndex(temp0, temp1);
        indexC1                  = GetIndex(temp0, temp2);
        set_interpolation_update_csteps(c_step, offsetTable[indexC0], offsetTable[indexC1]);
    }
    else {
        set_interpolation_update_csteps(c_step, offsetTable[0], offsetTable[0]);
    }
#else
    set_interpolation_update_csteps(c_step, offsetTable[0], offsetTable[0]);
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

    return VG_LITE_SUCCESS;
}
#endif

#if (CHIPID == 0x355 || CHIPID == 0x255)
vg_lite_void chip_stroke_cpath_process_last_close_opcode(vg_lite_char last_opcode, vg_lite_char_ptr* cpath,
                                                         vg_lite_float_ptr* pfloat, vg_lite_float_t* real_size,
                                                         vg_lite_uint32_t delta)
{
    vg_lite_float_ptr ifloat = *pfloat;
    vg_lite_char_ptr  ipath  = NULL;

    *real_size += (vg_lite_float_t)delta;

    if (last_opcode == VLC_OP_CLOSE) {
        ipath    = (vg_lite_char_ptr)(ifloat - 1) + 1;
        *ipath++ = VLC_OP_MOVE;
        ipath    = (vg_lite_char_ptr)ifloat;
        *real_size -= 4;
    }
    else {
        ipath  = (vg_lite_char_ptr)ifloat;
        *ipath = VLC_OP_MOVE;
        ifloat++;
    }

    *cpath  = ipath;
    *pfloat = ifloat;
}
#else
vg_lite_void chip_stroke_cpath_process_last_close_opcode(vg_lite_char last_opcode, vg_lite_char_ptr* cpath,
                                                         vg_lite_float_ptr* pfloat, vg_lite_float_t* real_size,
                                                         vg_lite_uint32_t delta)
{
    vg_lite_float_ptr ifloat = *pfloat;
    vg_lite_char_ptr  ipath  = (vg_lite_char_ptr)ifloat;

    *ipath = VLC_OP_MOVE;
    ifloat++;
    *real_size += (vg_lite_float_t)delta;

    *cpath  = ipath;
    *pfloat = ifloat;
}
#endif

#if (CHIPID == 0x355 || CHIPID == 0x255)
vg_lite_void chip_stroke_path_update_last_opcode(vg_lite_char* last_opcode, vg_lite_char cpath)
{
    *last_opcode = cpath;
}
#else
vg_lite_void chip_stroke_path_update_last_opcode(vg_lite_char* last_opcode, vg_lite_char cpath)
{
    (vg_lite_void) last_opcode;
    (vg_lite_void) cpath;
}
#endif

#if (CHIPID == 0x355)
vg_lite_uint8_t chip_get_cpath_append_close_flag(vg_lite_uint32_t current, vg_lite_uint32_t next)
{
    return (current == VLC_OP_CLOSE && (next == VLC_OP_MOVE || next == VLC_OP_MOVE_REL)) ? VGL_TRUE : VGL_FALSE;
}
#else
vg_lite_uint8_t chip_get_cpath_append_close_flag(vg_lite_uint32_t current, vg_lite_uint32_t next)
{
    return VGL_FALSE;
}
#endif

#if (CHIPID == 0x355)
vg_lite_void chip_cpath_append_close_opcode(vg_lite_uint8_t flag, vg_lite_int32_t data_size, vg_lite_char_ptr cpath)
{
    if (flag) {
        if (data_size == 1)
            *cpath = VLC_OP_CLOSE;
        else if (data_size == 2)
            *(uint16_t*)cpath = 0x0101;
        else if (data_size == 4)
            *(vg_lite_uint32_t*)cpath = 0x01010101;
    }
    else {
        *cpath = VLC_OP_CLOSE;
    }
}
#else
vg_lite_void chip_cpath_append_close_opcode(vg_lite_uint8_t flag, vg_lite_int32_t data_size, vg_lite_char_ptr cpath)
{
    (vg_lite_void) flag;
    (vg_lite_void) data_size;
    *cpath = VLC_OP_CLOSE;
}
#endif

#if gcFEATURE_COMBO_VG_MESH_RENDERING_WITH_BLIT
#if CHIPID == 0x865
vg_lite_error_t chip_set_mesh_copy_target_addr(vg_lite_context_t* context, vg_lite_uint32_t address)
{
    return push_state(context, 0x211E, address);
}
#elif CHIPID == 0x265
vg_lite_error_t chip_set_mesh_copy_target_addr(vg_lite_context_t* context, vg_lite_uint32_t address)
{
    return push_state(context, 0x169E, address);
}
#else
vg_lite_error_t chip_set_mesh_copy_target_addr(vg_lite_context_t* context, vg_lite_uint32_t address)
{
    return push_state(context, 0x161E, address);
}
#endif
#else
vg_lite_error_t chip_set_mesh_copy_target_addr(vg_lite_context_t* context, vg_lite_uint32_t address)
{
    (vg_lite_void) context;
    (vg_lite_void) address;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_SIMPLE_BLT
#if gcFEATURE_VG_BLT_512BL || gcFEATURE_VG_BLT_DECNANO
/* gcregBltCopyConfig (logical address 0x61C).
 * Burst [18:16]/[22:20]: 64=0, 8=1, 16=2, 32=3, 128=4, 256=5, 512=6.
 * DEC format [7:0]: A8R8G8B8=0, X8R8G8B8=1, R8G8B8=2, R5G6B5=3, A1R5G5B5=4, L8=5.
 * Compression [11:8]: disable=0, vcompression=1, DEC nano mode0..3 = 2..5.
 * Copy mode [12]: 0 normal, 1 compressed source / decompressed dest.
 * Tile mode [28]: 0 is tile 4x4. Only tile 4x4 is supported.
 */
#if gcFEATURE_VG_BLT_DECNANO
/* Each register value is a packing class. Channel order inside the class is not encoded. */
static vg_lite_uint32_t blt_dec_format(vg_lite_buffer_format_t format)
{
    switch (format) {
    /* A8R8G8B8: 32-bit 8888 with alpha. */
    case VG_LITE_RGBA8888:
    case VG_LITE_BGRA8888:
    case VG_LITE_ABGR8888:
    case VG_LITE_ARGB8888:
    case OPENVG_sRGBA_8888:
    case OPENVG_sRGBA_8888_PRE:
    case OPENVG_lRGBA_8888:
    case OPENVG_lRGBA_8888_PRE:
    case OPENVG_sARGB_8888:
    case OPENVG_sARGB_8888_PRE:
    case OPENVG_lARGB_8888:
    case OPENVG_lARGB_8888_PRE:
    case OPENVG_sBGRA_8888:
    case OPENVG_sBGRA_8888_PRE:
    case OPENVG_lBGRA_8888:
    case OPENVG_lBGRA_8888_PRE:
    case OPENVG_sABGR_8888:
    case OPENVG_sABGR_8888_PRE:
    case OPENVG_lABGR_8888:
    case OPENVG_lABGR_8888_PRE:
        return 0x00u;

    /* X8R8G8B8: 32-bit 8888 without alpha. */
    case VG_LITE_RGBX8888:
    case VG_LITE_BGRX8888:
    case VG_LITE_XBGR8888:
    case VG_LITE_XRGB8888:
    case OPENVG_sRGBX_8888:
    case OPENVG_sRGBX_8888_PRE:
    case OPENVG_lRGBX_8888:
    case OPENVG_lRGBX_8888_PRE:
    case OPENVG_sXRGB_8888:
    case OPENVG_lXRGB_8888:
    case OPENVG_sBGRX_8888:
    case OPENVG_lBGRX_8888:
    case OPENVG_sXBGR_8888:
    case OPENVG_lXBGR_8888:
        return 0x01u;

    /* R8G8B8: 24-bit. */
    case VG_LITE_RGB888:
    case VG_LITE_BGR888:
        return 0x02u;

    /* R5G6B5. */
    case VG_LITE_RGB565:
    case VG_LITE_BGR565:
    case OPENVG_sRGB_565:
    case OPENVG_sRGB_565_PRE:
    case OPENVG_lRGB_565:
    case OPENVG_lRGB_565_PRE:
    case OPENVG_sBGR_565:
        return 0x03u;

    /* A1R5G5B5: 16-bit with a 1-bit alpha. */
    case VG_LITE_BGRA5551:
    case VG_LITE_RGBA5551:
    case VG_LITE_ABGR1555:
    case VG_LITE_ARGB1555:
    case OPENVG_sRGBA_5551:
    case OPENVG_sRGBA_5551_PRE:
    case OPENVG_lRGBA_5551:
    case OPENVG_lRGBA_5551_PRE:
    case OPENVG_sARGB_1555:
    case OPENVG_sBGRA_5551:
    case OPENVG_sABGR_1555:
        return 0x04u;

    /* L8. */
    case VG_LITE_L8:
    case OPENVG_sL_8:
    case OPENVG_lL_8:
        return 0x05u;

    default:
        return VG_LITE_HW_FORMAT_TARGET_INVALID;
    }
}
#endif

static vg_lite_uint32_t chip_blt_copy_config(vg_lite_context_t* context, vg_lite_buffer_t* target,
                                             vg_lite_bool_t enable_dec)
{
    vg_lite_uint32_t config = 0;

#if gcFEATURE_VG_BLT_512BL
    config |= ((vg_lite_uint32_t)(context->blt_read_burst & 0x7u) << 16)
              | ((vg_lite_uint32_t)(context->blt_write_burst & 0x7u) << 20);
#else
    (vg_lite_void) context;
#endif

#if gcFEATURE_VG_BLT_DECNANO
    {
        vg_lite_compress_mode_t dec_mode = target->mesh_compress_mode;

        if (target->mesh_buffer != NULL && target->mesh_compress_mode != VG_LITE_DEC_DISABLE)
            dec_mode = target->mesh_compress_mode;
        if (enable_dec && dec_mode != VG_LITE_DEC_DISABLE) {
            vg_lite_uint32_t dec_format = blt_dec_format(target->format);

            if (dec_format != VG_LITE_HW_FORMAT_TARGET_INVALID)
                config |= dec_format & 0xFFu;
            config |= target->mesh_compress_mode << 8;
            config |= 1u << 12;
            /* Tile mode stays 0: tile 4x4 is the only supported layout. */
        }
    }
#else
    (vg_lite_void) enable_dec;
    (vg_lite_void) target;
#endif

    return config;
}
#endif

vg_lite_error_t chip_target_mesh_copy(vg_lite_context_t* context, vg_lite_buffer_t* target, vg_lite_float_t ratio)
{
    vg_lite_error_t error;
    vg_lite_float_t copy_ratio = ratio;
#if gcFEATURE_VG_BLT_DECNANO
    /* Mesh is marked compressed but allocated at full size for hardware decode.
     * A mesh allocated at the compressed size keeps the ratio copy. */
    vg_lite_bool_t dec_copy = VGL_FALSE;

    if (target->mesh_buffer != NULL
        && target->mesh_compress_mode != VG_LITE_DEC_DISABLE
        && !target->allocated_compressed) {
        if (blt_dec_format(target->format) == VG_LITE_HW_FORMAT_TARGET_INVALID)
            return VG_LITE_NOT_SUPPORT;
        dec_copy   = VGL_TRUE;
        /* Dest size and stride stay decompressed. ratio remains the pre-decode ratio. */
        copy_ratio = 1.0f;
    }
#endif

#if CHIPID == 0x865
    vg_lite_uint32_t mesh_control, n;

    /* context->mesh_height is already rounded up to a multiple of 16. */
    n            = context->mesh_height / 16 - 1;
    mesh_control = (context->mesh_count << 24) | (n << 15) | (context->mesh_mode << 1);

    VG_LITE_RETURN_ERROR(push_state(context, 0x2006, mesh_control));
    VG_LITE_RETURN_ERROR(push_state(context, 0x2007, GET_BUFFER_WIDTH(target) | (GET_BUFFER_HEIGHT(target) << 16)));

    /* Wait for the VG pipe to hand this mesh over. */
    VG_LITE_RETURN_ERROR(push_mesh_stall(context, 0x1E1D));

#if gcFEATURE_VG_BLT_512BL || gcFEATURE_VG_BLT_DECNANO
    /* gcregBltCopyConfig (0x61C + BLT base) before copy addresses. State address 0x211C. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x211C, chip_blt_copy_config(context, target,
#if gcFEATURE_VG_BLT_DECNANO
        dec_copy
#else
        VGL_FALSE
#endif
        )));
#endif

    /* gcregBltFeCopyStrideForSrc is the mesh stride. gcregBltFeCopyStride is the dest stride:
     * decompressed when BLT DEC is on, compressed when it is off. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x014E, target->mesh_buffer->stride));
    VG_LITE_RETURN_ERROR(push_state(context, 0x014D, (vg_lite_uint32_t)(target->stride * copy_ratio)));
#if gcFEATURE_VG_BLT_DECNANO
    /* gcregBltFeCompressedCopyStride, logical 0x14F. Pre-decode stride. */
    if (dec_copy)
        VG_LITE_RETURN_ERROR(push_state(context, 0x014F, (vg_lite_uint32_t)(target->stride * ratio)));
#endif

    /* gcregBltCopySrcAddress / CopyDestAddress / CopySize / BltExecute */
    VG_LITE_RETURN_ERROR(push_state(context, 0x211D, target->mesh_buffer->address));
    VG_LITE_RETURN_ERROR(push_state(context, 0x211E, target->address));
    VG_LITE_RETURN_ERROR(push_state(context, 0x211F, (vg_lite_uint32_t)(target->height * target->stride * copy_ratio)));
#if gcFEATURE_VG_BLT_DECNANO
    /* gcregBltCompressedCopySize, logical 0x66A. State 0x216A. Pre-decode size. */
    if (dec_copy)
        VG_LITE_RETURN_ERROR(push_state(context, 0x216A,
                                        (vg_lite_uint32_t)(target->height * target->stride * ratio)));
#endif
    VG_LITE_RETURN_ERROR(push_state(context, 0x2100, 0x3));
    if (target->mesh_buffer->yuv.alpha_planar && target->yuv.alpha_planar) {
        /* gcregBltCopySrcAlphaAddress / CopyDestAlphaAddress, missing from the spec. */
#if gcFEATURE_VG_BLT_DECNANO
        /* Alpha plane is copied raw; do not run the color decoder on it. */
        if (dec_copy)
            VG_LITE_RETURN_ERROR(push_state(context, 0x211C, chip_blt_copy_config(context, target, VGL_FALSE)));
#endif
        VG_LITE_RETURN_ERROR(push_state(context, 0x014A, target->mesh_buffer->yuv.alpha_planar));
        VG_LITE_RETURN_ERROR(push_state(context, 0x014B, target->yuv.alpha_planar));
        VG_LITE_RETURN_ERROR(push_state(context, 0x211F, (vg_lite_uint32_t)(target->height * target->stride * copy_ratio)));
        VG_LITE_RETURN_ERROR(push_state(context, 0x2100, 0x3));
    }

    /* AQPipeBltSemaphore: run the copy, wait for it, then release the VG pipe. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x2003, 0x00001F1E));
    VG_LITE_RETURN_ERROR(push_mesh_stall(context, 0x1F1E));
    VG_LITE_RETURN_ERROR(push_state(context, 0x2003, 0x00001D1E));
#elif CHIPID == 0x265
#if gcFEATURE_VG_BLT_512BL || gcFEATURE_VG_BLT_DECNANO
    /* gcregBltCopyConfig state address 0x169C (BLT base 0x1080 + 0x61C). */
    VG_LITE_RETURN_ERROR(push_state(context, 0x169C, chip_blt_copy_config(context, target,
#if gcFEATURE_VG_BLT_DECNANO
        dec_copy
#else
        VGL_FALSE
#endif
        )));
#endif
    /* Dest stride: decompressed when BLT DEC is on, compressed when it is off. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x014D, (vg_lite_uint32_t)(target->stride * copy_ratio)));
#if gcFEATURE_VG_BLT_DECNANO
    /* gcregBltFeCompressedCopyStride, logical 0x14F. Pre-decode stride. */
    if (dec_copy)
        VG_LITE_RETURN_ERROR(push_state(context, 0x014F, (vg_lite_uint32_t)(target->stride * ratio)));
#endif
    VG_LITE_RETURN_ERROR(push_state(context, 0x169D, target->mesh_buffer->address));
    VG_LITE_RETURN_ERROR(push_state(context, 0x169E, target->address));
    VG_LITE_RETURN_ERROR(push_state(context, 0x169F, (vg_lite_uint32_t)(target->height * target->stride * copy_ratio)));
#if gcFEATURE_VG_BLT_DECNANO
    /* gcregBltCompressedCopySize, logical 0x66A. State 0x16EA (BLT base 0x1080). */
    if (dec_copy)
        VG_LITE_RETURN_ERROR(push_state(context, 0x16EA,
                                        (vg_lite_uint32_t)(target->height * target->stride * ratio)));
#endif
    VG_LITE_RETURN_ERROR(push_state(context, 0x1680, 0x3));
    if (target->mesh_buffer->yuv.alpha_planar && target->yuv.alpha_planar) {
#if gcFEATURE_VG_BLT_DECNANO
        if (dec_copy)
            VG_LITE_RETURN_ERROR(push_state(context, 0x169C, chip_blt_copy_config(context, target, VGL_FALSE)));
#endif
        VG_LITE_RETURN_ERROR(push_state(context, 0x114A, target->mesh_buffer->yuv.alpha_planar));
        VG_LITE_RETURN_ERROR(push_state(context, 0x114B, target->yuv.alpha_planar));
        VG_LITE_RETURN_ERROR(push_state(context, 0x169F, (vg_lite_uint32_t)(target->height * target->stride * copy_ratio)));
        VG_LITE_RETURN_ERROR(push_state(context, 0x1680, 0x3));
    }
    VG_LITE_RETURN_ERROR(push_mesh_stall(context, (0x1F | (1 << 8))));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A1B, 0x00011001));
#else
#if gcFEATURE_VG_BLT_512BL || gcFEATURE_VG_BLT_DECNANO
    /* gcregBltCopyConfig state address 0x161C (BLT base 0x1000 + 0x61C). */
    VG_LITE_RETURN_ERROR(push_state(context, 0x161C, chip_blt_copy_config(context, target,
#if gcFEATURE_VG_BLT_DECNANO
        dec_copy
#else
        VGL_FALSE
#endif
        )));
#endif
    /* Dest stride: decompressed when BLT DEC is on, compressed when it is off. */
    VG_LITE_RETURN_ERROR(push_state(context, 0x114D, (vg_lite_uint32_t)(target->stride * copy_ratio)));
#if gcFEATURE_VG_BLT_DECNANO
    /* gcregBltFeCompressedCopyStride, logical 0x14F. State 0x114F. Pre-decode stride. */
    if (dec_copy)
        VG_LITE_RETURN_ERROR(push_state(context, 0x114F, (vg_lite_uint32_t)(target->stride * ratio)));
#endif
    VG_LITE_RETURN_ERROR(push_state(context, 0x161D, target->mesh_buffer->address));
    VG_LITE_RETURN_ERROR(push_state(context, 0x161E, target->address));
    VG_LITE_RETURN_ERROR(push_state(context, 0x161F, (vg_lite_uint32_t)(target->height * target->stride * copy_ratio)));
#if gcFEATURE_VG_BLT_DECNANO
    /* gcregBltCompressedCopySize, logical 0x66A. State 0x166A (BLT base 0x1000). */
    if (dec_copy)
        VG_LITE_RETURN_ERROR(push_state(context, 0x166A,
                                        (vg_lite_uint32_t)(target->height * target->stride * ratio)));
#endif
    VG_LITE_RETURN_ERROR(push_state(context, 0x1600, 0x3));
    if (target->mesh_buffer->yuv.alpha_planar && target->yuv.alpha_planar) {
#if gcFEATURE_VG_BLT_DECNANO
        if (dec_copy)
            VG_LITE_RETURN_ERROR(push_state(context, 0x161C, chip_blt_copy_config(context, target, VGL_FALSE)));
#endif
        VG_LITE_RETURN_ERROR(push_state(context, 0x114A, target->mesh_buffer->yuv.alpha_planar));
        VG_LITE_RETURN_ERROR(push_state(context, 0x114B, target->yuv.alpha_planar));
        VG_LITE_RETURN_ERROR(push_state(context, 0x161F, (vg_lite_uint32_t)(target->height * target->stride * copy_ratio)));
        VG_LITE_RETURN_ERROR(push_state(context, 0x1600, 0x3));
    }
    VG_LITE_RETURN_ERROR(push_mesh_stall(context, (0x1F | (1 << 8))));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A1B, 0x00011001));
#endif
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t chip_target_mesh_copy(vg_lite_context_t* context, vg_lite_buffer_t* target, vg_lite_float_t ratio)
{
    (vg_lite_void) context;
    (vg_lite_void) target;
    (vg_lite_void) ratio;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_COMBO_VG_SUPPORT_DEC_COMPRESS
#if gcFEATURE_VG_DEC_COMPRESS_2_2
static vg_lite_error_t check_compress_by_dec_version(vg_lite_buffer_format_t format,
                                                     vg_lite_compress_mode_t compress_mode)
{
    switch (compress_mode) {
    case VG_LITE_DEC_NON_SAMPLE:
        if (format != VG_LITE_BGRA8888 && format != VG_LITE_BGRX8888 && format != VG_LITE_BGR888
            && format != VG_LITE_YUY2 && format != VG_LITE_UYVY) {
            printf("Invalid compression format!\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
        break;

    case VG_LITE_DEC_HSAMPLE:
    case VG_LITE_DEC_HIGH_QUALITY:
        if (format != VG_LITE_BGRA8888 && format != VG_LITE_BGRX8888 && format != VG_LITE_BGR888) {
            printf("Invalid compression format!\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
        break;

    case VG_LITE_DEC_HV_SAMPLE:
        if (format != VG_LITE_BGRA8888) {
            printf("Invalid compression format!\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
        break;

    default:
        break;
    }

    return VG_LITE_SUCCESS;
}
#elif gcFEATURE_VG_DEC_COMPRESS_2_0 || gcFEATURE_VG_DEC_COMPRESS_2_1
static vg_lite_error_t check_compress_by_dec_version(vg_lite_buffer_format_t format,
                                                     vg_lite_compress_mode_t compress_mode)
{
    (vg_lite_void) compress_mode;
    if (format != VG_LITE_BGRA8888 && format != VG_LITE_BGRX8888 && format != VG_LITE_BGR888) {
        printf("Invalid compression format!\n");
        return VG_LITE_INVALID_ARGUMENT;
    }

    return VG_LITE_SUCCESS;
}
#elif gcFEATURE_VG_DEC_COMPRESS_3_0
static vg_lite_error_t check_compress_by_dec_version(vg_lite_buffer_format_t format,
                                                     vg_lite_compress_mode_t compress_mode)
{
    (vg_lite_void) compress_mode;
    switch (compress_mode) {
    case VG_LITE_DEC_NON_SAMPLE:
        if (format != VG_LITE_BGRA8888 && format != VG_LITE_BGRX8888 && format != VG_LITE_BGR888
            && format != VG_LITE_BGR565 && format != VG_LITE_BGRA5658 && format != VG_LITE_L8) {
            printf("Invalid compression format!\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
        break;
    default:
        return VG_LITE_INVALID_ARGUMENT;
    }
    return VG_LITE_SUCCESS;
}
#else
static vg_lite_error_t check_compress_by_dec_version(vg_lite_buffer_format_t format,
                                                     vg_lite_compress_mode_t compress_mode)
{
    (vg_lite_void) compress_mode;
    if (format != VG_LITE_BGRX8888 && format != VG_LITE_RGBX8888 && format != VG_LITE_BGRA8888
        && format != VG_LITE_RGBA8888 && format != VG_LITE_RGB888 && format != VG_LITE_BGR888) {
        printf("Invalid compression format!\n");
        return VG_LITE_INVALID_ARGUMENT;
    }

    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_DEC_COMPRESS_2_2
static vg_lite_float_t calc_compress_ratio_by_dec_version(vg_lite_buffer_format_t format,
                                                          vg_lite_compress_mode_t compress_mode)
{
    vg_lite_float_t ratio = -1.0f;
    switch (compress_mode) {
    case VG_LITE_DEC_NON_SAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
            ratio = 0.5f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.375f;
            break;
        case VG_LITE_BGR888:
        case VG_LITE_YUY2:
        case VG_LITE_UYVY:
            ratio = 0.5f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HSAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
            ratio = 0.375f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.25f;
            break;
        case VG_LITE_BGR888:
            ratio = 0.334f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HV_SAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
            ratio = 0.25f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HIGH_QUALITY:
        switch (format) {
        case VG_LITE_BGRA8888:
            ratio = 0.625f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.5f;
            break;
        case VG_LITE_BGR888:
            ratio = 0.667f;
            break;
        default:
            return ratio;
        }
        break;

    default:
        return ratio;
    }

    return ratio;
}
#elif gcFEATURE_VG_DEC_COMPRESS_2_1
static vg_lite_float_t calc_compress_ratio_by_dec_version(vg_lite_buffer_format_t format,
                                                          vg_lite_compress_mode_t compress_mode)
{
    vg_lite_float_t ratio = -1.0f;
    switch (compress_mode) {
    case VG_LITE_DEC_NON_SAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
        case VG_LITE_BGR888:
            ratio = 0.5f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.385f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HSAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
            ratio = 0.385f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.25f;
            break;
        case VG_LITE_BGR888:
            ratio = 0.334f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HV_SAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
        case VG_LITE_BGRX8888:
            ratio = 0.25f;
            break;
        case VG_LITE_BGR888:
            ratio = 0.334f;
            break;
        default:
            return ratio;
        }
        break;

    default:
        return ratio;
    }

    return ratio;
}
#elif gcFEATURE_VG_DEC_COMPRESS_2_0
static vg_lite_float_t calc_compress_ratio_by_dec_version(vg_lite_buffer_format_t format,
                                                          vg_lite_compress_mode_t compress_mode)
{
    vg_lite_float_t ratio = -1.0f;
    switch (compress_mode) {
    case VG_LITE_DEC_NON_SAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
        case VG_LITE_BGR888:
            ratio = 0.5f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.385f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HSAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
            ratio = 0.385f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.25f;
            break;
        case VG_LITE_BGR888:
            ratio = 0.334f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HV_SAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
            ratio = 0.385f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.25f;
            break;
        case VG_LITE_BGR888:
            ratio = 0.334f;
            break;
        default:
            return ratio;
        }
        break;

    default:
        return ratio;
    }

    return ratio;
}
#elif gcFEATURE_VG_DEC_COMPRESS_3_0
static vg_lite_float_t calc_compress_ratio_by_dec_version(vg_lite_buffer_format_t format,
                                                          vg_lite_compress_mode_t compress_mode)
{
    vg_lite_float_t ratio = -1.0f;
    switch (compress_mode) {
    case VG_LITE_DEC_NON_SAMPLE:
        switch (format) {
        case VG_LITE_BGRA8888:
            ratio = 0.5f;
            break;
        case VG_LITE_BGRX8888:
            ratio = 0.375f;
            break;
        case VG_LITE_BGR888:
            ratio = 0.5f;
            break;
        case VG_LITE_BGR565:
            ratio = 0.75f;
            break;
        case VG_LITE_BGRA5658:
            ratio = 0.667f;
            break;
        case VG_LITE_L8:
            ratio = 0.5f;
            break;
        default:
            return ratio;
        }
        break;
    default:
        return ratio;
    }
    return ratio;
}
#else
static vg_lite_float_t calc_compress_ratio_by_dec_version(vg_lite_buffer_format_t format,
                                                          vg_lite_compress_mode_t compress_mode)
{
    vg_lite_float_t ratio = -1.0f;
    switch (compress_mode) {
    case VG_LITE_DEC_NON_SAMPLE:
        switch (format) {
        case VG_LITE_ABGR8888:
        case VG_LITE_ARGB8888:
        case VG_LITE_BGRA8888:
        case VG_LITE_RGBA8888:
            ratio = 0.625f;
            break;
        case VG_LITE_XBGR8888:
        case VG_LITE_XRGB8888:
        case VG_LITE_BGRX8888:
        case VG_LITE_RGBX8888:
            ratio = 0.5f;
            break;
        case VG_LITE_RGB888:
        case VG_LITE_BGR888:
            ratio = 0.667f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HSAMPLE:
        switch (format) {
        case VG_LITE_ABGR8888:
        case VG_LITE_ARGB8888:
        case VG_LITE_BGRA8888:
        case VG_LITE_RGBA8888:
        case VG_LITE_RGB888:
        case VG_LITE_BGR888:
            ratio = 0.5f;
            break;
        case VG_LITE_XBGR8888:
        case VG_LITE_XRGB8888:
        case VG_LITE_BGRX8888:
        case VG_LITE_RGBX8888:
            ratio = 0.375f;
            break;
        default:
            return ratio;
        }
        break;

    case VG_LITE_DEC_HV_SAMPLE:
        switch (format) {
        case VG_LITE_ABGR8888:
        case VG_LITE_ARGB8888:
        case VG_LITE_BGRA8888:
        case VG_LITE_RGBA8888:
            ratio = 0.375f;
            break;
        case VG_LITE_XBGR8888:
        case VG_LITE_XRGB8888:
        case VG_LITE_BGRX8888:
        case VG_LITE_RGBX8888:
            ratio = 0.25f;
            break;
        default:
            return ratio;
        }
        break;
    default:
        return ratio;
    }

    return ratio;
}
#endif

#if gcFEATURE_VG_DEC_COMPRESS_2_2
static vg_lite_error_t check_compress_stride_align_by_dec_version(vg_lite_buffer_format_t format,
                                                                  vg_lite_uint32_t        stride_mul_height)
{
    if ((format == VG_LITE_YUY2 || format == VG_LITE_UYVY) && (stride_mul_height % 32 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if ((format == VG_LITE_BGRA8888 || format == VG_LITE_BGRX8888) && (stride_mul_height % 64 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if (format == VG_LITE_BGR888 && (stride_mul_height % 48 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    return VG_LITE_SUCCESS;
}
#elif gcFEATURE_VG_DEC_COMPRESS_2_0 || gcFEATURE_VG_DEC_COMPRESS_2_1
static vg_lite_error_t check_compress_stride_align_by_dec_version(vg_lite_buffer_format_t format,
                                                                  vg_lite_uint32_t        stride_mul_height)
{
    if ((format == VG_LITE_BGRA8888 || format == VG_LITE_BGRX8888) && (stride_mul_height % 64 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if (format == VG_LITE_BGR888 && (stride_mul_height % 48 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    return VG_LITE_SUCCESS;
}
#elif gcFEATURE_VG_DEC_COMPRESS_3_0
static vg_lite_error_t check_compress_stride_align_by_dec_version(vg_lite_buffer_format_t format,
                                                                  vg_lite_uint32_t        stride_mul_height)
{
    if ((format == VG_LITE_BGRA8888 || format == VG_LITE_BGRX8888) && (stride_mul_height % 64 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if ((format == VG_LITE_BGR888 || format == VG_LITE_BGRA5658) && (stride_mul_height % 48 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if (format == VG_LITE_BGR565 && (stride_mul_height % 32 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if (format == VG_LITE_L8 && (stride_mul_height % 16 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    return VG_LITE_SUCCESS;
}
#else
static vg_lite_error_t check_compress_stride_align_by_dec_version(vg_lite_buffer_format_t format,
                                                                  vg_lite_uint32_t        stride_mul_height)
{
    if ((format == VG_LITE_BGRX8888 || format == VG_LITE_RGBX8888 || format == VG_LITE_BGRA8888
         || format == VG_LITE_RGBA8888)
        && (stride_mul_height % 64 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if ((format == VG_LITE_RGB888 || format == VG_LITE_BGR888) && (stride_mul_height % 48 != 0)) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    return VG_LITE_SUCCESS;
}
#endif
#endif

#if gcFEATURE_COMBO_VG_SUPPORT_DEC_COMPRESS
vg_lite_error_t feature_check_compress(vg_lite_buffer_format_t format, vg_lite_compress_mode_t compress_mode,
                                       vg_lite_buffer_layout_t tiled, vg_lite_uint32_t width, vg_lite_uint32_t height)
{
    switch (compress_mode) {
    case VG_LITE_DEC_DISABLE:
        return VG_LITE_SUCCESS;
    case VG_LITE_DEC_NON_SAMPLE:
    case VG_LITE_DEC_HSAMPLE:
    case VG_LITE_DEC_HV_SAMPLE:
    case VG_LITE_DEC_HIGH_QUALITY:
        break;
    default:
        return VG_LITE_INVALID_ARGUMENT;
    }

    if (tiled) {
        if (width % 16 || height % 4) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    else if (width % 16 || compress_mode == VG_LITE_DEC_HV_SAMPLE) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    return check_compress_by_dec_version(format, compress_mode);
}
#else
vg_lite_error_t feature_check_compress(vg_lite_buffer_format_t format, vg_lite_compress_mode_t compress_mode,
                                       vg_lite_buffer_layout_t tiled, vg_lite_uint32_t width, vg_lite_uint32_t height)
{
    (vg_lite_void) format;
    (vg_lite_void) compress_mode;
    (vg_lite_void) tiled;
    (vg_lite_void) width;
    (vg_lite_void) height;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_COMBO_VG_SUPPORT_DEC_COMPRESS
vg_lite_float_t _calc_decnano_compress_ratio(vg_lite_buffer_format_t format, vg_lite_compress_mode_t compress_mode)
{
    return calc_compress_ratio_by_dec_version(format, compress_mode);
}
#else
vg_lite_float_t _calc_decnano_compress_ratio(vg_lite_buffer_format_t format, vg_lite_compress_mode_t compress_mode)
{
    (vg_lite_void) format;
    (vg_lite_void) compress_mode;
    return -1.0f;
}
#endif

#if gcFEATURE_COMBO_VG_SUPPORT_DEC_COMPRESS
vg_lite_error_t check_compress_stride_align(vg_lite_buffer_format_t format, vg_lite_uint32_t stride_mul_height)
{
    return check_compress_stride_align_by_dec_version(format, stride_mul_height);
}
#else
vg_lite_error_t check_compress_stride_align(vg_lite_buffer_format_t format, vg_lite_uint32_t stride_mul_height)
{
    (vg_lite_void) format;
    (vg_lite_void) stride_mul_height;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_COMBO_VG_SUPPORT_DEC_COMPRESS
vg_lite_error_t check_compress_target_address_align(vg_lite_uint32_t address)
{
    if (address % 64 != 0) {
        printf("target address need to be aligned to 64 bytes.");
        return VG_LITE_INVALID_ARGUMENT;
    }

    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t check_compress_target_address_align(vg_lite_uint32_t address)
{
    (vg_lite_void) address;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_BORDER_CULLING
vg_lite_void feature_border_culling_special_process(vg_lite_blend_t* blend, vg_lite_uint32_t* transparency_mode)
{
    if (blend == NULL || transparency_mode == NULL) {
        return;
    }
    (vg_lite_void) blend;
    /* Mark that we have rotation (border culling path). */
    *transparency_mode = 0x8000;
}
#else
vg_lite_void feature_border_culling_special_process(vg_lite_blend_t* blend, vg_lite_uint32_t* transparency_mode)
{
    if (blend == NULL || transparency_mode == NULL) {
        return;
    }
    (vg_lite_void) transparency_mode;
    *blend = VG_LITE_BLEND_SRC_OVER;
}
#endif

#if gcFEATURE_VG_QUALITY_8X
vg_lite_error_t feature_check_8x_csaa_support(vg_lite_quality_t quality)
{
    (vg_lite_void) quality;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_8x_csaa_support(vg_lite_quality_t quality)
{
    return quality == VG_LITE_UPPER ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_GLOBAL_ALPHA
static vg_lite_error_t feature_push_global_alpha_state(vg_lite_context_t* context)
{
    return push_state(context, 0x0AD1,
                      context->dst_alpha_mode | context->dst_alpha_value | context->src_alpha_mode
                          | context->src_alpha_value);
}

vg_lite_error_t feature_apply_source_global_alpha(vg_lite_context_t* context, vg_lite_global_alpha_t alpha_mode,
                                                  vg_lite_uint8_t alpha_value)
{
    context->src_alpha_mode  = (vg_lite_uint8_t)alpha_mode;
    context->src_alpha_value = alpha_value << 2;

    return feature_push_global_alpha_state(context);
}

vg_lite_error_t feature_apply_dest_global_alpha(vg_lite_context_t* context, vg_lite_global_alpha_t alpha_mode,
                                                vg_lite_uint8_t alpha_value)
{
    context->dst_alpha_mode  = (alpha_mode == VG_LITE_NORMAL)   ? 0
                               : (alpha_mode == VG_LITE_GLOBAL) ? 0x00000400
                                                                : 0x00000800;
    context->dst_alpha_value = alpha_value << 12;

    return feature_push_global_alpha_state(context);
}
#else
vg_lite_error_t feature_apply_source_global_alpha(vg_lite_context_t* context, vg_lite_global_alpha_t alpha_mode,
                                                  vg_lite_uint8_t alpha_value)
{
    (vg_lite_void) context;
    (vg_lite_void) alpha_mode;
    (vg_lite_void) alpha_value;
    return VG_LITE_NOT_SUPPORT;
}

vg_lite_error_t feature_apply_dest_global_alpha(vg_lite_context_t* context, vg_lite_global_alpha_t alpha_mode,
                                                vg_lite_uint8_t alpha_value)
{
    (vg_lite_void) context;
    (vg_lite_void) alpha_mode;
    (vg_lite_void) alpha_value;
    return VG_LITE_NOT_SUPPORT;
}
#endif

#if gcFEATURE_VG_PIXEL_MATRIX
vg_lite_error_t feature_enable_color_transform(vg_lite_context_t* context)
{
    context->matrix_enable = (1 << 7) | (1 << 23) | (1 << 22) | (1 << 21);
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_disable_color_transform(vg_lite_context_t* context)
{
    context->matrix_enable = 0;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_set_color_transform(vg_lite_context_t* context, vg_lite_color_transform_t* values)
{
    vg_lite_error_t        error          = VG_LITE_SUCCESS;
    vg_lite_pixel_matrix_t matrix         = { 0 };
    vg_lite_int16_t        pix_matrix[20] = { 0 };
    vg_lite_int32_t        i              = 0;

    matrix[0]  = values->a_scale;
    matrix[4]  = values->a_bias;
    matrix[6]  = values->r_scale;
    matrix[9]  = values->r_bias;
    matrix[12] = values->g_scale;
    matrix[14] = values->g_bias;
    matrix[18] = values->b_scale;
    matrix[19] = values->b_bias;

    if (context->matrix_enable) {
        for (i = 0; i < 20; i++) {
            if (i % 6 == 0) {
                matrix[i] = CLAMP(matrix[i], -127.0f, 127.0f);
            }
            if (i % 5 == 4) {
                matrix[i] = CLAMP(matrix[i], -1.0f, 1.0f);
            }
            pix_matrix[i] = (vg_lite_int16_t)(matrix[i] * 256);
            VG_LITE_RETURN_ERROR(push_state(context, 0x0ADE + i, pix_matrix[i]));
        }
    }

    return error;
}
#elif gcFEATURE_VG_COLOR_TRANSFORMATION
vg_lite_error_t feature_enable_color_transform(vg_lite_context_t* context)
{
    context->color_transform = (1 << 16);
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_disable_color_transform(vg_lite_context_t* context)
{
    context->color_transform = 0;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_set_color_transform(vg_lite_context_t* context, vg_lite_color_transform_t* values)
{
    vg_lite_error_t  error                 = VG_LITE_SUCCESS;
    vg_lite_float_t* color_transformations = (vg_lite_float_t*)values;
    vg_lite_int32_t  color_elements        = 0;
    vg_lite_int16_t  temp_transform[8]     = { 0 };
    vg_lite_uint32_t final_transform[8]    = { 0 };

    for (color_elements = 0; color_elements < 8; color_elements++) {
        if (color_elements % 2) {
            color_transformations[color_elements] = CLAMP(color_transformations[color_elements], -1.0f, 1.0f);
        }
        else {
            color_transformations[color_elements] = CLAMP(color_transformations[color_elements], -127.0f, 127.0f);
        }
        temp_transform[color_elements]  = (vg_lite_int16_t)(color_transformations[color_elements] * 256);
        final_transform[color_elements] = (vg_lite_uint32_t)temp_transform[color_elements] & 0x0000FFFF;
    }

    VG_LITE_RETURN_ERROR(push_state(context, 0x0A0C, final_transform[2] | final_transform[3] << 16));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A0D, final_transform[4] | final_transform[5] << 16));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A0E, final_transform[6] | final_transform[7] << 16));
    VG_LITE_RETURN_ERROR(push_state(context, 0x0A0F, final_transform[0] | final_transform[1] << 16));

    return error;
}
#else
vg_lite_error_t feature_enable_color_transform(vg_lite_context_t* context)
{
    (vg_lite_void) context;
    return VG_LITE_NOT_SUPPORT;
}

vg_lite_error_t feature_disable_color_transform(vg_lite_context_t* context)
{
    (vg_lite_void) context;
    return VG_LITE_NOT_SUPPORT;
}

vg_lite_error_t feature_set_color_transform(vg_lite_context_t* context, vg_lite_color_transform_t* values)
{
    (vg_lite_void) context;
    (vg_lite_void) values;
    return VG_LITE_NOT_SUPPORT;
}
#endif

#if gcFEATURE_VG_RGBA8_ETC2_EAC
vg_lite_error_t feature_check_source_rgba8888_etc2_eac(vg_lite_buffer_format_t format, vg_lite_uint32_t width,
                                                       vg_lite_uint32_t height)
{
    return (format != VG_LITE_RGBA8888_ETC2_EAC)
               ? VG_LITE_SUCCESS
               : ((width % 4 || height % 4) ? VG_LITE_INVALID_ARGUMENT : VG_LITE_SUCCESS);
}
#else
vg_lite_error_t feature_check_source_rgba8888_etc2_eac(vg_lite_buffer_format_t format, vg_lite_uint32_t width,
                                                       vg_lite_uint32_t height)
{
    (vg_lite_void) width;
    (vg_lite_void) height;
    return (format != VG_LITE_RGBA8888_ETC2_EAC) ? VG_LITE_SUCCESS : VG_LITE_NOT_SUPPORT;
}
#endif

#if gcFEATURE_VG_RGB8_ETC2_EAC
vg_lite_error_t feature_check_source_rgb888_etc2_eac(vg_lite_buffer_format_t format, vg_lite_uint32_t width,
                                                     vg_lite_uint32_t height)
{
    return (format != VG_LITE_RGB888_ETC2_EAC)
               ? VG_LITE_SUCCESS
               : ((width % 4 || height % 4) ? VG_LITE_INVALID_ARGUMENT : VG_LITE_SUCCESS);
}
#else
vg_lite_error_t feature_check_source_rgb888_etc2_eac(vg_lite_buffer_format_t format, vg_lite_uint32_t width,
                                                     vg_lite_uint32_t height)
{
    (vg_lite_void) width;
    (vg_lite_void) height;
    return (format != VG_LITE_RGB888_ETC2_EAC) ? VG_LITE_SUCCESS : VG_LITE_NOT_SUPPORT;
}
#endif

#if gcFEATURE_VG_YUY2_INPUT
vg_lite_error_t feature_check_source_packed_yuy_input(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_source_packed_yuy_input(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_YUY2 || format == VG_LITE_UYVY) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_YUV_INPUT
vg_lite_error_t feature_check_source_planar_yuv_input(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_source_planar_yuv_input(vg_lite_buffer_format_t format)
{
    return ((format >= VG_LITE_NV12 && format <= VG_LITE_NV16) || format == VG_LITE_NV24) ? VG_LITE_NOT_SUPPORT
                                                                                          : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_COMBO_VG_NOT_SUPPORT_PLANAR_YUV_NV24
vg_lite_error_t feature_check_source_planar_nv24_input(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_NV24) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_source_planar_nv24_input(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_AYUV_INPUT
vg_lite_error_t feature_check_source_ayuv_input(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_source_ayuv_input(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_ANV12 || format == VG_LITE_AYUY2) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_AYUV_INPUT
vg_lite_uint8_t is_yuv2rgb_source_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_YUY2 || format == VG_LITE_UYVY || format == VG_LITE_NV12 || format == VG_LITE_ANV12
            || format == VG_LITE_AYUY2)
               ? 1U
               : 0U;
}
#else
vg_lite_uint8_t is_yuv2rgb_source_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_YUY2 || format == VG_LITE_UYVY || format == VG_LITE_NV12) ? 1U : 0U;
}
#endif

#if gcFEATURE_VG_YUV_TILED_INPUT
vg_lite_error_t feature_check_source_yuv_tiled_input(vg_lite_buffer_format_t format, vg_lite_buffer_layout_t tiled)
{
    (vg_lite_void) format;
    (vg_lite_void) tiled;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_source_yuv_tiled_input(vg_lite_buffer_format_t format, vg_lite_buffer_layout_t tiled)
{
    if (tiled == VG_LITE_TILED
        && (format == VG_LITE_YUY2 || format == VG_LITE_UYVY || format == VG_LITE_NV12 || format == VG_LITE_ANV12
            || format == VG_LITE_AYUY2 || format == VG_LITE_NV24)) {
        return VG_LITE_NOT_SUPPORT;
    }
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_YUV_OUTPUT
vg_lite_error_t feature_check_target_yuv_output_format(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_target_yuv_output_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_NV12 || format == VG_LITE_ANV12 || format == VG_LITE_YUY2 || format == VG_LITE_UYVY
            || format == VG_LITE_AYUY2)
               ? VG_LITE_NOT_SUPPORT
               : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_INDEX_ENDIAN
vg_lite_error_t feature_check_source_index_endian(vg_lite_buffer_format_t format, vg_lite_index_endian_t index_endian)
{
    (vg_lite_void) format;
    (vg_lite_void) index_endian;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_source_index_endian(vg_lite_buffer_format_t format, vg_lite_index_endian_t index_endian)
{
    return (((format >= VG_LITE_INDEX_1) && (format <= VG_LITE_INDEX_4) && index_endian) ? VG_LITE_NOT_SUPPORT
                                                                                         : VG_LITE_SUCCESS);
}
#endif

#if gcFEATURE_VG_INDEX_ENDIAN
vg_lite_void chip_get_source_index_endian_bits(vg_lite_buffer_format_t format, vg_lite_index_endian_t src_index_endian,
                                               vg_lite_uint32_t* index_endian)
{
    if ((format >= VG_LITE_INDEX_1) && (format <= VG_LITE_INDEX_4) && src_index_endian) {
        *index_endian = 1U << 14;
    }
}
#else
vg_lite_void chip_get_source_index_endian_bits(vg_lite_buffer_format_t format, vg_lite_index_endian_t src_index_endian,
                                               vg_lite_uint32_t* index_endian)
{
    (vg_lite_void) format;
    (vg_lite_void) src_index_endian;
    (vg_lite_void) index_endian;
}
#endif

#if gcFEATURE_VG_24BIT
vg_lite_error_t feature_check_24bit_packed_format(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_24bit_packed_format(vg_lite_buffer_format_t format)
{
    return (format >= VG_LITE_RGB888 && format <= VG_LITE_RGBA5658) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_NEW_BLEND_MODE
vg_lite_error_t feature_check_new_blend_mode(vg_lite_blend_t blend)
{
    (vg_lite_void) blend;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_new_blend_mode(vg_lite_blend_t blend)
{
    return (blend == VG_LITE_BLEND_DARKEN || blend == VG_LITE_BLEND_LIGHTEN) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_COMBO_VG_MESH_BLT_WITH_SW_LVGL_BLEND
vg_lite_error_t feature_check_mesh_blt_sw_lvgl_blend(vg_lite_blend_t blend, vg_lite_mesh_mode_t mesh_mode)
{
    if (is_lvgl_blend_mode(blend)
        && (mesh_mode == VG_LITE_MESH_COPY_INTERNAL || mesh_mode == VG_LITE_MESH_COPY_EXTERNAL)) {
        return VG_LITE_NOT_SUPPORT;
    }
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_mesh_blt_sw_lvgl_blend(vg_lite_blend_t blend, vg_lite_mesh_mode_t mesh_mode)
{
    (vg_lite_void) blend;
    (vg_lite_void) mesh_mode;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_MESH_FOR_FRAME
vg_lite_error_t feature_check_render_target_mesh_for_frame(vg_lite_buffer_t* target, vg_lite_mesh_mode_t mesh_mode,
                                                           vg_lite_uint32_t mirror_dirty, vg_lite_uint32_t mesh_height)
{
    if (mesh_mode) {
        if (target->height < (vg_lite_int32_t)mesh_height) {
            printf("The mesh_height need to be less than the target height.\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
#if !gcFEATURE_VG_MESH_WITH_DECNANO
        else if (target->compress_mode != 0) {
            printf("The dec and mesh cannot be enabled simultaneously.\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
#endif
        else if (mirror_dirty != 0) {
            printf("The mirror and mesh cannot be enabled simultaneously.\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_render_target_mesh_for_frame(vg_lite_buffer_t* target, vg_lite_mesh_mode_t mesh_mode,
                                                           vg_lite_uint32_t mirror_dirty, vg_lite_uint32_t mesh_height)
{
    (vg_lite_void) target;
    (vg_lite_void) mesh_mode;
    (vg_lite_void) mirror_dirty;
    (vg_lite_void) mesh_height;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_COMBO_VG_MESH_RENDERING_WITH_BLIT
vg_lite_error_t feature_check_mesh_render_target(vg_lite_buffer_t* rtbuffer, vg_lite_buffer_t* target,
                                                 vg_lite_mesh_mode_t mesh_mode, vg_lite_uint8_t mesh_dirty,
                                                 vg_lite_uint32_t mesh_height, vg_lite_uint8_t mesh_count)
{
    vg_lite_uint32_t mesh_stride;
    vg_lite_float_t  ratio = 1;
    if ((mesh_mode == VG_LITE_MESH_COPY_INTERNAL) || (mesh_mode == VG_LITE_MESH_COPY_EXTERNAL)) {
        if ((rtbuffer->memory != target->memory) && (mesh_dirty == 0)) {
            printf(
                "The target buffer shouldn't be changed, when using "
                "VG_LITE_MESH_COPY_INTERNAL/VG_LITE_MESH_COPY_EXTERNAL.\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
        if (!target->mesh_buffer) {
            target->mesh_buffer = (vg_lite_buffer_t*)vg_lite_os_malloc(sizeof(vg_lite_buffer_t));
            memcpy(target->mesh_buffer, target, sizeof(vg_lite_buffer_t));
            target->mesh_buffer->height      = mesh_height * mesh_count;
            target->mesh_buffer->mesh_buffer = NULL;
#if gcFEATURE_VG_MESH_WITH_DECNANO
            if (target->mesh_buffer->compress_mode) {
                if (target->mesh_buffer->format == VG_LITE_BGR888)
                    target->mesh_buffer->format = VG_LITE_BGRX8888;
                else if (target->mesh_buffer->format == VG_LITE_RGB888)
                    target->mesh_buffer->format = VG_LITE_RGBX8888;
                target->mesh_buffer->compress_mode = VG_LITE_DEC_DISABLE;
            }
#endif
            return vg_lite_allocate(target->mesh_buffer);
        }
        else {
            mesh_stride = target->stride;
#if gcFEATURE_VG_MESH_WITH_DECNANO
            if (target->compress_mode) {
                if (target->format == VG_LITE_BGR888 || target->format == VG_LITE_RGB888)
                    mesh_stride = target->stride / 3 * 4;
            }
            if (target->mesh_buffer->compress_mode)
                ratio = _calc_decnano_compress_ratio(target->mesh_buffer->format, target->mesh_buffer->compress_mode);
#endif
            if (target->mesh_buffer->stride * target->mesh_buffer->height * ratio
                < mesh_stride * mesh_height * mesh_count)
                return VG_LITE_INVALID_ARGUMENT;
        }
    }
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_mesh_render_target(vg_lite_buffer_t* rtbuffer, vg_lite_buffer_t* target,
                                                 vg_lite_mesh_mode_t mesh_mode, vg_lite_uint8_t mesh_dirty,
                                                 vg_lite_uint32_t mesh_height, vg_lite_uint8_t mesh_count)
{
    (vg_lite_void) rtbuffer;
    (vg_lite_void) target;
    (vg_lite_void) mesh_mode;
    (vg_lite_void) mesh_dirty;
    (vg_lite_void) mesh_height;
    (vg_lite_void) mesh_count;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_FLEXA
vg_lite_error_t feature_check_flexa_render_target(vg_lite_buffer_t* rtbuffer, vg_lite_buffer_t* target,
                                                  vg_lite_uint32_t sync_mode, vg_lite_uint8_t flexa_dirty)
{
    if (sync_mode == 2) {
        if ((rtbuffer->memory != target->memory) && (flexa_dirty == 0)) {
            printf("The target buffer shouldn't be changed, when using Flexa.\n");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_flexa_render_target(vg_lite_buffer_t* rtbuffer, vg_lite_buffer_t* target,
                                                  vg_lite_uint32_t sync_mode, vg_lite_uint8_t flexa_dirty)
{
    (vg_lite_void) rtbuffer;
    (vg_lite_void) target;
    (vg_lite_void) sync_mode;
    (vg_lite_void) flexa_dirty;
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_RECTANGLE_TILED_OUT
vg_lite_error_t feature_check_target_rectangle_tiled_out(vg_lite_buffer_layout_t tiled)
{
    (vg_lite_void) tiled;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_target_rectangle_tiled_out(vg_lite_buffer_layout_t tiled)
{
    return (tiled != VG_LITE_LINEAR) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_LVGL_SUPPORT
vg_lite_error_t feature_check_lvgl_recolor_image_mode(vg_lite_buffer_image_mode_t mode)
{
    (vg_lite_void) mode;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_lvgl_recolor_image_mode(vg_lite_buffer_image_mode_t mode)
{
    return (mode == VG_LITE_RECOLOR_MODE) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_A124_A8L8_L4
vg_lite_error_t feature_check_a124_a8l8_target_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_L4) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_a124_a8l8_source_format(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}

vg_lite_uint32_t feature_a124_a8l8_l8_conversion(vg_lite_buffer_format_t target_format,
                                                 vg_lite_buffer_format_t source_format)
{
    (vg_lite_void) target_format;
    (vg_lite_void) source_format;
    return 0;
}

vg_lite_uint8_t is_alpha_premultiply_source_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_A1 || format == VG_LITE_A2 || format == VG_LITE_A4 || format == VG_LITE_A8) ? 1U : 0U;
}
#else
vg_lite_error_t feature_check_a124_a8l8_target_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_A1 || format == VG_LITE_A2 || format == VG_LITE_A4 || format == VG_LITE_A8L8
            || format == VG_LITE_L4)
               ? VG_LITE_NOT_SUPPORT
               : VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_a124_a8l8_source_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_A1 || format == VG_LITE_A2 || format == VG_LITE_A4 || format == VG_LITE_A8L8
            || format == VG_LITE_L4)
               ? VG_LITE_NOT_SUPPORT
               : VG_LITE_SUCCESS;
}

vg_lite_uint32_t feature_a124_a8l8_l8_conversion(vg_lite_buffer_format_t target_format,
                                                 vg_lite_buffer_format_t source_format)
{
    if ((target_format == VG_LITE_L8) && ((source_format != VG_LITE_L8) && (source_format != VG_LITE_A8))) {
        return 0x80000000;
    }
    return 0;
}

vg_lite_uint8_t is_alpha_premultiply_source_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_A8) ? 1U : 0U;
}
#endif

#if gcFEATURE_VG_24BIT_PLANAR
vg_lite_error_t feature_check_24bit_planar_format(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_24bit_planar_format(vg_lite_buffer_format_t format)
{
    return (format >= VG_LITE_ABGR8565_PLANAR && format <= VG_LITE_RGBA5658_PLANAR) ? VG_LITE_NOT_SUPPORT
                                                                                    : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_STENCIL
vg_lite_error_t feature_check_stencil_image_mode(vg_lite_buffer_image_mode_t mode)
{
    (vg_lite_void) mode;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_stencil_image_mode(vg_lite_buffer_image_mode_t mode)
{
    return (mode == VG_LITE_STENCIL_MODE) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_IM_DEC_INPUT
vg_lite_error_t feature_check_im_dec_input_compress(vg_lite_compress_mode_t compress_mode)
{
    (vg_lite_void) compress_mode;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_im_dec_input_compress(vg_lite_compress_mode_t compress_mode)
{
    return (compress_mode != VG_LITE_DEC_DISABLE) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_VG_USE_DST
vg_lite_uint32_t feature_set_reg_filed_for_read_destination(vg_lite_buffer_t* target)
{
    (vg_lite_void) target;
    return 0x00100000;
}

vg_lite_error_t feature_check_dst_screen_copy_blend(vg_lite_buffer_t* target, vg_lite_blend_t* blend)
{
    (vg_lite_void) target;
    (vg_lite_void) blend;
    return VG_LITE_SUCCESS;
}
#else
vg_lite_uint32_t feature_set_reg_filed_for_read_destination(vg_lite_buffer_t* target)
{
    return (!target->screen_copy && target->compress_mode) ? 0x00100000 : 0;
}

vg_lite_error_t feature_check_dst_screen_copy_blend(vg_lite_buffer_t* target, vg_lite_blend_t* blend)
{
    if (!target->screen_copy) {
        return VG_LITE_SUCCESS;
    }
    if (!target->compress_mode) {
        return VG_LITE_INVALID_ARGUMENT;
    }
    if (*blend > VG_LITE_BLEND_NONE && *blend <= VG_LITE_BLEND_MULTIPLY_LVGL) {
        *blend = VG_LITE_BLEND_NONE;
    }
    if (*blend > OPENVG_BLEND_SRC && *blend <= OPENVG_BLEND_ADDITIVE) {
        *blend = OPENVG_BLEND_SRC;
    }
    return VG_LITE_SUCCESS;
}
#endif

#if gcFEATURE_COMBO_VG_WAR_FOR_LEGACY_LVGL_BLEND
vg_lite_error_t feature_war_legacy_lvgl_blend(vg_lite_blend_t blend, vg_lite_global_alpha_t dest_alpha_mode)
{
    if (is_lvgl_blend_mode(blend)) {
        return vg_lite_dest_global_alpha(dest_alpha_mode, 0xff);
    }
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_war_legacy_lvgl_blend(vg_lite_blend_t blend, vg_lite_global_alpha_t dest_alpha_mode)
{
    (vg_lite_void) blend;
    (vg_lite_void) dest_alpha_mode;
    return VG_LITE_SUCCESS;
}
#endif

#if !gcFEATURE_VG_HW_STALL_SCISSOR_TARGET
vg_lite_error_t feature_check_hw_stall_scissor_target()
{
    vg_flush_previous_rt();
    return VG_LITE_SUCCESS;
}
#elif gcFEATURE_VG_FLEXA || gcFEATURE_VG_MESH_FOR_FRAME
vg_lite_error_t feature_check_hw_stall_scissor_target()
{
    if (s_context.mesh_mode || s_context.sync_mode) {
        vg_flush_previous_rt();
    }
    return VG_LITE_SUCCESS;
}
#else
vg_lite_error_t feature_check_hw_stall_scissor_target()
{
    return VG_LITE_SUCCESS;
}
#endif
