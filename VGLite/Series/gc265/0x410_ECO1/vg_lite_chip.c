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

vg_lite_error_t chip_check_target_format(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t check_draw_pattern_source_format(vg_lite_buffer_format_t format)
{
    if (format == VG_LITE_A1 || format == VG_LITE_A2 || format == VG_LITE_A4 || format == VG_LITE_A8
        || format == VG_LITE_A8L8 || format == VG_LITE_L4) {
        return VG_LITE_NOT_SUPPORT;
    }
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_lvgl_blend_mode(vg_lite_blend_t blend)
{
    return is_lvgl_blend_mode(blend) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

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
            c_dst.a = 1.0;
            lvgl_sw_write_pixel(dst, i, j, &c_dst);
        }
    }
    return;
}

vg_lite_error_t feature_check_grad_spread_mode(vg_lite_gradient_spreadmode_t spread_mode)
{
    if (spread_mode == VG_LITE_GRADIENT_SPREAD_REPEAT || spread_mode == VG_LITE_GRADIENT_SPREAD_REFLECT) {
        return VG_LITE_NOT_SUPPORT;
    }
    return VG_LITE_SUCCESS;
}

vg_lite_void chip_adjust_src_premultiply_enable(vg_lite_uint32_t* src_premultiply_enable)
{
    (vg_lite_void) src_premultiply_enable;
}

vg_lite_uint32_t chip_get_mirror_mode(vg_lite_orientation_t mirror_orient)
{
    return (mirror_orient == VG_LITE_ORIENTATION_BOTTOM_TOP) ? (1U << 16) : 0U;
}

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

vg_lite_void chip_setup_tessellation_buffer_layout(vg_lite_context_t* context, vg_lite_uint32_t* tessellation_size)
{
    (vg_lite_void) context;
    (vg_lite_void) tessellation_size;
}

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

static vg_lite_char query_rec_tile_dif_support(vg_lite_buffer_t* target, vg_lite_buffer_t* source)
{
    vg_lite_char support = 1;
    return support;
}

vg_lite_error_t chip_set_rec_tile(vg_lite_buffer_t* target, vg_lite_buffer_t* source, vg_lite_matrix_t* matrix,
                                  vg_lite_uint32_t* tile_setting, vg_lite_uint32_t* stripe_mode)
{
    vg_lite_char support;
    support = 0;
    return vg_rec_tile_set(support, target, source, matrix, tile_setting, stripe_mode);
}

vg_lite_error_t vg_tes_tile_set(vg_lite_char support, vg_lite_buffer_t* target, vg_lite_uint32_t* tile_setting)
{
    if (support) {
    }
    else {
        if (target->tiled == VG_LITE_TILED) {
            return VG_LITE_NOT_SUPPORT;
        }
    }
    return VG_LITE_SUCCESS;
}

static vg_lite_char query_tes_tile_dif_support(vg_lite_buffer_t* target)
{
    vg_lite_char support = 1;
    return support;
}

vg_lite_error_t chip_set_tes_tile(vg_lite_buffer_t* target, vg_lite_uint32_t* tile_setting)
{
    vg_lite_char support;
    support = 0;

    return vg_tes_tile_set(support, target, tile_setting);
}

vg_lite_void set_interpolation_update_csteps(vg_lite_float_t c_step[3], vg_lite_float_t offset0, vg_lite_float_t offset1)
{
    c_step[0] = c_step[0] + offset0;
    c_step[1] = c_step[1] + offset1;
}

vg_lite_int32_t chip_process_blit_boundary_point(vg_lite_uint32_t rect_x, vg_lite_uint32_t rect_y,
                                                 vg_lite_uint32_t rect_w)
{
    return rect_w;
}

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

vg_lite_void chip_stroke_path_update_last_opcode(vg_lite_char* last_opcode, vg_lite_char cpath)
{
    (vg_lite_void) last_opcode;
    (vg_lite_void) cpath;
}

vg_lite_uint8_t chip_get_cpath_append_close_flag(vg_lite_uint32_t current, vg_lite_uint32_t next)
{
    return VGL_FALSE;
}

vg_lite_void chip_cpath_append_close_opcode(vg_lite_uint8_t flag, vg_lite_int32_t data_size, vg_lite_char_ptr cpath)
{
    (vg_lite_void) flag;
    (vg_lite_void) data_size;
    *cpath = VLC_OP_CLOSE;
}

vg_lite_error_t chip_set_mesh_copy_target_addr(vg_lite_context_t* context, vg_lite_uint32_t address)
{
    (vg_lite_void) context;
    (vg_lite_void) address;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t chip_target_mesh_copy(vg_lite_context_t* context, vg_lite_buffer_t* target, vg_lite_float_t ratio)
{
    (vg_lite_void) context;
    (vg_lite_void) target;
    (vg_lite_void) ratio;
    return VG_LITE_SUCCESS;
}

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

vg_lite_float_t _calc_decnano_compress_ratio(vg_lite_buffer_format_t format, vg_lite_compress_mode_t compress_mode)
{
    (vg_lite_void) format;
    (vg_lite_void) compress_mode;
    return -1.0f;
}

vg_lite_error_t check_compress_stride_align(vg_lite_buffer_format_t format, vg_lite_uint32_t stride_mul_height)
{
    (vg_lite_void) format;
    (vg_lite_void) stride_mul_height;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t check_compress_target_address_align(vg_lite_uint32_t address)
{
    (vg_lite_void) address;
    return VG_LITE_SUCCESS;
}

vg_lite_void feature_border_culling_special_process(vg_lite_blend_t* blend, vg_lite_uint32_t* transparency_mode)
{
    if (blend == NULL || transparency_mode == NULL) {
        return;
    }
    (vg_lite_void) blend;
    /* Mark that we have rotation (border culling path). */
    *transparency_mode = 0x8000;
}

vg_lite_error_t feature_check_8x_csaa_support(vg_lite_quality_t quality)
{
    return quality == VG_LITE_UPPER ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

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

vg_lite_error_t feature_check_source_rgba8888_etc2_eac(vg_lite_buffer_format_t format, vg_lite_uint32_t width,
                                                       vg_lite_uint32_t height)
{
    (vg_lite_void) width;
    (vg_lite_void) height;
    return (format != VG_LITE_RGBA8888_ETC2_EAC) ? VG_LITE_SUCCESS : VG_LITE_NOT_SUPPORT;
}

vg_lite_error_t feature_check_source_rgb888_etc2_eac(vg_lite_buffer_format_t format, vg_lite_uint32_t width,
                                                     vg_lite_uint32_t height)
{
    (vg_lite_void) width;
    (vg_lite_void) height;
    return (format != VG_LITE_RGB888_ETC2_EAC) ? VG_LITE_SUCCESS : VG_LITE_NOT_SUPPORT;
}

vg_lite_error_t feature_check_source_packed_yuy_input(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_source_planar_yuv_input(vg_lite_buffer_format_t format)
{
    return ((format >= VG_LITE_NV12 && format <= VG_LITE_NV16) || format == VG_LITE_NV24) ? VG_LITE_NOT_SUPPORT
                                                                                          : VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_source_planar_nv24_input(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_source_ayuv_input(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}

vg_lite_uint8_t is_yuv2rgb_source_format(vg_lite_buffer_format_t format)
{
    return (format == VG_LITE_YUY2 || format == VG_LITE_UYVY || format == VG_LITE_NV12 || format == VG_LITE_ANV12
            || format == VG_LITE_AYUY2)
               ? 1U
               : 0U;
}

vg_lite_error_t feature_check_source_yuv_tiled_input(vg_lite_buffer_format_t format, vg_lite_buffer_layout_t tiled)
{
    (vg_lite_void) format;
    (vg_lite_void) tiled;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_target_yuv_output_format(vg_lite_buffer_format_t format)
{
    (vg_lite_void) format;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_source_index_endian(vg_lite_buffer_format_t format, vg_lite_index_endian_t index_endian)
{
    return (((format >= VG_LITE_INDEX_1) && (format <= VG_LITE_INDEX_4) && index_endian) ? VG_LITE_NOT_SUPPORT
                                                                                         : VG_LITE_SUCCESS);
}

vg_lite_void chip_get_source_index_endian_bits(vg_lite_buffer_format_t format, vg_lite_index_endian_t src_index_endian,
                                               vg_lite_uint32_t* index_endian)
{
    (vg_lite_void) format;
    (vg_lite_void) src_index_endian;
    (vg_lite_void) index_endian;
}

vg_lite_error_t feature_check_24bit_packed_format(vg_lite_buffer_format_t format)
{
    return (format >= VG_LITE_RGB888 && format <= VG_LITE_RGBA5658) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_new_blend_mode(vg_lite_blend_t blend)
{
    return (blend == VG_LITE_BLEND_DARKEN || blend == VG_LITE_BLEND_LIGHTEN) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_mesh_blt_sw_lvgl_blend(vg_lite_blend_t blend, vg_lite_mesh_mode_t mesh_mode)
{
    (vg_lite_void) blend;
    (vg_lite_void) mesh_mode;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_render_target_mesh_for_frame(vg_lite_buffer_t* target, vg_lite_mesh_mode_t mesh_mode,
                                                           vg_lite_uint32_t mirror_dirty, vg_lite_uint32_t mesh_height)
{
    (vg_lite_void) target;
    (vg_lite_void) mesh_mode;
    (vg_lite_void) mirror_dirty;
    (vg_lite_void) mesh_height;
    return VG_LITE_SUCCESS;
}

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

vg_lite_error_t feature_check_flexa_render_target(vg_lite_buffer_t* rtbuffer, vg_lite_buffer_t* target,
                                                  vg_lite_uint32_t sync_mode, vg_lite_uint8_t flexa_dirty)
{
    (vg_lite_void) rtbuffer;
    (vg_lite_void) target;
    (vg_lite_void) sync_mode;
    (vg_lite_void) flexa_dirty;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_target_rectangle_tiled_out(vg_lite_buffer_layout_t tiled)
{
    return (tiled != VG_LITE_LINEAR) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_lvgl_recolor_image_mode(vg_lite_buffer_image_mode_t mode)
{
    return (mode == VG_LITE_RECOLOR_MODE) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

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

vg_lite_error_t feature_check_24bit_planar_format(vg_lite_buffer_format_t format)
{
    return (format >= VG_LITE_ABGR8565_PLANAR && format <= VG_LITE_RGBA5658_PLANAR) ? VG_LITE_NOT_SUPPORT
                                                                                    : VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_stencil_image_mode(vg_lite_buffer_image_mode_t mode)
{
    return (mode == VG_LITE_STENCIL_MODE) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_im_dec_input_compress(vg_lite_compress_mode_t compress_mode)
{
    return (compress_mode != VG_LITE_DEC_DISABLE) ? VG_LITE_NOT_SUPPORT : VG_LITE_SUCCESS;
}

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

vg_lite_error_t feature_war_legacy_lvgl_blend(vg_lite_blend_t blend, vg_lite_global_alpha_t dest_alpha_mode)
{
    (vg_lite_void) blend;
    (vg_lite_void) dest_alpha_mode;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t feature_check_hw_stall_scissor_target()
{
    vg_flush_previous_rt();
    return VG_LITE_SUCCESS;
}
