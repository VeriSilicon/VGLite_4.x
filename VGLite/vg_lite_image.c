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
#include "vg_lite_chip.h"

#if !VG_3D_ENABLE
#include "vg_lite_interface.h"
#else
#include "vg3d_interface.h"
#endif

#define MATRIX_FP_ABS(x)            (((x) < 0) ? -(x) : (x))
#define MATRIX_FP_EPS               2.2204460492503131e-14f

extern vg_lite_matrix_t identity_mtx;

/* Get the plane memory pointer and strides info. */
static vg_lite_uint32_t get_buffer_planes(vg_lite_buffer_t* buffer, vg_lite_uint8_t** memory, vg_lite_uint32_t* strides)
{
    vg_lite_uint32_t count = query_format_plane_num(buffer->format);

    memory[0]  = (vg_lite_uint8_t*)buffer->memory;
    strides[0] = buffer->stride;

    switch (count) {
    case 1: {
        memory[1] = memory[2] = ((vg_lite_uint8_t*)0);
        strides[1] = strides[2] = 0U;
        if (buffer->format == VG_LITE_AYUY2) {
            memory[2]  = (vg_lite_uint8_t*)buffer->yuv.v_memory;
            strides[2] = buffer->yuv.alpha_stride;
            count++;
        }
        break;
    }
    case 2: {
        memory[1]  = (vg_lite_uint8_t*)buffer->yuv.uv_memory;
        memory[2]  = 0;
        strides[1] = buffer->yuv.uv_stride;
        strides[2] = 0U;

        if (buffer->format == VG_LITE_ANV12) {
            memory[2]  = (vg_lite_uint8_t*)buffer->yuv.v_memory;
            strides[2] = buffer->yuv.alpha_stride;
            count++;
        }
        break;
    }
    case 3: {
        memory[1]  = (vg_lite_uint8_t*)buffer->yuv.uv_memory;
        memory[2]  = (vg_lite_uint8_t*)buffer->yuv.v_memory;
        strides[1] = buffer->yuv.uv_stride;
        strides[2] = buffer->yuv.v_stride;
        break;
    }
    default:
        count = 0;
        break;
    }

    return count;
}

vg_lite_error_t vg_lite_upload_buffer(vg_lite_buffer_t* buffer, vg_lite_uint8_t* data[3], vg_lite_uint32_t stride[3])
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_UPLOAD_BUFFER_API);
    DUMP_API_CALL(vg_lite_upload_buffer, buffer, data, stride);
    VG_LITE_TRACE_API("vg_lite_upload_buffer %p %p %p\n", buffer, data, stride);

    vg_lite_error_t  error = VG_LITE_SUCCESS;
    vg_lite_int32_t  plane_count;
    vg_lite_uint8_t* buffer_memory[3]  = { ((vg_lite_uint8_t*)0) };
    vg_lite_uint32_t buffer_strides[3] = { 0 };
    vg_lite_uint8_t* pdata;
    vg_lite_int32_t  i, j;

    /* Get buffer memory info. */
    plane_count = get_buffer_planes(buffer, buffer_memory, buffer_strides);

    if (plane_count > 0) {
        /* Copy the data to buffer. */
        for (i = 0; i < plane_count; i++) {
            pdata = data[i];
            for (j = 0; j < GET_BUFFER_HEIGHT(buffer); j++) {
                memcpy(buffer_memory[i], pdata, buffer_strides[i]);
                buffer_memory[i] += buffer_strides[i];
                pdata += stride[i];
            }
        }
    }
    else {
        error = VG_LITE_INVALID_ARGUMENT;
    }

    return error;
}

static vg_lite_error_t swap(vg_lite_float_t* a, vg_lite_float_t* b)
{
    vg_lite_float_t temp;
    VG_LITE_CHECK_NULL_POINTER2(a, b);
    temp = *a;
    *a   = *b;
    *b   = temp;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_get_transform_matrix(vg_lite_float_point4_t src, vg_lite_float_point4_t dst,
                                             vg_lite_matrix_t* mat)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_TRANSFORM_MATRIX_API);
    VG_LITE_TRACE_API("vg_lite_get_transform_matrix %p %p %p\n", src, dst, mat);

    vg_lite_float_t a[8][8], b[9], A[64];
    vg_lite_int32_t i, j, k, m = 8, n = 1;
    vg_lite_int32_t astep = 8, bstep = 1;
    vg_lite_float_t d;

    VG_LITE_CHECK_NULL_POINTER3(src, dst, mat);

    for (i = 0; i < 4; ++i) {
        a[i][0] = a[i + 4][3] = (vg_lite_float_t)src[i].x;
        a[i][1] = a[i + 4][4] = (vg_lite_float_t)src[i].y;
        a[i][2] = a[i + 4][5] = 1.0f;
        a[i][3] = a[i][4] = a[i][5] = a[i + 4][0] = a[i + 4][1] = a[i + 4][2] = 0.0f;
        a[i][6]                                                               = (vg_lite_float_t)(-src[i].x * dst[i].x);
        a[i][7]                                                               = (vg_lite_float_t)(-src[i].y * dst[i].x);
        a[i + 4][6]                                                           = (vg_lite_float_t)(-src[i].x * dst[i].y);
        a[i + 4][7]                                                           = (vg_lite_float_t)(-src[i].y * dst[i].y);
        b[i]                                                                  = (vg_lite_float_t)dst[i].x;
        b[i + 4]                                                              = (vg_lite_float_t)dst[i].y;
    }
    for (i = 0; i < 8; ++i) {
        for (j = 0; j < 8; ++j) {
            A[8 * i + j] = a[i][j];
        }
    }

    for (i = 0; i < m; i++) {
        k = i;
        for (j = i + 1; j < m; j++)
            if (MATRIX_FP_ABS(A[j * astep + i]) > MATRIX_FP_ABS(A[k * astep + i]))
                k = j;
        if (MATRIX_FP_ABS(A[k * astep + i]) < MATRIX_FP_EPS)
            return VG_LITE_INVALID_ARGUMENT;
        if (k != i) {
            for (j = i; j < m; j++) {
                swap(&A[i * astep + j], &A[k * astep + j]);
            }
            for (j = 0; j < n; j++) {
                swap(&b[i * bstep + j], &b[k * bstep + j]);
            }
        }
        d = -1 / A[i * astep + i];
        for (j = i + 1; j < m; j++) {
            vg_lite_float_t alpha = A[j * astep + i] * d;
            for (k = i + 1; k < m; k++) {
                A[j * astep + k] += alpha * A[i * astep + k];
            }
            for (k = 0; k < n; k++) {
                b[j * bstep + k] += alpha * b[i * bstep + k];
            }
        }
    }

    for (i = m - 1; i >= 0; i--)
        for (j = 0; j < n; j++) {
            vg_lite_float_t s = b[i * bstep + j];
            for (k = i + 1; k < m; k++) {
                s -= A[i * astep + k] * b[k * bstep + j];
            }
            b[i * bstep + j] = s / A[i * astep + i];
        }

    b[8] = 1;

    for (i = 0; i < 3; ++i) {
        for (j = 0; j < 3; ++j) {
            mat->m[i][j] = b[i * 3 + j];
        }
    }

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_set_scissor(vg_lite_int32_t x, vg_lite_int32_t y, vg_lite_int32_t right, vg_lite_int32_t bottom)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_SCISSOR_API);
    DUMP_API_CALL(vg_lite_set_scissor, x, y, right, bottom);
    VG_LITE_TRACE_API("vg_lite_set_scissor %d %d %d %d\n", x, y, right, bottom);

#if gcFEATURE_VG_SCISSOR
    vg_lite_error_t error = VG_LITE_SUCCESS;

    /* Save scissor Box States. */
    s_context.scissor[0] = x;
    s_context.scissor[1] = y;
    s_context.scissor[2] = right;
    s_context.scissor[3] = bottom;

    /* Scissor dirty. */
    s_context.scissor_dirty = 1;
    s_context.scissor_set   = (x == -1 && y == -1 && right == -1 && bottom == -1) ? 0 : 1;

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_enable_scissor()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_ENABLE_SCISSOR_API);
    DUMP_API_CALL(vg_lite_enable_scissor);
    VG_LITE_TRACE_API("vg_lite_enable_scissor\n");

#if gcFEATURE_VG_MASK

    /* Enable scissor Mode. */
    if (!s_context.scissor_enable) {
        s_context.scissor_enable = 1 << 4;
        s_context.scissor_dirty  = 1;
    }

    return VG_LITE_SUCCESS;
#else
    /* Noop */
    return VG_LITE_SUCCESS;
#endif
}

vg_lite_error_t vg_lite_disable_scissor()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_DISABLE_SCISSOR_API);
    DUMP_API_CALL(vg_lite_disable_scissor);
    VG_LITE_TRACE_API("vg_lite_disable_scissor\n");

#if gcFEATURE_VG_MASK

    /* Disable scissor Mode. */
    if (s_context.scissor_enable) {
        s_context.scissor_enable = 0;
        s_context.scissor_dirty  = 1;
    }

    return VG_LITE_SUCCESS;
#else
    /* Noop */
    return VG_LITE_SUCCESS;
#endif
}

vg_lite_error_t vg_lite_set_CLUT(vg_lite_uint32_t count, vg_lite_uint32_t* colors)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_CLUT_API);
    VG_LITE_TRACE_API("vg_lite_set_CLUT %d %p\n", count, colors);

#if gcFEATURE_VG_IM_INDEX_FORMAT
    vg_lite_error_t  error = VG_LITE_SUCCESS;
    vg_lite_uint32_t addr  = 0x0B00;

#if gcFEATURE_VG_NEW_IMAGE_INDEX
    {
        switch (count) {
        case 256:
        case 16:
        case 4:
        case 2:
            addr = 0x0B00;
            break;
        default:
            error = VG_LITE_INVALID_ARGUMENT;
            return error;
        }
    }
#else
    {
        switch (count) {
        case 256:
            addr = 0x0B00;
            break;
        case 16:
            addr = 0x0AA0;
            break;
        case 4:
            addr = 0x0A9C;
            break;
        case 2:
            addr = 0x0A98;
            break;
        default:
            error = VG_LITE_INVALID_ARGUMENT;
            return error;
        }
    }
#endif

    VG_LITE_RETURN_ERROR(push_clut(&s_context, addr, count, (vg_lite_uint32_t*)colors));

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_source_global_alpha(vg_lite_global_alpha_t alpha_mode, vg_lite_uint8_t alpha_value)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SOURCE_GLOBAL_ALPHA_API);
    DUMP_API_CALL(vg_lite_source_global_alpha, alpha_mode, alpha_value);
    VG_LITE_TRACE_API("vg_lite_source_global_alpha %d %d\n", alpha_mode, alpha_value);

    return feature_apply_source_global_alpha(&s_context, alpha_mode, alpha_value);
}

vg_lite_error_t vg_lite_dest_global_alpha(vg_lite_global_alpha_t alpha_mode, vg_lite_uint8_t alpha_value)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_DEST_GLOBAL_ALPHA_API);
    DUMP_API_CALL(vg_lite_dest_global_alpha, alpha_mode, alpha_value);
    VG_LITE_TRACE_API("vg_lite_dest_global_alpha %d %d\n", alpha_mode, alpha_value);

    return feature_apply_dest_global_alpha(&s_context, alpha_mode, alpha_value);
}

vg_lite_error_t vg_lite_set_color_key(vg_lite_color_key4_t colorkey)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_COLOR_KEY_API);
    DUMP_API_CALL(vg_lite_set_color_key, colorkey);
    VG_LITE_TRACE_API("vg_lite_set_color_key %p\n", colorkey);

#if gcFEATURE_VG_COLOR_KEY
    vg_lite_uint8_t  i;
    vg_lite_uint32_t value_low  = 0;
    vg_lite_uint32_t value_high = 0;
    vg_lite_uint8_t  r, g, b, a, e;
    vg_lite_error_t  error = VG_LITE_SUCCESS;

    /* Set color key states. */
    for (i = 0; i < 4; i++) {
        if (colorkey[i].enable == 1) {
            /* Set gcregVGPEColorKeyLow. Layout "E/R/G/B". */
            r         = colorkey[i].low_r;
            g         = colorkey[i].low_g;
            b         = colorkey[i].low_b;
            e         = colorkey[i].enable;
            value_low = (e << 24) | (r << 16) | (g << 8) | b;
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A90 + i, value_low));

            /* Set gcregVGPEColorKeyHigh. Layout "A/R/G/B". */
            r          = colorkey[i].high_r;
            g          = colorkey[i].high_g;
            b          = colorkey[i].high_b;
            a          = colorkey[i].alpha;
            value_high = (a << 24) | (r << 16) | (g << 8) | b;
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A94 + i, value_high));
        }
        else {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A90 + i, 0));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A94 + i, 0));
        }
    }

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_enable_dither()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_ENABLE_DITHER_API);
    DUMP_API_CALL(vg_lite_enable_dither);
    VG_LITE_TRACE_API("vg_lite_enable_dither\n");

#if gcFEATURE_VG_DITHER
    vg_lite_error_t  error      = VG_LITE_SUCCESS;
    vg_lite_uint32_t table_low  = 0x7B48F3C0;
    vg_lite_uint32_t table_high = 0x596AD1E2;

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A5A, table_low));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A5B, table_high));

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_disable_dither()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_DISABLE_DITHER_API);
    DUMP_API_CALL(vg_lite_disable_dither);
    VG_LITE_TRACE_API("vg_lite_disable_dither\n");

#if gcFEATURE_VG_DITHER
    vg_lite_error_t error = VG_LITE_SUCCESS;

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A5A, 0xFFFFFFFF));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A5B, 0xFFFFFFFF));

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_enable_masklayer()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_ENABLE_MASKLAYER_API);
    DUMP_API_CALL(vg_lite_enable_masklayer);
    VG_LITE_TRACE_API("vg_lite_enable_masklayer\n");

#if gcFEATURE_VG_MASK
    vg_lite_error_t error = VG_LITE_SUCCESS;

    s_context.enable_mask = (1 << 20);

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_disable_masklayer()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_DISABLE_MASKLAYER_API);
    DUMP_API_CALL(vg_lite_disable_masklayer);
    VG_LITE_TRACE_API("vg_lite_disable_masklayer\n");

#if gcFEATURE_VG_MASK
    vg_lite_error_t error = VG_LITE_SUCCESS;

    s_context.enable_mask = 0;

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_create_masklayer(vg_lite_buffer_t* masklayer, vg_lite_uint32_t width, vg_lite_uint32_t height)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_CREATE_MASKLAYER_API);
    DUMP_API_CALL(vg_lite_create_masklayer, masklayer, width, height);
    VG_LITE_TRACE_API("vg_lite_create_masklayer %p %d %d\n", masklayer, width, height);

#if gcFEATURE_VG_MASK

    vg_lite_error_t error = VG_LITE_SUCCESS;

    VG_LITE_CHECK_NULL_POINTER(masklayer);

    if (width) {
        masklayer->width = width;
    }
    if (height) {
        masklayer->height = height;
    }

#if gcFEATURE_VG_A24_MASK || gcFEATURE_VG_A1_MASK
    if (
#if gcFEATURE_VG_A1_MASK
        masklayer->format == VG_LITE_A1 ||
#endif
#if gcFEATURE_VG_A24_MASK
        masklayer->format == VG_LITE_A2 || masklayer->format == VG_LITE_A4 ||
#endif
        masklayer->format == VG_LITE_A8) {
        s_context.mask_format = masklayer->format;
    }
    else {
        masklayer->format     = VG_LITE_A8;
        s_context.mask_format = VG_LITE_A8;
    }
#else
    masklayer->format = VG_LITE_A8;
#endif

    VG_LITE_RETURN_ERROR(vg_lite_allocate(masklayer));

    VG_LITE_RETURN_ERROR(vg_lite_clear(masklayer, NULL, (vg_lite_color_t)(0xFF << 24)));

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_fill_masklayer(vg_lite_buffer_t* masklayer, vg_lite_rectangle_t* rect, vg_lite_uint8_t value)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_FILL_MASKLAYER_API);
    DUMP_API_CALL(vg_lite_fill_masklayer, masklayer, rect, value);
    VG_LITE_TRACE_API("vg_lite_fill_masklayer %p %p %d\n", masklayer, rect, value);

#if gcFEATURE_VG_MASK
    vg_lite_error_t error = VG_LITE_SUCCESS;

    error = vg_lite_clear(masklayer, rect, value << 24);

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_blend_masklayer(vg_lite_buffer_t* dst_masklayer, vg_lite_buffer_t* src_masklayer,
                                        vg_lite_mask_operation_t operation, vg_lite_rectangle_t* rect)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_BLEND_MASKLAYER_API);
    DUMP_API_CALL(vg_lite_blend_masklayer, dst_masklayer, src_masklayer, operation, rect);
    VG_LITE_TRACE_API("vg_lite_blend_masklayer %p %p %d %p\n", dst_masklayer, src_masklayer, operation, rect);

#if gcFEATURE_VG_MASK
    vg_lite_error_t     error = VG_LITE_SUCCESS;
    vg_lite_matrix_t    matrix;
    vg_lite_filter_t    filter = VG_LITE_FILTER_POINT;
    vg_lite_rectangle_t area   = *rect;

    vg_lite_identity(&matrix);
    vg_lite_translate((vg_lite_float_t)rect->x, (vg_lite_float_t)rect->y, &matrix);

    switch (operation) {
    case VG_LITE_CLEAR_MASK:
        VG_LITE_RETURN_ERROR(vg_lite_clear(dst_masklayer, &area, 0x0));
        break;
    case VG_LITE_FILL_MASK:
        VG_LITE_RETURN_ERROR(vg_lite_clear(dst_masklayer, &area, (vg_lite_color_t)(0xFF << 24)));
        break;
    case VG_LITE_SET_MASK:
        area.x = 0;
        area.y = 0;
        VG_LITE_RETURN_ERROR(vg_lite_blit_rect(dst_masklayer, src_masklayer, &area, &matrix, VG_LITE_BLEND_NONE, 0,
                                               filter));
        break;
    case VG_LITE_UNION_MASK:
        area.x = 0;
        area.y = 0;
        VG_LITE_RETURN_ERROR(vg_lite_blit_rect(dst_masklayer, src_masklayer, &area, &matrix, VG_LITE_BLEND_SCREEN, 0,
                                               filter));
        break;
    case VG_LITE_INTERSECT_MASK:
        area.x = 0;
        area.y = 0;
        VG_LITE_RETURN_ERROR(vg_lite_blit_rect(dst_masklayer, src_masklayer, &area, &matrix, VG_LITE_BLEND_DST_IN, 0,
                                               filter));
        break;
    case VG_LITE_SUBTRACT_MASK:
        area.x = 0;
        area.y = 0;
        VG_LITE_RETURN_ERROR(vg_lite_blit_rect(dst_masklayer, src_masklayer, &area, &matrix, VG_LITE_BLEND_SUBTRACT, 0,
                                               filter));
        break;
    default:
        break;
    }

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_set_masklayer(vg_lite_buffer_t* masklayer, vg_lite_int32_t x, vg_lite_int32_t y)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_MASKLAYER_API);
    DUMP_API_CALL(vg_lite_set_masklayer, masklayer);
    VG_LITE_TRACE_API("vg_lite_set_masklayer %p\n", masklayer);

#if gcFEATURE_VG_MASK
    vg_lite_error_t error = VG_LITE_SUCCESS;

#if gcFEATURE_VG_NEW_ROI_MASK
    if (x < 0 || y < 0)
        return VG_LITE_INVALID_ARGUMENT;
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF2, y << 16 | x));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF3,
                                    GET_BUFFER_HEIGHT(masklayer) << 16 | GET_BUFFER_WIDTH(masklayer)));
#endif

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A14, masklayer->address));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A15, masklayer->stride));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000010));

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_render_masklayer(vg_lite_buffer_t* masklayer, vg_lite_mask_operation_t operation,
                                         vg_lite_path_t* path, vg_lite_fill_t fill_rule, vg_lite_color_t color,
                                         vg_lite_matrix_t* matrix)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_RENDER_MASKLAYER_API);
    DUMP_API_CALL(vg_lite_render_masklayer, masklayer, operation, path, fill_rule, color, matrix);
    VG_LITE_TRACE_API("vg_lite_render_masklayer %p %d %p %d %d %p\n", masklayer, operation, path, fill_rule, color,
                      matrix);

#if gcFEATURE_VG_MASK
    vg_lite_error_t error = VG_LITE_SUCCESS;

    if (!matrix) {
        matrix = &identity_mtx;
    }

    switch (operation) {
    case VG_LITE_CLEAR_MASK:
        VG_LITE_RETURN_ERROR(vg_lite_draw(masklayer, path, fill_rule, matrix, VG_LITE_BLEND_NONE, 0));
        break;
    case VG_LITE_FILL_MASK:
        VG_LITE_RETURN_ERROR(vg_lite_draw(masklayer, path, fill_rule, matrix, VG_LITE_BLEND_NONE,
                                          (vg_lite_color_t)(0xFF << 24)));
        break;
    case VG_LITE_SET_MASK:
        VG_LITE_RETURN_ERROR(vg_lite_draw(masklayer, path, fill_rule, matrix, VG_LITE_BLEND_NONE, color << 24));
        break;
    case VG_LITE_UNION_MASK:
        VG_LITE_RETURN_ERROR(vg_lite_draw(masklayer, path, fill_rule, matrix, VG_LITE_BLEND_SCREEN, color << 24));
        break;
    case VG_LITE_INTERSECT_MASK:
        VG_LITE_RETURN_ERROR(vg_lite_draw(masklayer, path, fill_rule, matrix, VG_LITE_BLEND_DST_IN, color << 24));
        break;
    case VG_LITE_SUBTRACT_MASK:
        VG_LITE_RETURN_ERROR(vg_lite_draw(masklayer, path, fill_rule, matrix, VG_LITE_BLEND_SUBTRACT, color << 24));
        break;
    default:
        break;
    }

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_destroy_masklayer(vg_lite_buffer_t* masklayer)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_DESTROY_MASKLAYER_API);
    DUMP_API_CALL(vg_lite_destroy_masklayer, masklayer);
    VG_LITE_TRACE_API("vg_lite_destroy_masklayer %p\n", masklayer);

#if gcFEATURE_VG_MASK
    vg_lite_error_t error = VG_LITE_SUCCESS;

#if DUMP_CAPTURE
    vglitemDUMP_BUFFER("masklayer", (size_t)masklayer->address, masklayer->memory, 0,
                       (masklayer->stride) * (GET_BUFFER_HEIGHT(masklayer)));
#endif

    VG_LITE_RETURN_ERROR(vg_lite_free(masklayer));

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_set_pixel_matrix(vg_lite_pixel_matrix_t matrix, vg_lite_pixel_channel_enable_t* channel)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_PIXEL_MATRIX_API);
    DUMP_API_CALL(vg_lite_set_pixel_matrix, matrix, channel);
    VG_LITE_TRACE_API("vg_lite_set_pixel_matrix %p (%d %d %d %d)\n", matrix, channel->enable_a, channel->enable_b,
                      channel->enable_g, channel->enable_r);

#if gcFEATURE_VG_PIXEL_MATRIX
    vg_lite_error_t error          = VG_LITE_SUCCESS;
    vg_lite_int16_t pix_matrix[20] = { 0 };
    vg_lite_int32_t i              = 0;

    s_context.matrix_enable = (channel->enable_a ? (1 << 7) : 0) | (channel->enable_r ? (1 << 23) : 0)
                              | (channel->enable_g ? (1 << 22) : 0) | (channel->enable_b ? (1 << 21) : 0);

    if (s_context.matrix_enable) {
        for (i = 0; i < 20; i++) {
            if (matrix[i] > 127.0f || matrix[i] < -128.0f) {
                return VG_LITE_INVALID_ARGUMENT;
            }
            pix_matrix[i] = (vg_lite_int16_t)(matrix[i] * 256);
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0ADE + i, pix_matrix[i]));
        }
    }

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_gaussian_filter(vg_lite_float_t w0, vg_lite_float_t w1, vg_lite_float_t w2)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GAUSSIAN_FILTER_API);
    DUMP_API_CALL(vg_lite_gaussian_filter, w0, w1, w2);
    VG_LITE_TRACE_API("vg_lite_gaussian_filter %f %f %f\n", w0, w1, w2);

#if gcFEATURE_VG_GAUSSIAN_BLUR
    vg_lite_error_t error = VG_LITE_SUCCESS;

    if (fabsf(w0 + 4 * w1 + 4 * w2 - 1.0f) > 0.000001f || w0 < 0 || w1 < 0 || w2 < 0)
        return VG_LITE_INVALID_ARGUMENT;
#if (CHIPID == 0X555)
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AD4 + 1, (vg_lite_uint32_t)(w1 * 1024)));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AD6 + 1, (vg_lite_uint32_t)(w2 * 1024)));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AD2 + 1,
                                    (vg_lite_uint32_t)(1024 - floor(w1 * 1024) * 4 - floor(w2 * 1024) * 4)));
#else
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AD4 + 1, (vg_lite_uint32_t)(w1 * 256)));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AD6 + 1, (vg_lite_uint32_t)(w2 * 256)));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AD2 + 1,
                                    (vg_lite_uint32_t)(256 - floor(w1 * 256) * 4 - floor(w2 * 256) * 4)));
#endif

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

#if gcFEATURE_VG_NEW_ROI_MASK && gcFEATURE_VG_ROI_SCISSOR_LAYER
static vg_lite_error_t findMinBoundingRect(vg_lite_rectangle_t* rects, vg_lite_buffer_t* target, vg_lite_uint32_t nums,
                                           vg_lite_rectangle_t* boundingRect)
{
    if (nums == 0 || rects == NULL || target == NULL || boundingRect == NULL) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    vg_lite_int32_t minX  = 0x7fffffff;
    vg_lite_int32_t minY  = 0x7fffffff;
    vg_lite_int32_t maxX  = 0;
    vg_lite_int32_t maxY  = 0;
    vg_lite_int32_t found = 0;

    for (vg_lite_int32_t i = 0; i < (vg_lite_int32_t)nums; i++) {
        if (rects[i].width <= 0 || rects[i].height <= 0) {
            continue;
        }
        int64_t x0 = (int64_t)rects[i].x;
        int64_t y0 = (int64_t)rects[i].y;
        int64_t x1 = x0 + (int64_t)rects[i].width;
        int64_t y1 = y0 + (int64_t)rects[i].height;

        /* Clamp to target bounds. */
        if (x0 < 0)
            x0 = 0;
        if (y0 < 0)
            y0 = 0;
        if (x1 > (int64_t)GET_BUFFER_WIDTH(target))
            x1 = (int64_t)GET_BUFFER_WIDTH(target);
        if (y1 > (int64_t)GET_BUFFER_HEIGHT(target))
            y1 = (int64_t)GET_BUFFER_HEIGHT(target);

        if (x1 <= x0 || y1 <= y0) {
            continue;
        }

        if ((vg_lite_int32_t)x0 < minX)
            minX = (vg_lite_int32_t)x0;
        if ((vg_lite_int32_t)y0 < minY)
            minY = (vg_lite_int32_t)y0;
        if ((vg_lite_int32_t)x1 > maxX)
            maxX = (vg_lite_int32_t)x1;
        if ((vg_lite_int32_t)y1 > maxY)
            maxY = (vg_lite_int32_t)y1;
        found = 1;
    }
    if (!found) {
        return VG_LITE_INVALID_ARGUMENT;
    }
    boundingRect->x      = minX;
    boundingRect->y      = minY;
    boundingRect->width  = maxX - minX;
    boundingRect->height = maxY - minY;
    return VG_LITE_SUCCESS;
}
#endif

vg_lite_error_t vg_lite_scissor_rects(vg_lite_buffer_t* target, vg_lite_uint32_t nums, vg_lite_rectangle_t rect[])
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SCISSOR_RECTS_API);
    DUMP_API_CALL(vg_lite_scissor_rects, target, nums, rect);

#if gcFEATURE_VG_MASK
    vg_lite_error_t     error = VG_LITE_SUCCESS;
    vg_lite_rectangle_t rect_clamp, rect_draw;
    vg_lite_int32_t     left_x, right_x, left_len, middle_len, right_len, stride, j, max_x, max_y;
    vg_lite_uint8_t     alpha;
    vg_lite_uint32_t    i;
#if gcFEATURE_VG_NEW_ROI_MASK && gcFEATURE_VG_ROI_SCISSOR_LAYER
    vg_lite_rectangle_t rect_scissor_layer;
#endif

    VG_LITE_TRACE_API("vg_lite_scissor_rects %d %p\n", nums, rect);
    for (i = 0; i < nums; i++) {
        VG_LITE_TRACE_API("    Rect(%d, %d, %d, %d)\n", rect[i].x, rect[i].y, rect[i].width, rect[i].height);
    }

    // initial range
    if (nums == 0 && rect != NULL) {
        s_context.scissor_layer_range[0] = 0;
        s_context.scissor_layer_range[1] = 0;
        s_context.scissor_layer_range[2] = 0;
        s_context.scissor_layer_range[3] = 0;
    }
    else if (nums > 0 && rect != NULL) {
        s_context.scissor_layer_range[0] = rect[0].x;
        s_context.scissor_layer_range[1] = rect[0].y;
        s_context.scissor_layer_range[2] = rect[0].x + rect[0].width;
        s_context.scissor_layer_range[3] = rect[0].y + rect[0].height;
    }
    else
        return VG_LITE_INVALID_ARGUMENT;

    /* Record scissor enable flag and disable scissor. */
    vg_lite_uint8_t enable   = (vg_lite_uint8_t)s_context.scissor_enable;
    s_context.scissor_enable = 0;

#if gcFEATURE_VG_NEW_ROI_MASK && gcFEATURE_VG_ROI_SCISSOR_LAYER
    vg_lite_error_t br_err = findMinBoundingRect(rect, target, nums, &rect_scissor_layer);
    if (br_err != VG_LITE_SUCCESS) {
        rect_scissor_layer.x      = 0;
        rect_scissor_layer.y      = 0;
        rect_scissor_layer.width  = GET_BUFFER_WIDTH(target);
        rect_scissor_layer.height = GET_BUFFER_HEIGHT(target);
    }
    vg_lite_int32_t req_w = (rect_scissor_layer.width + 7) / 8;
    vg_lite_int32_t req_h = rect_scissor_layer.height;
#else
    vg_lite_int32_t req_w = (GET_BUFFER_WIDTH(target) + 7) / 8;
    vg_lite_int32_t req_h = GET_BUFFER_HEIGHT(target);
#endif

    /* Free the old scissor layer if its size is too small for target */
    if (s_context.scissor_layer
        && ((GET_BUFFER_WIDTH(s_context.scissor_layer) < req_w)
            || (GET_BUFFER_HEIGHT(s_context.scissor_layer) < req_h))) {
        vg_lite_free(s_context.scissor_layer);
        vg_lite_os_free(s_context.scissor_layer);
        s_context.scissor_layer = NULL;
    }

    /* Allocate if scissor layer is NULL */
    if (s_context.scissor_layer == NULL) {
        s_context.scissor_layer = (vg_lite_buffer_t*)vg_lite_os_malloc(sizeof(vg_lite_buffer_t));
        if (!s_context.scissor_layer) {
            return VG_LITE_OUT_OF_RESOURCES;
        }

        memset(s_context.scissor_layer, 0, sizeof(vg_lite_buffer_t));
        s_context.scissor_layer->scissor_buffer = 1;

        s_context.scissor_layer->width  = req_w;
        s_context.scissor_layer->height = req_h;
        s_context.scissor_layer->format = VG_LITE_A8;
        VG_LITE_RETURN_ERROR(vg_lite_allocate(s_context.scissor_layer));
    }
    s_context.scissor_layer->scissor_buffer = 1;

    /* Clear scissor layer*/
    VG_LITE_RETURN_ERROR(vg_lite_clear(s_context.scissor_layer, NULL, 0x00000000));
    vg_lite_finish();

#if gcFEATURE_VG_NEW_ROI_MASK && gcFEATURE_VG_ROI_SCISSOR_LAYER
    max_x = rect_scissor_layer.width;
    max_y = rect_scissor_layer.height;
#else
    max_x = GET_BUFFER_WIDTH(s_context.scissor_layer) * 8;
    max_y = GET_BUFFER_HEIGHT(s_context.scissor_layer);
#endif
    /* Draw rectangle to scissor layer, one bit data of scissor layer corresponds to one pixel. */
    /* Clear at first. */
    for (i = 0; i < nums; ++i) {
#if gcFEATURE_VG_NEW_ROI_MASK && gcFEATURE_VG_ROI_SCISSOR_LAYER
        /* Clamp the rect relative to the scissor_layer coordinates. */
        int64_t rx0 = (int64_t)rect[i].x;
        int64_t ry0 = (int64_t)rect[i].y;
        int64_t rx1 = rx0 + (int64_t)rect[i].width;
        int64_t ry1 = ry0 + (int64_t)rect[i].height;

        int64_t sx0 = (int64_t)rect_scissor_layer.x;
        int64_t sy0 = (int64_t)rect_scissor_layer.y;
        int64_t sx1 = sx0 + (int64_t)rect_scissor_layer.width;
        int64_t sy1 = sy0 + (int64_t)rect_scissor_layer.height;

        int64_t ix0 = (rx0 > sx0) ? rx0 : sx0;
        int64_t iy0 = (ry0 > sy0) ? ry0 : sy0;
        int64_t ix1 = (rx1 < sx1) ? rx1 : sx1;
        int64_t iy1 = (ry1 < sy1) ? ry1 : sy1;

        if (rect[i].width <= 0 || rect[i].height <= 0 || ix1 <= ix0 || iy1 <= iy0) {
            rect_clamp.x = rect_clamp.y = rect_clamp.width = rect_clamp.height = 0;
        }
        else {
            /* Convert to coordinates relative to the scissor layer origin. */
            rect_clamp.x      = (vg_lite_int32_t)(ix0 - sx0);
            rect_clamp.y      = (vg_lite_int32_t)(iy0 - sy0);
            rect_clamp.width  = (vg_lite_int32_t)(ix1 - ix0);
            rect_clamp.height = (vg_lite_int32_t)(iy1 - iy0);
        }
#else
        /* Clamp the rect */
        memcpy(&rect_clamp, &rect[i], sizeof(vg_lite_rectangle_t));
        {
            if (rect_clamp.x < 0) {
                rect_clamp.width += rect_clamp.x;
                rect_clamp.x = 0;
            }

            if (rect_clamp.y < 0) {
                rect_clamp.height += rect_clamp.y;
                rect_clamp.y = 0;
            }

            if (rect_clamp.x >= max_x || rect_clamp.y >= max_y || rect_clamp.width <= 0 || rect_clamp.height <= 0) {
                rect_clamp.x = rect_clamp.y = rect_clamp.width = rect_clamp.height = 0;
            }
            if (rect_clamp.x + rect_clamp.width > max_x) {
                rect_clamp.width = max_x - rect_clamp.x;
            }
            if (rect_clamp.y + rect_clamp.height > max_y) {
                rect_clamp.height = max_y - rect_clamp.y;
            }
        }

#endif
        if (rect_clamp.width <= 0 || rect_clamp.height <= 0)
            continue;

        if (((rect_clamp.x + rect_clamp.width) >> 3) != (rect_clamp.x >> 3)) {
            /* Split the rect */
            left_x     = (rect_clamp.x % 8 == 0) ? rect_clamp.x : ((rect_clamp.x + 7) & 0xFFFFFFF8);
            right_x    = (rect_clamp.x + rect_clamp.width) & 0xFFFFFFF8;
            middle_len = right_x - left_x;

            /* Draw middle rect */
            if (middle_len) {
                rect_draw.x      = left_x / 8;
                rect_draw.y      = rect_clamp.y;
                rect_draw.width  = middle_len / 8;
                rect_draw.height = rect_clamp.height;
                VG_LITE_RETURN_ERROR(vg_lite_clear(s_context.scissor_layer, &rect_draw, 0xFFFFFFFF));
            }
        }

        // update scissor_layer_range
        if (i != 0) {
            s_context.scissor_layer_range[0] = MIN(rect[i].x, s_context.scissor_layer_range[0]);
            s_context.scissor_layer_range[1] = MIN(rect[i].y, s_context.scissor_layer_range[1]);
            s_context.scissor_layer_range[2] = MAX(rect[i].x + rect[i].width, s_context.scissor_layer_range[2]);
            s_context.scissor_layer_range[3] = MAX(rect[i].y + rect[i].height, s_context.scissor_layer_range[3]);
        }
    }
    VG_LITE_RETURN_ERROR(vg_lite_frame_delimiter(VG_LITE_FRAME_END_FLAG, 1));

    /* write */
    for (i = 0; i < nums; ++i) {
#if gcFEATURE_VG_NEW_ROI_MASK && gcFEATURE_VG_ROI_SCISSOR_LAYER
        /* Clamp the rect relative to the scissor_layer coordinates. */
        int64_t rx0 = (int64_t)rect[i].x;
        int64_t ry0 = (int64_t)rect[i].y;
        int64_t rx1 = rx0 + (int64_t)rect[i].width;
        int64_t ry1 = ry0 + (int64_t)rect[i].height;

        int64_t sx0 = (int64_t)rect_scissor_layer.x;
        int64_t sy0 = (int64_t)rect_scissor_layer.y;
        int64_t sx1 = sx0 + (int64_t)rect_scissor_layer.width;
        int64_t sy1 = sy0 + (int64_t)rect_scissor_layer.height;

        int64_t ix0 = (rx0 > sx0) ? rx0 : sx0;
        int64_t iy0 = (ry0 > sy0) ? ry0 : sy0;
        int64_t ix1 = (rx1 < sx1) ? rx1 : sx1;
        int64_t iy1 = (ry1 < sy1) ? ry1 : sy1;

        if (rect[i].width <= 0 || rect[i].height <= 0 || ix1 <= ix0 || iy1 <= iy0) {
            rect_clamp.x = rect_clamp.y = rect_clamp.width = rect_clamp.height = 0;
        }
        else {
            /* Convert to coordinates relative to the scissor layer origin. */
            rect_clamp.x      = (vg_lite_int32_t)(ix0 - sx0);
            rect_clamp.y      = (vg_lite_int32_t)(iy0 - sy0);
            rect_clamp.width  = (vg_lite_int32_t)(ix1 - ix0);
            rect_clamp.height = (vg_lite_int32_t)(iy1 - iy0);
        }
#else
        /* Clamp the rect */
        memcpy(&rect_clamp, &rect[i], sizeof(vg_lite_rectangle_t));
        {
            if (rect_clamp.x < 0) {
                rect_clamp.width += rect_clamp.x;
                rect_clamp.x = 0;
            }

            if (rect_clamp.y < 0) {
                rect_clamp.height += rect_clamp.y;
                rect_clamp.y = 0;
            }
            if (rect_clamp.x >= max_x || rect_clamp.y >= max_y || rect_clamp.width <= 0 || rect_clamp.height <= 0) {
                rect_clamp.x = rect_clamp.y = rect_clamp.width = rect_clamp.height = 0;
            }
            if (rect_clamp.x + rect_clamp.width > max_x) {
                rect_clamp.width = max_x - rect_clamp.x;
            }
            if (rect_clamp.y + rect_clamp.height > max_y) {
                rect_clamp.height = max_y - rect_clamp.y;
            }
        }

#endif
        if (rect_clamp.width <= 0 || rect_clamp.height <= 0)
            continue;

        if (((rect_clamp.x + rect_clamp.width) >> 3) == (rect_clamp.x >> 3)) {
            rect_draw.x      = rect_clamp.x / 8;
            rect_draw.y      = rect_clamp.y;
            rect_draw.width  = 1;
            rect_draw.height = rect_clamp.height;
            alpha  = (vg_lite_uint8_t)(((vg_lite_uint8_t)(0xff >> (8 - rect_clamp.width))) << (rect_clamp.x % 8));
            stride = s_context.scissor_layer->stride;
            for (j = rect_draw.y; j < rect_draw.height + rect_draw.y; ++j) {
                ((vg_lite_uint8_t*)s_context.scissor_layer->memory)[j * stride + rect_draw.x] |= alpha;
            }
        }
        else {
            /* Split the rect */
            left_x    = (rect_clamp.x % 8 == 0) ? rect_clamp.x : ((rect_clamp.x + 7) & 0xFFFFFFF8);
            right_x   = (rect_clamp.x + rect_clamp.width) & 0xFFFFFFF8;
            left_len  = left_x - rect_clamp.x;
            right_len = rect_clamp.x + rect_clamp.width - right_x;

            /* Draw left rect */
            if (left_len) {
                rect_draw.x      = rect_clamp.x / 8;
                rect_draw.y      = rect_clamp.y;
                rect_draw.width  = 1;
                rect_draw.height = rect_clamp.height;
                alpha            = (vg_lite_uint8_t)(0xff << (8 - left_len));
                stride           = s_context.scissor_layer->stride;
                for (j = rect_draw.y; j < rect_draw.height + rect_draw.y; ++j) {
                    ((vg_lite_uint8_t*)s_context.scissor_layer->memory)[j * stride + rect_draw.x] |= alpha;
                }
            }

            /* Draw right rect */
            if (right_len) {
                rect_draw.x      = (rect_clamp.x + rect_clamp.width - right_len) / 8;
                rect_draw.y      = rect_clamp.y;
                rect_draw.width  = 1;
                rect_draw.height = rect_clamp.height;
                alpha            = (vg_lite_uint8_t)(0xff >> (8 - right_len));
                stride           = s_context.scissor_layer->stride;
                for (j = rect_draw.y; j < rect_draw.height + rect_draw.y; ++j) {
                    ((vg_lite_uint8_t*)s_context.scissor_layer->memory)[j * stride + rect_draw.x] |= alpha;
                }
            }
        }
    }

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A16, s_context.scissor_layer->address));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A17, s_context.scissor_layer->stride));
#if gcFEATURE_VG_NEW_ROI_MASK
#if gcFEATURE_VG_ROI_SCISSOR_LAYER
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF4, (rect_scissor_layer.y << 16) | rect_scissor_layer.x));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF5, (rect_scissor_layer.height) << 16 | rect_scissor_layer.width));
#else
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF4, 0x0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF5, max_y << 16 | max_x));
#endif
#endif
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000100));
    VG_LITE_RETURN_ERROR(vg_lite_finish());
    s_context.scissor_enable = enable;
    s_context.scissor_dirty  = 1;

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_set_mirror(vg_lite_orientation_t orientation)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_MIRROR_API);
    DUMP_API_CALL(vg_lite_set_mirror, orientation);
    VG_LITE_TRACE_API("vg_lite_set_mirror %d\n", orientation);

#if gcFEATURE_VG_MIRROR
    vg_lite_error_t error = VG_LITE_SUCCESS;

    s_context.mirror_orient = orientation;
    s_context.mirror_dirty  = 1;

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_set_gamma(vg_lite_gamma_conversion_t gamma_value)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_GAMMA_API);
    DUMP_API_CALL(vg_lite_set_gamma, gamma_value);
    VG_LITE_TRACE_API("vg_lite_set_gamma %d\n", gamma_value);

#if gcFEATURE_VG_GAMMA
    vg_lite_error_t error = VG_LITE_SUCCESS;

    s_context.gamma_value = gamma_value << 12;
    s_context.gamma_dirty = 1;

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

static vg_lite_uint32_t gamma_value_from_src_dest(void)
{
    return (s_context.gamma_src == 0 && s_context.gamma_dst == 1)   ? 0x00002000
           : (s_context.gamma_src == 1 && s_context.gamma_dst == 0) ? 0x00001000
                                                                    : 0x00000000;
}

static vg_lite_void gamma_apply_if_needed(vg_lite_uint32_t gamma_value)
{
    if (s_context.gamma_dirty == 0 && gamma_value != s_context.gamma_value) {
        s_context.gamma_value = gamma_value;
        s_context.gamma_dirty = 1;
    }
}

/* Set s_context.gamma_value base on target buffer */
vg_lite_void set_gamma_dest_only(vg_lite_buffer_t* target, vg_lite_int32_t stencil)
{
    vg_lite_uint32_t gamma_value = 0;

    /* Set gamma configuration of source buffer */
    /* Openvg paintcolor defaults to SRGB */
    s_context.gamma_src = 1;

    /* Set gamma configuration of dst buffer */
    s_context.gamma_dst = query_format_has_gamma(target->format);
    gamma_value         = gamma_value_from_src_dest();

    if (stencil && target->image_mode == VG_LITE_STENCIL_MODE) {
        s_context.gamma_stencil = gamma_value;
        gamma_value             = 0x00000000;
    }

    gamma_apply_if_needed(gamma_value);
}

/* Set s_context.gamma_value base on source and target buffers */
vg_lite_void get_st_gamma_src_dest(vg_lite_buffer_t* source, vg_lite_buffer_t* target)
{
    vg_lite_uint32_t gamma_value;

    s_context.gamma_src = query_format_has_gamma(source->format);
    s_context.gamma_dst = query_format_has_gamma(target->format);
    gamma_value         = gamma_value_from_src_dest();

    if (source->image_mode == VG_LITE_STENCIL_MODE) {
        if (source->paintType == VG_LITE_PAINT_PATTERN || source->paintType == VG_LITE_PAINT_RADIAL_GRADIENT
            || source->paintType == VG_LITE_PAINT_LINEAR_GRADIENT) {
            gamma_value = s_context.gamma_stencil;
        }
        else if (source->paintType == VG_LITE_PAINT_COLOR && s_context.gamma_dst == 0) {
            gamma_value = 0x00001000;
        }
        else {
            gamma_value = 0x00000000;
        }
    }

    gamma_apply_if_needed(gamma_value);
}

/* Set s_context.gamma_value base on source and target buffers */
vg_lite_void save_st_gamma_src_dest(vg_lite_buffer_t* source, vg_lite_buffer_t* target)
{
    vg_lite_uint32_t gamma_value;

    s_context.gamma_src = query_format_has_gamma(source->format);
    s_context.gamma_dst = query_format_has_gamma(target->format);
    gamma_value         = gamma_value_from_src_dest();

    if (target->image_mode == VG_LITE_STENCIL_MODE) {
        s_context.gamma_stencil = gamma_value;
        gamma_value             = 0x00000000;
    }

    gamma_apply_if_needed(gamma_value);
}

vg_lite_error_t vg_lite_enable_color_transform()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_ENABLE_COLOR_TRANSFORM_API);
    DUMP_API_CALL(vg_lite_enable_color_transform);
    VG_LITE_TRACE_API("vg_lite_enable_color_transform\n");

    return feature_enable_color_transform(&s_context);
}

vg_lite_error_t vg_lite_disable_color_transform()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_DISABLE_COLOR_TRANSFORM_API);
    DUMP_API_CALL(vg_lite_disable_color_transform);
    VG_LITE_TRACE_API("vg_lite_disable_color_transform\n");

    return feature_disable_color_transform(&s_context);
}

vg_lite_error_t vg_lite_set_color_transform(vg_lite_color_transform_t* values)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_COLOR_TRANSFORM_API);
    DUMP_API_CALL(vg_lite_enable_color_transform);
    VG_LITE_TRACE_API("vg_lite_set_color_transform %p\n", values);

    return feature_set_color_transform(&s_context, values);
}

/****************** FLEXA Support ***************/

vg_lite_error_t vg_lite_flexa_enable(vg_lite_bool_t enable)
{
    DUMP_API_CALL(vg_lite_flexa_enable);
    VG_LITE_TRACE_API("vg_lite_flexa_enable(%d)\n", enable);

#if gcFEATURE_VG_FLEXA
    vg_lite_error_t             error      = VG_LITE_SUCCESS;
    vg_lite_kernel_flexa_info_t flexa_data = { 0 };

    if (enable) {
        flexa_data.sync_mode = s_context.sync_mode = BIT(1);
        flexa_data.mesh_size                       = 0;
        VG_LITE_RETURN_ERROR(vglite_kernel_flexa_enable(&flexa_data));
    }
    else {
        flexa_data.sync_mode = s_context.sync_mode = BIT(0);
        flexa_data.stream_id = s_context.stream_id = 0;
        flexa_data.sbi_mode = s_context.sbi_mode = 0x0;
        flexa_data.start_flag = s_context.start_flag = 0x0;
        flexa_data.stop_flag = s_context.stop_flag = 0x0;
        flexa_data.reset_flag = s_context.reset_flag = 0x0;
        VG_LITE_RETURN_ERROR(vglite_kernel_flexa_disable(&flexa_data));
    }

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_flexa_set_stream(vg_lite_flexa_role_t role, vg_lite_flexa_config_t* flexa_cfg,
                                         vg_lite_buffer_t* buffer)
{
    DUMP_API_CALL(vg_lite_flexa_set_stream);
#if gcFEATURE_VG_FLEXA
    vg_lite_error_t             error      = VG_LITE_SUCCESS;
    vg_lite_kernel_flexa_info_t flexa_data = { 0 };

    flexa_data.sbi_mode = s_context.sbi_mode = 0x1;
    flexa_data.segment_address = s_context.segment_address = buffer->address;
    flexa_data.segment_count = s_context.segment_count = flexa_cfg->seg_count;
    flexa_data.segment_size = s_context.segment_size = flexa_cfg->seg_size;
    flexa_data.mesh_size                             = 0;
    flexa_data.plane1_stream_id                      = flexa_cfg->plane1_stream_id << 1;
    flexa_data.start_flag = s_context.start_flag = BIT(9);
    flexa_data.reset_flag = s_context.reset_flag = flexa_cfg->offset_reset_mode << 10;
    flexa_data.segment_offset = s_context.segment_offset = flexa_cfg->seg_offset;

    if (role == VG_LITE_FLEXA_ROLE_PRODUCER) {
        flexa_data.producer0_start_timeout_mode = s_context.producer0_init_timeout_mode =
            flexa_cfg->init_timeout_mode << 12;
        flexa_data.producer0_request_timeout_mode = s_context.producer0_runtime_timeout_mode =
            flexa_cfg->runtime_timeout_mode << 14;
        flexa_data.producer0_consumer_id = s_context.producer0_consumer_id = flexa_cfg->consumer_id << 16;

        switch (buffer->format) {
        case VG_LITE_NV12:
        case VG_LITE_ANV12:
        case VG_LITE_NV16:
        case VG_LITE_NV24:
            if (!flexa_cfg->coupled_seg0_enable) {
                VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_producer_address(&flexa_data));
                /* Dual-stream mode: P1 = UV plane (independent stream), skipped in coupled mode */
                flexa_data.stream_id                    = flexa_cfg->plane2_stream_id << 1;
                flexa_data.producer1_start_timeout_mode = s_context.producer1_init_timeout_mode =
                    flexa_cfg->init_timeout_mode << 12;
                flexa_data.producer1_request_timeout_mode = s_context.producer1_runtime_timeout_mode =
                    flexa_cfg->runtime_timeout_mode << 14;
                flexa_data.producer1_consumer_id = s_context.producer1_consumer_id = flexa_cfg->consumer_id << 16;
                flexa_data.segment_address = s_context.segment_address = buffer->yuv.uv_planar;
                if (buffer->format == VG_LITE_NV16)
                    flexa_data.segment_size = s_context.segment_size = flexa_cfg->seg_size;
                else if (buffer->format == VG_LITE_NV24)
                    flexa_data.segment_size = s_context.segment_size = flexa_cfg->seg_size * 2;
                else
                    flexa_data.segment_size = s_context.segment_size = flexa_cfg->seg_size / 2;
                VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_producer1_address(&flexa_data));
            }
            break;

        default:
            VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_producer_address(&flexa_data));
            break;
        }

        /* Coupled mode: plane 2 bound to producer0 stream.
         * Plane 2 address is derived from the main buffer: buffer->yuv.uv_planar */
        if (flexa_cfg->coupled_seg0_enable) {
            flexa_data.coupled_seg0_address = s_context.segment_address = buffer->yuv.uv_planar;
            flexa_data.coupled_seg0_size = s_context.segment_size = flexa_cfg->coupled_seg0.seg_size;
            flexa_data.coupled_seg0_offset = s_context.segment_offset = flexa_cfg->coupled_seg0.seg_offset;
            flexa_data.coupled_seg0_enable                            = 1;
            VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_producer0_coupled_segment(&flexa_data));
        }
    }
    else { /* VG_LITE_FLEXA_ROLE_CONSUMER */
        flexa_data.plane2_stream_id             = flexa_cfg->plane2_stream_id << 1;
        flexa_data.consumer1_start_timeout_mode = s_context.consumer1_init_timeout_mode =
            flexa_cfg->init_timeout_mode << 12;
        flexa_data.consumer1_request_timeout_mode = s_context.consumer1_runtime_timeout_mode =
            flexa_cfg->runtime_timeout_mode << 14;
        flexa_data.consumer1_consumer_id = s_context.consumer1_consumer_id = flexa_cfg->consumer_id << 16;
        flexa_data.consumer0_start_timeout_mode                            = s_context.consumer0_init_timeout_mode =
            flexa_cfg->init_timeout_mode << 12;
        flexa_data.consumer0_request_timeout_mode = s_context.consumer0_runtime_timeout_mode =
            flexa_cfg->runtime_timeout_mode << 14;
        flexa_data.consumer0_consumer_id = s_context.consumer0_consumer_id = flexa_cfg->consumer_id << 16;

        switch (buffer->format) {
        case VG_LITE_NV12:
        case VG_LITE_ANV12:
        case VG_LITE_NV16:
        case VG_LITE_NV24:
            flexa_data.consumer0_set = 1;
            flexa_data.consumer1_set = 0 << 1;
            if (!flexa_cfg->coupled_seg0_enable) {
                /* Dual-consumer mode: C1 = Y plane, C0 = UV plane (independent streams) */
                VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_distribute_consumer1(&flexa_data));
                flexa_data.segment_address = s_context.segment_address = buffer->yuv.uv_planar;
                if (buffer->format == VG_LITE_NV16)
                    flexa_data.segment_size = s_context.segment_size = flexa_cfg->seg_size;
                else if (buffer->format == VG_LITE_NV24)
                    flexa_data.segment_size = s_context.segment_size = flexa_cfg->seg_size * 2;
                else
                    flexa_data.segment_size = s_context.segment_size = flexa_cfg->seg_size / 2;
                VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_distribute_consumer0(&flexa_data));
            }
            break;
        case VG_LITE_AYUY2:
        case VG_LITE_ABGR8565_PLANAR:
        case VG_LITE_BGRA5658_PLANAR:
        case VG_LITE_ARGB8565_PLANAR:
        case VG_LITE_RGBA5658_PLANAR:
            flexa_data.consumer0_set = 1;
            flexa_data.consumer1_set = 0 << 1;
            VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_distribute_consumer1(&flexa_data));
            flexa_data.segment_address = s_context.segment_address = buffer->yuv.alpha_planar;
            flexa_data.segment_size = s_context.segment_size = flexa_cfg->seg_size / 2;
            VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_distribute_consumer0(&flexa_data));
            break;
        case VG_LITE_YV12:
        case VG_LITE_YV16:
        case VG_LITE_YV24:
            flexa_data.consumer0_set = 1;
            flexa_data.consumer1_set = 0 << 1;
            if (!(flexa_cfg->coupled_seg0_enable && flexa_cfg->coupled_seg1_enable)) {
                /* Coupled 3-planar: C1 主段 = Y; U -> coupled seg0(uv_planar), V -> coupled seg1(v_planar)
                 * Dual-stream(C0+C1) has  only 2 plane slots, 3 planes must be coupled */
                return VG_LITE_NOT_SUPPORT;
            }
            break;
        default:
            VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_consumer1_address(&flexa_data));
            break;
        }

        /* Coupled segments: seg0 = plane 2, seg1 = plane 3.
         * Addresses derived from the main buffer:
         *   seg0 = buffer->yuv.uv_planar, seg1 = buffer->yuv.v_planar */
        if (flexa_cfg->coupled_seg0_enable) {
            flexa_data.coupled_seg0_address = s_context.segment_address = buffer->yuv.uv_planar;
            flexa_data.coupled_seg0_size = s_context.segment_size = flexa_cfg->coupled_seg0.seg_size;
            flexa_data.coupled_seg0_offset = s_context.segment_offset = flexa_cfg->coupled_seg0.seg_offset;
            flexa_data.coupled_seg0_enable                            = 1;
        }
        if (flexa_cfg->coupled_seg1_enable) {
            flexa_data.coupled_seg1_address = s_context.segment_address = buffer->yuv.v_planar;
            flexa_data.coupled_seg1_size = s_context.segment_size = flexa_cfg->coupled_seg1.seg_size;
            flexa_data.coupled_seg1_offset = s_context.segment_offset = flexa_cfg->coupled_seg1.seg_offset;
            flexa_data.coupled_seg1_enable                            = 1;
        }
        if (flexa_data.coupled_seg0_enable || flexa_data.coupled_seg1_enable) {
            VG_LITE_RETURN_ERROR(vglite_kernel_flexa_set_consumer1_coupled_segment(&flexa_data));
        }
    }

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_flexa_stop(vg_lite_flexa_role_t role, vg_lite_flexa_config_t* flexa_cfg)
{
    DUMP_API_CALL(vg_lite_flexa_stop);
    VG_LITE_TRACE_API("vg_lite_flexa_stop(%d)\n", role);

#if gcFEATURE_VG_FLEXA
    vg_lite_error_t             error      = VG_LITE_SUCCESS;
    vg_lite_kernel_flexa_info_t flexa_data = { 0 };

    flexa_data.stop_flag = s_context.stop_flag = BIT(11);

    if (role == VG_LITE_FLEXA_ROLE_PRODUCER) {
        VG_LITE_RETURN_ERROR(vglite_kernel_flexa_stop_producer(&flexa_data));
    }
    else {
        VG_LITE_RETURN_ERROR(vglite_kernel_flexa_stop_consumer(&flexa_data));
    }

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}
