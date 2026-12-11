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
#include "vg_lite_command.h"
#include "vg_lite_interface.h"
#else
#include "vg3d_command.h"
#include "vg3d_interface.h"
#include "vg3d_register.h"
#endif

#if gcFEATURE_VG_CONIC_GRADIENT
#include "vg_lite_atan.h"

#if !CONIC_ATAN_RUNTIME_CONFIG
/* Bind unsuffixed aliases to the single table emitted for CONIC_ATAN_TEX_SIZE. */
#define _CONIC_CAT2(a, b) a##b
#define _CONIC_CAT(a, b)  _CONIC_CAT2(a, b)
#define CONIC_ATAN_REF_TABLE   _CONIC_CAT(conic_atan_ref_,  CONIC_ATAN_TEX_SIZE)
#define CONIC_ATAN_QMAP_TABLE  _CONIC_CAT(conic_atan_qmap_, CONIC_ATAN_TEX_SIZE)
#define CONIC_ATAN_IDX_TABLE   _CONIC_CAT(conic_atan_idx_,  CONIC_ATAN_TEX_SIZE)
#endif

/* View onto the currently-active atan LUTs; populated once per bake. */
typedef struct
{
    vg_lite_uint32_t       tsz;
    vg_lite_uint8_t        quarter;
    const vg_lite_uint8_t* idx_flat; /* full-LUT table, or NULL */
    const vg_lite_uint8_t* ref_flat; /* quarter path ref table, or NULL */
    vg_lite_uint32_t       ref_stride;
    const vg_lite_uint8_t (*qmap)[64]; /* quarter path qmap table, or NULL */
} conic_lut_view_t;
#endif

/* Global context variables and feature table. */
vg_lite_context_t s_context     = { 0 };
vg_lite_uint32_t  submit_flag   = 0;
vg_lite_char      dump_api_flag = 1;

#if gcFEATURE_VG_SINGLE_COMMAND_BUFFER
vg_lite_uint32_t command_buffer_size = VG_LITE_COMMAND_BUFFER_SIZE * 2;
#else
vg_lite_uint32_t command_buffer_size = VG_LITE_COMMAND_BUFFER_SIZE;
#endif

#if VG_3D_ENABLE
uint32_t shared_command_buffer_size = VG_GL_SHARED_COMMAND_BUFFER_SIZE;
#endif

// clang-format off
vg_lite_matrix_t    identity_mtx = {
        {
            { 1.0f, 0.0f, 0.0f },
            { 0.0f, 1.0f, 0.0f },
            { 0.0f, 0.0f, 1.0f }
        },
        1.0f, 1.0f, 0.0f
    };

/* Initialize the feature table of a chip. */
vg_lite_ftable_t    s_ftable = {
    {
        gcFEATURE_VG_IM_INDEX_FORMAT,
        gcFEATURE_VG_SCISSOR,
        gcFEATURE_VG_BORDER_CULLING,
        gcFEATURE_VG_RGBA2_FORMAT,
        gcFEATURE_VG_QUALITY_8X,
        gcFEATURE_VG_IM_FASTCLEAR,
        gcFEATURE_VG_RADIAL_GRADIENT,
        gcFEATURE_VG_GLOBAL_ALPHA,
        gcFEATURE_VG_RGBA8_ETC2_EAC,
        gcFEATURE_VG_COLOR_KEY,
        gcFEATURE_VG_DOUBLE_IMAGE,
        gcFEATURE_VG_YUV_OUTPUT,
        gcFEATURE_VG_FLEXA,
        gcFEATURE_VG_24BIT,
        gcFEATURE_VG_DITHER,
        gcFEATURE_VG_USE_DST,
        gcFEATURE_VG_PE_CLEAR,
        gcFEATURE_VG_IM_INPUT,
        gcFEATURE_VG_DEC_COMPRESS,
        gcFEATURE_VG_LINEAR_GRADIENT_EXT,
        gcFEATURE_VG_MASK,
        gcFEATURE_VG_MIRROR,
        gcFEATURE_VG_GAMMA,
        gcFEATURE_VG_NEW_BLEND_MODE,
        gcFEATURE_VG_STENCIL,
        gcFEATURE_VG_SRC_PREMULTIPLIED,
        gcFEATURE_VG_HW_PREMULTIPLY,
        gcFEATURE_VG_COLOR_TRANSFORMATION,
        gcFEATURE_VG_LVGL_SUPPORT,
        gcFEATURE_VG_INDEX_ENDIAN,
        gcFEATURE_VG_24BIT_PLANAR,
        gcFEATURE_VG_PIXEL_MATRIX,
        gcFEATURE_VG_NEW_IMAGE_INDEX,
        gcFEATURE_VG_PARALLEL_PATHS_DISABLE,
        gcFEATURE_VG_STRIPE_MODE_DISABLE,
        gcFEATURE_VG_IM_DEC_INPUT,
        gcFEATURE_VG_GAUSSIAN_BLUR,
        gcFEATURE_VG_RECTANGLE_TILED_OUT,
        gcFEATURE_VG_TESSELLATION_TILED_OUT,
        gcFEATURE_VG_IM_REPEAT_REFLECT,
        gcFEATURE_VG_YUY2_INPUT,
        gcFEATURE_VG_YUV_INPUT,
        gcFEATURE_VG_YUV_TILED_INPUT,
        gcFEATURE_VG_AYUV_INPUT,
        gcFEATURE_VG_16PIXELS_ALIGNED,
        gcFEATURE_VG_DEC_COMPRESS_2_0,
        gcFEATURE_VG_NV24_INPUT,
        gcFEATURE_VG_TILED_LIMIT,
        gcFEATURE_VG_TILED_MODE,
        gcFEATURE_VG_SRC_ADDRESS_16BYTES_ALIGNED,
        gcFEATURE_VG_SRC_ADDRESS_64BYTES_ALIGNED,
        gcFEATURE_VG_SRC_ADDRESS_DETAIL_ALIGNED,
        gcFEATURE_VG_SRC_ADDRESS_DETAIL_ALIGNED_1,
        gcFEATURE_VG_SRC_TILE_4PIXELS_ALIGNED,
        gcFEATURE_VG_SRC_BUF_ALIGNED,
        gcFEATURE_VG_DST_ADDRESS_64BYTES_ALIGNED,
        gcFEATURE_VG_DST_ADDRESS_DETAIL_ALIGNED,
        gcFEATURE_VG_DST_TILE_4PIXELS_ALIGNED,
        gcFEATURE_VG_DST_BUF_ALIGNED,
        gcFEATURE_VG_DST_24BIT_PLANAR_ALIGNED,
        gcFEATURE_VG_DST_BUFLEN_ALIGNED,
        gcFEATURE_VG_FORMAT_SUPPORT_CHECK,
        gcFEATURE_VG_YUV_ALIGNED_CHECK,
        gcFEATURE_VG_512_PARALLEL_PATHS_DISABLE,
        gcFEATURE_VG_DEC_COMPRESS_2_1,
        gcFEATURE_VG_24BIT_PLANAR_SW,
        gcFEATURE_VG_RGB8_ETC2_EAC,
        gcFEATURE_VG_NEW_FACTOR,
        gcFEATURE_VG_NEW_ROI_MASK,
        gcFEATURE_VG_A124_A8L8_L4,
        gcFEATURE_VG_DEC_COMPRESS_2_2,
        gcFEATURE_VG_DEC_COMPRESS_3_0,
        gcFEATURE_VG_MESH_FOR_FRAME,
        gcFEATURE_VG_SIMPLE_BLT,
        gcFEATURE_VG_EXTERNAL_DMA_MESH,
        gcFEATURE_VG_FULL_RANGE_YUV2RGB,
        gcFEATURE_VG_A24_MASK,
        gcFEATURE_VG_MESH_WITH_DECNANO,
        gcFEATURE_VG_ELLIPSE,
        gcFEATURE_VG_A1_MASK,
    }
};
// clang-format on

#if DUMP_LAST_CAPTURE
vg_lite_uint8_t last_api_call[LAST_CALL_API_NUMS];
vg_lite_uint8_t api_call_nums = 0;

vg_lite_void record_api(vg_lite_api_id_t api_id)
{
    if (api_call_nums < LAST_CALL_API_NUMS)
        last_api_call[api_call_nums++] = api_id;
    else {
        printf("The number of vg api calls in last frame exceeded LAST_CALL_API_NUMS, please increase it");
        api_call_nums++;
    }
}
#endif

static vg_lite_error_t check_hardware_chip_info(void)
{
#if !VG_3D_ENABLE
    vg_lite_uint32_t chip_id = 0, chip_rev = 0, cid = 0, eco_id = 0;

    vg_lite_get_product_info(NULL, &chip_id, &chip_rev);
    vg_lite_get_register(VG_REGISTER_CID_ADDRESS, &cid);
    vg_lite_get_register(VG_REGISTER_ECO_ID_ADDRESS, &eco_id);

    if (CHIPID != chip_id || REVISION != chip_rev || CID != cid || ECOID != eco_id) {
        printf(
            "VGLite API initialization Error!!! \nHardware ChipId: 0x%X  ChipRevision: 0x%X  Cid: 0x%X Ecoid: 0x%X \n",
            chip_id, chip_rev, cid, eco_id);
        printf("NOT match vg_lite_options.h CHIPID: 0x%X  REVISION: 0x%X  CID: 0x%X Ecoid: 0x%X \n", CHIPID, REVISION,
               CID, ECOID);
        return VG_LITE_NOT_SUPPORT;
    }
#endif

    return VG_LITE_SUCCESS;
}

vg_lite_int32_t has_valid_command_buffer(vg_lite_context_t* context)
{
    if (context == NULL)
        return 0;
    if (context->command_buffer_current >= CMDBUF_COUNT)
        return 0;
    if (context->command_buffer[context->command_buffer_current] == NULL)
        return 0;

    return 1;
}

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
vg_lite_void ptr_modify_cache_command(vg_lite_context_t* context, vg_lite_uint32_t offset, vg_lite_void* data_ptr)
{
    vg_lite_uint32_t data                                         = *(vg_lite_uint32_t*)data_ptr;
    ((vg_lite_uint32_t*)(context->fb_command_buffer + offset))[1] = data;
}

vg_lite_error_t modify_matrix_cache_command(vg_lite_cache_cmd_info* execute_buf, vg_lite_matrix_t* value)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    if (value == NULL)
        return VG_LITE_SUCCESS;
    else {
        vg_lite_matrix_t* matrix = value;
        vg_lite_float_t   new_matrix[6];
        new_matrix[0] = matrix->m[0][0];
        new_matrix[1] = matrix->m[0][1];
        new_matrix[2] = matrix->m[0][2];
        new_matrix[3] = matrix->m[1][0];
        new_matrix[4] = matrix->m[1][1];
        new_matrix[5] = matrix->m[1][2];

        ptr_modify_cache_command(&s_context, execute_buf->special_register_offset_start,
                                 (vg_lite_pointer)&new_matrix[0]);
        ptr_modify_cache_command(&s_context, execute_buf->special_register_offset_start + 8,
                                 (vg_lite_pointer)&new_matrix[1]);
        ptr_modify_cache_command(&s_context, execute_buf->special_register_offset_start + 16,
                                 (vg_lite_pointer)&new_matrix[2]);
        ptr_modify_cache_command(&s_context, execute_buf->special_register_offset_start + 24,
                                 (vg_lite_pointer)&new_matrix[3]);
        ptr_modify_cache_command(&s_context, execute_buf->special_register_offset_start + 32,
                                 (vg_lite_pointer)&new_matrix[4]);
        ptr_modify_cache_command(&s_context, execute_buf->special_register_offset_start + 40,
                                 (vg_lite_pointer)&new_matrix[5]);
        ptr_modify_cache_command(&s_context, execute_buf->special_register_offset_start + 48,
                                 (vg_lite_pointer)&matrix->m[0][2]);
        ptr_modify_cache_command(&s_context, execute_buf->special_register_offset_start + 56,
                                 (vg_lite_pointer)&matrix->m[1][2]);
    }

    return error;
}
#endif

typedef vg_lite_float_t FLOATVECTOR4[4];

static vg_lite_void ClampColor(FLOATVECTOR4 Source, FLOATVECTOR4 Target, vg_lite_uint8_t Premultiplied)
{
    vg_lite_float_t colorMax;
    /* Clamp the alpha channel. */
    Target[3] = CLAMP(Source[3], 0.0f, 1.0f);

    /* Determine the maximum value for the color channels. */
    colorMax = Premultiplied ? Target[3] : 1.0f;

    /* Clamp the color channels. */
    Target[0] = CLAMP(Source[0], 0.0f, colorMax);
    Target[1] = CLAMP(Source[1], 0.0f, colorMax);
    Target[2] = CLAMP(Source[2], 0.0f, colorMax);
}

static vg_lite_uint8_t PackColorComponent(vg_lite_float_t value)
{
    /* Compute the rounded normalized value. */
    vg_lite_float_t rounded = value * 255.0f + 0.5f;

    /* Get the integer part. */
    vg_lite_int32_t roundedInt = (vg_lite_int32_t)rounded;

    /* Clamp to 0..1 range. */
    vg_lite_uint8_t clamped = (vg_lite_uint8_t)CLAMP(roundedInt, 0, 255);

    /* Return result. */
    return clamped;
}

#if DUMP_IMAGE
static vg_lite_void dump_img(vg_lite_void* memory, vg_lite_int32_t width, vg_lite_int32_t height,
                             vg_lite_buffer_format_t format)
{
    FILE*                  fp;
    vg_lite_char           imgname[255] = { '\0' };
    static vg_lite_int32_t num          = 1;
    vg_lite_uint32_t*      pt           = (vg_lite_uint32_t*)memory;
    vg_lite_int32_t        i;

    sprintf(imgname, "img_pid%d_%d.txt", getpid(), num++);

    fp = fopen(imgname, "w");

    if (fp == NULL)
        printf("error!\n");

    switch (format) {
    case VG_LITE_INDEX_1:
        for (i = 0; i < width * height / 32; ++i) {
            fprintf(fp, "0x%08x\n", pt[i]);
        }
        break;

    case VG_LITE_INDEX_2:
        for (i = 0; i < width * height / 16; ++i) {
            fprintf(fp, "0x%08x\n", pt[i]);
        }
        break;

    case VG_LITE_INDEX_4:
        for (i = 0; i < width * height / 8; ++i) {
            fprintf(fp, "0x%08x\n", pt[i]);
        }
        break;

    case VG_LITE_INDEX_8:
        for (i = 0; i < width * height / 4; ++i) {
            fprintf(fp, "0x%08x\n", pt[i]);
        }
        break;

    case VG_LITE_RGBA2222:
        for (i = 0; i < width * height / 4; ++i) {
            fprintf(fp, "0x%08x\n", pt[i]);
        }
        break;

    case VG_LITE_RGBA4444:
    case VG_LITE_BGRA4444:
    case VG_LITE_RGB565:
    case VG_LITE_BGR565:
        for (i = 0; i < width * height / 2; ++i) {
            fprintf(fp, "0x%08x\n", pt[i]);
        }
        break;

    case VG_LITE_RGBA8888:
    case VG_LITE_BGRA8888:
    case VG_LITE_RGBX8888:
    case VG_LITE_BGRX8888:
        for (i = 0; i < width * height; ++i) {
            fprintf(fp, "0x%08x\n", pt[i]);
        }
        break;

    default:
        break;
    }
    fclose(fp);
    fp = NULL;
}
#endif

#if DUMP_CAPTURE
/* Dump the alpha plane the same way uv_plane / v_plane are dumped.
   24bit-planar and AYUY2 store an 8-bit alpha row. allocate() records the
   RGB plane stride in alpha_stride, while the alpha allocation is half of that. */
vg_lite_void dump_alpha_plane(vg_lite_buffer_t* buffer)
{
    vg_lite_uint32_t height;
    vg_lite_uint32_t stride;
    size_t           bytes;

    if (buffer == NULL || buffer->yuv.alpha_planar == 0 || buffer->yuv.alpha_memory == NULL) {
        return;
    }

    height = buffer->yuv.alpha_height;
    if (height == 0) {
        height = (vg_lite_uint32_t)GET_BUFFER_HEIGHT(buffer);
    }

    stride = buffer->yuv.alpha_stride;
    if (buffer->format == VG_LITE_AYUY2
        || (buffer->format >= VG_LITE_ABGR8565_PLANAR && buffer->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (stride == 0 || stride == (vg_lite_uint32_t)buffer->stride) {
            stride = (vg_lite_uint32_t)buffer->stride / 2U;
        }
    }
    else if (stride == 0) {
        stride = (vg_lite_uint32_t)buffer->stride;
    }

    bytes = (size_t)stride * (size_t)height;
    if (bytes == 0) {
        return;
    }

    vglitemDUMP_BUFFER("alpha_plane", (size_t)buffer->yuv.alpha_planar, buffer->yuv.alpha_memory, 0, bytes);
}
#endif

static vg_lite_uint32_t rgb_to_l(vg_lite_uint32_t color, vg_lite_buffer_t* target)
{
    vg_lite_uint32_t l = 0;
    switch (target->yuv.yuv2rgb) {
    case VG_LITE_YUV601:
        l = (vg_lite_uint32_t)((0.299f * (vg_lite_float_t)(color & 0xFF))
                               + (0.587f * (vg_lite_float_t)((color >> 8) & 0xFF))
                               + (0.114f * (vg_lite_float_t)((color >> 16) & 0xFF)));
        break;
    case VG_LITE_YUV709:
        l = (vg_lite_uint32_t)((0.2126f * (vg_lite_float_t)(color & 0xFF))
                               + (0.7152f * (vg_lite_float_t)((color >> 8) & 0xFF))
                               + (0.0722f * (vg_lite_float_t)((color >> 16) & 0xFF)));
        break;
    default:
        break;
    }

    switch (target->format) {
    case VG_LITE_L8:
        l = l | l << 24;
        break;
    case VG_LITE_A8L8:
        l = l | (color & 0xFF000000);
        break;
    default:
        break;
    }

    return l;
}

vg_lite_uint8_t is_lvgl_blend_mode(vg_lite_blend_t blend)
{
    return (vg_lite_uint8_t)((blend >= VG_LITE_BLEND_NORMAL_LVGL && blend <= VG_LITE_BLEND_MULTIPLY_LVGL) ? 1U : 0U);
}

/* Packed YUY render targets do not support blending in blit APIs. */
static vg_lite_error_t blit_check_blend_on_yuy_target(vg_lite_blend_t blend, vg_lite_buffer_format_t target_format)
{
    if (blend && query_is_packed_yuv_format(target_format)) {
        return VG_LITE_NOT_SUPPORT;
    }
    return VG_LITE_SUCCESS;
}

vg_lite_buffer_format_t convert_24bit_format(vg_lite_buffer_format_t format)
{
    switch (format) {
    case VG_LITE_ABGR8565_PLANAR:
        return VG_LITE_ABGR8565;
        break;
    case VG_LITE_BGRA5658_PLANAR:
        return VG_LITE_BGRA5658;
        break;
    case VG_LITE_ARGB8565_PLANAR:
        return VG_LITE_ARGB8565;
        break;
    case VG_LITE_RGBA5658_PLANAR:
        return VG_LITE_RGBA5658;
        break;
    default:
        return VG_LITE_ARGB8565;
        break;
    }
}

#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
/* Convert 24BIT to 24BIT_PLANAR buffer to enable software support 24BIT_PLANAR fotmat.*/
static vg_lite_error_t convert_24bit_to_24bitplanar_sw(vg_lite_buffer_t* source, vg_lite_buffer_t* target)
{
    vg_lite_uint32_t i;
    vg_lite_int8_t*  data_source = source->memory;
    vg_lite_int8_t*  data_rgb    = target->memory;
    vg_lite_int8_t*  data_alpha  = target->yuv.alpha_memory;

    if ((target->format >= VG_LITE_ABGR8565_PLANAR) && (target->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (!target->sw24bit_buffer)
            return VG_LITE_SUCCESS;
    }

    if ((source->stride * GET_BUFFER_HEIGHT(source) % 3) != 0)
        return VG_LITE_INVALID_ARGUMENT;
    vg_lite_uint32_t pixel_size = source->stride * GET_BUFFER_HEIGHT(source) / 3;
    switch (source->format) {
    case VG_LITE_ABGR8565:
    case VG_LITE_ARGB8565:
        for (i = 0; i < pixel_size; i++) {
            *data_alpha = *data_source;
            data_alpha++;
            data_source++;

            *data_rgb = *data_source;
            data_rgb++;
            data_source++;
            *data_rgb = *data_source;
            data_rgb++;
            data_source++;
        }
        break;
    case VG_LITE_BGRA5658:
    case VG_LITE_RGBA5658:
        for (i = 0; i < pixel_size; i++) {
            *data_rgb = *data_source;
            data_rgb++;
            data_source++;
            *data_rgb = *data_source;
            data_rgb++;
            data_source++;

            *data_alpha = *data_source;
            data_alpha++;
            data_source++;
        }
        break;
    default:
        break;
    }

    return VG_LITE_SUCCESS;
}

vg_lite_error_t convert_24bitplanar_to_24bit_sw(vg_lite_buffer_t* source, vg_lite_buffer_t* target)
{
    if ((source->format >= VG_LITE_ABGR8565_PLANAR) && (source->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (!source->sw24bit_buffer)
            return VG_LITE_SUCCESS;
    }
    vg_lite_uint32_t i;
    vg_lite_uint8_t* data_target = target->memory;
    vg_lite_uint8_t* data_rgb    = source->memory;
    vg_lite_uint8_t* data_alpha  = source->yuv.alpha_memory;
    if ((target->stride * GET_BUFFER_HEIGHT(target) % 3) != 0)
        return VG_LITE_INVALID_ARGUMENT;
    vg_lite_uint32_t pixel_size = target->stride * GET_BUFFER_HEIGHT(target) / 3;
    switch (source->format) {
    case VG_LITE_ABGR8565_PLANAR:
    case VG_LITE_ARGB8565_PLANAR:
        for (i = 0; i < pixel_size; i++) {
            *data_target = *data_alpha;
            data_target++;
            data_alpha++;

            *data_target = *data_rgb;
            data_target++;
            data_rgb++;

            *data_target = *data_rgb;
            data_target++;
            data_rgb++;
        }
        break;
    case VG_LITE_BGRA5658_PLANAR:
    case VG_LITE_RGBA5658_PLANAR:
        for (i = 0; i < pixel_size; i++) {
            *data_target = *data_rgb;
            data_target++;
            data_rgb++;

            *data_target = *data_rgb;
            data_target++;
            data_rgb++;

            *data_target = *data_alpha;
            data_target++;
            data_alpha++;
        }
        break;
    default:
        break;
    }

    return VG_LITE_SUCCESS;
}
#endif

void vg_flush_previous_rt(void)
{
#if gcFEATURE_VG_SINGLE_COMMAND_BUFFER
    vg_lite_finish();
#else
#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((s_context.rtbuffer->format >= VG_LITE_ABGR8565) && (s_context.rtbuffer->format <= VG_LITE_RGBA5658)) {
        if (s_context.rtbuffer->sw24bit_planar_buffer) {
            vg_lite_finish();
            convert_24bit_to_24bitplanar_sw(s_context.rtbuffer, s_context.rtbuffer->sw24bit_planar_buffer);
        }
        else {
            vg_lite_flush();
        }
    }
    else
        vg_lite_flush();
#else
    vg_lite_flush();
#endif
#endif /* gcFEATURE_VG_SINGLE_COMMAND_BUFFER */
}

#define FORMAT_ALIGNMENT(stride, align)      \
    {                                        \
        if ((stride) % (align) != 0)         \
            return VG_LITE_INVALID_ARGUMENT; \
        return VG_LITE_SUCCESS;              \
    }

#if gcFEATURE_VG_16PIXELS_ALIGNED || VG_3D_16PIXELS_ALIGNED
/* Determine source IM is aligned by specified bytes */
static vg_lite_error_t _check_source_aligned(vg_lite_buffer_format_t format, vg_lite_uint32_t stride)
{
    switch (format) {
    case VG_LITE_A4:
    case VG_LITE_INDEX_1:
    case VG_LITE_INDEX_2:
    case VG_LITE_INDEX_4:
        FORMAT_ALIGNMENT(stride, 8);
        break;

    case VG_LITE_L8:
    case VG_LITE_A8:
    case VG_LITE_INDEX_8:
    case VG_LITE_RGBA2222:
    case VG_LITE_BGRA2222:
    case VG_LITE_ABGR2222:
    case VG_LITE_ARGB2222:
    case VG_LITE_RGBA8888_ETC2_EAC:
        FORMAT_ALIGNMENT(stride, 16);
        break;

    case VG_LITE_RGBA4444:
    case VG_LITE_BGRA4444:
    case VG_LITE_ABGR4444:
    case VG_LITE_ARGB4444:
    case VG_LITE_RGB565:
    case VG_LITE_BGR565:
    case VG_LITE_BGRA5551:
    case VG_LITE_RGBA5551:
    case VG_LITE_ABGR1555:
    case VG_LITE_ARGB1555:
    case VG_LITE_YUY2:
    case VG_LITE_UYVY:
    case VG_LITE_NV12:
    case VG_LITE_YV12:
    case VG_LITE_YV24:
    case VG_LITE_YV16:
    case VG_LITE_NV16:
    case VG_LITE_NV24:
    case VG_LITE_ABGR8565_PLANAR:
    case VG_LITE_BGRA5658_PLANAR:
    case VG_LITE_ARGB8565_PLANAR:
    case VG_LITE_RGBA5658_PLANAR:
        FORMAT_ALIGNMENT(stride, 32);
        break;

    case VG_LITE_RGB888:
    case VG_LITE_BGR888:
    case VG_LITE_ABGR8565:
    case VG_LITE_BGRA5658:
    case VG_LITE_ARGB8565:
    case VG_LITE_RGBA5658:
        FORMAT_ALIGNMENT(stride, 48);
        break;

    case VG_LITE_RGBA8888:
    case VG_LITE_BGRA8888:
    case VG_LITE_ABGR8888:
    case VG_LITE_ARGB8888:
    case VG_LITE_RGBX8888:
    case VG_LITE_BGRX8888:
    case VG_LITE_XBGR8888:
    case VG_LITE_XRGB8888:
        FORMAT_ALIGNMENT(stride, 64);
        break;

    default:
        return VG_LITE_SUCCESS;
    }
}
#endif

#if gcFEATURE_VG_SRC_BUF_ALIGNED
static vg_lite_error_t _check_source_aligned_2(vg_lite_buffer_format_t format, vg_lite_uint32_t stride)
{
    switch (format) {
    case VG_LITE_A1:
    case VG_LITE_A2:
    case VG_LITE_A4:
    case VG_LITE_A8:
    case VG_LITE_L4:
    case VG_LITE_L8:
    case VG_LITE_INDEX_1:
    case VG_LITE_INDEX_2:
    case VG_LITE_INDEX_4:
    case VG_LITE_INDEX_8:
    case VG_LITE_RGBA2222:
    case VG_LITE_BGRA2222:
    case VG_LITE_ABGR2222:
    case VG_LITE_ARGB2222:
    case VG_LITE_RGBA8888_ETC2_EAC:
        FORMAT_ALIGNMENT(stride, 1);
        break;

    case VG_LITE_A8L8:
    case VG_LITE_RGBA4444:
    case VG_LITE_BGRA4444:
    case VG_LITE_ABGR4444:
    case VG_LITE_ARGB4444:
    case VG_LITE_RGB565:
    case VG_LITE_BGR565:
    case VG_LITE_BGRA5551:
    case VG_LITE_RGBA5551:
    case VG_LITE_ABGR1555:
    case VG_LITE_ARGB1555:
    case VG_LITE_YV16:
    case VG_LITE_NV16:
    case VG_LITE_YV12:
    case VG_LITE_NV12:
    case VG_LITE_YV24:
    case VG_LITE_ABGR8565_PLANAR:
    case VG_LITE_BGRA5658_PLANAR:
    case VG_LITE_ARGB8565_PLANAR:
    case VG_LITE_RGBA5658_PLANAR:
        FORMAT_ALIGNMENT(stride, 2);
        break;

    case VG_LITE_RGB888:
    case VG_LITE_BGR888:
    case VG_LITE_ABGR8565:
    case VG_LITE_BGRA5658:
    case VG_LITE_ARGB8565:
    case VG_LITE_RGBA5658:
        FORMAT_ALIGNMENT(stride, 3);
        break;

    case VG_LITE_YUY2:
    case VG_LITE_UYVY:
    case VG_LITE_RGBA8888:
    case VG_LITE_BGRA8888:
    case VG_LITE_ABGR8888:
    case VG_LITE_ARGB8888:
    case VG_LITE_RGBX8888:
    case VG_LITE_BGRX8888:
    case VG_LITE_XBGR8888:
    case VG_LITE_XRGB8888:
        FORMAT_ALIGNMENT(stride, 4);
        break;

    default:
        return VG_LITE_SUCCESS;
    }
}

static vg_lite_error_t _check_source_aligned_3(vg_lite_buffer_format_t format, vg_lite_uint32_t stride)
{
    switch (format) {
    case VG_LITE_A1:
    case VG_LITE_A2:
    case VG_LITE_INDEX_1:
    case VG_LITE_INDEX_2:
        FORMAT_ALIGNMENT(stride, 1);
        break;

    case VG_LITE_A4:
    case VG_LITE_L4:
    case VG_LITE_INDEX_4:
    case VG_LITE_RGB888_ETC2_EAC:
        FORMAT_ALIGNMENT(stride, 2);
        break;

    case VG_LITE_A8:
    case VG_LITE_L8:
    case VG_LITE_YV24:
    case VG_LITE_INDEX_8:
    case VG_LITE_RGBA2222:
    case VG_LITE_BGRA2222:
    case VG_LITE_ABGR2222:
    case VG_LITE_ARGB2222:
    case VG_LITE_RGBA8888_ETC2_EAC:
        FORMAT_ALIGNMENT(stride, 4);
        break;

    case VG_LITE_A8L8:
    case VG_LITE_RGBA4444:
    case VG_LITE_BGRA4444:
    case VG_LITE_ABGR4444:
    case VG_LITE_ARGB4444:
    case VG_LITE_BGRA5551:
    case VG_LITE_RGBA5551:
    case VG_LITE_ABGR1555:
    case VG_LITE_ARGB1555:
    case VG_LITE_RGB565:
    case VG_LITE_BGR565:
    case VG_LITE_YUY2:
    case VG_LITE_UYVY:
    case VG_LITE_NV12:
    case VG_LITE_ABGR8565_PLANAR:
    case VG_LITE_BGRA5658_PLANAR:
    case VG_LITE_ARGB8565_PLANAR:
    case VG_LITE_RGBA5658_PLANAR:
        FORMAT_ALIGNMENT(stride, 8);
        break;

    case VG_LITE_RGB888:
    case VG_LITE_BGR888:
    case VG_LITE_ABGR8565:
    case VG_LITE_BGRA5658:
    case VG_LITE_ARGB8565:
    case VG_LITE_RGBA5658:
        FORMAT_ALIGNMENT(stride, 12);
        break;

    case VG_LITE_RGBA8888:
    case VG_LITE_BGRA8888:
    case VG_LITE_ABGR8888:
    case VG_LITE_ARGB8888:
    case VG_LITE_RGBX8888:
    case VG_LITE_BGRX8888:
    case VG_LITE_XBGR8888:
    case VG_LITE_XRGB8888:
        FORMAT_ALIGNMENT(stride, 16);
        break;

    default:
        return VG_LITE_SUCCESS;
    }
}
#endif

#if gcFEATURE_VG_FORMAT_SUPPORT_CHECK
static vg_lite_error_t _check_format_support_1(vg_lite_buffer_format_t format)
{
    switch (format) {
    case VG_LITE_A8:
    case VG_LITE_L8:
    case VG_LITE_RGBA2222:
    case VG_LITE_BGRA2222:
    case VG_LITE_ABGR2222:
    case VG_LITE_ARGB2222:
    case VG_LITE_RGBA4444:
    case VG_LITE_BGRA4444:
    case VG_LITE_ABGR4444:
    case VG_LITE_ARGB4444:
    case VG_LITE_BGRA5551:
    case VG_LITE_RGBA5551:
    case VG_LITE_ABGR1555:
    case VG_LITE_ARGB1555:
    case VG_LITE_RGB565:
    case VG_LITE_BGR565:
    case VG_LITE_RGB888:
    case VG_LITE_BGR888:
    case VG_LITE_ABGR8565:
    case VG_LITE_BGRA5658:
    case VG_LITE_ARGB8565:
    case VG_LITE_RGBA5658:
    case VG_LITE_RGBA8888:
    case VG_LITE_BGRA8888:
    case VG_LITE_ABGR8888:
    case VG_LITE_ARGB8888:
    case VG_LITE_RGBX8888:
    case VG_LITE_BGRX8888:
    case VG_LITE_XBGR8888:
    case VG_LITE_XRGB8888:
        break;
    default:
        return VG_LITE_NOT_SUPPORT;
    }

    return VG_LITE_SUCCESS;
}

static vg_lite_error_t _check_format_support_2(vg_lite_buffer_format_t format)
{
    switch (format) {
    case VG_LITE_INDEX_1:
    case VG_LITE_INDEX_2:
    case VG_LITE_INDEX_4:
    case VG_LITE_INDEX_8:
    case VG_LITE_A4:
    case VG_LITE_YUY2:
    case VG_LITE_UYVY:
    case VG_LITE_RGBA8888_ETC2_EAC:
        break;
    default:
        return VG_LITE_NOT_SUPPORT;
    }

    return VG_LITE_SUCCESS;
}
#endif

vg_lite_error_t peclear_align_check(vg_lite_buffer_t* target, vg_lite_int32_t y)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

#if gcFEATURE_VG_DST_ADDRESS_DETAIL_ALIGNED
    if ((vg_lite_uint32_t)(target->address) % 64 != 0) {
        return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    if (target->compress_mode == VG_LITE_DEC_DISABLE) {
#if gcFEATURE_VG_DST_BUFLEN_ALIGNED
        if (query_format_bpp(target->format) != 24 && ((target->stride * y) % 64 != 0)) {
            return VG_LITE_INVALID_ARGUMENT;
        }
#endif

#if gcFEATURE_VG_24BIT
        if (query_format_bpp(target->format) == 24 && ((target->stride * y) % 48 != 0)) {
            return VG_LITE_INVALID_ARGUMENT;
        }
#endif
    }
    else
        VG_LITE_RETURN_ERROR(check_compress_stride_align(target->format, target->stride * y));

    return error;
}

vg_lite_error_t srcbuf_align_check(vg_lite_buffer_t* source)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

#if gcFEATURE_VG_FORMAT_SUPPORT_CHECK
    if (_check_format_support_1(source->format) && _check_format_support_2(source->format)) {
        return VG_LITE_NOT_SUPPORT;
    }
#endif

#if gcFEATURE_VG_SRC_ADDRESS_64BYTES_ALIGNED
    if ((vg_lite_uint32_t)(source->address) % 64 != 0) {
        printf("buffer address need to be aglined to 64 bytes.");
        return VG_LITE_INVALID_ARGUMENT;
    }
#endif

#if gcFEATURE_VG_SRC_ADDRESS_DETAIL_ALIGNED
    vg_lite_uint32_t bpp = query_format_bpp(source->format);

    if (bpp == 8) {
        if ((vg_lite_uint32_t)(source->address) % 16 != 0) {
            printf("buffer address need to be aglined to 16 bytes.");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    else if (bpp == 16) {
        if ((vg_lite_uint32_t)(source->address) % 32 != 0) {
            printf("buffer address need to be aglined to 32 bytes.");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    else if (bpp == 24 || bpp == 32) {
        if ((vg_lite_uint32_t)(source->address) % 64 != 0) {
            printf("buffer address need to be aglined to 64 bytes.");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    else {
        if ((vg_lite_uint32_t)(source->address) % 8 != 0) {
            printf("buffer address need to be aglined to 8 bytes.");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
#endif

#if gcFEATURE_VG_SRC_ADDRESS_DETAIL_ALIGNED_1
    vg_lite_uint32_t bpp = query_format_bpp(source->format);

    if (bpp == 32) {
        if ((vg_lite_uint32_t)(source->address) % 16 != 0) {
            printf("buffer address need to be aglined to 16 bytes.");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    else {
        if ((vg_lite_uint32_t)(source->address) % 8 != 0) {
            printf("buffer address need to be aglined to 8 bytes.");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
#endif

#if gcFEATURE_VG_SRC_BUF_ALIGNED
#if gcFEATURE_VG_SRC_ADDRESS_16BYTES_ALIGNED
    if (source->format == VG_LITE_ARGB8888 || source->format == VG_LITE_BGRA8888 || source->format == VG_LITE_ABGR8888
        || source->format == VG_LITE_ARGB8888) {
        if ((vg_lite_uint32_t)(source->address) % 16 != 0) {
            printf("buffer address need to be aglined to 16 bytes.");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    else
#endif
    {
        if ((vg_lite_uint32_t)(source->address) % 8 != 0) {
            printf("buffer address need to be aglined to 8 bytes.");
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
#endif

    if (source->tiled == VG_LITE_TILED) {
#if gcFEATURE_VG_SRC_TILE_4PIXELS_ALIGNED
        vg_lite_uint32_t src_tile_align = (vg_lite_uint32_t)(4U * query_format_bytes_per_pixel(source->format));
        if ((src_tile_align != 0 && source->stride % src_tile_align != 0) || (GET_BUFFER_HEIGHT(source) % 4 != 0)) {
            return VG_LITE_INVALID_ARGUMENT;
        }
#endif

#if gcFEATURE_VG_SRC_BUF_ALIGNED
        error = _check_source_aligned_3(source->format, source->stride);
        if (error != VG_LITE_SUCCESS) {
            return VG_LITE_INVALID_ARGUMENT;
        }
#endif

#if gcFEATURE_VG_YUV_ALIGNED_CHECK
        if (source->format == VG_LITE_YUY2 || source->format == VG_LITE_UYVY) {
#if !gcFEATURE_VG_SRC_ADDRESS_DETAIL_ALIGNED_1
            if (source->address % 32 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
#endif

#if gcFEATURE_VG_YUV_TILED_INPUT
            if (source->tiled == VG_LITE_TILED) {
                if (source->stride % 8 != 0) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
            }
            else
#endif
            {
                if (source->stride % 32 != 0) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
            }
        }
#endif

#if gcFEATURE_VG_YUV_DETAIL_ALIGNED_CHECK
        if (source->tiled == VG_LITE_TILED && (source->format == VG_LITE_NV12 || source->format == VG_LITE_NV24)) {
            if (source->yuv.uv_planar % 8 != 0 || source->yuv.uv_stride % 8 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
#endif
    }

    if (source->tiled == VG_LITE_LINEAR) {
#if gcFEATURE_VG_16PIXELS_ALIGNED || VG_3D_16PIXELS_ALIGNED
        if (source->stride % (vg_lite_int32_t)(16U * query_format_bytes_per_pixel(source->format)) != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
#endif

#if gcFEATURE_VG_SRC_BUF_ALIGNED
        error = _check_source_aligned_2(source->format, source->stride);
        if (error != VG_LITE_SUCCESS) {
            return VG_LITE_INVALID_ARGUMENT;
        }
#endif

#if gcFEATURE_VG_YUV_ALIGNED_CHECK
#if !gcFEATURE_VG_SRC_ADDRESS_DETAIL_ALIGNED_1
        if (source->format == VG_LITE_NV12 || source->format == VG_LITE_NV16) {
            if (source->address % 32 != 0 || source->stride % 32 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }

            if (source->yuv.uv_planar % 32 != 0 || source->yuv.uv_stride % 32 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }

        if (source->format == VG_LITE_YV12 || source->format == VG_LITE_YV16) {
            if (source->address % 32 != 0 || source->stride % 32 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }

            if (source->yuv.uv_planar % 16 != 0 || source->yuv.uv_stride % 16 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }

            if (source->yuv.v_planar % 16 != 0 || source->yuv.v_stride % 16 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }

        if (source->format == VG_LITE_YV24) {
            if (source->address % 32 != 0 || source->stride % 32 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }

            if (source->yuv.uv_planar % 32 != 0 || source->yuv.uv_stride % 32 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }

            if (source->yuv.v_planar % 32 != 0 || source->yuv.v_stride % 32 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
#endif
#endif

#if gcFEATURE_VG_YUV_DETAIL_ALIGNED_CHECK
        if (source->format == VG_LITE_NV12 || source->format == VG_LITE_NV16 || source->format == VG_LITE_NV24) {
            if (source->yuv.uv_planar % 8 != 0 || source->yuv.uv_stride % 2 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }

        if (source->format == VG_LITE_YV12 || source->format == VG_LITE_YV16 || source->format == VG_LITE_YV24) {
            if (source->yuv.uv_planar % 8 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }

            if (source->yuv.v_planar % 8 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
#endif

#if gcFEATURE_VG_YUV_HEIGHT_ALIGNED_CHECK
        if (source->format == VG_LITE_NV12) {
            if (GET_BUFFER_HEIGHT(source) % 2 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
#endif
    }

    if (source->compress_mode != VG_LITE_DEC_DISABLE) {
        VG_LITE_RETURN_ERROR(check_compress_stride_align(source->format, source->stride * GET_BUFFER_HEIGHT(source)));
    }

    return error;
}

vg_lite_error_t dstbuf_align_check(vg_lite_buffer_t* target)
{
    vg_lite_error_t  error           = VG_LITE_SUCCESS;
    vg_lite_uint32_t bpp             = query_format_bpp(target->format);
    vg_lite_float_t  bytes_per_pixel = query_format_bytes_per_pixel(target->format);
#if gcFEATURE_VG_TILED_LIMIT
    vg_lite_uint32_t tile_flag  = 0;
    vg_lite_uint32_t tile_flag1 = 0;
#endif

#if gcFEATURE_VG_FORMAT_SUPPORT_CHECK
    if (_check_format_support_1(target->format)) {
        return VG_LITE_NOT_SUPPORT;
    }
#endif

#if gcFEATURE_VG_DST_TILE_4PIXELS_ALIGNED
    if (target->tiled == VG_LITE_TILED) {
        vg_lite_int32_t dst_tile_align = (vg_lite_int32_t)(4U * bytes_per_pixel);
        if ((dst_tile_align != 0 && target->stride % dst_tile_align != 0) || (GET_BUFFER_HEIGHT(target) % 4 != 0)) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
#endif

    if (target->compress_mode == VG_LITE_DEC_DISABLE) {
#if gcFEATURE_VG_DST_BUF_ALIGNED
        if (target->tiled == VG_LITE_TILED) {
            if (bpp == 8 || bpp == 16 || bpp == 32) {
                if (target->stride % (vg_lite_int32_t)(4U * bytes_per_pixel)) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
            }

            if (target->format >= VG_LITE_RGB888 && target->format <= VG_LITE_RGBA5658) {
                if (target->stride % 12 != 0) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
            }

            if (target->format >= VG_LITE_ABGR8565_PLANAR && target->format <= VG_LITE_RGBA5658_PLANAR) {
                if (target->stride % 8 != 0) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
#if gcFEATURE_VG_DST_24BIT_PLANAR_ALIGNED_1
                if (target->alpha_stride % 4 != 0) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
#endif
            }
        }
        else {
            if (bpp == 8 || bpp == 16 || bpp == 32) {
                if (target->stride % (vg_lite_int32_t)bytes_per_pixel) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
            }

            if (target->format >= VG_LITE_RGB888 && target->format <= VG_LITE_RGBA5658) {
                if (target->stride % 3 != 0) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
            }

            if (target->format >= VG_LITE_ABGR8565_PLANAR && target->format <= VG_LITE_RGBA5658_PLANAR) {
                if (target->stride % 2 != 0) {
                    return VG_LITE_INVALID_ARGUMENT;
                }
            }
        }

        if (bpp == 8 || bpp == 16 || bpp == 32) {
            if ((vg_lite_uint32_t)(target->address) % 4 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }

        if (target->format >= VG_LITE_RGB888 && target->format <= VG_LITE_RGBA5658) {
            if ((vg_lite_uint32_t)(target->address) % 64 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
#endif

#if gcFEATURE_VG_DST_ADDRESS_64BYTES_ALIGNED
        if ((vg_lite_uint32_t)(target->address) % 64 != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
#endif

#if gcFEATURE_VG_DST_24BIT_PLANAR_ALIGNED
        if (target->format >= VG_LITE_ABGR8565_PLANAR && target->format <= VG_LITE_RGBA5658_PLANAR) {
            if ((vg_lite_uint32_t)(target->address) % 32 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
            if ((vg_lite_uint32_t)(target->yuv.alpha_planar) % 16 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
#endif

#if gcFEATURE_VG_DST_24BIT_PLANAR_ALIGNED_1
        if (target->format >= VG_LITE_ABGR8565_PLANAR && target->format <= VG_LITE_RGBA5658_PLANAR) {
            if ((vg_lite_uint32_t)(target->address) % 64 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
            if ((vg_lite_uint32_t)(target->yuv.alpha_planar) % 64 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
#endif
    }
    else {
        VG_LITE_RETURN_ERROR(check_compress_target_address_align(target->address));
        VG_LITE_RETURN_ERROR(check_compress_stride_align(target->format, target->stride * GET_BUFFER_HEIGHT(target)));
    }

#if gcFEATURE_VG_DST_ADDRESS_DETAIL_ALIGNED
    if (bpp == 24 || target->tiled == VG_LITE_TILED) {
        if ((vg_lite_uint32_t)(target->address) % 64 != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    else {
        if ((vg_lite_uint32_t)(target->address) % 4 != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }

    if (target->tiled == VG_LITE_TILED) {
        if (GET_BUFFER_HEIGHT(target) % 4 != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
        if (bpp == 24) {
            if ((vg_lite_uint32_t)(target->stride) % 12 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
        else {
            if ((vg_lite_uint32_t)(target->stride) % 16 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
    }
    else {
        if ((vg_lite_uint32_t)(target->stride) % bytes_per_pixel != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
#endif

#if gcFEATURE_VG_TILED_LIMIT
    if (target->tiled == VG_LITE_TILED) {
#if gcFEATURE_VG_RECTANGLE_TILED_OUT
        tile_flag1 = 1;
#else
        tile_flag1 = 0;
#endif
        tile_flag = 1;
    }
#endif

#if (gcFEATURE_VG_TILED_LIMIT == 1)
    if (tile_flag1 ^ tile_flag) {
        if (bpp != 24) {
            if (target->stride % 64 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
        else {
            if (target->stride % 48 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
    }
#elif (gcFEATURE_VG_TILED_LIMIT == 2)
    if (tile_flag1 ^ tile_flag) {
        return VG_LITE_INVALID_ARGUMENT;
    }
#elif (gcFEATURE_VG_TILED_LIMIT == 3)
    if (target->address % 4 != 0) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if ((vg_lite_int32_t)bytes_per_pixel != 0) {
        if (target->stride % (vg_lite_int32_t)bytes_per_pixel != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }

    if (target->compress_mode || bpp == 24) {
        if (target->address % 64 != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    if (target->tiled) {
        if (bpp != 24) {
            if (target->stride % 16 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
        else {
            if (target->stride % 12 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
        if (target->address % 64 != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }

    if (tile_flag1 ^ tile_flag) {
        if (target->address % 64 != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
        if (bpp != 24) {
            if (target->stride % 64 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
        else {
            if (target->stride % 48 != 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }
        }
    }
#endif
    return error;
}

/* Convert VGLite blend modes to HW values. */
vg_lite_uint32_t convert_blend(vg_lite_blend_t blend)
{
    switch (blend) {
    case VG_LITE_BLEND_SRC_OVER:
    case VG_LITE_BLEND_NORMAL_LVGL:
    case OPENVG_BLEND_SRC_OVER:
        return 0x00000100;

    case VG_LITE_BLEND_DST_OVER:
    case OPENVG_BLEND_DST_OVER:
        return 0x00000200;

    case VG_LITE_BLEND_SRC_IN:
    case OPENVG_BLEND_SRC_IN:
        return 0x00000300;

    case VG_LITE_BLEND_DST_IN:
    case OPENVG_BLEND_DST_IN:
        return 0x00000400;

    case VG_LITE_BLEND_MULTIPLY:
    case VG_LITE_BLEND_MULTIPLY_LVGL:
    case OPENVG_BLEND_MULTIPLY:
        return 0x00000500;

    case VG_LITE_BLEND_SCREEN:
    case OPENVG_BLEND_SCREEN:
        return 0x00000600;

    case VG_LITE_BLEND_DARKEN:
    case OPENVG_BLEND_DARKEN:
        return 0x00000700;

    case VG_LITE_BLEND_LIGHTEN:
    case OPENVG_BLEND_LIGHTEN:
        return 0x00000800;

    case VG_LITE_BLEND_ADDITIVE:
    case VG_LITE_BLEND_ADDITIVE_LVGL:
    case OPENVG_BLEND_ADDITIVE:
        return 0x00000900;

    case VG_LITE_BLEND_SUBTRACT:
        return 0x00000A00;

    case VG_LITE_BLEND_SUBTRACT_LVGL:
#if gcFEATURE_VG_LVGL_SUPPORT
        return 0x00000C00;
#else
        return 0x00000A00;
#endif

    default:
        return 0;
    }
}

/* Convert VGLite mask formats to HW values. */
vg_lite_uint32_t convert_mask_format(vg_lite_buffer_format_t format)
{
#if gcFEATURE_VG_A24_MASK || gcFEATURE_VG_A1_MASK
    switch (format) {
    case VG_LITE_A8:
        return 0;
#if gcFEATURE_VG_A1_MASK
    case VG_LITE_A1:
        return 0x00020000;
#endif
#if gcFEATURE_VG_A24_MASK
    case VG_LITE_A2:
        return 0x00040000;
    case VG_LITE_A4:
        return 0x00060000;
#endif
    default:
        return 0;
    }
#else
    return 0;
#endif
}

/* Check the input factor is conforms to one of VG_LITE_BLEND_NONE/VG_LITE_BLEND_SRC_IN/VG_LITE_BLEND_DST_IN. */
vg_lite_uint32_t check_factor_config_blend_match(vg_lite_blend_t               blend,
                                                 vg_lite_factor_config_blend_t factor_config_blend)
{
#if gcFEATURE_VG_NEW_FACTOR
    if (blend != VG_LITE_BLEND_FACTOR_CONFIG)
        return 0;

    if (
        /* case1: factor configuration is same as VG_LITE_BLEND_NONE. */
        (factor_config_blend.factor_src_alpha == VG_LITE_BLEND_FACTOR_ALPHA_ZERO
         && factor_config_blend.factor_src_color == VG_LITE_BLEND_FACTOR_COLOR_ZERO
         && factor_config_blend.factor_dst_alpha == VG_LITE_BLEND_FACTOR_ALPHA_ZERO
         && factor_config_blend.factor_dst_color == VG_LITE_BLEND_FACTOR_COLOR_ZERO
         && factor_config_blend.final_equation_opcode == VG_LITE_BLEND_FUNC_ADD
         && factor_config_blend.src_channel_mode == VG_LITE_CHANNEL_MODE_PREMULTIPLY
         && factor_config_blend.dst_channel_mode == VG_LITE_CHANNEL_MODE_PREMULTIPLY)
        ||
        /* case2: factor configuration is same as VG_LITE_BLEND_SRC_IN. */
        (factor_config_blend.factor_src_alpha == VG_LITE_BLEND_FACTOR_ALPHA_DEST_ALPHA
         && factor_config_blend.factor_src_color == VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA
         && factor_config_blend.factor_dst_alpha == VG_LITE_BLEND_FACTOR_ALPHA_ZERO
         && factor_config_blend.factor_dst_color == VG_LITE_BLEND_FACTOR_COLOR_ZERO
         && factor_config_blend.final_equation_opcode == VG_LITE_BLEND_FUNC_ADD
         && factor_config_blend.src_channel_mode == VG_LITE_CHANNEL_MODE_PREMULTIPLY
         && factor_config_blend.dst_channel_mode == VG_LITE_CHANNEL_MODE_PREMULTIPLY)
        ||
        /* case3: factor configuration is same as VG_LITE_BLEND_DST_IN. */
        (factor_config_blend.factor_src_alpha == VG_LITE_BLEND_FACTOR_ALPHA_ONE
         && factor_config_blend.factor_src_color == VG_LITE_BLEND_FACTOR_COLOR_ONE
         && factor_config_blend.factor_dst_alpha == VG_LITE_BLEND_FACTOR_ALPHA_SRC_ALPHA
         && factor_config_blend.factor_dst_color == VG_LITE_BLEND_FACTOR_COLOR_SRC_ALPHA
         && factor_config_blend.final_equation_opcode == VG_LITE_BLEND_FUNC_ADD
         && factor_config_blend.src_channel_mode == VG_LITE_CHANNEL_MODE_PREMULTIPLY
         && factor_config_blend.dst_channel_mode == VG_LITE_CHANNEL_MODE_PREMULTIPLY)
    )
        return 1;
#endif
    return 0;
}

/* Config parameters according to the blend mode. */
vg_lite_void config_factor_parameter(vg_lite_blend_t blend, vg_lite_factor_config_blend_t factor_config_blend,
                                     vg_factor_config_t* factor_config)
{
    if (factor_config == NULL) {
        return;
    }

    switch (blend) {
    case VG_LITE_BLEND_NONE:
    case OPENVG_BLEND_SRC:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ZERO;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ZERO;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_SRC_OVER:
    case OPENVG_BLEND_SRC_OVER:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_DST_OVER:
    case OPENVG_BLEND_DST_OVER:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_DEST_ALPHA;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_SRC_IN:
    case OPENVG_BLEND_SRC_IN:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_DEST_ALPHA;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ZERO;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ZERO;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_DST_IN:
    case OPENVG_BLEND_DST_IN:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ZERO;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ZERO;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_MULTIPLY:
    case OPENVG_BLEND_MULTIPLY:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA_PLUS;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_SCREEN:
    case OPENVG_BLEND_SCREEN:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA_MUL_DEST_COLOR;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_DARKEN:
    case OPENVG_BLEND_DARKEN:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_MIN;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_LIGHTEN:
    case OPENVG_BLEND_LIGHTEN:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_MAX;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_ADDITIVE:
    case OPENVG_BLEND_ADDITIVE:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_SUBTRACT:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ZERO;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ZERO;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
        break;
    case VG_LITE_BLEND_NORMAL_LVGL:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_SRC_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_DEST_COLOR;
        break;
    case VG_LITE_BLEND_ADDITIVE_LVGL:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_SRC_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_ADD_DEST;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_DEST_COLOR;
        break;
    case VG_LITE_BLEND_SUBTRACT_LVGL:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_SRC_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_DEST_SUB_SRC;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_DEST_COLOR;
        break;
    case VG_LITE_BLEND_MULTIPLY_LVGL:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_SRC_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_MUL_DEST;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_DEST_COLOR;
        break;
    case VG_LITE_BLEND_DIFFERENCE_LVGL:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_SRC_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_SRC_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_DEST_SUB_SRC_ABS;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_DEST_COLOR;
        break;
    case SVG2_BLEND_NORMAL:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        break;
    case SVG2_BLEND_MULTIPLY:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_SRC_MUL_DEST;
        break;
    case SVG2_BLEND_SCREEN:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_SRC_ADD_DEST_MINUS;
        break;
    case SVG2_BLEND_LIGHTEN:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_MAX_SRC_DEST;
        break;
    case SVG2_BLEND_DARKEN:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_MIN_SRC_DEST;
        break;
    case SVG2_BLEND_DIFFERENCE:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_DEST_SUB_SRC_ABS;
        break;
    case SVG2_BLEND_EXCLUSION:
        factor_config->factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
        factor_config->factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_INV_DEST_ALPHA;
        factor_config->factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_INV_SRC_ALPHA;
        factor_config->factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_DEST_ALPHA;
        factor_config->final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
        factor_config->srcchannelmode        = VG_LITE_CHANNEL_MODE_SRC_COLOR;
        factor_config->dstchannelmode        = VG_LITE_CHANNEL_MODE_SRC_ADD_DEST_MINUS2;
        break;
    case VG_LITE_BLEND_FACTOR_CONFIG:
        if (s_context.factor_config_blend_enable) {
            factor_config->factor_src_alpha      = factor_config_blend.factor_src_alpha;
            factor_config->factor_src_color      = factor_config_blend.factor_src_color;
            factor_config->factor_dst_alpha      = factor_config_blend.factor_dst_alpha;
            factor_config->factor_dst_color      = factor_config_blend.factor_dst_color;
            factor_config->final_equation_opcode = factor_config_blend.final_equation_opcode;
            factor_config->dstchannelmode        = factor_config_blend.dst_channel_mode;
            factor_config->srcchannelmode        = factor_config_blend.src_channel_mode;
        }
        else {
            VGLITE_LOG("Porter duff factor is not configured, please configure it via vg_lite_blend_func() first.\n");
            return;
        }
        break;
    default:
        break;
    }
};

/* Config parameters according to the blend mode. */
vg_lite_void config_yuv2rgb_parameter(vg_lite_yuv2rgb_t yuv2rgb, vg_yuv2rgb_config_t* yuv2rgb_config)
{
    if (yuv2rgb_config == NULL) {
        return;
    }

    switch (yuv2rgb) {
    case VG_LITE_YUV601:
        yuv2rgb_config->yuv2rgb_coef0_0       = 0x12A;
        yuv2rgb_config->yuv2rgb_coef0_1       = 0x0;
        yuv2rgb_config->yuv2rgb_coef1_0       = 0x199;
        yuv2rgb_config->yuv2rgb_coef1_1       = 0x12A;
        yuv2rgb_config->yuv2rgb_coef2_0       = 0xFF9c;
        yuv2rgb_config->yuv2rgb_coef2_1       = 0xFF30;
        yuv2rgb_config->yuv2rgb_coef3_0       = 0x12A;
        yuv2rgb_config->yuv2rgb_coef3_1       = 0x204;
        yuv2rgb_config->yuv2rgb_coef4_0       = 0x0;
        yuv2rgb_config->yuv2rgb_pre_offset_y  = 0x10;
        yuv2rgb_config->yuv2rgb_pre_offset_u  = 0x80;
        yuv2rgb_config->yuv2rgb_pre_offset_v  = 0x80;
        yuv2rgb_config->yuv2rgb_post_offset_r = 0x0;
        yuv2rgb_config->yuv2rgb_post_offset_g = 0x0;
        yuv2rgb_config->yuv2rgb_post_offset_b = 0x0;
        break;
    case VG_LITE_YUV709:
        yuv2rgb_config->yuv2rgb_coef0_0       = 0x12A;
        yuv2rgb_config->yuv2rgb_coef0_1       = 0x0;
        yuv2rgb_config->yuv2rgb_coef1_0       = 0x1CB;
        yuv2rgb_config->yuv2rgb_coef1_1       = 0x12A;
        yuv2rgb_config->yuv2rgb_coef2_0       = 0xFFC9;
        yuv2rgb_config->yuv2rgb_coef2_1       = 0xFF78;
        yuv2rgb_config->yuv2rgb_coef3_0       = 0x12A;
        yuv2rgb_config->yuv2rgb_coef3_1       = 0x21D;
        yuv2rgb_config->yuv2rgb_coef4_0       = 0x0;
        yuv2rgb_config->yuv2rgb_pre_offset_y  = 0x10;
        yuv2rgb_config->yuv2rgb_pre_offset_u  = 0x80;
        yuv2rgb_config->yuv2rgb_pre_offset_v  = 0x80;
        yuv2rgb_config->yuv2rgb_post_offset_r = 0x0;
        yuv2rgb_config->yuv2rgb_post_offset_g = 0x0;
        yuv2rgb_config->yuv2rgb_post_offset_b = 0x0;
        break;
    case VG_LITE_YUV601_FULL:
        yuv2rgb_config->yuv2rgb_coef0_0       = 0x100;
        yuv2rgb_config->yuv2rgb_coef0_1       = 0x0;
        yuv2rgb_config->yuv2rgb_coef1_0       = 0x167;
        yuv2rgb_config->yuv2rgb_coef1_1       = 0x100;
        yuv2rgb_config->yuv2rgb_coef2_0       = 0xFFA8;
        yuv2rgb_config->yuv2rgb_coef2_1       = 0xFF49;
        yuv2rgb_config->yuv2rgb_coef3_0       = 0x100;
        yuv2rgb_config->yuv2rgb_coef3_1       = 0x1C6;
        yuv2rgb_config->yuv2rgb_coef4_0       = 0x0;
        yuv2rgb_config->yuv2rgb_pre_offset_y  = 0x0;
        yuv2rgb_config->yuv2rgb_pre_offset_u  = 0x80;
        yuv2rgb_config->yuv2rgb_pre_offset_v  = 0x80;
        yuv2rgb_config->yuv2rgb_post_offset_r = 0x0;
        yuv2rgb_config->yuv2rgb_post_offset_g = 0x0;
        yuv2rgb_config->yuv2rgb_post_offset_b = 0x0;
        break;
    case VG_LITE_YUV709_FULL:
        yuv2rgb_config->yuv2rgb_coef0_0       = 0x100;
        yuv2rgb_config->yuv2rgb_coef0_1       = 0x0;
        yuv2rgb_config->yuv2rgb_coef1_0       = 0x193;
        yuv2rgb_config->yuv2rgb_coef1_1       = 0x100;
        yuv2rgb_config->yuv2rgb_coef2_0       = 0xFFD0;
        yuv2rgb_config->yuv2rgb_coef2_1       = 0xFF88;
        yuv2rgb_config->yuv2rgb_coef3_0       = 0x100;
        yuv2rgb_config->yuv2rgb_coef3_1       = 0x1DB;
        yuv2rgb_config->yuv2rgb_coef4_0       = 0x0;
        yuv2rgb_config->yuv2rgb_pre_offset_y  = 0x0;
        yuv2rgb_config->yuv2rgb_pre_offset_u  = 0x80;
        yuv2rgb_config->yuv2rgb_pre_offset_v  = 0x80;
        yuv2rgb_config->yuv2rgb_post_offset_r = 0x0;
        yuv2rgb_config->yuv2rgb_post_offset_g = 0x0;
        yuv2rgb_config->yuv2rgb_post_offset_b = 0x0;
        break;
    default:
        break;
    }
}

/* Convert VGLite uv swizzle enums to HW values. */
vg_lite_uint32_t convert_uv_swizzle(vg_lite_swizzle_t swizzle)
{
    switch (swizzle) {
    case VG_LITE_SWIZZLE_UV:
        return 0x00000040;
        break;

    case VG_LITE_SWIZZLE_VU:
        return 0x00000050;

    default:
        return 0;
        break;
    }
}

/* Convert VGLite yuv standard enums to HW values. */
vg_lite_uint32_t convert_yuv2rgb(vg_lite_yuv2rgb_t yuv)
{
    switch (yuv) {
    case VG_LITE_YUV601:
    case VG_LITE_YUV601_FULL:
        return 0;
        break;

    case VG_LITE_YUV709:
    case VG_LITE_YUV709_FULL:
        return 0x00008000;

    default:
        return 0;
        break;
    }
}

#if gcFEATURE_VG_FULL_RANGE_YUV2RGB
static vg_lite_error_t config_yuv2rgb_conversion_coef(vg_lite_yuv2rgb_t yuv2rgb)
{
    vg_lite_error_t     error;
    vg_yuv2rgb_config_t yuv2rgb_config;

    config_yuv2rgb_parameter(yuv2rgb, &yuv2rgb_config);

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AB4,
                                    yuv2rgb_config.yuv2rgb_coef0_0 | yuv2rgb_config.yuv2rgb_coef0_1 << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AB6,
                                    yuv2rgb_config.yuv2rgb_coef1_0 | yuv2rgb_config.yuv2rgb_coef1_1 << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AB8,
                                    yuv2rgb_config.yuv2rgb_coef2_0 | yuv2rgb_config.yuv2rgb_coef2_1 << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0ABA,
                                    yuv2rgb_config.yuv2rgb_coef3_0 | yuv2rgb_config.yuv2rgb_coef3_1 << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0ABC, yuv2rgb_config.yuv2rgb_coef4_0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0C02,
                                    yuv2rgb_config.yuv2rgb_pre_offset_y | yuv2rgb_config.yuv2rgb_pre_offset_u << 8
                                        | yuv2rgb_config.yuv2rgb_pre_offset_v << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0C04,
                                    yuv2rgb_config.yuv2rgb_post_offset_r | yuv2rgb_config.yuv2rgb_post_offset_g << 8
                                        | yuv2rgb_config.yuv2rgb_post_offset_b << 16));

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AB5,
                                    yuv2rgb_config.yuv2rgb_coef0_0 | yuv2rgb_config.yuv2rgb_coef0_1 << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AB7,
                                    yuv2rgb_config.yuv2rgb_coef1_0 | yuv2rgb_config.yuv2rgb_coef1_1 << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AB9,
                                    yuv2rgb_config.yuv2rgb_coef2_0 | yuv2rgb_config.yuv2rgb_coef2_1 << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0ABB,
                                    yuv2rgb_config.yuv2rgb_coef3_0 | yuv2rgb_config.yuv2rgb_coef3_1 << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0ABD, yuv2rgb_config.yuv2rgb_coef4_0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0C03,
                                    yuv2rgb_config.yuv2rgb_pre_offset_y | yuv2rgb_config.yuv2rgb_pre_offset_u << 8
                                        | yuv2rgb_config.yuv2rgb_pre_offset_v << 16));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0C05,
                                    yuv2rgb_config.yuv2rgb_post_offset_r | yuv2rgb_config.yuv2rgb_post_offset_g << 8
                                        | yuv2rgb_config.yuv2rgb_post_offset_b << 16));

    return error;
}
#endif

/* submit/stall/handle_cmd_overflow now live in vg_lite_command.c (see vg_lite_command.h). */
#if gcFEATURE_VG_MESH_FOR_FRAME
vg_lite_error_t mesh_rt_reset(vg_lite_buffer_t* target);
vg_lite_error_t vg_lite_target_mesh_copy(vg_lite_buffer_t* target);
#endif

/* Get the inversion of a matrix. */
vg_lite_uint32_t inverse(vg_lite_matrix_t* result, vg_lite_matrix_t* matrix)
{
    vg_lite_float_t det00, det01, det02;
    vg_lite_float_t d;
    vg_lite_int32_t isAffine;

    /* Test for identity matrix. */
    if (matrix == NULL) {
        result->m[0][0] = 1.0f;
        result->m[0][1] = 0.0f;
        result->m[0][2] = 0.0f;
        result->m[1][0] = 0.0f;
        result->m[1][1] = 1.0f;
        result->m[1][2] = 0.0f;
        result->m[2][0] = 0.0f;
        result->m[2][1] = 0.0f;
        result->m[2][2] = 1.0f;

        /* Success. */
        return 1;
    }

    det00 = (matrix->m[1][1] * matrix->m[2][2]) - (matrix->m[2][1] * matrix->m[1][2]);
    det01 = (matrix->m[2][0] * matrix->m[1][2]) - (matrix->m[1][0] * matrix->m[2][2]);
    det02 = (matrix->m[1][0] * matrix->m[2][1]) - (matrix->m[2][0] * matrix->m[1][1]);

    /* Compute determinant. */
    d = (matrix->m[0][0] * det00) + (matrix->m[0][1] * det01) + (matrix->m[0][2] * det02);

    /* Return 0 if there is no inverse matrix. */
    if (d == 0.0f)
        return 0;

    /* Compute reciprocal. */
    d = 1.0f / d;

    /* Determine if the matrix is affine. */
    isAffine = (matrix->m[2][0] == 0.0f) && (matrix->m[2][1] == 0.0f) && (matrix->m[2][2] == 1.0f);

    result->m[0][0] = d * det00;
    result->m[0][1] = d * ((matrix->m[2][1] * matrix->m[0][2]) - (matrix->m[0][1] * matrix->m[2][2]));
    result->m[0][2] = d * ((matrix->m[0][1] * matrix->m[1][2]) - (matrix->m[1][1] * matrix->m[0][2]));
    result->m[1][0] = d * det01;
    result->m[1][1] = d * ((matrix->m[0][0] * matrix->m[2][2]) - (matrix->m[2][0] * matrix->m[0][2]));
    result->m[1][2] = d * ((matrix->m[1][0] * matrix->m[0][2]) - (matrix->m[0][0] * matrix->m[1][2]));
    result->m[2][0] = isAffine ? 0.0f : d * det02;
    result->m[2][1] = isAffine ? 0.0f : d * ((matrix->m[2][0] * matrix->m[0][1]) - (matrix->m[0][0] * matrix->m[2][1]));
    result->m[2][2] = isAffine ? 1.0f : d * ((matrix->m[0][0] * matrix->m[1][1]) - (matrix->m[1][0] * matrix->m[0][1]));

    /* Success. */
    return 1;
}

/* Transform a 2D point by a given matrix. */
vg_lite_uint32_t transform(vg_lite_point_t* result, vg_lite_float_t x, vg_lite_float_t y, vg_lite_matrix_t* matrix)
{
    vg_lite_float_t pt_x;
    vg_lite_float_t pt_y;
    vg_lite_float_t pt_w;

    /* Test for identity matrix. */
    if (matrix == NULL) {
        result->x = (vg_lite_int32_t)x;
        result->y = (vg_lite_int32_t)y;

        /* Success. */
        return 1;
    }

    if (((matrix->m[0][1] != 0.0f) || (matrix->m[1][0] != 0.0f) || (matrix->m[2][0] != 0.0f)
         || (matrix->m[2][1] != 0.0f) || (matrix->m[2][2] != 1.0f))
        && (s_context.filter == VG_LITE_FILTER_LINEAR || s_context.filter == VG_LITE_FILTER_BI_LINEAR)) {
        if (x != 0) {
            x = x + 0.5f;
        }

        if (y != 0 && s_context.filter == VG_LITE_FILTER_BI_LINEAR) {
            y = y + 0.5f;
        }
    }

    /* Transform x, y, and w. */
    pt_x = (x * matrix->m[0][0]) + (y * matrix->m[0][1]) + matrix->m[0][2];
    pt_y = (x * matrix->m[1][0]) + (y * matrix->m[1][1]) + matrix->m[1][2];
    pt_w = (x * matrix->m[2][0]) + (y * matrix->m[2][1]) + matrix->m[2][2];

    if (pt_w <= 0.0f) {
        s_context.filter = 0;
        return 0;
    }

    /* Compute projected x and y. */
    if (pt_x < 0) {
        result->x = (vg_lite_int32_t)((pt_x / pt_w) - 0.5f);
    }
    else {
        result->x = (vg_lite_int32_t)((pt_x / pt_w) + 0.5f);
    }
    if (pt_y < 0) {
        result->y = (vg_lite_int32_t)((pt_y / pt_w) - 0.5f);
    }
    else {
        result->y = (vg_lite_int32_t)((pt_y / pt_w) + 0.5f);
    }

    /* Success. */
    return 1;
}

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
/* Transform a 2D float point by a given matrix. */
vg_lite_uint32_t transform_float(vg_lite_float_point_t* result, vg_lite_float_t x, vg_lite_float_t y,
                                 vg_lite_matrix_t* matrix)
{
    vg_lite_float_t pt_x;
    vg_lite_float_t pt_y;
    vg_lite_float_t pt_w;

    /* Test for identity matrix. */
    if (matrix == NULL) {
        result->x = truncf(x);
        result->y = truncf(y);

        /* Success. */
        return 1;
    }

    /* Transform x, y, and w. */
    pt_x = (x * matrix->m[0][0]) + (y * matrix->m[0][1]) + matrix->m[0][2];
    pt_y = (x * matrix->m[1][0]) + (y * matrix->m[1][1]) + matrix->m[1][2];
    pt_w = (x * matrix->m[2][0]) + (y * matrix->m[2][1]) + matrix->m[2][2];

    if (pt_w <= 0.0f)
        return 0;

    /* Compute projected x and y. */
    result->x = (pt_x / pt_w);
    result->y = (pt_y / pt_w);

    /* Success. */
    return 1;
}
#endif

/* Flush specific VG module. */
static vg_lite_error_t flush_target(vg_lite_void)
{
    vg_lite_error_t    error   = VG_LITE_SUCCESS;
    vg_lite_context_t* context = GET_CONTEXT();

    do {
        VG_LITE_BREAK_ERROR(push_state(context, 0x0A1B, 0x00000011));
        VG_LITE_BREAK_ERROR(push_stall(context, 7));
    } while (VGL_FALSE);

    return error;
}

/* Allocate memory for image. */
static vg_lite_error_t image_buffer_update(vg_lite_buffer_t* image, vg_lite_uint32_t width)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    VG_LITE_CHECK_NULL_POINTER(image);

    /* Check if the memory is reusable. */
    if (image->handle != NULL) {
        if ((vg_lite_uint32_t)GET_BUFFER_WIDTH(image) >= width)
            return VG_LITE_SUCCESS;
        /* If the memory size is insufficient, release the old memory first. */
        VG_LITE_RETURN_ERROR(vg_lite_free(image));
    }

    /* Allocate the color ramp surface. */
    memset(image, 0, sizeof(vg_lite_buffer_t));
    image->width      = width;
    image->height     = 1;
    image->stride     = 0;
    image->image_mode = VG_LITE_NONE_IMAGE_MODE;
    image->format     = VG_LITE_ABGR8888;

    /* Allocate image buffer. */
    VG_LITE_RETURN_ERROR(vg_lite_allocate(image));

    return error;
}

/**
 * Pre-flight command buffer space check: ensure enough space for a complete
 * draw operation.  Call once at the top of each API function (blit, clear, draw)
 * with the worst-case command byte count.  This eliminates the per-push_state
 * overflow checks for the remainder of the call — the inline HANDLE_CMD_OVERFLOW
 * macro becomes a no-op since the space is already guaranteed.
 *
 * If the buffer cannot accommodate the request, it is flushed and reclaimed.
 */
static vg_lite_error_t ensure_cmdbuf_space(vg_lite_context_t* context, vg_lite_uint32_t bytes)
{
    if (!has_valid_command_buffer(context))
        return VG_LITE_NO_CONTEXT;

    if (CMDBUF_OFFSET(*context) + bytes >= CMDBUF_SIZE(*context)) {
        return handle_cmd_overflow_slow(CMDBUF_OFFSET(*context) + bytes, context);
    }
    return VG_LITE_SUCCESS;
}

/* Maximum command buffer bytes consumed by a single vg_lite_blit call.
 * set_render_target: ~6 regs * 8 = 48
 * blend factors:     1 batch of 6 = 28
 * draw control:      ~8 regs * 8 = 64
 * step values:       3 batches   = 48
 * source config:     ~8 regs * 8 = 64
 * rectangle:                       8
 * stripe mode:       2 regs * 8 = 16
 * YUV/planar:        ~3 regs * 8 = 24
 * precision opt:     ~6 regs * 8 = 48
 * submit END:                      8
 * Padding/headroom:               64
 * Total:                         ~420, rounded up to 512
 */
#define VG_LITE_BLIT_CMD_BUDGET  512

/* Set the current render target. */
vg_lite_error_t set_render_target(vg_lite_buffer_t* target)
{
    vg_lite_error_t  error           = VG_LITE_SUCCESS;
    vg_lite_uint32_t yuv2rgb         = 0;
    vg_lite_uint32_t uv_swiz         = 0;
    vg_lite_uint32_t tile_setting    = 0;
    vg_lite_uint32_t compress_mode   = 0;
    vg_lite_uint32_t mirror_mode     = 0;
    vg_lite_uint32_t premultiply_dst = 0;
    vg_lite_uint32_t rgb_alphadiv    = 0;
    vg_lite_uint32_t read_dest       = 0;
    vg_lite_uint32_t dst_format      = 0;
    vg_lite_uint32_t rt_changed      = 0;

    VG_LITE_CHECK_NULL_POINTER(target);

    /* Check if render target parameters are really changed. */
    if (RT_FIELDS_CHANGED(s_context.rtbuffer, target)) {
        rt_changed = 1;
    }
    /* Simply return if render target, scissor, mirror, gamma, flexa states are not changed. */
    if (
        !rt_changed && !s_context.scissor_dirty && !s_context.mirror_dirty && !s_context.gamma_dirty
#if gcFEATURE_VG_FLEXA
        && !s_context.flexa_dirty
#endif
#if gcFEATURE_VG_MESH_FOR_FRAME
        && !s_context.mesh_mode_dirty && !(s_context.mesh_mode && s_context.mesh_dirty)
#endif
    ) {
        return VG_LITE_SUCCESS;
    }

#if gcFEATURE_VG_ERROR_CHECK
    VG_LITE_RETURN_ERROR(feature_check_target_yuv_output_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_planar_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_render_target_mesh_for_frame(target, s_context.mesh_mode, s_context.mirror_dirty,
                                                                    s_context.mesh_height));
    VG_LITE_RETURN_ERROR(feature_check_mesh_render_target(s_context.rtbuffer, target, s_context.mesh_mode,
                                                          s_context.mesh_dirty, s_context.mesh_height,
                                                          s_context.mesh_count));
    VG_LITE_RETURN_ERROR(feature_check_flexa_render_target(s_context.rtbuffer, target, s_context.sync_mode,
                                                           s_context.flexa_dirty));
    VG_LITE_RETURN_ERROR(dstbuf_align_check(target));
    VG_LITE_RETURN_ERROR(feature_check_compress(target->format, target->compress_mode, target->tiled,
                                                GET_BUFFER_WIDTH(target), GET_BUFFER_HEIGHT(target)));
#endif /* gcFEATURE_VG_ERROR_CHECK */

    /* Flush previous render target before setting the new render target. */
    VG_LITE_RETURN_ERROR(feature_check_hw_stall_scissor_target());

    /* Program render target states */
    {
#if gcFEATURE_VG_YUV_OUTPUT
        if (is_yuv2rgb_source_format(target->format)) {
            yuv2rgb = convert_yuv2rgb(target->yuv.yuv2rgb);
            uv_swiz = convert_uv_swizzle(target->yuv.swizzle);
        }
#endif

#if gcFEATURE_VG_NEW_FACTOR
        yuv2rgb = convert_yuv2rgb(target->yuv.yuv2rgb);
#endif

        mirror_mode   = chip_get_mirror_mode(s_context.mirror_orient);
        compress_mode = ((vg_lite_uint32_t)target->compress_mode) << 25;

        if (target->premultiplied || target->apply_premult) {
            premultiply_dst = 0x00000100;
        }
        if (target->svg_blend_flag)
            premultiply_dst = 0x0000000;

#if gcFEATURE_VG_HW_PREMULTIPLY
        rgb_alphadiv = 0x00000200;
#endif
        read_dest  = feature_set_reg_filed_for_read_destination(target);
        dst_format = convert_target_format(target->format);
        if (dst_format == 0xFF) {
            printf("Target format: 0x%x is not supported.\n", target->format);
            return VG_LITE_NOT_SUPPORT;
        }
#if gcFEATURE_VG_MESH_FOR_FRAME
#if VG_3D_ENABLE
        /* gcregVGTargetFrameBounds. */
        if (s_context.mesh_mode) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x14C,
                                            GET_BUFFER_WIDTH(target) | (GET_BUFFER_HEIGHT(target) << 16)));
        }
#endif
#endif
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A10,
                                        dst_format | read_dest | uv_swiz | yuv2rgb | compress_mode | mirror_mode
                                            | s_context.gamma_value | premultiply_dst | rgb_alphadiv));

        s_context.mirror_dirty = 0;
        s_context.gamma_dirty  = 0;

        /* Set scissor rectangle on the render target */
        if (s_context.scissor_set) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A13,
                                            (MIN(s_context.scissor[2], GET_BUFFER_WIDTH(target)))
                                                | (((MIN(s_context.scissor[3], GET_BUFFER_HEIGHT(target))) << 16))));
        }
        else {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A13,
                                            GET_BUFFER_WIDTH(target) | (GET_BUFFER_HEIGHT(target) << 16)));
        }
        s_context.scissor_dirty = 0;
#if gcFEATURE_VG_MESH_FOR_FRAME
        if (s_context.mesh_mode) {
            s_context.mesh_dirty = 0;
        }
#endif

        tile_setting = (target->tiled != VG_LITE_LINEAR) ? 0x10000000 : 0;

        /* 24bit format stride configured to 4bpp. */
        if (target->format >= VG_LITE_RGB888 && target->format <= VG_LITE_RGBA5658) {
            vg_lite_uint32_t stride = target->stride / 3 * 4;
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A12, stride | tile_setting));
        }
        else {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A12, target->stride | tile_setting));
        }

#if gcFEATURE_VG_MESH_FOR_FRAME
        s_context.mesh_mode_dirty = 0;
#if gcFEATURE_VG_SIMPLE_BLT || gcFEATURE_VG_EXTERNAL_DMA_MESH
        if ((s_context.mesh_mode == VG_LITE_MESH_COPY_INTERNAL) || (s_context.mesh_mode == VG_LITE_MESH_COPY_EXTERNAL)) {
#if _WIN32
            /* The simulation of DMA in CModel requires additional register configuration */
            if (s_context.mesh_mode == VG_LITE_MESH_COPY_EXTERNAL) {
                VG_LITE_RETURN_ERROR(chip_set_mesh_copy_target_addr(&s_context, target->yuv.alpha_planar));
            }
#endif
            if (target->yuv.uv_planar) { /* Program uv plane address if necessary. */
                VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A5C, target->mesh_buffer->yuv.uv_planar));
            }
            if (target->yuv.alpha_planar) {
                VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A5D, target->mesh_buffer->yuv.alpha_planar));
            }
#if _WIN32
            /* The simulation of DMA in CModel requires additional register configuration */
            if (s_context.mesh_mode == VG_LITE_MESH_COPY_EXTERNAL) {
                VG_LITE_RETURN_ERROR(chip_set_mesh_copy_target_addr(&s_context, target->address));
            }
#endif
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A11, target->mesh_buffer->address));
            /* Base_address == target_address */
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AFF, target->mesh_buffer->address));
        }
        else
#endif
#endif
        {
            if (target->yuv.uv_planar) { /* Program uv plane address if necessary. */
                VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A5C, target->yuv.uv_planar));
            }
            if (target->yuv.alpha_planar) {
                VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A5D, target->yuv.alpha_planar));
            }

            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A11, target->address));
            /* Base_address == target_address */
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AFF, target->address));
        }
    }

#if gcFEATURE_VG_FLEXA
    s_context.flexa_dirty = 0;
#endif

    VG_LITE_TRACE_API("    set_render_target %p (%d, %d)\n", target, GET_BUFFER_WIDTH(target),
                      GET_BUFFER_HEIGHT(target));

    /* Copy the current render target parameters into s_context.rtbuffer */
    if (rt_changed) {
        memcpy(s_context.rtbuffer, target, sizeof(vg_lite_buffer_t));
    }

    return error;
}

vg_lite_void calculate_step_value(vg_lite_filter_t filter, vg_lite_matrix_t* inverse_matrix, vg_lite_int32_t width,
                                  vg_lite_int32_t height, vg_lite_float_t x_step[3], vg_lite_float_t y_step[3],
                                  vg_lite_float_t c_step[3])
{
#if gcFEATURE_VG_MATH_PRECISION_FIX_DISABLE
    if (filter == VG_LITE_FILTER_LINEAR) {
        /* Compute interpolation steps. */
        x_step[0] = (inverse_matrix->m[0][0] - 0.5f * inverse_matrix->m[2][0]);
        x_step[1] = inverse_matrix->m[1][0];
        x_step[2] = inverse_matrix->m[2][0];
        y_step[0] = (inverse_matrix->m[0][1] - 0.5f * inverse_matrix->m[2][1]);
        y_step[1] = inverse_matrix->m[1][1];
        y_step[2] = inverse_matrix->m[2][1];
        c_step[0] = (0.5f * (inverse_matrix->m[0][0] + inverse_matrix->m[0][1])
                     - 0.25f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[0][2]
                     - 0.5f * inverse_matrix->m[2][2]);
        c_step[1] = (0.5f * (inverse_matrix->m[1][0] + inverse_matrix->m[1][1]) + inverse_matrix->m[1][2]);
        c_step[2] = 0.5f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[2][2];
    }
    else if (filter == VG_LITE_FILTER_BI_LINEAR) {
        /* Shift the linear sampling points to center of pixels to avoid pixel offset issue */
        x_step[0] = (inverse_matrix->m[0][0] - 0.5f * inverse_matrix->m[2][0]);
        x_step[1] = (inverse_matrix->m[1][0] - 0.5f * inverse_matrix->m[2][0]);
        x_step[2] = inverse_matrix->m[2][0];
        y_step[0] = (inverse_matrix->m[0][1] - 0.5f * inverse_matrix->m[2][1]);
        y_step[1] = (inverse_matrix->m[1][1] - 0.5f * inverse_matrix->m[2][1]);
        y_step[2] = inverse_matrix->m[2][1];
        c_step[0] = (0.5f * (inverse_matrix->m[0][0] + inverse_matrix->m[0][1])
                     - 0.25f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[0][2]
                     - 0.5f * inverse_matrix->m[2][2]);
        c_step[1] = (0.5f * (inverse_matrix->m[1][0] + inverse_matrix->m[1][1])
                     - 0.25f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[1][2]
                     - 0.5f * inverse_matrix->m[2][2]);
        c_step[2] = 0.5f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[2][2];
    }
    else {
        /* Compute interpolation steps. */
        x_step[0] = inverse_matrix->m[0][0];
        x_step[1] = inverse_matrix->m[1][0];
        x_step[2] = inverse_matrix->m[2][0];
        y_step[0] = inverse_matrix->m[0][1];
        y_step[1] = inverse_matrix->m[1][1];
        y_step[2] = inverse_matrix->m[2][1];
        c_step[0] = (0.5f * (inverse_matrix->m[0][0] + inverse_matrix->m[0][1]) + inverse_matrix->m[0][2]);
        c_step[1] = (0.5f * (inverse_matrix->m[1][0] + inverse_matrix->m[1][1]) + inverse_matrix->m[1][2]);
        c_step[2] = 0.5f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[2][2];

        // For FL32 rounding trick
        vg_lite_uint32_t datax[2], datay[2], datac[2];
        for (vg_lite_int32_t idx = 0; idx < 2; idx++) {
            datax[idx] = *(vg_lite_uint32_t*)((vg_lite_pointer)&x_step[idx]);
            datay[idx] = *(vg_lite_uint32_t*)((vg_lite_pointer)&y_step[idx]);
            datac[idx] = *(vg_lite_uint32_t*)((vg_lite_pointer)&c_step[idx]);
        }
        for (vg_lite_int32_t i = 0; i < 2; i++) {
            vg_lite_int32_t aSign = (datax[i] & 0x80000000) >> 31;
            vg_lite_int32_t bSign = (datay[i] & 0x80000000) >> 31;
            vg_lite_int32_t cSign = (datac[i] & 0x80000000) >> 31;
            vg_lite_int32_t aIn   = (datax[i] & 0x20) >> 5;
            vg_lite_int32_t bIn   = (datay[i] & 0x20) >> 5;
            if ((aSign == 0) && (bSign == 0) && (aIn == bIn)) {
                vg_lite_int32_t cIn = (aSign ^ cSign) ^ ((~aIn) & 0x1);
                if (cIn == 0) {
                    datac[i] &= 0xFFFFFFDF;
                }
                else {
                    datac[i] |= 0x00000020;
                }
                c_step[i] = *(vg_lite_float_t*)((vg_lite_pointer)&datac[i]);
            }
        }
    }
#else
    if (filter == VG_LITE_FILTER_LINEAR) {
        /* Compute interpolation steps. */
        x_step[0] = (inverse_matrix->m[0][0] - 0.5f * inverse_matrix->m[2][0]) / width;
        x_step[1] = inverse_matrix->m[1][0] / height;
        x_step[2] = inverse_matrix->m[2][0];
        y_step[0] = (inverse_matrix->m[0][1] - 0.5f * inverse_matrix->m[2][1]) / width;
        y_step[1] = inverse_matrix->m[1][1] / height;
        y_step[2] = inverse_matrix->m[2][1];
        c_step[0] = (0.5f * (inverse_matrix->m[0][0] + inverse_matrix->m[0][1])
                     - 0.25f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[0][2]
                     - 0.5f * inverse_matrix->m[2][2])
                    / width;
        c_step[1] = (0.5f * (inverse_matrix->m[1][0] + inverse_matrix->m[1][1]) + inverse_matrix->m[1][2]) / height;
        c_step[2] = 0.5f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[2][2];
    }
    else if (filter == VG_LITE_FILTER_BI_LINEAR) {
        /* Shift the linear sampling points to center of pixels to avoid pixel offset issue */
        x_step[0] = (inverse_matrix->m[0][0] - 0.5f * inverse_matrix->m[2][0]) / width;
        x_step[1] = (inverse_matrix->m[1][0] - 0.5f * inverse_matrix->m[2][0]) / height;
        x_step[2] = inverse_matrix->m[2][0];
        y_step[0] = (inverse_matrix->m[0][1] - 0.5f * inverse_matrix->m[2][1]) / width;
        y_step[1] = (inverse_matrix->m[1][1] - 0.5f * inverse_matrix->m[2][1]) / height;
        y_step[2] = inverse_matrix->m[2][1];
        c_step[0] = (0.5f * (inverse_matrix->m[0][0] + inverse_matrix->m[0][1])
                     - 0.25f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[0][2]
                     - 0.5f * inverse_matrix->m[2][2])
                    / width;
        c_step[1] = (0.5f * (inverse_matrix->m[1][0] + inverse_matrix->m[1][1])
                     - 0.25f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[1][2]
                     - 0.5f * inverse_matrix->m[2][2])
                    / height;
        c_step[2] = 0.5f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[2][2];
    }
    else {
        /* Compute interpolation steps. */
        x_step[0] = inverse_matrix->m[0][0] / width;
        x_step[1] = inverse_matrix->m[1][0] / height;
        x_step[2] = inverse_matrix->m[2][0];
        y_step[0] = inverse_matrix->m[0][1] / width;
        y_step[1] = inverse_matrix->m[1][1] / height;
        y_step[2] = inverse_matrix->m[2][1];
        c_step[0] = (0.5f * (inverse_matrix->m[0][0] + inverse_matrix->m[0][1]) + inverse_matrix->m[0][2]) / width;
        c_step[1] = (0.5f * (inverse_matrix->m[1][0] + inverse_matrix->m[1][1]) + inverse_matrix->m[1][2]) / height;
        c_step[2] = 0.5f * (inverse_matrix->m[2][0] + inverse_matrix->m[2][1]) + inverse_matrix->m[2][2];
    }
#endif
}

#if gcFEATURE_VG_MESH_FOR_FRAME
vg_lite_error_t mesh_rt_reset(vg_lite_buffer_t* target)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;
    if (s_context.mesh_dirty && s_context.mesh_mode) {
        VG_LITE_RETURN_ERROR(set_render_target(target));
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A01, 0));
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A39, s_context.tessbuf.tess_x_y));
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A3A, s_context.tessbuf.tess_w_h));
        s_context.mesh_dirty = 0;
    }

    return error;
}

static vg_lite_error_t check_mesh_params(vg_lite_mesh_mode_t mesh_mode, vg_lite_uint32_t mesh_height,
                                         vg_lite_uint32_t mesh_count)
{
#if !gcFEATURE_VG_SIMPLE_BLT
    if (mesh_mode == VG_LITE_MESH_COPY_INTERNAL)
        return VG_LITE_NOT_SUPPORT;
#endif
#if !gcFEATURE_VG_EXTERNAL_DMA_MESH
    if (mesh_mode == VG_LITE_MESH_COPY_EXTERNAL)
        return VG_LITE_NOT_SUPPORT;
#endif

    if (mesh_mode == VG_LITE_MESH_COPY_INTERNAL || mesh_mode == VG_LITE_MESH_COPY_EXTERNAL)
        if (mesh_count <= 0 || mesh_count > 63)
            return VG_LITE_INVALID_ARGUMENT;
    if (mesh_mode && mesh_height <= 0)
        return VG_LITE_INVALID_ARGUMENT;

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_set_target_mesh(vg_lite_mesh_mode_t mesh_mode, vg_lite_uint32_t mesh_height,
                                        vg_lite_uint32_t mesh_count)
{
    DUMP_API_CALL(vg_lite_set_target_mesh);
    VG_LITE_TRACE_API("vg_lite_set_target_mesh\n");

    vg_lite_error_t            error = VG_LITE_SUCCESS;
    vg_lite_uint32_t           mesh_control;
    vg_lite_uint32_t           n              = 0;
    static vg_lite_mesh_mode_t last_mesh_mode = VG_LITE_MESH_DISABLE;

    VG_LITE_RETURN_ERROR(check_mesh_params(mesh_mode, mesh_height, mesh_count));
    VG_LITE_RETURN_ERROR(vg_lite_finish());

    mesh_control = 0;
    switch (mesh_mode) {
    case VG_LITE_MESH_DISABLE:
        /*disable*/
        s_context.mesh_mode   = VG_LITE_MESH_DISABLE;
        s_context.mesh_height = 0;
        s_context.mesh_count  = 0;
        break;

    case VG_LITE_MESH_COPY_EXTERNAL:
    case VG_LITE_MESH_COPY_INTERNAL:
        mesh_control |= mesh_count << 24;
    case VG_LITE_MESH_FRAME:
        n = mesh_height / 16 - 1;
        if (mesh_height % 16) {
            n++;
            printf("Mesh height not aligned for 16p. Set mesh height to %d\n", (n + 1) * 16);
        }
        s_context.mesh_mode   = mesh_mode;
        s_context.mesh_height = (n + 1) * 16;
        s_context.mesh_count  = mesh_count;
        mesh_control |= (n << 15);
        mesh_control |= (mesh_mode << 1);

        break;
    default:
        return VG_LITE_INVALID_ARGUMENT;
    }

#if VG_3D_ENABLE
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x148, mesh_control));
#else
    VG_LITE_RETURN_ERROR(vglite_kernel_set_target_mesh_control(mesh_control));
#if DUMP_CAPTURE
    vglitemDUMP_BUFFER("AHB", 0x520, &mesh_control, 0, 4);
#endif
#endif

    if (last_mesh_mode != mesh_mode) {
        s_context.mesh_mode_dirty = 1;
        last_mesh_mode            = mesh_mode;
    }

    return error;
}

#if gcFEATURE_VG_SIMPLE_BLT
vg_lite_error_t vg_lite_target_mesh_copy(vg_lite_buffer_t* target)
{
    DUMP_API_CALL(vg_lite_target_mesh_copy);

    vg_lite_float_t ratio = 1;

    if (target->compress_mode)
        ratio = _calc_decnano_compress_ratio(target->format, target->compress_mode);

    return chip_target_mesh_copy(&s_context, target, ratio);
}
#endif
#else
vg_lite_error_t vg_lite_set_target_mesh(vg_lite_mesh_mode_t mesh_mode, vg_lite_uint32_t mesh_height,
                                        vg_lite_uint32_t mesh_count)
{
    return VG_LITE_NOT_SUPPORT;
}

#endif /* gcFEATURE_VG_MESH_FOR_FRAME */

/*************** VGLite API Functions ***********************************************/

vg_lite_error_t vg_lite_clear(vg_lite_buffer_t* target, vg_lite_rectangle_t* rect, vg_lite_color_t color)
{
    DUMP_API_CALL(vg_lite_clear, target, rect, color);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_CLEAR_API);
    VG_LITE_TRACE_API("vg_lite_clear %p %p 0x%08X\n", target, rect, color);

    vg_lite_error_t  error;
    vg_lite_point_t  point_min, point_max;
    vg_lite_int32_t  left, top, right, bottom;
    vg_lite_uint32_t color32;
    vg_lite_uint32_t tile_setting = 0;
    vg_lite_uint32_t stripe_mode  = 0;
    vg_lite_uint32_t in_premult   = 0;
#if gcFEATURE_VG_PE_CLEAR || !gcFEATURE_VG_L8_3PPC_MODE
    vg_lite_bool_t use_pe_clear = VGL_FALSE;
#endif
#if gcFEATURE_VG_NEW_FACTOR
    vg_factor_config_t factor_config;
    factor_config.factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
    factor_config.factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
    factor_config.factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ZERO;
    factor_config.factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ZERO;
    factor_config.final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
    factor_config.srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
    factor_config.dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
#endif
#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((target->format >= VG_LITE_ABGR8565_PLANAR) && (target->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (target->sw24bit_buffer) {
            target->sw24bit_buffer->format = convert_24bit_format(target->format);
            target                         = target->sw24bit_buffer;
        }
    }
#endif

    if (rect)
        VG_LITE_TRACE_API("    Rect(%d, %d, %d, %d)\n", rect->x, rect->y, rect->width, rect->height);

#if gcFEATURE_VG_ERROR_CHECK
    VG_LITE_RETURN_ERROR(chip_check_target_format(target->format));
#endif

#if gcFEATURE_VG_GAMMA
    set_gamma_dest_only(target, VGL_FALSE);
#endif

    if (target->premultiplied) {
        in_premult            = 0x00000000;
        target->apply_premult = 0;
    }
    else {
        in_premult            = 0x10000000;
        target->apply_premult = 1;
    }
    error = set_render_target(target);
    if (error != VG_LITE_SUCCESS) {
        return error;
    }

    /* Get rectangle. */
    if (rect) {
        point_min.x = rect->x;
        point_min.y = rect->y;
        point_max.x = rect->x + rect->width;
        point_max.y = rect->y + rect->height;
    }
    else {
        point_min.x = 0;
        point_min.y = 0;
        point_max.x = GET_BUFFER_WIDTH(s_context.rtbuffer);
        point_max.y = GET_BUFFER_HEIGHT(s_context.rtbuffer);
    }

    /* Clip to target. */
    left   = 0;
    top    = 0;
    right  = GET_BUFFER_WIDTH(target);
    bottom = GET_BUFFER_HEIGHT(target);

    if (s_context.scissor_set && !target->scissor_buffer) {
        left   = MAX(s_context.scissor[0], left);
        top    = MAX(s_context.scissor[1], top);
        right  = MIN(s_context.scissor[2], right);
        bottom = MIN(s_context.scissor[3], bottom);
    }

    if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer) {
        left   = MAX(s_context.scissor_layer_range[0], left);
        top    = MAX(s_context.scissor_layer_range[1], top);
        right  = MIN(s_context.scissor_layer_range[2], right);
        bottom = MIN(s_context.scissor_layer_range[3], bottom);
    }

    point_min.x = MAX(point_min.x, left);
    point_min.y = MAX(point_min.y, top);
    point_max.x = MIN(point_max.x, right);
    point_max.y = MIN(point_max.y, bottom);

    /* No need to draw. */
    if ((point_max.x <= point_min.x) || (point_max.y <= point_min.y)) {
        return VG_LITE_SUCCESS;
    }
#if gcFEATURE_VG_PE_CLEAR
    use_pe_clear =
        ((!rect && (point_min.x == 0 && point_min.y == 0 && (point_max.x - point_min.x) == GET_BUFFER_WIDTH(target)))
         && !s_context.scissor_enable && !s_context.scissor_set && !s_context.enable_mask
         && !peclear_align_check(target, point_max.y - point_min.y));
#endif
    /* With gcFEATURE_VG_L8_3PPC_MODE == 0, rectangle clear keeps raw color. */
    color32 = color32 = ((target->format == VG_LITE_L8 || target->format == VG_LITE_A8L8)
#if !gcFEATURE_VG_L8_3PPC_MODE
        && use_pe_clear
#endif
        ) ? rgb_to_l(color, target) : color;

#if gcFEATURE_VG_RECTANGLE_TILED_OUT
    if (target->tiled == VG_LITE_TILED) {
        tile_setting = 0x40;
        stripe_mode  = 0x20000000;
    }
#endif

    {
        /* Setup the command buffer. */
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A34, 0));
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A02, color32));

        /* Clear operation is not affected by color transformation and pixel matrix.
         * So PE clear and push_rectangle() clear have the same clear result color.
         */
#if gcFEATURE_VG_NEW_FACTOR
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF6,
                                        factor_config.srcchannelmode | (factor_config.dstchannelmode << 8)));
        VG_LITE_RETURN_ERROR(push_src_factor_state(0x0AF8, factor_config.factor_src_alpha));
        VG_LITE_RETURN_ERROR(push_src_factor_state(0x0AF9, factor_config.factor_src_color));
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AFA, factor_config.factor_dst_alpha));
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AFB, factor_config.factor_dst_color));
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF7, factor_config.final_equation_opcode));
#endif

#if gcFEATURE_VG_PE_CLEAR
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A39, 0));
        s_context.tessbuf.tess_x_y = 0;
        if ((!rect && (point_min.x == 0 && point_min.y == 0 && (point_max.x - point_min.x) == GET_BUFFER_WIDTH(target)))
            && !s_context.scissor_enable && !s_context.scissor_set && !s_context.enable_mask
            && !peclear_align_check(target, point_max.y - point_min.y)) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00,
                                            in_premult | 0x00000004 | tile_setting | s_context.scissor_enable
                                                | stripe_mode));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A01, 0));
#if gcFEATURE_VG_MESH_WITH_DECNANO
            if (target->compress_mode && s_context.mesh_mode
                && ((target->format == VG_LITE_RGB888) || (target->format == VG_LITE_BGR888))) {
                VG_LITE_RETURN_ERROR(push_pe_clear(&s_context, target->stride / 3 * 4 * (point_max.y - point_min.y)));
            }
            else
#endif
                VG_LITE_RETURN_ERROR(push_pe_clear(&s_context, target->stride * (point_max.y - point_min.y)));
        }
        else
#endif
        {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00,
                                            in_premult | 0x00000001 | tile_setting | s_context.scissor_enable
                                                | stripe_mode));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A01, 0));
            VG_LITE_RETURN_ERROR(push_rectangle(&s_context, point_min.x, point_min.y, point_max.x - point_min.x,
                                                point_max.y - point_min.y));
        }

        /* flush VGPE after clear */
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000011));
    }
#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((target->format >= VG_LITE_ABGR8565) && (target->format <= VG_LITE_RGBA5658)) {
        if (target->sw24bit_planar_buffer)
            target = target->sw24bit_planar_buffer;
    }
#endif

    /* Success. */
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_blit2(vg_lite_buffer_t* target, vg_lite_buffer_t* source0, vg_lite_buffer_t* source1,
                              vg_lite_matrix_t* matrix0, vg_lite_matrix_t* matrix1, vg_lite_blend_t blend,
                              vg_lite_filter_t filter)
{
    DUMP_API_CALL(vg_lite_blit2, target, source0, source1, matrix0, matrix1, blend, filter);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_BLIT2_API);
    VG_LITE_TRACE_API("vg_lite_blit2 %p %p %p %p %p %d %d\n", target, source0, source1, matrix0, matrix1, blend, filter);

#if gcFEATURE_VG_DOUBLE_IMAGE && gcFEATURE_VG_IM_INPUT
    vg_lite_error_t  error;
    vg_lite_point_t  point_min0, point_max0, point_min1, point_max1, temp;
    vg_lite_matrix_t inverse_matrix;
    vg_lite_float_t  x_step[2][3];
    vg_lite_float_t  y_step[2][3];
    vg_lite_float_t  c_step[2][3];
    vg_lite_float_t  ratio0 = 1;
    vg_lite_float_t  ratio1 = 1;
    vg_lite_uint32_t imageMode;
    vg_lite_uint32_t blend_mode;
    vg_lite_uint32_t filter_mode = 0;
    vg_lite_int32_t  stride0;
    vg_lite_int32_t  stride1;
    vg_lite_int32_t  mask_format;
    vg_lite_uint32_t rotation   = 0;
    vg_lite_uint32_t conversion = 0;
    vg_lite_uint32_t tiled0, tiled1;
    vg_lite_int32_t  left, right, bottom, top;

#if gcFEATURE_VG_ERROR_CHECK
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(source0->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(source1->format));
    VG_LITE_RETURN_ERROR(feature_check_source_packed_yuy_input(source0->format));
    VG_LITE_RETURN_ERROR(feature_check_source_packed_yuy_input(source1->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_yuv_input(source0->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_yuv_input(source1->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_nv24_input(source0->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_nv24_input(source1->format));
    VG_LITE_RETURN_ERROR(feature_check_source_ayuv_input(source0->format));
    VG_LITE_RETURN_ERROR(feature_check_source_ayuv_input(source1->format));
    VG_LITE_RETURN_ERROR(feature_check_source_yuv_tiled_input(source0->format, source0->tiled));
    VG_LITE_RETURN_ERROR(feature_check_source_yuv_tiled_input(source1->format, source1->tiled));
    VG_LITE_RETURN_ERROR(feature_check_new_blend_mode(blend));
    VG_LITE_RETURN_ERROR(feature_check_lvgl_recolor_image_mode(source0->image_mode));
    VG_LITE_RETURN_ERROR(feature_check_lvgl_recolor_image_mode(source1->image_mode));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_target_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_source_format(source0->format));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_source_format(source1->format));
#endif /* gcFEATURE_VG_ERROR_CHECK */

    if (!matrix0) {
        matrix0 = &identity_mtx;
    }
    if (!matrix1) {
        matrix1 = &identity_mtx;
    }

    error = set_render_target(target);
    if (error != VG_LITE_SUCCESS) {
        return error;
    }

    /* Check if the specified matrix has rotation or perspective. */
    if ((matrix0->m[0][1] != 0.0f) || (matrix0->m[1][0] != 0.0f) || (matrix0->m[2][0] != 0.0f)
        || (matrix0->m[2][1] != 0.0f) || (matrix0->m[2][2] != 1.0f)) {
        /* Mark that we have rotation. */
        rotation = 0x8000;
    }

    conversion = feature_a124_a8l8_l8_conversion(target->format, source0->format);

    /* Calculate transformation for Image0 (Paint) & Image1 (Image). */
    /* Image1. */
    /* Transform image (0,0) to screen. */
    if (!transform(&temp, 0.0f, 0.0f, matrix0))
        return VG_LITE_INVALID_ARGUMENT;

    /* Set initial point. */
    point_min0 = temp;
    point_max0 = temp;

    /* Transform image (0,height) to screen. */
    if (!transform(&temp, 0.0f, (vg_lite_float_t)GET_BUFFER_HEIGHT(source0), matrix0))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min0.x)
        point_min0.x = temp.x;
    if (temp.y < point_min0.y)
        point_min0.y = temp.y;
    if (temp.x > point_max0.x)
        point_max0.x = temp.x;
    if (temp.y > point_max0.y)
        point_max0.y = temp.y;

    /* Transform image (width,height) to screen. */
    if (!transform(&temp, (vg_lite_float_t)GET_BUFFER_WIDTH(source0), (vg_lite_float_t)GET_BUFFER_HEIGHT(source0),
                   matrix0))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min0.x)
        point_min0.x = temp.x;
    if (temp.y < point_min0.y)
        point_min0.y = temp.y;
    if (temp.x > point_max0.x)
        point_max0.x = temp.x;
    if (temp.y > point_max0.y)
        point_max0.y = temp.y;

    /* Transform image (width,0) to screen. */
    if (!transform(&temp, (vg_lite_float_t)GET_BUFFER_WIDTH(source0), 0.0f, matrix0))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min0.x)
        point_min0.x = temp.x;
    if (temp.y < point_min0.y)
        point_min0.y = temp.y;
    if (temp.x > point_max0.x)
        point_max0.x = temp.x;
    if (temp.y > point_max0.y)
        point_max0.y = temp.y;

    /* Clip to target. */
    if (s_context.scissor_set) {
        left   = s_context.scissor[0];
        top    = s_context.scissor[1];
        right  = s_context.scissor[2];
        bottom = s_context.scissor[3];
    }
    else {
        left = top = 0;
        right      = GET_BUFFER_WIDTH(target);
        bottom     = GET_BUFFER_HEIGHT(target);
    }

    point_min0.x = MAX(point_min0.x, left);
    point_min0.y = MAX(point_min0.y, top);
    point_max0.x = MIN(point_max0.x, right);
    point_max0.y = MIN(point_max0.y, bottom);

    if ((point_max0.x - point_min0.x) <= 0 || (point_max0.y - point_min0.y) <= 0)
        return VG_LITE_SUCCESS;
    /* Compute inverse matrix. */
    if (!inverse(&inverse_matrix, matrix0))
        return VG_LITE_SUCCESS;

    /* Compute interpolation steps for image1 (Image). */
    calculate_step_value(filter, &inverse_matrix, GET_BUFFER_WIDTH(source0), GET_BUFFER_HEIGHT(source0), &x_step[1][0],
                         &y_step[1][0], &c_step[1][0]);

    /* Image0 (Paint, as background ). */
    /* Transform image (0,0) to screen. */
    if (!transform(&temp, 0.0f, 0.0f, matrix1))
        return VG_LITE_INVALID_ARGUMENT;

    /* Set initial point. */
    point_min1 = temp;
    point_max1 = temp;

    /* Transform image (0,height) to screen. */
    if (!transform(&temp, 0.0f, (vg_lite_float_t)GET_BUFFER_HEIGHT(source1), matrix1))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min1.x)
        point_min1.x = temp.x;
    if (temp.y < point_min1.y)
        point_min1.y = temp.y;
    if (temp.x > point_max1.x)
        point_max1.x = temp.x;
    if (temp.y > point_max1.y)
        point_max1.y = temp.y;

    /* Transform image (width,height) to screen. */
    if (!transform(&temp, (vg_lite_float_t)GET_BUFFER_WIDTH(source1), (vg_lite_float_t)GET_BUFFER_HEIGHT(source1),
                   matrix1))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min1.x)
        point_min1.x = temp.x;
    if (temp.y < point_min1.y)
        point_min1.y = temp.y;
    if (temp.x > point_max1.x)
        point_max1.x = temp.x;
    if (temp.y > point_max1.y)
        point_max1.y = temp.y;

    /* Transform image (width,0) to screen. */
    if (!transform(&temp, (vg_lite_float_t)GET_BUFFER_WIDTH(source1), 0.0f, matrix1))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min1.x)
        point_min1.x = temp.x;
    if (temp.y < point_min1.y)
        point_min1.y = temp.y;
    if (temp.x > point_max1.x)
        point_max1.x = temp.x;
    if (temp.y > point_max1.y)
        point_max1.y = temp.y;

    /* Clip to target. */
    if (s_context.scissor_set) {
        left   = s_context.scissor[0];
        top    = s_context.scissor[1];
        right  = s_context.scissor[2];
        bottom = s_context.scissor[3];
    }
    else {
        left = top = 0;
        right      = GET_BUFFER_WIDTH(target);
        bottom     = GET_BUFFER_HEIGHT(target);
    }

    point_min1.x = MAX(point_min1.x, left);
    point_min1.y = MAX(point_min1.y, top);
    point_max1.x = MIN(point_max1.x, right);
    point_max1.y = MIN(point_max1.y, bottom);

    /* Compute inverse matrix. */
    if (!inverse(&inverse_matrix, matrix1))
        return VG_LITE_SUCCESS;

    /* Compute interpolation steps for image1 (Image). */
    calculate_step_value(filter, &inverse_matrix, GET_BUFFER_WIDTH(source1), GET_BUFFER_HEIGHT(source1), &x_step[0][0],
                         &y_step[0][0], &c_step[0][0]);

    /* DOUBLE_IMAGE mode. */
    imageMode  = 0x5000;
    blend_mode = convert_blend(blend);
    tiled0     = (source0->tiled != VG_LITE_LINEAR) ? 0x10000000 : 0;
    tiled1     = (source1->tiled != VG_LITE_LINEAR) ? 0x10000000 : 0;

    switch (filter) {
    case VG_LITE_FILTER_POINT:
        filter_mode = 0;
        break;

    case VG_LITE_FILTER_LINEAR:
        filter_mode = 0x10000;
        break;

    case VG_LITE_FILTER_BI_LINEAR:
        filter_mode = 0x20000;
        break;

    case VG_LITE_FILTER_GAUSSIAN:
        filter_mode = 0x30000;
        break;
    }

    mask_format = convert_mask_format(s_context.mask_format);
    /* Setup the command buffer. */
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00,
                                    0x10000001 | imageMode | blend_mode | rotation | s_context.enable_mask
                                        | s_context.color_transform | s_context.matrix_enable | mask_format));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A34, 0));
    /* Program image1. */
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A18, (vg_lite_void*)&c_step[1][0]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A19, (vg_lite_void*)&c_step[1][1]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A1A, (vg_lite_void*)&c_step[1][2]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A1C, (vg_lite_void*)&x_step[1][0]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A1D, (vg_lite_void*)&x_step[1][1]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A1E, (vg_lite_void*)&x_step[1][2]));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1F, 0x00000001));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A20, (vg_lite_void*)&y_step[1][0]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A21, (vg_lite_void*)&y_step[1][1]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A22, (vg_lite_void*)&y_step[1][2]));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A25,
                                    convert_source_format(source0->format) | filter_mode | conversion));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A27, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A29, source0->address));

    if (source0->yuv.uv_planar != 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A51, source0->yuv.uv_planar));
    }
    if (source0->yuv.v_planar != 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A53, source0->yuv.v_planar));
    }

    if (source0->yuv.alpha_planar != 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A53, source0->yuv.alpha_planar));
    }
    /* 24bit format stride configured to 4bpp. */
    if (source0->format >= VG_LITE_RGB888 && source0->format <= VG_LITE_RGBA5658) {
        stride0 = source0->stride / 3 * 4;
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2B, stride0 | tiled0));
    }
    else {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2B, source0->stride | tiled0));
    }
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2D, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2F, GET_BUFFER_WIDTH(source0) | (GET_BUFFER_HEIGHT(source0) << 16)));

    VG_LITE_RETURN_ERROR(push_rectangle(&s_context, point_min0.x, point_min0.y, point_max0.x - point_min0.x,
                                        point_max0.y - point_min0.y));

    /* Program image0 (Paint, as background). */
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A84, (vg_lite_void*)&c_step[0][0]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A85, (vg_lite_void*)&c_step[0][1]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A86, (vg_lite_void*)&c_step[0][2]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A7C, (vg_lite_void*)&x_step[0][0]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A7D, (vg_lite_void*)&x_step[0][1]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A7E, (vg_lite_void*)&x_step[0][2]));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1F, 0x00000001));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A80, (vg_lite_void*)&y_step[0][0]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A81, (vg_lite_void*)&y_step[0][1]));
    VG_LITE_RETURN_ERROR(push_state_ptr(&s_context, 0x0A82, (vg_lite_void*)&y_step[0][2]));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A24,
                                    convert_source_format(source1->format) | filter_mode | conversion));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A26, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A28, source1->address));
    if (source1->yuv.uv_planar != 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A50, source1->yuv.uv_planar));
    }
    if (source1->yuv.v_planar != 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A52, source1->yuv.v_planar));
    }
    if (source1->yuv.alpha_planar != 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A52, source1->yuv.alpha_planar));
    }
    /* 24bit format stride configured to 4bpp. */
    if (source1->format >= VG_LITE_RGB888 && source1->format <= VG_LITE_RGBA5658) {
        stride1 = source1->stride / 3 * 4;
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2A, stride1 | tiled1));
    }
    else {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2A, source1->stride | tiled1));
    }
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2C, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2E, GET_BUFFER_WIDTH(source1) | (GET_BUFFER_HEIGHT(source1) << 16)));

    VG_LITE_RETURN_ERROR(push_rectangle(&s_context, point_min1.x, point_min1.y, point_max1.x - point_min1.x,
                                        point_max1.y - point_min1.y));
    VG_LITE_RETURN_ERROR(flush_target());

#if DUMP_CAPTURE
    if (source0->compress_mode)
        ratio0 = _calc_decnano_compress_ratio(source0->format, source0->compress_mode);
    if (source1->compress_mode)
        ratio1 = _calc_decnano_compress_ratio(source1->format, source1->compress_mode);
    vglitemDUMP_BUFFER("image", (size_t)source0->address, source0->memory, 0,
                       (source0->stride) * (GET_BUFFER_HEIGHT(source0)) * ratio0);
    vglitemDUMP_BUFFER("image", (size_t)source1->address, source1->memory, 0,
                       (source1->stride) * (GET_BUFFER_HEIGHT(source1)) * ratio1);
    dump_alpha_plane(source0);
    dump_alpha_plane(source1);
#endif
#if DUMP_IMAGE
    dump_img(source0->memory, GET_BUFFER_WIDTH(source0), GET_BUFFER_HEIGHT(source0), source0->format);
    dump_img(source1->memory, GET_BUFFER_WIDTH(source1), GET_BUFFER_HEIGHT(source1), source1->format);
#endif

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_blend_func(vg_lite_uint32_t factor_src_alpha, vg_lite_uint32_t factor_src_color,
                                   vg_lite_uint32_t factor_dst_alpha, vg_lite_uint32_t factor_dst_color,
                                   vg_lite_uint32_t final_equation_opcode, vg_lite_uint32_t srcchannelmode,
                                   vg_lite_uint32_t dstchannelmode)
{
#if gcFEATURE_VG_NEW_FACTOR

    s_context.factor_config_blend.factor_src_alpha      = factor_src_alpha;
    s_context.factor_config_blend.factor_src_color      = factor_src_color;
    s_context.factor_config_blend.factor_dst_alpha      = factor_dst_alpha;
    s_context.factor_config_blend.factor_dst_color      = factor_dst_color;
    s_context.factor_config_blend.final_equation_opcode = final_equation_opcode;
    s_context.factor_config_blend.src_channel_mode      = srcchannelmode;
    s_context.factor_config_blend.dst_channel_mode      = dstchannelmode;

    s_context.factor_config_blend_enable = 1;

#endif
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_blit(vg_lite_buffer_t* target, vg_lite_buffer_t* source, vg_lite_matrix_t* matrix,
                             vg_lite_blend_t blend, vg_lite_color_t color, vg_lite_filter_t filter)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_BLIT_API);
    DUMP_API_CALL(vg_lite_blit, target, source, matrix, blend, color, filter);
    VG_LITE_TRACE_API("vg_lite_blit %p %p %p %d 0x%08X %d\n", target, source, matrix, blend, color, filter);

#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((target->format >= VG_LITE_ABGR8565_PLANAR) && (target->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (target->sw24bit_buffer) {
            target->sw24bit_buffer->format = convert_24bit_format(target->format);
            target                         = target->sw24bit_buffer;
        }
    }
    if ((source->format >= VG_LITE_ABGR8565_PLANAR) && (source->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (source->sw24bit_buffer) {
            convert_24bitplanar_to_24bit_sw(source, source->sw24bit_buffer);
            source = source->sw24bit_buffer;
        }
    }
#endif

#if gcFEATURE_VG_IM_INPUT
    vg_lite_error_t               error;
    vg_lite_point_t               point_min, point_max, temp;
    vg_lite_matrix_t              inverse_matrix;
    vg_lite_float_t               x_step[3];
    vg_lite_float_t               y_step[3];
    vg_lite_float_t               c_step[3];
    vg_lite_uint32_t              imageMode  = 0;
    vg_lite_uint32_t              paintType  = 0;
    vg_lite_uint32_t              in_premult = 0;
    vg_lite_uint32_t              blend_mode;
    vg_lite_uint32_t              filter_mode       = 0;
    vg_lite_uint32_t              transparency_mode = 0;
    vg_lite_uint32_t              conversion        = 0;
    vg_lite_uint32_t              tiled_source;
    vg_lite_uint32_t              yuv2rgb                = 0;
    vg_lite_uint32_t              uv_swiz                = 0;
    vg_lite_uint32_t              compress_mode          = 0;
    vg_lite_uint32_t              src_premultiply_enable = 0;
    vg_lite_uint32_t              index_endian           = 0;
    vg_lite_uint32_t              eco_fifo               = 0;
    vg_lite_uint32_t              tile_setting           = 0;
    vg_lite_uint32_t              stripe_mode            = 0;
    vg_lite_uint32_t              premul_flag            = 0;
    vg_lite_uint32_t              prediv_flag            = 0;
    vg_lite_int32_t               left, top, right, bottom;
    vg_lite_int32_t               stride;
    vg_lite_int32_t               mask_format;
    vg_lite_uint32_t              pattern_tile = 0;
    vg_lite_factor_config_blend_t factor_config_blend;
#if gcFEATURE_VG_NEW_FACTOR
    vg_factor_config_t factor_config;
    vg_lite_yuv2rgb_t  saved_yuv2rgb;
    vg_lite_uint8_t    saved_svg_blend;
    factor_config.factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
    factor_config.factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
    factor_config.factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ZERO;
    factor_config.factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ZERO;
    factor_config.final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
    factor_config.srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
    factor_config.dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
    saved_yuv2rgb                       = target->yuv.yuv2rgb;
    saved_svg_blend                     = target->svg_blend_flag;
    if (blend >= SVG2_BLEND_NORMAL)
        target->svg_blend_flag = 1;
    if ((blend >= VG_LITE_BLEND_NONE && blend <= VG_LITE_BLEND_SUBTRACT)
        || (blend >= OPENVG_BLEND_SRC && blend <= OPENVG_BLEND_ADDITIVE))
        target->yuv.yuv2rgb = VG_LITE_YUV709;
#endif
#if DUMP_CAPTURE
    vg_lite_float_t ratio = 1;
#endif
#if !gcFEATURE_VG_LVGL_SUPPORT
    vg_lite_uint8_t lvgl_sw_blend = 0;
#endif

    vg_lite_uint8_t enable_sw_pre_opt = 0;

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    vg_lite_uint8_t*       buffer_pointer;
    vg_lite_uint32_t       buffer_address = 0, buffer_scissor_address = 0, buffer_mask_address = 0, bytes_per_pixel = 0;
    vg_lite_buffer_t       new_target;
    vg_lite_point_t        image_display_top_left = { 0 };
    vg_lite_point_t        image_display_range    = { 0 };
    vg_lite_float_point_t  top_right_point, bottom_right_point, top_left_point, bottom_left_point;
    vg_lite_point_t        new_target_top_left                  = { 0 };
    vg_lite_float_point4_t image_position_on_new_target         = { 0 };
    vg_lite_float_point4_t image_display_position_on_new_target = { 0 };
    vg_lite_point_t        image_display_top_left_on_new_target = { 0 };
    vg_lite_point_t        image_display_range_on_new_target    = { 0 };
    vg_lite_matrix_t       matrix2_temp                         = { 0 };
    vg_lite_matrix_t       temp_matrix;

    if (matrix != NULL && target->tiled != VG_LITE_TILED && target->compress_mode == VG_LITE_DEC_DISABLE
        && ((target->format >= VG_LITE_RGBA8888 && target->format <= VG_LITE_BGRA5551) || target->format == VG_LITE_A8
            || target->format == VG_LITE_L8 || (target->format >= VG_LITE_RGBA2222 && target->format <= VG_LITE_XRGB8888)
            || (target->format >= VG_LITE_RGB888 && target->format <= VG_LITE_RGBA5658_PLANAR))) {
        enable_sw_pre_opt = 1;
        memcpy(&temp_matrix, matrix, sizeof(vg_lite_matrix_t));
    }
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

#if gcFEATURE_VG_ERROR_CHECK
    VG_LITE_RETURN_ERROR(feature_check_source_index_endian(source->format, source->index_endian));
    VG_LITE_RETURN_ERROR(feature_check_source_rgba8888_etc2_eac(source->format, GET_BUFFER_WIDTH(source),
                                                                GET_BUFFER_HEIGHT(source)));
    VG_LITE_RETURN_ERROR(feature_check_source_rgb888_etc2_eac(source->format, GET_BUFFER_WIDTH(source),
                                                              GET_BUFFER_HEIGHT(source)));
    VG_LITE_RETURN_ERROR(feature_check_source_packed_yuy_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_yuv_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_nv24_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_ayuv_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_yuv_tiled_input(source->format, source->tiled));
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_planar_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_im_dec_input_compress(source->compress_mode));
    VG_LITE_RETURN_ERROR(feature_check_stencil_image_mode(source->image_mode));
    VG_LITE_RETURN_ERROR(feature_check_dst_screen_copy_blend(target, &blend));
    VG_LITE_RETURN_ERROR(feature_check_new_blend_mode(blend));
    VG_LITE_RETURN_ERROR(blit_check_blend_on_yuy_target(blend, target->format));
    VG_LITE_RETURN_ERROR(feature_check_lvgl_recolor_image_mode(source->image_mode));
    VG_LITE_RETURN_ERROR(feature_check_mesh_blt_sw_lvgl_blend(blend, s_context.mesh_mode));
    VG_LITE_RETURN_ERROR(chip_check_target_format(target->format));
    VG_LITE_RETURN_ERROR(chip_check_source_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_target_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_source_format(source->format));
    VG_LITE_RETURN_ERROR(srcbuf_align_check(source));
    VG_LITE_RETURN_ERROR(feature_check_compress(source->format, source->compress_mode, source->tiled,
                                                GET_BUFFER_WIDTH(source), GET_BUFFER_HEIGHT(source)));
#endif /* gcFEATURE_VG_ERROR_CHECK */

#if !gcFEATURE_VG_LVGL_SUPPORT
    if ((blend >= VG_LITE_BLEND_ADDITIVE_LVGL && blend <= VG_LITE_BLEND_MULTIPLY_LVGL)
        || (blend == VG_LITE_BLEND_NORMAL_LVGL && gcFEATURE_VG_SRC_PREMULTIPLIED)) {
        if (!source->lvgl_buffer) {
            source->lvgl_buffer              = (vg_lite_buffer_t*)vg_lite_os_malloc(sizeof(vg_lite_buffer_t));
            *source->lvgl_buffer             = *source;
            source->lvgl_buffer->lvgl_buffer = NULL;
            vg_lite_allocate(source->lvgl_buffer);
        }
        /* Make sure render target is up to date before reading RT. */
        vg_lite_finish();
        setup_lvgl_image(target, source, source->lvgl_buffer, blend);
        blend         = VG_LITE_BLEND_SRC_OVER;
        lvgl_sw_blend = 1;
    }
#endif

    if (!matrix) {
        matrix = &identity_mtx;
    }

    chip_get_source_index_endian_bits(source->format, source->index_endian, &index_endian);
#if !gcFEATURE_VG_STRIPE_MODE_DISABLE
    /* Enable fifo feature to share buffer between vg and ts to improve the rotation performance */
    eco_fifo = 1 << 7;
#endif

    transparency_mode = (source->transparency_mode == VG_LITE_IMAGE_TRANSPARENT ? 0x8000 : 0);

    factor_config_blend = s_context.factor_config_blend;
    /* Check if the specified matrix has rotation or perspective. */
    if (((matrix->m[0][1] != 0.0f) || (matrix->m[1][0] != 0.0f) || (matrix->m[2][0] != 0.0f)
         || (matrix->m[2][1] != 0.0f) || (matrix->m[2][2] != 1.0f))
        && ((blend == VG_LITE_BLEND_NONE || blend == VG_LITE_BLEND_SRC_IN || blend == VG_LITE_BLEND_DST_IN)
            || check_factor_config_blend_match(blend, factor_config_blend) || target->format == VG_LITE_L8)) {
        feature_border_culling_special_process(&blend, &transparency_mode);
#if !gcFEATURE_VG_STRIPE_MODE_DISABLE
        stripe_mode = 1 << 29;
#endif
    }

    conversion = feature_a124_a8l8_l8_conversion(target->format, source->format);

#if gcFEATURE_VG_16PIXELS_ALIGNED || VG_3D_16PIXELS_ALIGNED
    /* Check if source specify bytes are aligned */
    error = _check_source_aligned(source->format, source->stride);
    if (error != VG_LITE_SUCCESS) {
        return error;
    }
#endif

    s_context.filter = filter;

    /* Transform image (0,0) to screen. */
    if (!transform(&temp, 0.0f, 0.0f, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Set initial point. */
    point_min = temp;
    point_max = temp;
#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (!transform_float(&top_left_point, 0.0f, 0.0f, matrix))
            return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    /* Transform image (0,height) to screen. */
    if (!transform(&temp, 0.0f, (vg_lite_float_t)GET_BUFFER_HEIGHT(source), matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (!transform_float(&bottom_left_point, 0.0f, (vg_lite_float_t)GET_BUFFER_HEIGHT(source), matrix))
            return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    /* Transform image (width,height) to screen. */
    if (!transform(&temp, (vg_lite_float_t)GET_BUFFER_WIDTH(source), (vg_lite_float_t)GET_BUFFER_HEIGHT(source), matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (!transform_float(&bottom_right_point, (vg_lite_float_t)GET_BUFFER_WIDTH(source),
                             (vg_lite_float_t)GET_BUFFER_HEIGHT(source), matrix))
            return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    /* Transform image (width,0) to screen. */
    if (!transform(&temp, (vg_lite_float_t)GET_BUFFER_WIDTH(source), 0.0f, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    s_context.filter = 0;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (!transform_float(&top_right_point, (vg_lite_float_t)GET_BUFFER_WIDTH(source), 0.0f, matrix))
            return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    /* Clip to target. */
    left   = 0;
    top    = 0;
    right  = GET_BUFFER_WIDTH(target);
    bottom = GET_BUFFER_HEIGHT(target);

    if (s_context.scissor_set && !target->scissor_buffer) {
        left   = MAX(s_context.scissor[0], left);
        top    = MAX(s_context.scissor[1], top);
        right  = MIN(s_context.scissor[2], right);
        bottom = MIN(s_context.scissor[3], bottom);
    }

    if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer) {
        left   = MAX(s_context.scissor_layer_range[0], left);
        top    = MAX(s_context.scissor_layer_range[1], top);
        right  = MIN(s_context.scissor_layer_range[2], right);
        bottom = MIN(s_context.scissor_layer_range[3], bottom);
    }

    point_min.x = MAX(point_min.x, left);
    point_min.y = MAX(point_min.y, top);
    point_max.x = MIN(point_max.x, right);
    point_max.y = MIN(point_max.y, bottom);

    /* No need to draw. */
    if ((point_max.x <= point_min.x) || (point_max.y <= point_min.y)) {
        return VG_LITE_SUCCESS;
    }

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        image_display_top_left.x          = point_min.x;
        image_display_top_left.y          = point_min.y;
        image_display_range.x             = point_max.x - point_min.x;
        image_display_range.y             = point_max.y - point_min.y;
        image_display_range_on_new_target = image_display_range;
    }
#endif

#if gcFEATURE_VG_GAMMA
    get_st_gamma_src_dest(source, target);
#endif

#if !gcFEATURE_VG_NEW_FACTOR
    VG_LITE_RETURN_ERROR(feature_war_legacy_lvgl_blend(blend, VG_LITE_GLOBAL));
#endif
    /*blend input into context*/
    s_context.blend_mode = blend;
    in_premult           = 0x00000000;

    /* Adjust premultiply setting according to openvg condition */
    src_premultiply_enable = 0x01000100;
#if gcFEATURE_VG_PIXEL_MATRIX
    if (s_context.matrix_enable == 0 && s_context.gamma_dst == s_context.gamma_src && s_context.matrix_enable == 0
        && s_context.dst_alpha_mode == 0 && s_context.src_alpha_mode == 0
        && (source->image_mode == VG_LITE_NORMAL_IMAGE_MODE || source->image_mode == 0)) {
        prediv_flag = 0;
    }
#else
    if (s_context.color_transform == 0 && s_context.gamma_dst == s_context.gamma_src && s_context.matrix_enable == 0
        && s_context.dst_alpha_mode == 0 && s_context.src_alpha_mode == 0
        && (source->image_mode == VG_LITE_NORMAL_IMAGE_MODE || source->image_mode == 0)) {
        prediv_flag = 0;
    }
#endif
    else {
        prediv_flag = 1;
    }
    if ((s_context.blend_mode >= OPENVG_BLEND_SRC && s_context.blend_mode <= OPENVG_BLEND_ADDITIVE)
        || source->image_mode == VG_LITE_STENCIL_MODE || is_lvgl_blend_mode(s_context.blend_mode)) {
        premul_flag = 1;
    }
    else {
        premul_flag = 0;
    }

    if ((source->premultiplied == 0 && target->premultiplied == 0 && premul_flag == 0)
        || (source->premultiplied == 1 && target->premultiplied == 0 && prediv_flag == 0)) {
        src_premultiply_enable = 0x01000100;
        in_premult             = 0x10000000;
    }
    /* when src and dst all pre format, im pre_out set to 0 to perform data truncation to prevent data overflow */
    else if (source->premultiplied == 1 && target->premultiplied == 1 && prediv_flag == 0) {
        src_premultiply_enable = 0x00000100;
        in_premult             = 0x00000000;
    }
    else if ((source->premultiplied == 0 && target->premultiplied == 1)
             || (source->premultiplied == 0 && target->premultiplied == 0 && premul_flag == 1)) {
        src_premultiply_enable = 0x01000100;
        in_premult             = 0x00000000;
    }
    else if ((source->premultiplied == 1 && target->premultiplied == 1 && prediv_flag == 1)
             || (source->premultiplied == 1 && target->premultiplied == 0 && prediv_flag == 1)) {
        src_premultiply_enable = 0x00000100;
        in_premult             = 0x00000000;
    }
    if (is_alpha_premultiply_source_format(source->format) && blend >= VG_LITE_BLEND_SRC_OVER
        && blend <= VG_LITE_BLEND_SUBTRACT) {
        chip_adjust_src_premultiply_enable(&src_premultiply_enable);
#if gcFEATURE_VG_SRC_PREMULTIPLIED
        src_premultiply_enable = src_premultiply_enable & ~(1 << 8);
#endif
        in_premult = 0x00000000;
    }
    if (source->premultiplied == target->premultiplied && premul_flag == 0) {
        target->apply_premult = 1;
    }
    else {
        target->apply_premult = 0;
    }

#if !gcFEATURE_VG_NEW_FACTOR
#if (gcFEATURE_VG_SRC_PREMULTIPLIED == 0)
    if (blend == VG_LITE_BLEND_NORMAL_LVGL)
        in_premult = 0x00000000;
#endif
#endif

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        // update target memory address
        bytes_per_pixel = (vg_lite_uint32_t)query_format_bytes_per_pixel(target->format);

        vg_lite_uint32_t temp_buffer_address = target->address;

        vg_lite_uint32_t temp_buffer_address1 = 0;
        if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer)
            temp_buffer_address1 = s_context.scissor_layer->address;

        vg_lite_uint32_t temp_buffer_address2 = 0;
        if (s_context.enable_mask && s_context.mask_layer)
            temp_buffer_address2 = s_context.mask_layer->address;

        vg_lite_int32_t align_require      = 4;
        vg_lite_int32_t align_require_temp = 4;
        vg_lite_int32_t align_flag         = 0;

        if (target->format >= VG_LITE_RGB888 && target->format <= VG_LITE_RGBA5658_PLANAR)
            align_require = 64;

        vg_lite_int32_t dy = image_display_top_left.y;
        vg_lite_int32_t dx = image_display_top_left.x;

        for (; dy > 0; dy--) {
            for (; dx > 0; dx--) {
                if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer)
                    dx = dx & (~7);  // dx need 8 align

                buffer_address = temp_buffer_address + dy * target->stride + dx * bytes_per_pixel;
                if ((buffer_address & (align_require - 1)) == 0) {
                    if (s_context.scissor_enable && s_context.enable_mask) {
                        if (s_context.scissor_layer->scissor_buffer && s_context.mask_layer) {
                            buffer_scissor_address =
                                temp_buffer_address1 + dy * s_context.scissor_layer->stride + dx / 8;
                            buffer_mask_address = temp_buffer_address2 + dy * s_context.mask_layer->stride + dx;

                            if (((buffer_scissor_address & (align_require_temp - 1)) == 0)
                                && ((buffer_mask_address & (align_require_temp - 1)) == 0)) {
                                align_flag = 1;
                                break;
                            }
                        }
                    }
                    else if (s_context.scissor_enable && s_context.scissor_layer
                             && s_context.scissor_layer->scissor_buffer) {  // then check scissor layer
                        buffer_scissor_address = temp_buffer_address1 + dy * s_context.scissor_layer->stride + dx / 8;

                        if ((buffer_scissor_address & (align_require_temp - 1)) == 0) {
                            align_flag = 1;
                            break;
                        }
                    }
                    else if (s_context.enable_mask && s_context.mask_layer) {
                        buffer_mask_address = temp_buffer_address2 + dy * s_context.mask_layer->stride + dx;

                        if ((buffer_mask_address & (align_require_temp - 1)) == 0) {
                            align_flag = 1;
                            break;
                        }
                    }
                    else {
                        align_flag = 1;
                        break;
                    }
                }
            }
            if (align_flag)
                break;
            dx = image_display_top_left.x;
        }

        if (!align_flag) {
            dx = dy = 0;

            if (s_context.scissor_enable)
                buffer_scissor_address = temp_buffer_address1;
            if (s_context.enable_mask)
                buffer_mask_address = temp_buffer_address2;
        }

        if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A16, buffer_scissor_address));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A17, s_context.scissor_layer->stride));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000100));
        }

        if (s_context.enable_mask && s_context.mask_layer) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A14, buffer_mask_address));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A15, s_context.mask_layer->stride));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000010));
        }

        // update new target coordinate
        new_target_top_left.x                  = dx;
        new_target_top_left.y                  = dy;
        image_display_top_left_on_new_target.x = image_display_top_left.x - new_target_top_left.x;
        image_display_top_left_on_new_target.y = image_display_top_left.y - new_target_top_left.y;

        if (align_flag) {
            // update buffer pointer address
            buffer_pointer = (vg_lite_uint8_t*)target->memory;
            buffer_pointer = buffer_pointer + (buffer_address - target->address);

            /* Calculate the transformation matrix */
            image_position_on_new_target[0].x = 0;
            image_position_on_new_target[0].y = 0;
            image_position_on_new_target[1].x = 0;
            image_position_on_new_target[1].y = (vg_lite_float_t)GET_BUFFER_HEIGHT(source);
            image_position_on_new_target[2].x = (vg_lite_float_t)GET_BUFFER_WIDTH(source);
            image_position_on_new_target[2].y = (vg_lite_float_t)GET_BUFFER_HEIGHT(source);
            image_position_on_new_target[3].x = (vg_lite_float_t)GET_BUFFER_WIDTH(source);
            image_position_on_new_target[3].y = 0;

            image_display_position_on_new_target[0].x = top_left_point.x - new_target_top_left.x;
            image_display_position_on_new_target[0].y = top_left_point.y - new_target_top_left.y;
            image_display_position_on_new_target[1].x = bottom_left_point.x - new_target_top_left.x;
            image_display_position_on_new_target[1].y = bottom_left_point.y - new_target_top_left.y;
            image_display_position_on_new_target[2].x = bottom_right_point.x - new_target_top_left.x;
            image_display_position_on_new_target[2].y = bottom_right_point.y - new_target_top_left.y;
            image_display_position_on_new_target[3].x = top_right_point.x - new_target_top_left.x;
            image_display_position_on_new_target[3].y = top_right_point.y - new_target_top_left.y;

            vg_lite_get_transform_matrix(image_position_on_new_target, image_display_position_on_new_target,
                                         &matrix2_temp);
            matrix2_temp.scaleX = matrix->scaleX;
            matrix2_temp.scaleY = matrix->scaleY;
            matrix2_temp.angle  = matrix->angle;

            // update new_target and set  it as target
            memcpy(&new_target, target, sizeof(vg_lite_buffer_t));
            new_target.address = buffer_address;
            new_target.memory  = buffer_pointer;
            target             = &new_target;

            // update matrix
            memcpy(matrix, &matrix2_temp, sizeof(vg_lite_matrix_t));
        }
    }
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

    VG_LITE_RETURN_ERROR(ensure_cmdbuf_space(&s_context, VG_LITE_BLIT_CMD_BUDGET));

    error = set_render_target(target);
#if gcFEATURE_VG_NEW_FACTOR
    /* Restore caller-size fields so subsequent calls(clear etc.) see original values */
    target->yuv.yuv2rgb    = saved_yuv2rgb;
    target->svg_blend_flag = saved_svg_blend;
#endif
    if (error != VG_LITE_SUCCESS) {
        return error;
    }

    /* Compute inverse matrix. */
    if (!inverse(&inverse_matrix, matrix))
        return VG_LITE_SUCCESS;

    VG_LITE_RETURN_ERROR(chip_calculate_blit_image_steps(GET_BUFFER_WIDTH(source), GET_BUFFER_HEIGHT(source), filter,
                                                         matrix, &inverse_matrix, x_step, y_step, c_step,
                                                         enable_sw_pre_opt));

    /* Determine image mode (NORMAL, NONE , MULTIPLY or STENCIL) depending on the color. */
    switch (source->image_mode) {
    case VG_LITE_NONE_IMAGE_MODE:
        imageMode = 0x00000000;
        break;
    case VG_LITE_MULTIPLY_IMAGE_MODE:
        imageMode = 0x00002000;
        break;
    case VG_LITE_NORMAL_IMAGE_MODE:
    case VG_LITE_ZERO:
        imageMode = 0x00001000;
        break;
    case VG_LITE_STENCIL_MODE:
        imageMode = 0x00003000;
        break;
    case VG_LITE_RECOLOR_MODE:
        imageMode = 0x00006000;
        break;
    }

    switch (filter) {
    case VG_LITE_FILTER_POINT:
        filter_mode = 0;
        break;

    case VG_LITE_FILTER_LINEAR:
        filter_mode = 0x10000;
        break;

    case VG_LITE_FILTER_BI_LINEAR:
        filter_mode = 0x20000;
        break;

    case VG_LITE_FILTER_GAUSSIAN:
        filter_mode = 0x30000;
        break;
    }

    switch (source->paintType) {
    case VG_LITE_PAINT_COLOR:
        paintType = 0;
        break;

    case VG_LITE_PAINT_LINEAR_GRADIENT:
        paintType = 1 << 24;
        break;

    case VG_LITE_PAINT_RADIAL_GRADIENT:
        paintType = 1 << 25;
        break;

    case VG_LITE_PAINT_PATTERN:
        paintType = 1 << 24 | 1 << 25;
        break;

    default:
        break;
    }

    blend_mode   = convert_blend(blend);
    tiled_source = (source->tiled != VG_LITE_LINEAR) ? 0x10000000 : 0;
    VG_LITE_RETURN_ERROR(chip_set_rec_tile(target, source, matrix, &tile_setting, &stripe_mode));

    compress_mode = (vg_lite_uint32_t)source->compress_mode << 25;

#if gcFEATURE_VG_NEW_FACTOR
    config_factor_parameter(blend, factor_config_blend, &factor_config);
    {
        /* Pack AF6-AFB in one command. Source factors use the same
         * normalization as push_src_factor_state(). */
        vg_lite_uint32_t factor_data[6];
        factor_data[0] = factor_config.srcchannelmode | (factor_config.dstchannelmode << 8);
        factor_data[1] = factor_config.final_equation_opcode;
        factor_data[2] = normalize_source_blend_factor(factor_config.factor_src_alpha);
        factor_data[3] = normalize_source_blend_factor(factor_config.factor_src_color);
        factor_data[4] = factor_config.factor_dst_alpha;
        factor_data[5] = factor_config.factor_dst_color;
        VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0AF6, 6, factor_data));
    }
#endif

    mask_format = convert_mask_format(s_context.mask_format);
    /* Setup the command buffer. */
    if (blend >= SVG2_BLEND_NORMAL && blend <= SVG2_BLEND_EXCLUSION)
        in_premult = 0x00000000;
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00,
                                    0x00000001 | paintType | in_premult | imageMode | blend_mode | transparency_mode
                                        | tile_setting | s_context.enable_mask | s_context.color_transform
                                        | s_context.matrix_enable | eco_fifo | s_context.scissor_enable | stripe_mode
                                        | mask_format));

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A01, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A02, color));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A18, 3, (const vg_lite_uint32_t*)c_step));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A1C, 3, (const vg_lite_uint32_t*)x_step));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1F, 0x00000001));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A20, 3, (const vg_lite_uint32_t*)y_step));

    if (is_yuv2rgb_source_format(source->format)) {
        yuv2rgb = convert_yuv2rgb(source->yuv.yuv2rgb);
        uv_swiz = convert_uv_swizzle(source->yuv.swizzle);
    }

#if gcFEATURE_VG_GAUSSIAN_BLUR
    if (target->pattern_mode) {
        if (target->pattern_mode == VG_LITE_PATTERN_COLOR) {
            vg_lite_uint8_t a, r, g, b;
            pattern_tile     = 0;
            a                = target->bg_color >> 24;
            r                = target->bg_color >> 16;
            g                = target->bg_color >> 8;
            b                = target->bg_color;
            target->bg_color = (a << 24) | (b << 16) | (g << 8) | r;
        }
        else if (target->pattern_mode == VG_LITE_PATTERN_PAD) {
            pattern_tile = 0x1000;
        }
#if gcFEATURE_VG_IM_REPEAT_REFLECT
        else if (target->pattern_mode == VG_LITE_PATTERN_REPEAT) {
            pattern_tile = 0x2000;
        }
        else if (target->pattern_mode == VG_LITE_PATTERN_REFLECT) {
            pattern_tile = 0x3000;
        }
#endif
        else {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
#endif

#if gcFEATURE_VG_FULL_RANGE_YUV2RGB
    VG_LITE_RETURN_ERROR(config_yuv2rgb_conversion_coef(source->yuv.yuv2rgb));
#endif

    if (blend >= SVG2_BLEND_NORMAL && blend <= SVG2_BLEND_EXCLUSION)
        src_premultiply_enable = 0x01000100;
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A25,
                                    convert_source_format(source->format) | filter_mode | pattern_tile | uv_swiz
                                        | yuv2rgb | conversion | compress_mode | src_premultiply_enable | index_endian));
    /* 24bit format stride configured to 4bpp. */
    if (source->format >= VG_LITE_RGB888 && source->format <= VG_LITE_RGBA5658) {
        stride = source->stride / 3 * 4;
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2B, stride | tiled_source));
    }
    else {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2B, source->stride | tiled_source));
    }
    if (source->yuv.uv_planar) {
        /* Program u plane address if necessary. */
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A51, source->yuv.uv_planar));
    }
    if (source->yuv.v_planar) {
        /* Program v plane address if necessary. */
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A53, source->yuv.v_planar));
    }
    if (source->yuv.alpha_planar != 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A53, source->yuv.alpha_planar));
    }
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A27, target->bg_color));

#if !gcFEATURE_VG_LVGL_SUPPORT
    if (lvgl_sw_blend) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A29, source->lvgl_buffer->address));
    }
    else
#endif
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A29, source->address));

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A34, 0));

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2D, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2F, GET_BUFFER_WIDTH(source) | (GET_BUFFER_HEIGHT(source) << 16)));

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        VG_LITE_RETURN_ERROR(push_rectangle(&s_context, image_display_top_left_on_new_target.x,
                                            image_display_top_left_on_new_target.y, image_display_range_on_new_target.x,
                                            image_display_range_on_new_target.y));
    }
    else
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */
    {
        VG_LITE_RETURN_ERROR(push_rectangle(&s_context, point_min.x, point_min.y, point_max.x - point_min.x,
                                            point_max.y - point_min.y));
    }

#if !gcFEATURE_VG_STRIPE_MODE_DISABLE
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0E02, 0x10 | (0x7 << 8)));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0F00, 0x10 | (0x7 << 8)));
#endif

#if !gcFEATURE_VG_NEW_FACTOR
    VG_LITE_RETURN_ERROR(feature_war_legacy_lvgl_blend(blend, VG_LITE_NORMAL));
#endif

    s_context.filter = 0;

    VG_LITE_BREAK_ERROR(push_state(&s_context, 0x0A1B, 0x00000011));

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A17, s_context.scissor_layer->stride));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A16, s_context.scissor_layer->address));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000100));
        }

        if (s_context.enable_mask && s_context.mask_layer) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A15, s_context.mask_layer->stride));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A14, s_context.mask_layer->address));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000010));
        }

        memcpy(matrix, &temp_matrix, sizeof(vg_lite_matrix_t));
    }
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((target->format >= VG_LITE_ABGR8565) && (target->format <= VG_LITE_RGBA5658)) {
        if (target->sw24bit_planar_buffer) {
            target = target->sw24bit_planar_buffer;
        }
    }
    if ((source->format >= VG_LITE_ABGR8565) && (source->format <= VG_LITE_RGBA5658)) {
        if (source->sw24bit_planar_buffer) {
            source = source->sw24bit_planar_buffer;
        }
    }
#endif

#if DUMP_CAPTURE
    if (source->compress_mode)
        ratio = _calc_decnano_compress_ratio(source->format, source->compress_mode);
    vglitemDUMP_BUFFER("image", (size_t)source->address, source->memory, 0,
                       (size_t)((source->stride) * (GET_BUFFER_HEIGHT(source)) * ratio));
    if (source->yuv.uv_planar)
        vglitemDUMP_BUFFER("uv_plane", (size_t)source->yuv.uv_planar, source->yuv.uv_memory, 0,
                           source->yuv.uv_stride * source->yuv.uv_height);
    if (source->yuv.v_planar)
        vglitemDUMP_BUFFER("v_plane", (size_t)source->yuv.v_planar, source->yuv.v_memory, 0,
                           source->yuv.v_stride * source->yuv.v_height);
    dump_alpha_plane(source);
#endif
#if DUMP_IMAGE
    dump_img(source->memory, GET_BUFFER_WIDTH(source), GET_BUFFER_HEIGHT(source), source->format);
#endif

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_blit_rect(vg_lite_buffer_t* target, vg_lite_buffer_t* source, vg_lite_rectangle_t* rect,
                                  vg_lite_matrix_t* matrix, vg_lite_blend_t blend, vg_lite_color_t color,
                                  vg_lite_filter_t filter)
{
    DUMP_API_CALL(vg_lite_blit_rect, target, source, rect, matrix, blend, color, filter);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_BLIT_RECT_API);
    VG_LITE_TRACE_API("vg_lite_blit_rect %p %p %p %p %d 0x%08X %d\n", target, source, rect, matrix, blend, color,
                      filter);

#if gcFEATURE_VG_IM_INPUT
    vg_lite_error_t               error;
    vg_lite_point_t               point_min, point_max, temp;
    vg_lite_matrix_t              inverse_matrix;
    vg_lite_float_t               x_step[3];
    vg_lite_float_t               y_step[3];
    vg_lite_float_t               c_step[3];
    vg_lite_uint32_t              imageMode  = 0;
    vg_lite_uint32_t              paintType  = 0;
    vg_lite_uint32_t              in_premult = 0;
    vg_lite_uint32_t              blend_mode;
    vg_lite_uint32_t              filter_mode       = 0;
    vg_lite_uint32_t              transparency_mode = 0;
    vg_lite_uint32_t              conversion        = 0;
    vg_lite_uint32_t              rect_x = 0, rect_y = 0, rect_w = 0, rect_h = 0;
    vg_lite_uint32_t              tiled_source;
    vg_lite_uint32_t              yuv2rgb                = 0;
    vg_lite_uint32_t              uv_swiz                = 0;
    vg_lite_uint32_t              compress_mode          = 0;
    vg_lite_uint32_t              src_premultiply_enable = 0;
    vg_lite_uint32_t              index_endian           = 0;
    vg_lite_uint32_t              eco_fifo               = 0;
    vg_lite_uint32_t              tile_setting           = 0;
    vg_lite_uint32_t              stripe_mode            = 0;
    vg_lite_uint32_t              premul_flag            = 0;
    vg_lite_uint32_t              prediv_flag            = 0;
    vg_lite_int32_t               left, top, right, bottom;
    vg_lite_int32_t               stride;
    vg_lite_int32_t               mask_format;
    vg_lite_uint8_t               enable_sw_pre_opt = 0;
    vg_lite_factor_config_blend_t factor_config_blend;

#if gcFEATURE_VG_NEW_FACTOR
    vg_factor_config_t factor_config;
    vg_lite_yuv2rgb_t  saved_yuv2rgb;
    vg_lite_uint8_t    saved_svg_blend;
    factor_config.factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
    factor_config.factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
    factor_config.factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ZERO;
    factor_config.factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ZERO;
    factor_config.final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
    factor_config.srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
    factor_config.dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
    saved_yuv2rgb                       = target->yuv.yuv2rgb;
    saved_svg_blend                     = target->svg_blend_flag;
    if (blend >= SVG2_BLEND_NORMAL)
        target->svg_blend_flag = 1;
    if ((blend >= VG_LITE_BLEND_NONE && blend <= VG_LITE_BLEND_SUBTRACT)
        || (blend >= OPENVG_BLEND_SRC && blend <= OPENVG_BLEND_ADDITIVE))
        target->yuv.yuv2rgb = VG_LITE_YUV709;
#endif
#if DUMP_CAPTURE
    vg_lite_float_t ratio = 1;
#endif
#if !gcFEATURE_VG_LVGL_SUPPORT
    vg_lite_uint8_t lvgl_sw_blend = 0;
#endif
#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((target->format >= VG_LITE_ABGR8565_PLANAR) && (target->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (target->sw24bit_buffer) {
            target->sw24bit_buffer->format = convert_24bit_format(target->format);
            target                         = target->sw24bit_buffer;
        }
    }
    if ((source->format >= VG_LITE_ABGR8565_PLANAR) && (source->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (source->sw24bit_buffer) {
            convert_24bitplanar_to_24bit_sw(source, source->sw24bit_buffer);
            source = source->sw24bit_buffer;
        }
    }
#endif
#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    vg_lite_uint8_t*       buffer_pointer;
    vg_lite_uint32_t       buffer_address = 0, buffer_scissor_address = 0, buffer_mask_address = 0, mul = 0, div = 0,
                           required_align = 0;
    vg_lite_buffer_t       new_target;
    vg_lite_float_point_t  top_right_point, bottom_right_point, top_left_point, bottom_left_point;
    vg_lite_point_t        image_display_top_left               = { 0 };
    vg_lite_point_t        image_display_range                  = { 0 };
    vg_lite_point_t        new_target_top_left                  = { 0 };
    vg_lite_float_point4_t image_position_on_new_target         = { 0 };
    vg_lite_float_point4_t image_display_position_on_new_target = { 0 };
    vg_lite_point_t        image_display_top_left_on_new_target = { 0 };
    vg_lite_point_t        image_display_range_on_new_target    = { 0 };
    vg_lite_matrix_t       matrix2_temp                         = { 0 };
    vg_lite_matrix_t       temp_matrix;

    if (matrix != NULL && target->tiled != VG_LITE_TILED && target->compress_mode == VG_LITE_DEC_DISABLE
        && ((target->format >= VG_LITE_RGBA8888 && target->format <= VG_LITE_BGRA5551) || target->format == VG_LITE_A8
            || target->format == VG_LITE_L8 || (target->format >= VG_LITE_RGBA2222 && target->format <= VG_LITE_XRGB8888)
            || (target->format >= VG_LITE_RGB888 && target->format <= VG_LITE_RGBA5658_PLANAR))) {
        enable_sw_pre_opt = 1;
        memcpy(&temp_matrix, matrix, sizeof(vg_lite_matrix_t));
    }
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

#if gcFEATURE_VG_ERROR_CHECK
    VG_LITE_RETURN_ERROR(feature_check_source_index_endian(source->format, source->index_endian));
    VG_LITE_RETURN_ERROR(feature_check_source_rgba8888_etc2_eac(source->format, GET_BUFFER_WIDTH(source),
                                                                GET_BUFFER_HEIGHT(source)));
    VG_LITE_RETURN_ERROR(feature_check_source_rgb888_etc2_eac(source->format, GET_BUFFER_WIDTH(source),
                                                              GET_BUFFER_HEIGHT(source)));
    VG_LITE_RETURN_ERROR(feature_check_source_packed_yuy_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_yuv_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_nv24_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_ayuv_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_yuv_tiled_input(source->format, source->tiled));
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_planar_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_im_dec_input_compress(source->compress_mode));
    VG_LITE_RETURN_ERROR(feature_check_stencil_image_mode(source->image_mode));
    VG_LITE_RETURN_ERROR(feature_check_dst_screen_copy_blend(target, &blend));
    VG_LITE_RETURN_ERROR(feature_check_new_blend_mode(blend));
    VG_LITE_RETURN_ERROR(feature_check_lvgl_recolor_image_mode(source->image_mode));
    VG_LITE_RETURN_ERROR(feature_check_mesh_blt_sw_lvgl_blend(blend, s_context.mesh_mode));
    VG_LITE_RETURN_ERROR(blit_check_blend_on_yuy_target(blend, target->format));
    VG_LITE_RETURN_ERROR(chip_check_target_format(target->format));
    VG_LITE_RETURN_ERROR(chip_check_source_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_target_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_source_format(source->format));
    VG_LITE_RETURN_ERROR(srcbuf_align_check(source));
    VG_LITE_RETURN_ERROR(feature_check_compress(source->format, source->compress_mode, source->tiled,
                                                GET_BUFFER_WIDTH(source), GET_BUFFER_HEIGHT(source)));
#endif /* gcFEATURE_VG_ERROR_CHECK */

#if !gcFEATURE_VG_LVGL_SUPPORT
    if ((blend >= VG_LITE_BLEND_ADDITIVE_LVGL && blend <= VG_LITE_BLEND_MULTIPLY_LVGL)
        || (blend == VG_LITE_BLEND_NORMAL_LVGL && gcFEATURE_VG_SRC_PREMULTIPLIED)) {
        if (!source->lvgl_buffer) {
            source->lvgl_buffer              = (vg_lite_buffer_t*)vg_lite_os_malloc(sizeof(vg_lite_buffer_t));
            *source->lvgl_buffer             = *source;
            source->lvgl_buffer->lvgl_buffer = NULL;
            vg_lite_allocate(source->lvgl_buffer);
        }
        /* Make sure render target is up to date before reading RT. */
        vg_lite_finish();
        setup_lvgl_image(target, source, source->lvgl_buffer, blend);
        blend         = VG_LITE_BLEND_SRC_OVER;
        lvgl_sw_blend = 1;
    }
#endif

    if (!matrix) {
        matrix = &identity_mtx;
    }

    chip_get_source_index_endian_bits(source->format, source->index_endian, &index_endian);
#if !gcFEATURE_VG_STRIPE_MODE_DISABLE
    /* Enable fifo feature to share buffer between vg and ts to improve the rotation performance */
    eco_fifo = 1 << 7;
#endif

    transparency_mode = (source->transparency_mode == VG_LITE_IMAGE_TRANSPARENT ? 0x8000 : 0);

    factor_config_blend = s_context.factor_config_blend;
    /* Check if the specified matrix has rotation or perspective. */
    if (((matrix->m[0][1] != 0.0f) || (matrix->m[1][0] != 0.0f) || (matrix->m[2][0] != 0.0f)
         || (matrix->m[2][1] != 0.0f) || (matrix->m[2][2] != 1.0f))
        && ((blend == VG_LITE_BLEND_NONE || blend == VG_LITE_BLEND_SRC_IN || blend == VG_LITE_BLEND_DST_IN)
            || check_factor_config_blend_match(blend, factor_config_blend) || target->format == VG_LITE_L8)) {
        feature_border_culling_special_process(&blend, &transparency_mode);
#if !gcFEATURE_VG_STRIPE_MODE_DISABLE
        stripe_mode = 1 << 29;
#endif
    }

    conversion = feature_a124_a8l8_l8_conversion(target->format, source->format);

#if gcFEATURE_VG_16PIXELS_ALIGNED || VG_3D_16PIXELS_ALIGNED
    /* Check if source specify bytes are aligned */
    error = _check_source_aligned(source->format, source->stride);
    if (error != VG_LITE_SUCCESS) {
        return error;
    }
#endif
    /* Set source region. */
    if (rect != NULL) {
        rect_x = (rect->x < 0) ? 0 : rect->x;
        rect_y = (rect->y < 0) ? 0 : rect->y;
        rect_w = rect->width;
        rect_h = rect->height;
        if ((rect_x > (vg_lite_uint32_t)GET_BUFFER_WIDTH(source))
            || (rect_y > (vg_lite_uint32_t)GET_BUFFER_HEIGHT(source)) || (rect_w == 0) || (rect_h == 0)) {
            printf("The width or height of the rect shouldn't be 0.\n");
            /*No intersection*/
            return VG_LITE_INVALID_ARGUMENT;
        }
        if (rect_x + rect_w > (vg_lite_uint32_t)GET_BUFFER_WIDTH(source)) {
            rect_w = GET_BUFFER_WIDTH(source) - rect_x;
        }
        if (rect_y + rect_h > (vg_lite_uint32_t)GET_BUFFER_HEIGHT(source)) {
            rect_h = GET_BUFFER_HEIGHT(source) - rect_y;
        }
    }
    else {
        rect_x = rect_y = 0;
        rect_w          = GET_BUFFER_WIDTH(source);
        rect_h          = GET_BUFFER_HEIGHT(source);
    }

    s_context.filter = filter;

    /* Transform image (0,0) to screen. */
    if (!transform(&temp, 0.0f, 0.0f, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Set initial point. */
    point_min = temp;
    point_max = temp;
#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (!transform_float(&top_left_point, 0.0f, 0.0f, matrix))
            return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    /* Transform image (0,height) to screen. */
    if (!transform(&temp, 0.0f, (vg_lite_float_t)rect_h, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (!transform_float(&bottom_left_point, 0.0f, (vg_lite_float_t)rect_h, matrix))
            return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    /* Transform image (width,height) to screen. */
    if (!transform(&temp, (vg_lite_float_t)rect_w, (vg_lite_float_t)rect_h, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (!transform_float(&bottom_right_point, (vg_lite_float_t)rect_w, (vg_lite_float_t)rect_h, matrix))
            return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    /* Transform image (width,0) to screen. */
    if (!transform(&temp, (vg_lite_float_t)rect_w, 0.0f, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    s_context.filter = 0;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (!transform_float(&top_right_point, (vg_lite_float_t)rect_w, 0.0f, matrix))
            return VG_LITE_INVALID_ARGUMENT;
    }
#endif

    /* Clip to target. */
    left   = 0;
    top    = 0;
    right  = GET_BUFFER_WIDTH(target);
    bottom = GET_BUFFER_HEIGHT(target);

    if (s_context.scissor_set && !target->scissor_buffer) {
        left   = MAX(s_context.scissor[0], left);
        top    = MAX(s_context.scissor[1], top);
        right  = MIN(s_context.scissor[2], right);
        bottom = MIN(s_context.scissor[3], bottom);
    }

    if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer) {
        left   = MAX(s_context.scissor_layer_range[0], left);
        top    = MAX(s_context.scissor_layer_range[1], top);
        right  = MIN(s_context.scissor_layer_range[2], right);
        bottom = MIN(s_context.scissor_layer_range[3], bottom);
    }

    point_min.x = MAX(point_min.x, left);
    point_min.y = MAX(point_min.y, top);
    point_max.x = MIN(point_max.x, right);
    point_max.y = MIN(point_max.y, bottom);
#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        image_display_top_left.x          = point_min.x;
        image_display_top_left.y          = point_min.y;
        image_display_range.x             = point_max.x - point_min.x;
        image_display_range.y             = point_max.y - point_min.y;
        image_display_range_on_new_target = image_display_range;
    }
#endif

    /* No need to draw. */
    if ((point_max.x <= point_min.x) || (point_max.y <= point_min.y)) {
        return VG_LITE_SUCCESS;
    }

#if gcFEATURE_VG_GAMMA
    get_st_gamma_src_dest(source, target);
#endif

#if !gcFEATURE_VG_NEW_FACTOR
    VG_LITE_RETURN_ERROR(feature_war_legacy_lvgl_blend(blend, VG_LITE_GLOBAL));
#endif

    /*blend input into context*/
    s_context.blend_mode = blend;
    in_premult           = 0x00000000;

    /* Adjust premultiply setting according to openvg condition */
    src_premultiply_enable = 0x01000100;
#if gcFEATURE_VG_PIXEL_MATRIX
    if (s_context.matrix_enable == 0 && s_context.gamma_dst == s_context.gamma_src && s_context.matrix_enable == 0
        && s_context.dst_alpha_mode == 0 && s_context.src_alpha_mode == 0
        && (source->image_mode == VG_LITE_NORMAL_IMAGE_MODE || source->image_mode == 0)) {
        prediv_flag = 0;
    }
#else
    if (s_context.color_transform == 0 && s_context.gamma_dst == s_context.gamma_src && s_context.matrix_enable == 0
        && s_context.dst_alpha_mode == 0 && s_context.src_alpha_mode == 0
        && (source->image_mode == VG_LITE_NORMAL_IMAGE_MODE || source->image_mode == 0)) {
        prediv_flag = 0;
    }
#endif
    else {
        prediv_flag = 1;
    }
    if ((s_context.blend_mode >= OPENVG_BLEND_SRC && s_context.blend_mode <= OPENVG_BLEND_ADDITIVE)
        || source->image_mode == VG_LITE_STENCIL_MODE || is_lvgl_blend_mode(s_context.blend_mode)) {
        premul_flag = 1;
    }
    else {
        premul_flag = 0;
    }

    if ((source->premultiplied == 0 && target->premultiplied == 0 && premul_flag == 0)
        || (source->premultiplied == 1 && target->premultiplied == 0 && prediv_flag == 0)) {
        src_premultiply_enable = 0x01000100;
        in_premult             = 0x10000000;
    }
    /* when src and dst all pre format, im pre_out set to 0 to perform data truncation to prevent data overflow */
    else if (source->premultiplied == 1 && target->premultiplied == 1 && prediv_flag == 0) {
        src_premultiply_enable = 0x00000100;
        in_premult             = 0x00000000;
    }
    else if ((source->premultiplied == 0 && target->premultiplied == 1)
             || (source->premultiplied == 0 && target->premultiplied == 0 && premul_flag == 1)) {
        src_premultiply_enable = 0x01000100;
        in_premult             = 0x00000000;
    }
    else if ((source->premultiplied == 1 && target->premultiplied == 1 && prediv_flag == 1)
             || (source->premultiplied == 1 && target->premultiplied == 0 && prediv_flag == 1)) {
        src_premultiply_enable = 0x00000100;
        in_premult             = 0x00000000;
    }
    if (is_alpha_premultiply_source_format(source->format) && blend >= VG_LITE_BLEND_SRC_OVER
        && blend <= VG_LITE_BLEND_SUBTRACT) {
        chip_adjust_src_premultiply_enable(&src_premultiply_enable);
#if gcFEATURE_VG_SRC_PREMULTIPLIED
        src_premultiply_enable = src_premultiply_enable & ~(1 << 8);
#endif
        in_premult = 0x00000000;
    }
    if (source->premultiplied == target->premultiplied && premul_flag == 0) {
        target->apply_premult = 1;
    }
    else {
        target->apply_premult = 0;
    }

#if !gcFEATURE_VG_NEW_FACTOR
#if (gcFEATURE_VG_SRC_PREMULTIPLIED == 0)
    if (blend == VG_LITE_BLEND_NORMAL_LVGL)
        in_premult = 0x00000000;
#endif
#endif

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        // update target memory address
        vg_lite_uint32_t bytes_per_pixel = (vg_lite_uint32_t)query_format_bytes_per_pixel(target->format);

        vg_lite_uint32_t temp_buffer_address = target->address;

        vg_lite_uint32_t temp_buffer_address1 = 0;
        if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer)
            temp_buffer_address1 = s_context.scissor_layer->address;

        vg_lite_uint32_t temp_buffer_address2 = 0;
        if (s_context.enable_mask && s_context.mask_layer)
            temp_buffer_address2 = s_context.mask_layer->address;

        vg_lite_int32_t align_require      = 4;
        vg_lite_int32_t align_require_temp = 4;
        vg_lite_int32_t align_flag         = 0;

        if (target->format >= VG_LITE_RGB888 && target->format <= VG_LITE_RGBA5658_PLANAR)
            align_require = 64;

        vg_lite_int32_t dy = image_display_top_left.y;
        vg_lite_int32_t dx = image_display_top_left.x;

        for (; dy > 0; dy--) {
            for (; dx > 0; dx--) {
                if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer)
                    dx = dx & (~7);  // dx need 8 align

                buffer_address = temp_buffer_address + dy * target->stride + dx * bytes_per_pixel;
                if ((buffer_address & (align_require - 1)) == 0) {
                    if (s_context.scissor_enable && s_context.enable_mask) {
                        if (s_context.scissor_layer->scissor_buffer && s_context.mask_layer) {
                            buffer_scissor_address =
                                temp_buffer_address1 + dy * s_context.scissor_layer->stride + dx / 8;
                            buffer_mask_address = temp_buffer_address2 + dy * s_context.mask_layer->stride + dx;

                            if (((buffer_scissor_address & (align_require_temp - 1)) == 0)
                                && ((buffer_mask_address & (align_require_temp - 1)) == 0)) {
                                align_flag = 1;
                                break;
                            }
                        }
                    }
                    else if (s_context.scissor_enable && s_context.scissor_layer
                             && s_context.scissor_layer->scissor_buffer) {  // then check scissor layer
                        buffer_scissor_address = temp_buffer_address1 + dy * s_context.scissor_layer->stride + dx / 8;

                        if ((buffer_scissor_address & (align_require_temp - 1)) == 0) {
                            align_flag = 1;
                            break;
                        }
                    }
                    else if (s_context.enable_mask && s_context.mask_layer) {
                        buffer_mask_address = temp_buffer_address2 + dy * s_context.mask_layer->stride + dx;

                        if ((buffer_mask_address & (align_require_temp - 1)) == 0) {
                            align_flag = 1;
                            break;
                        }
                    }
                    else {
                        align_flag = 1;
                        break;
                    }
                }
            }
            if (align_flag)
                break;
            dx = image_display_top_left.x;
        }

        if (!align_flag) {
            dx = dy = 0;

            if (s_context.scissor_enable)
                buffer_scissor_address = temp_buffer_address1;
            if (s_context.enable_mask)
                buffer_mask_address = temp_buffer_address2;
        }

        if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A16, buffer_scissor_address));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A17, s_context.scissor_layer->stride));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000100));
        }

        if (s_context.enable_mask && s_context.mask_layer) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A14, buffer_mask_address));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A15, s_context.mask_layer->stride));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000010));
        }

        // update new target coordinate
        new_target_top_left.x                  = dx;
        new_target_top_left.y                  = dy;
        image_display_top_left_on_new_target.x = image_display_top_left.x - new_target_top_left.x;
        image_display_top_left_on_new_target.y = image_display_top_left.y - new_target_top_left.y;

        if (align_flag) {
            // update buffer pointer address
            buffer_pointer = (vg_lite_uint8_t*)target->memory;
            buffer_pointer = buffer_pointer + (buffer_address - target->address);

            /* Calculate the transformation matrix */
            image_position_on_new_target[0].x = 0;
            image_position_on_new_target[0].y = 0;
            image_position_on_new_target[1].x = 0;
            image_position_on_new_target[1].y = (vg_lite_float_t)rect_h;
            image_position_on_new_target[2].x = (vg_lite_float_t)rect_w;
            image_position_on_new_target[2].y = (vg_lite_float_t)rect_h;
            image_position_on_new_target[3].x = (vg_lite_float_t)rect_w;
            image_position_on_new_target[3].y = 0;

            image_display_position_on_new_target[0].x = top_left_point.x - new_target_top_left.x;
            image_display_position_on_new_target[0].y = top_left_point.y - new_target_top_left.y;
            image_display_position_on_new_target[1].x = bottom_left_point.x - new_target_top_left.x;
            image_display_position_on_new_target[1].y = bottom_left_point.y - new_target_top_left.y;
            image_display_position_on_new_target[2].x = bottom_right_point.x - new_target_top_left.x;
            image_display_position_on_new_target[2].y = bottom_right_point.y - new_target_top_left.y;
            image_display_position_on_new_target[3].x = top_right_point.x - new_target_top_left.x;
            image_display_position_on_new_target[3].y = top_right_point.y - new_target_top_left.y;
            vg_lite_get_transform_matrix(image_position_on_new_target, image_display_position_on_new_target,
                                         &matrix2_temp);
            matrix2_temp.scaleX = matrix->scaleX;
            matrix2_temp.scaleY = matrix->scaleY;
            matrix2_temp.angle  = matrix->angle;

            // update new_target and set  it as target
            memcpy(&new_target, target, sizeof(vg_lite_buffer_t));
            new_target.address = buffer_address;
            new_target.memory  = buffer_pointer;
            target             = &new_target;

            // update matrix
            memcpy(matrix, &matrix2_temp, sizeof(vg_lite_matrix_t));
        }
    }
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

    VG_LITE_RETURN_ERROR(ensure_cmdbuf_space(&s_context, VG_LITE_BLIT_CMD_BUDGET));

    error = set_render_target(target);
    if (error != VG_LITE_SUCCESS) {
        return error;
    }

#if gcFEATURE_VG_NEW_FACTOR
    /* Restore caller-size fields so subsequent calls(clear etc.) see original values */
    target->yuv.yuv2rgb    = saved_yuv2rgb;
    target->svg_blend_flag = saved_svg_blend;
#endif

    /* Compute inverse matrix. */
    if (!inverse(&inverse_matrix, matrix))
        return VG_LITE_SUCCESS;

    VG_LITE_RETURN_ERROR(chip_calculate_blit_image_steps(chip_process_blit_boundary_point(rect_x, rect_y, rect_w),
                                                         rect_h, filter, matrix, &inverse_matrix, x_step, y_step,
                                                         c_step, enable_sw_pre_opt));

    /* Determine image mode (NORMAL, NONE , MULTIPLY or STENCIL) depending on the color. */
    switch (source->image_mode) {
    case VG_LITE_NONE_IMAGE_MODE:
        imageMode = 0x00000000;
        break;
    case VG_LITE_MULTIPLY_IMAGE_MODE:
        imageMode = 0x00002000;
        break;
    case VG_LITE_NORMAL_IMAGE_MODE:
    case VG_LITE_ZERO:
        imageMode = 0x00001000;
        break;
    case VG_LITE_STENCIL_MODE:
        imageMode = 0x00003000;
        break;
    case VG_LITE_RECOLOR_MODE:
        imageMode = 0x00006000;
        break;
    }

    switch (filter) {
    case VG_LITE_FILTER_POINT:
        filter_mode = 0;
        break;

    case VG_LITE_FILTER_LINEAR:
        filter_mode = 0x10000;
        break;

    case VG_LITE_FILTER_BI_LINEAR:
        filter_mode = 0x20000;
        break;

    case VG_LITE_FILTER_GAUSSIAN:
        filter_mode = 0x30000;
        break;
    }

    switch (source->paintType) {
    case VG_LITE_PAINT_COLOR:
        paintType = 0;
        break;

    case VG_LITE_PAINT_LINEAR_GRADIENT:
        paintType = 1 << 24;
        break;

    case VG_LITE_PAINT_RADIAL_GRADIENT:
        paintType = 1 << 25;
        break;

    case VG_LITE_PAINT_PATTERN:
        paintType = 1 << 24 | 1 << 25;
        break;

    default:
        break;
    }

    blend_mode   = convert_blend(blend);
    tiled_source = (source->tiled != VG_LITE_LINEAR) ? 0x10000000 : 0;
    VG_LITE_RETURN_ERROR(chip_set_rec_tile(target, source, matrix, &tile_setting, &stripe_mode));

    compress_mode = (vg_lite_uint32_t)source->compress_mode << 25;

#if gcFEATURE_VG_NEW_FACTOR
    config_factor_parameter(blend, factor_config_blend, &factor_config);
    {
        /* Pack AF6-AFB in one command. Source factors use the same
         * normalization as push_src_factor_state(). */
        vg_lite_uint32_t factor_data[6];
        factor_data[0] = factor_config.srcchannelmode | (factor_config.dstchannelmode << 8);
        factor_data[1] = factor_config.final_equation_opcode;
        factor_data[2] = normalize_source_blend_factor(factor_config.factor_src_alpha);
        factor_data[3] = normalize_source_blend_factor(factor_config.factor_src_color);
        factor_data[4] = factor_config.factor_dst_alpha;
        factor_data[5] = factor_config.factor_dst_color;
        VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0AF6, 6, factor_data));
    }
#endif

    mask_format = convert_mask_format(s_context.mask_format);
    /* Setup the command buffer. */
    if (blend >= SVG2_BLEND_NORMAL && blend <= SVG2_BLEND_EXCLUSION)
        in_premult = 0x00000000;
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00,
                                    0x00000001 | paintType | in_premult | imageMode | blend_mode | transparency_mode
                                        | tile_setting | s_context.enable_mask | s_context.color_transform
                                        | s_context.matrix_enable | eco_fifo | s_context.scissor_enable | stripe_mode
                                        | mask_format));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A01, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A02, color));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A18, 3, (const vg_lite_uint32_t*)c_step));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A1C, 3, (const vg_lite_uint32_t*)x_step));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1F, 0x00000001));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A20, 3, (const vg_lite_uint32_t*)y_step));

    if (is_yuv2rgb_source_format(source->format)) {
        yuv2rgb = convert_yuv2rgb(source->yuv.yuv2rgb);
        uv_swiz = convert_uv_swizzle(source->yuv.swizzle);
    }

#if gcFEATURE_VG_FULL_RANGE_YUV2RGB
    VG_LITE_RETURN_ERROR(config_yuv2rgb_conversion_coef(source->yuv.yuv2rgb));
#endif
    if (blend >= SVG2_BLEND_NORMAL && blend <= SVG2_BLEND_EXCLUSION)
        src_premultiply_enable = 0x01000100;
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A25,
                                    convert_source_format(source->format) | filter_mode | uv_swiz | yuv2rgb | conversion
                                        | compress_mode | src_premultiply_enable | index_endian));
    /* 24bit format stride configured to 4bpp. */
    if (source->format >= VG_LITE_RGB888 && source->format <= VG_LITE_RGBA5658) {
        stride = source->stride / 3 * 4;
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2B, stride | tiled_source));
    }
    else {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2B, source->stride | tiled_source));
    }

    if (source->yuv.uv_planar) {
        /* Program u plane address if necessary. */
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A51, source->yuv.uv_planar));
    }
    if (source->yuv.v_planar) {
        /* Program v plane address if necessary. */
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A53, source->yuv.v_planar));
    }
    if (source->yuv.alpha_planar != 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A53, source->yuv.alpha_planar));
    }
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A27, target->bg_color));

#if !gcFEATURE_VG_LVGL_SUPPORT
    if (lvgl_sw_blend) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A29, source->lvgl_buffer->address));
    }
    else
#endif
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A29, source->address));

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A34, 0));

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2D, rect_x | (rect_y << 16)));

#if gcFEATURE_VG_BOUNDARY_FILTER_BYPASS && (gcFEATURE_VG_16PIXELS_ALIGNED || VG_3D_16PIXELS_ALIGNED)
    if (rect_x == 0 && rect_y == 0) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2F, ((rect_w + 15) & ~15) | (rect_h << 16)));
    }
    else
#endif
    {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2F, rect_w | (rect_h << 16)));
    }

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        VG_LITE_RETURN_ERROR(push_rectangle(&s_context, image_display_top_left_on_new_target.x,
                                            image_display_top_left_on_new_target.y, image_display_range_on_new_target.x,
                                            image_display_range_on_new_target.y));
    }
    else
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */
    {
        VG_LITE_RETURN_ERROR(push_rectangle(&s_context, point_min.x, point_min.y, point_max.x - point_min.x,
                                            point_max.y - point_min.y));
    }

#if !gcFEATURE_VG_STRIPE_MODE_DISABLE
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0E02, 0x10 | (0x7 << 8)));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0F00, 0x10 | (0x7 << 8)));
#endif

    error = flush_target();

#if !gcFEATURE_VG_NEW_FACTOR
    VG_LITE_RETURN_ERROR(feature_war_legacy_lvgl_blend(blend, VG_LITE_NORMAL));
#endif

    s_context.filter = 0;

    VG_LITE_BREAK_ERROR(push_state(&s_context, 0x0A1B, 0x00000011));

#if gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW
    if (enable_sw_pre_opt) {
        if (s_context.scissor_enable && s_context.scissor_layer && s_context.scissor_layer->scissor_buffer) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A17, s_context.scissor_layer->stride));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A16, s_context.scissor_layer->address));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000100));
        }

        if (s_context.enable_mask && s_context.mask_layer) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A15, s_context.mask_layer->stride));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A14, s_context.mask_layer->address));
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1B, 0x00000010));
        }

        memcpy(matrix, &temp_matrix, sizeof(vg_lite_matrix_t));
    }
#endif /* gcFEATURE_COMBO_VG_BLIT_PRECISION_OPT_BY_SW */

#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((target->format >= VG_LITE_ABGR8565) && (target->format <= VG_LITE_RGBA5658)) {
        if (target->sw24bit_planar_buffer) {
            target = target->sw24bit_planar_buffer;
        }
    }
    if ((source->format >= VG_LITE_ABGR8565) && (source->format <= VG_LITE_RGBA5658)) {
        if (source->sw24bit_planar_buffer) {
            source = source->sw24bit_planar_buffer;
        }
    }
#endif
#if DUMP_CAPTURE
    if (source->compress_mode)
        ratio = _calc_decnano_compress_ratio(source->format, source->compress_mode);
    vglitemDUMP_BUFFER("image", (size_t)source->address, source->memory, 0,
                       (size_t)((source->stride) * (GET_BUFFER_HEIGHT(source)) * ratio));
    dump_alpha_plane(source);
#endif
#if DUMP_IMAGE
    dump_img(source->memory, GET_BUFFER_WIDTH(source), GET_BUFFER_HEIGHT(source), source->format);
#endif

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_init(vg_lite_uint32_t tess_width, vg_lite_uint32_t tess_height)
{
    vg_lite_error_t             error;
    vg_lite_kernel_initialize_t initialize;
    vg_lite_uint8_t             i;

    DUMP_API_CALL(vg_lite_init, tess_width, tess_height);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_INIT_API);
    VG_LITE_TRACE_API("vg_lite_init %d %d\n", tess_width, tess_height);

#if DUMP_CAPTURE || DUMP_LAST_CAPTURE
    _SetDumpFileInfo();
#endif

    memset(s_context.hw.hw_states, 0, sizeof(s_context.hw.hw_states));

    if (s_context.state != 0) {
        if (s_context.tess_width >= tess_width && s_context.tess_height >= tess_height) {
            /* VGLite is already initialized properly. Return */
            return VG_LITE_SUCCESS;
        }
        else {
            VG_LITE_RETURN_ERROR(vg_lite_close());
        }
    }

    s_context.rtbuffer = (vg_lite_buffer_t*)vg_lite_os_malloc(sizeof(vg_lite_buffer_t));
    if (!s_context.rtbuffer)
        return VG_LITE_OUT_OF_RESOURCES;
    memset(s_context.rtbuffer, 0, sizeof(vg_lite_buffer_t));

    if (tess_width <= 0) {
        tess_width  = 0;
        tess_height = 0;
    }
    if (tess_height <= 0) {
        tess_height = 0;
        tess_width  = 0;
    }
    tess_width = VG_LITE_ALIGN(tess_width, 16);

    /* Allocate a command buffer and a tessellation buffer.
       Add extra 8 bytes in the allocated command buffer so there is space for a END command. */
    initialize.command_buffer_size = command_buffer_size + 8;
    initialize.tess_width          = tess_width;
    initialize.tess_height         = tess_height;
    initialize.command_buffer_pool = (vg_lite_vidmem_pool_t)s_context.command_buffer_pool;
    initialize.tess_buffer_pool    = (vg_lite_vidmem_pool_t)s_context.tess_buffer_pool;
    initialize.context             = &s_context.context;
#if VG_3D_ENABLE
    initialize.shared_command_buffer_size = shared_command_buffer_size;
#endif
    VG_LITE_RETURN_ERROR(vglite_kernel_initialize(&initialize));

    /* Verify driver ChipId/ChipRevision/Cid match hardware chip information */
    VG_LITE_RETURN_ERROR(check_hardware_chip_info());

    /* Save draw context. */
    s_context.capabilities        = initialize.capabilities;
    s_context.command_buffer[0]   = (vg_lite_uint8_t*)initialize.command_buffer[0];
    s_context.command_buffer[1]   = (vg_lite_uint8_t*)initialize.command_buffer[1];
    s_context.command_buffer_size = command_buffer_size;
    s_context.command_offset[0]   = 0;
    s_context.command_offset[1]   = 0;

#if VG_3D_ENABLE
    for (i = 0; i < CMDBUF_COUNT; i++) {
        VG_LITE_RETURN_ERROR(vg_lite_os_create_signal(VGL_FALSE, &s_context.command_buffer_signal[i]));
    }

#if (CMDBUF_COUNT > 1)
    VG_LITE_RETURN_ERROR(vg_lite_os_signal(s_context.command_buffer_signal[CMDBUF_COUNT - 1], VGL_TRUE));
#endif

    VG_LITE_RETURN_ERROR(vg_lite_os_create_signal(VGL_FALSE, &s_context.stall_signal_vg));

    /* Save shared command buffer. */
    s_context.shared_command_buffer        = initialize.shared_cmd_logical;
    s_context.shared_command_buffer_size   = shared_command_buffer_size;
    s_context.shared_command_buffer_offset = 0;
#endif

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    s_context.fb_command_buffer          = (vg_lite_uint8_t*)initialize.fb_command_buffer;
    s_context.fb_command_buffer_size     = initialize.fb_command_buffer_size;
    s_context.fb_command_buffer_physical = initialize.fb_command_buffer_gpu;
    s_context.fb_command_buffer_index    = 0;
#endif

    if ((tess_width > 0) && (tess_height > 0)) {
        /* Set and Program Tessellation Buffer states. */
        s_context.tessbuf.physical_addr = initialize.physical_addr;
        s_context.tessbuf.logical_addr  = initialize.logical_addr;
        s_context.tessbuf.tess_w_h      = initialize.tess_w_h;
        s_context.tessbuf.tessbuf_size  = initialize.tessbuf_size;
        s_context.tessbuf.countbuf_size = initialize.countbuf_size;

        VG_LITE_RETURN_ERROR(chip_program_tessellation(&s_context));
        /* Init register gcregVGPEColorKey. */
        for (i = 0; i < 8; i++) {
            VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A90 + i, 0));
        }
    }
    s_context.custom_tessbuf = 0;
    s_context.custom_cmdbuf  = 0;
    s_context.tess_width     = tess_width;
    s_context.tess_height    = tess_height;

    /* Init scissor rect. */
    s_context.scissor[0] = s_context.scissor[1] = s_context.scissor[2] = s_context.scissor[3] = 0;

    s_context.path_counter = 0;

#if gcFEATURE_COMBO_VG_SPLIT_PATH_SUPPORT_BY_SW
    s_context.split_path = 1;
#endif

#if gcFEATURE_VG_MESH_FOR_FRAME
    s_context.mesh_dirty = 1;
#endif

#if gcFEATURE_VG_FLEXA
    s_context.flexa_dirty = 1;
#endif

    s_context.mirror_orient = VG_LITE_ORIENTATION_TOP_BOTTOM;

#if !VG_3D_ENABLE
    /* backup init commands */
    memcpy(s_context.context.init_command_buffer_logical,
           s_context.context.command_buffer_logical[CMDBUF_INDEX(s_context)], CMDBUF_OFFSET(s_context));
    s_context.context.init_command_buffer_offset = CMDBUF_OFFSET(s_context);
#endif

    s_context.state = 1;
#if gcFEATURE_VG_STROKE_FAST_MODE
    s_context.stroke_fast_mode = 1;
#endif

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_close(vg_lite_void)
{
    DUMP_API_CALL(vg_lite_close);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_CLOSE_API);
    VG_LITE_TRACE_API("vg_lite_close\n");

    vg_lite_error_t error;

    if (s_context.state == 0) {
        /* VGLite is already closed properly. Return */
        return VG_LITE_SUCCESS;
    }

    /* Ensure the GPU finishes potential pending tasks. */
    VG_LITE_RETURN_ERROR(vg_lite_finish());

    if (s_context.scissor_layer) {
        vg_lite_free(s_context.scissor_layer);
        vg_lite_os_free(s_context.scissor_layer);
    }

    if (s_context.custom_cmdbuf) {
        VG_LITE_RETURN_ERROR(vglite_kernel_unmap_memory(s_context.command_buffer[0], s_context.command_buffer_size * 2));
    }

    if (s_context.custom_tessbuf) {
        VG_LITE_RETURN_ERROR(vglite_kernel_unmap_memory(s_context.tessbuf.logical_addr,
                                                        s_context.tessbuf.tessbuf_size
                                                            + s_context.tessbuf.countbuf_size));
    }

    if (s_context.fb_command_buffer_start) {
        vg_lite_cache_cmd_info* buf_start = s_context.fb_command_buffer_start;
        vg_lite_cache_cmd_info* buf_next  = NULL;

        while (buf_start != NULL) {
            buf_next = buf_start->next;
            vg_lite_os_free(buf_start);
            buf_start = buf_next;
        }

        s_context.fb_command_buffer_start = NULL;
    }

    /* Termnate the draw context. */
    VG_LITE_RETURN_ERROR(vglite_kernel_terminate(&s_context.context));

    if (s_context.rtbuffer)
        vg_lite_os_free(s_context.rtbuffer);

    submit_flag = 0;

#if VG_3D_ENABLE
    for (vg_lite_uint32_t i = 0; i < CMDBUF_COUNT; i++) {
        if (s_context.command_buffer_signal[i])
            VG_LITE_RETURN_ERROR(vg_lite_os_destroy_signal(s_context.command_buffer_signal[i]));
    }

    if (s_context.stall_signal_vg)
        VG_LITE_RETURN_ERROR(vg_lite_os_destroy_signal(s_context.stall_signal_vg));
#endif

    /* Reset the draw context. */
    memset(&s_context, 0, sizeof(s_context));

#if DUMP_CAPTURE
    _SetDumpFileInfo();
#endif
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_set_command_buffer_size(vg_lite_uint32_t size)
{
    DUMP_API_CALL(vg_lite_set_command_buffer_size, size);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_COMMAND_BUFFER_SIZE_API);
    VG_LITE_TRACE_API("vg_lite_set_command_buffer_size %d\n", size);

    if (command_buffer_size == 0)
        return VG_LITE_INVALID_ARGUMENT;

    command_buffer_size = size;

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_set_command_buffer(vg_lite_uint32_t physical, vg_lite_uint32_t size)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_COMMAND_BUFFER_API);
    VG_LITE_TRACE_API("vg_lite_set_command_buffer 0x%08X %d\n", physical, size);

    vg_lite_error_t error = vglite_set_command_buffer(physical, size);

    return error;
}

vg_lite_error_t vg_lite_set_tess_buffer(vg_lite_uint32_t physical, vg_lite_uint32_t size)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_TESS_BUFFER_API);
    VG_LITE_TRACE_API("vg_lite_set_tess_buffer 0x%08X %d\n", physical, size);

    vg_lite_error_t error = VG_LITE_SUCCESS;

    error = vglite_set_tess_buffer(physical, size);

    return error;
}

vg_lite_error_t vg_lite_get_mem_size(vg_lite_uint32_t* size)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_MEM_SIZE_API);
    VG_LITE_TRACE_API("vg_lite_get_mem_size %p\n", size);

    vg_lite_error_t error = VG_LITE_SUCCESS;

    VG_LITE_RETURN_ERROR(vglite_kernel_query_mem(VG_LITE_POOL_RESERVED_MEMORY1, size));

    return error;
}

/* Handle planar yuv allocation. Currently including NV12, ANV12, YV12, YV16, NV16, YV24, NV24. */
static vg_lite_error_t allocate_planar_yuv(vg_lite_buffer_t* buffer)
{
    vg_lite_error_t  error       = VG_LITE_SUCCESS;
    vg_lite_uint32_t yplane_size = 0;
    vglite_mem_t     mem;

    if (!query_is_planar_yuv_format(buffer->format)) {
        return error;
    }

    /* For NV12/ANV12, YUV layout has 2 planes (Y, UV); ANV12 alpha is separate.
     Each plane must be aligned by (4, 8).
     Then Y plane must be aligned by (8, 8).
     For YVxx, there are 3 planes (Y, U, V).
     YV12 is similar to NV12, both YUV420 format.
     YV16 and NV16 are YUV422 format.
     YV24 is YUV444 format.
     */
    buffer->width  = VG_LITE_ALIGN(buffer->width, 8);
    buffer->height = VG_LITE_ALIGN(buffer->height, 8);
    buffer->stride = VG_LITE_ALIGN(buffer->width, 64);

    switch (buffer->format) {
    case VG_LITE_NV12:
    case VG_LITE_ANV12:
        buffer->yuv.uv_stride    = buffer->stride;
        buffer->yuv.alpha_stride = buffer->stride;
        buffer->yuv.uv_height    = GET_BUFFER_HEIGHT(buffer) / 2;
        break;

    case VG_LITE_NV16:
        buffer->yuv.uv_stride = buffer->stride;
        buffer->yuv.uv_height = GET_BUFFER_HEIGHT(buffer);
        break;

    case VG_LITE_NV24:
        buffer->yuv.uv_stride = buffer->stride * 2;
        buffer->yuv.uv_height = GET_BUFFER_HEIGHT(buffer);
        break;

    case VG_LITE_YV12:
        buffer->yuv.uv_stride = buffer->yuv.v_stride = buffer->stride / 2;
        buffer->yuv.uv_height = buffer->yuv.v_height = GET_BUFFER_HEIGHT(buffer) / 2;
        break;

    case VG_LITE_YV16:
        buffer->yuv.uv_stride = buffer->yuv.v_stride = buffer->stride;
        buffer->yuv.uv_height = buffer->yuv.v_height = GET_BUFFER_HEIGHT(buffer) / 2;
        break;

    case VG_LITE_YV24:
        buffer->yuv.uv_stride = buffer->yuv.v_stride = buffer->stride;
        buffer->yuv.uv_height = buffer->yuv.v_height = GET_BUFFER_HEIGHT(buffer);
        break;

    default:
        return error;
    }

    yplane_size = buffer->stride * GET_BUFFER_HEIGHT(buffer);

    /* Allocate buffer memory: Y. */
    VG_LITE_RETURN_ERROR(vglite_kernel_allocate(yplane_size, 1, VG_LITE_POOL_RESERVED_MEMORY1, 0, 64, &mem));

    /* Save the allocation. */
    buffer->handle  = mem.handle;
    buffer->memory  = mem.logical;
    buffer->address = mem.gpu_address;

    if (query_format_plane_num(buffer->format) == 2U) {
        /* Allocate buffer memory: UV. */
        VG_LITE_RETURN_ERROR(vglite_kernel_allocate(buffer->yuv.uv_stride * buffer->yuv.uv_height, 1,
                                                    VG_LITE_POOL_RESERVED_MEMORY1, 0, 64, &mem));
        buffer->yuv.uv_handle = mem.handle;
        buffer->yuv.uv_memory = mem.logical;
        buffer->yuv.uv_planar = mem.gpu_address;

        if (buffer->format == VG_LITE_ANV12) {
            VG_LITE_RETURN_ERROR(vglite_kernel_allocate(yplane_size, 1, VG_LITE_POOL_RESERVED_MEMORY1, 0, 64, &mem));
            buffer->yuv.alpha_handle = mem.handle;
            buffer->yuv.alpha_memory = mem.logical;
            buffer->yuv.alpha_planar = mem.gpu_address;
            buffer->yuv.alpha_height = GET_BUFFER_HEIGHT(buffer);
        }
    }
    else {
        /* Allocate buffer memory: U, V. */
        VG_LITE_RETURN_ERROR(vglite_kernel_allocate(buffer->yuv.uv_stride * buffer->yuv.uv_height, 1,
                                                    VG_LITE_POOL_RESERVED_MEMORY1, 0, 64, &mem));
        buffer->yuv.uv_handle = mem.handle;
        buffer->yuv.uv_memory = mem.logical;
        buffer->yuv.uv_planar = mem.gpu_address;

        VG_LITE_RETURN_ERROR(vglite_kernel_allocate(buffer->yuv.v_stride * buffer->yuv.v_height, 1,
                                                    VG_LITE_POOL_RESERVED_MEMORY1, 0, 64, &mem));
        buffer->yuv.v_handle = mem.handle;
        buffer->yuv.v_memory = mem.logical;
        buffer->yuv.v_planar = mem.gpu_address;
    }

    return error;
}

/* Handle tiled & yuv map. Currently including NV12, ANV12, YV12, YV16, NV16, YV24, NV24. */
static vg_lite_error_t _map_yuv_planar(vg_lite_buffer_t* buffer, vg_lite_map_flag_t flag, vg_lite_int32_t fd)
{
    vg_lite_error_t  error = VG_LITE_SUCCESS;
    vglite_mem_t     mem;
    vg_lite_uint32_t yplane_size = 0;
    vg_lite_uint32_t map_flags   = 0;

    /* For NV12, there are 2 planes (Y, UV);
    For ANV12, there are 3 planes (Y, UV, Alpha).
    Each plane must be aligned by (4, 8).
    Then Y plane must be aligned by (8, 8).
    For YVxx, there are 3 planes (Y, U, V).
    YV12 is similar to NV12, both YUV420 format.
    YV16 and NV16 are YUV422 format.
    YV24 is YUV444 format.
    */
    if (((GET_BUFFER_WIDTH(buffer) % 8) != 0) || ((GET_BUFFER_HEIGHT(buffer) % 8) != 0) || ((buffer->stride % 64) != 0))
        return VG_LITE_INVALID_ARGUMENT;
    buffer->stride = VG_LITE_ALIGN(GET_BUFFER_WIDTH(buffer), 64);
    switch (buffer->format) {
    case VG_LITE_NV12:
    case VG_LITE_ANV12:
        buffer->yuv.uv_stride    = buffer->stride;
        buffer->yuv.alpha_stride = buffer->stride;
        buffer->yuv.uv_height    = GET_BUFFER_HEIGHT(buffer) / 2;
        break;

    case VG_LITE_NV16:
        buffer->yuv.uv_stride = buffer->stride;
        buffer->yuv.uv_height = GET_BUFFER_HEIGHT(buffer);
        break;

    case VG_LITE_NV24:
        buffer->yuv.uv_stride = buffer->stride * 2;
        buffer->yuv.uv_height = GET_BUFFER_HEIGHT(buffer);
        break;

    case VG_LITE_YV12:
        buffer->yuv.uv_stride = buffer->yuv.v_stride = buffer->stride / 2;
        buffer->yuv.uv_height = buffer->yuv.v_height = GET_BUFFER_HEIGHT(buffer) / 2;
        break;

    case VG_LITE_YV16:
        buffer->yuv.uv_stride = buffer->yuv.v_stride = buffer->stride;
        buffer->yuv.uv_height = buffer->yuv.v_height = GET_BUFFER_HEIGHT(buffer) / 2;
        break;

    case VG_LITE_YV24:
        buffer->yuv.uv_stride = buffer->yuv.v_stride = buffer->stride;
        buffer->yuv.uv_height = buffer->yuv.v_height = GET_BUFFER_HEIGHT(buffer);
        break;

    default:
        return error;
    }

    yplane_size = buffer->stride * GET_BUFFER_HEIGHT(buffer);

    if (flag == VG_LITE_MAP_USER_MEMORY) {
        map_flags = VG_LITE_HAL_MAP_USER_MEMORY;
    }
    else if (flag == VG_LITE_MAP_DMABUF) {
        map_flags = VG_LITE_HAL_MAP_DMABUF;
    }
    else {
        return VG_LITE_INVALID_ARGUMENT;
    }

    /* Map the buffer: Y. */
    VG_LITE_RETURN_ERROR(vglite_kernel_map(map_flags, buffer->memory, buffer->address, yplane_size, fd, &mem));
    /* Save the buffer allocation. */
    buffer->handle  = mem.handle;
    buffer->address = mem.gpu_address;

    if (query_format_plane_num(buffer->format) == 2U) {
        /* Map buffer memory: UV. */
        VG_LITE_RETURN_ERROR(vglite_kernel_map(map_flags, buffer->yuv.uv_memory, buffer->yuv.uv_planar,
                                               buffer->yuv.uv_stride * buffer->yuv.uv_height, fd, &mem));
        buffer->yuv.uv_handle = mem.handle;
        buffer->yuv.uv_planar = mem.gpu_address;

        if (buffer->format == VG_LITE_ANV12) {
            VG_LITE_RETURN_ERROR(vglite_kernel_map(map_flags, buffer->yuv.alpha_memory, 0, yplane_size / 2, fd, &mem));
            buffer->yuv.alpha_handle = mem.handle;
            buffer->yuv.alpha_planar = mem.gpu_address;
            if (buffer->yuv.alpha_stride != 0) {
                buffer->yuv.alpha_height = (yplane_size / 2) / buffer->yuv.alpha_stride;
            }
        }
    }
    else {
        /* Map buffer memory: U, V. */
        VG_LITE_RETURN_ERROR(vglite_kernel_map(map_flags, buffer->yuv.uv_memory, 0,
                                               buffer->yuv.uv_stride * buffer->yuv.uv_height, fd, &mem));
        buffer->yuv.uv_handle = mem.handle;
        buffer->yuv.uv_planar = mem.gpu_address;

        VG_LITE_RETURN_ERROR(vglite_kernel_map(map_flags, buffer->yuv.v_memory, 0,
                                               buffer->yuv.v_stride * buffer->yuv.v_height, fd, &mem));
        buffer->yuv.v_handle = mem.handle;
        buffer->yuv.v_planar = mem.gpu_address;
    }

    return error;
}

vg_lite_error_t vg_lite_allocate(vg_lite_buffer_t* buffer)
{
    vg_lite_error_t  error = VG_LITE_SUCCESS;
    vglite_mem_t     mem;
    vg_lite_uint32_t alloc_bytes = 0;

    DUMP_API_CALL(vg_lite_allocate, buffer);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_ALLOCATE_API);
    VG_LITE_TRACE_API("vg_lite_allocate %p  (w: %d, h: %d, fmt: %d)\n", buffer, GET_BUFFER_WIDTH(buffer),
                      GET_BUFFER_HEIGHT(buffer), buffer->format);

    if ((buffer->format == VG_LITE_RGBA8888_ETC2_EAC || buffer->format == VG_LITE_RGB888_ETC2_EAC)
        && (GET_BUFFER_WIDTH(buffer) % 4 || GET_BUFFER_HEIGHT(buffer) % 4))
        return VG_LITE_INVALID_ARGUMENT;

    /* Default to tiled mode for ETC2 format */
    if (buffer->format == VG_LITE_RGBA8888_ETC2_EAC || buffer->format == VG_LITE_RGB888_ETC2_EAC) {
        buffer->tiled = VG_LITE_TILED;
    }

    /* Set buffer->premultiplied properly according to buffer->format */
    if (buffer->format < VG_LITE_RGBA8888) { /* For all OpenVG VG_* formats */
#if gcFEATURE_VG_HW_PREMULTIPLY
        switch (buffer->format) {
        case OPENVG_sRGBA_8888_PRE:
        case OPENVG_lRGBA_8888_PRE:
        case OPENVG_sARGB_8888_PRE:
        case OPENVG_lARGB_8888_PRE:
        case OPENVG_sBGRA_8888_PRE:
        case OPENVG_lBGRA_8888_PRE:
        case OPENVG_sABGR_8888_PRE:
        case OPENVG_lABGR_8888_PRE:
        case OPENVG_sRGBX_8888_PRE:
        case OPENVG_lRGBX_8888_PRE:
        case OPENVG_sRGB_565_PRE:
        case OPENVG_lRGB_565_PRE:
        case OPENVG_sRGBA_5551_PRE:
        case OPENVG_lRGBA_5551_PRE:
        case OPENVG_sRGBA_4444_PRE:
        case OPENVG_lRGBA_4444_PRE:
            buffer->premultiplied = 1;
            break;
        default:
            buffer->premultiplied = 0;
            break;
        };
#else
        /* Cannot support OpenVG VG_* format if HW does not support premultiply */
        return VG_LITE_INVALID_ARGUMENT;
#endif
    }
    else {
        /* All VG_LITE_* formats are not premultiplied */
        buffer->premultiplied = 0;
    }

    /* Reset planar. */
    buffer->yuv.uv_planar = buffer->yuv.v_planar = buffer->yuv.alpha_planar = 0;

    /* Align height in case format is tiled. */
    if ((buffer->format >= VG_LITE_YUY2 && buffer->format <= VG_LITE_NV16) || buffer->format == VG_LITE_NV24
        || buffer->format == VG_LITE_UYVY) {
        buffer->height      = VG_LITE_ALIGN(buffer->height, 4);
        buffer->yuv.swizzle = VG_LITE_SWIZZLE_UV;
    }

    if (query_is_planar_yuv_format(buffer->format)) {
        allocate_planar_yuv(buffer);
    }
    else {
        /* Driver need compute the stride always with RT500 project. */

        vg_lite_float_t ratio           = 1.0f;
        vg_lite_float_t bytes_per_pixel = query_format_bytes_per_pixel(buffer->format);

        buffer->stride = (vg_lite_int32_t)(GET_BUFFER_WIDTH(buffer) * bytes_per_pixel);

#if gcFEATURE_VG_16PIXELS_ALIGNED || VG_3D_16PIXELS_ALIGNED
        vg_lite_int32_t tmp_align = (vg_lite_int32_t)(16U * query_format_bytes_per_pixel(buffer->format));
        if ((vg_lite_int32_t)bytes_per_pixel % 2 != 0) {
            if (buffer->stride % tmp_align != 0) {
                buffer->stride = (buffer->stride + tmp_align) / tmp_align * tmp_align;
            }
        }
        else {
            buffer->stride = VG_LITE_ALIGN(buffer->stride, tmp_align);
        }
#endif
        /* Allocate the buffer. */
        if (buffer->compress_mode)
            ratio = _calc_decnano_compress_ratio(buffer->format, buffer->compress_mode);
        if (ratio < 0)
            return VG_LITE_NOT_SUPPORT;
        alloc_bytes = (vg_lite_uint32_t)(buffer->stride * GET_BUFFER_HEIGHT(buffer) * ratio);
        VG_LITE_RETURN_ERROR(vglite_kernel_allocate(alloc_bytes, 1, (vg_lite_vidmem_pool_t)s_context.render_buffer_pool,
                                                    0, 64, &mem));

        /* Save the buffer allocation. */
        buffer->handle  = mem.handle;
        buffer->memory  = mem.logical;
        buffer->address = mem.gpu_address;
        buffer->pool    = (vg_lite_memory_pool_t)s_context.render_buffer_pool;

        if (buffer->format == VG_LITE_AYUY2) {
            VG_LITE_RETURN_ERROR(vglite_kernel_allocate((buffer->stride / 2) * GET_BUFFER_HEIGHT(buffer), 1,
                                                        (vg_lite_vidmem_pool_t)s_context.render_buffer_pool, 0, 64,
                                                        &mem));
            buffer->yuv.alpha_stride = buffer->stride;
            buffer->yuv.alpha_height = GET_BUFFER_HEIGHT(buffer);
            buffer->yuv.alpha_handle = mem.handle;
            buffer->yuv.alpha_memory = mem.logical;
            buffer->yuv.alpha_planar = mem.gpu_address;
        }
        else if (query_format_plane_num(buffer->format) == 2 && ((vg_lite_uint32_t)buffer->format & 0x400U)) {
            VG_LITE_RETURN_ERROR(vglite_kernel_allocate((buffer->stride / 2) * GET_BUFFER_HEIGHT(buffer), 1,
                                                        (vg_lite_vidmem_pool_t)s_context.render_buffer_pool, 0, 64,
                                                        &mem));
            buffer->yuv.alpha_stride = buffer->stride;
            buffer->yuv.alpha_height = GET_BUFFER_HEIGHT(buffer);
            buffer->yuv.alpha_handle = mem.handle;
            buffer->yuv.alpha_memory = mem.logical;
            buffer->yuv.alpha_planar = mem.gpu_address;
#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
            if (buffer->sw24bit_buffer) {
                vg_lite_free(buffer->sw24bit_buffer);
                buffer->sw24bit_buffer = NULL;
            }

            buffer->sw24bit_buffer = (vg_lite_buffer_t*)vg_lite_os_malloc(sizeof(vg_lite_buffer_t));
            memcpy(buffer->sw24bit_buffer, buffer, sizeof(vg_lite_buffer_t));
            buffer->sw24bit_buffer->format = convert_24bit_format(buffer->format);
            memset(&(buffer->sw24bit_buffer->yuv), 0, sizeof(vg_lite_yuvinfo_t));
            buffer->sw24bit_buffer->sw24bit_buffer = NULL;
            vg_lite_allocate(buffer->sw24bit_buffer);
            buffer->sw24bit_buffer->sw24bit_planar_buffer = buffer;
#endif
        }
    }

    VG_LITE_TRACE_API("=>buffer: width=%d, height=%d, stride=%d, bytes=%d, format=%d\n", GET_BUFFER_WIDTH(buffer),
                      GET_BUFFER_HEIGHT(buffer), buffer->stride, alloc_bytes, buffer->format);

    return VG_LITE_SUCCESS;
}

vg_lite_error_t drain_pipeline(vg_lite_buffer_t* buffer)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

#if DUMP_CAPTURE
    vg_lite_float_t ratio = 1;
#endif
    vg_lite_bool_t release_rt = VGL_FALSE;

    if (s_context.rtbuffer != NULL && s_context.rtbuffer->width == buffer->width
        && s_context.rtbuffer->height == buffer->height && s_context.rtbuffer->address == buffer->address) {
        release_rt = VGL_TRUE;
    }
#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if (s_context.rtbuffer != NULL && s_context.rtbuffer->sw24bit_planar_buffer == buffer) {
        release_rt = VGL_TRUE;
    }
#endif
    if (release_rt) {
        VG_LITE_RETURN_ERROR(vg_lite_finish());

#if DUMP_CAPTURE
        vglitemDUMP("@[swap 0x%08X %dx%d +%u]", s_context.rtbuffer->address, GET_BUFFER_WIDTH(s_context.rtbuffer),
                    GET_BUFFER_HEIGHT(s_context.rtbuffer), s_context.rtbuffer->stride);

        if (buffer->compress_mode)
            ratio = _calc_decnano_compress_ratio(buffer->format, buffer->compress_mode);
        vglitemDUMP_BUFFER(buffer->tiled == VG_LITE_LINEAR  ? "framebuffer linear"
                           : buffer->tiled == VG_LITE_TILED ? "framebuffer tiled"
                                                            : "framebuffer unknown",
                           (size_t)s_context.rtbuffer->address, s_context.rtbuffer->memory, 0,
                           (size_t)(s_context.rtbuffer->stride * (GET_BUFFER_HEIGHT(s_context.rtbuffer)) * ratio));
        dump_alpha_plane(buffer);
#endif

        memset(s_context.rtbuffer, 0, sizeof(vg_lite_buffer_t));
    }

    return error;
}

vg_lite_error_t vg_lite_free(vg_lite_buffer_t* buffer)
{
    vg_lite_error_t error;

    DUMP_API_CALL(vg_lite_free, buffer);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_FREE_API);
    VG_LITE_TRACE_API("vg_lite_free %p\n", buffer);

    VG_LITE_CHECK_NULL_POINTER(buffer);

    VG_LITE_RETURN_ERROR(drain_pipeline(buffer));

#if !gcFEATURE_VG_LVGL_SUPPORT
    if (buffer->lvgl_buffer != NULL) {
        VG_LITE_RETURN_ERROR(vglite_kernel_free(buffer->lvgl_buffer->handle));
        vg_lite_os_free(buffer->lvgl_buffer);
        buffer->lvgl_buffer = NULL;
    }
#endif

#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((buffer->format >= VG_LITE_ABGR8565_PLANAR) && (buffer->format <= VG_LITE_RGBA5658_PLANAR)) {
        if (buffer->sw24bit_buffer != NULL) {
            VG_LITE_RETURN_ERROR(vglite_kernel_free(buffer->sw24bit_buffer->handle));
            vg_lite_os_free(buffer->sw24bit_buffer);
            buffer->sw24bit_buffer = NULL;
        }
    }
#endif

#if gcFEATURE_VG_SIMPLE_BLT || gcFEATURE_VG_EXTERNAL_DMA_MESH
    if (buffer->mesh_buffer != NULL && buffer->mesh_buffer->handle != NULL) {
        VG_LITE_RETURN_ERROR(vg_lite_free(buffer->mesh_buffer));
        vg_lite_os_free(buffer->mesh_buffer);
        buffer->mesh_buffer = NULL;
    }
#endif

    if (buffer->yuv.uv_planar) {
        /* Free UV(U) planar buffer. */
#if DUMP_CAPTURE
        vglitemDUMP_BUFFER("uv_plane", (size_t)buffer->yuv.uv_planar, buffer->yuv.uv_memory, 0,
                           buffer->yuv.uv_stride * buffer->yuv.uv_height);
#endif
        VG_LITE_RETURN_ERROR(vglite_kernel_free(buffer->yuv.uv_handle));

        /* Mark the buffer as freed. */
        buffer->yuv.uv_handle = NULL;
        buffer->yuv.uv_memory = NULL;
    }

    if (buffer->yuv.v_planar) {
        /* Free V planar buffer. */
#if DUMP_CAPTURE
        vglitemDUMP_BUFFER("v_plane", (size_t)buffer->yuv.v_planar, buffer->yuv.v_memory, 0,
                           buffer->yuv.v_stride * buffer->yuv.v_height);
#endif
        /* Free V planar buffer. */
        VG_LITE_RETURN_ERROR(vglite_kernel_free(buffer->yuv.v_handle));

        /* Mark the buffer as freed. */
        buffer->yuv.v_handle = NULL;
        buffer->yuv.v_memory = NULL;
    }

    if (buffer->yuv.alpha_planar) {
#if DUMP_CAPTURE
        dump_alpha_plane(buffer);
#endif
        if (buffer->yuv.alpha_handle != NULL) {
            VG_LITE_RETURN_ERROR(vglite_kernel_free(buffer->yuv.alpha_handle));
            buffer->yuv.alpha_handle = NULL;
            buffer->yuv.alpha_memory = NULL;
        }
    }

    /* Make sure we have a valid memory handle. */
    if (buffer->handle == NULL) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    /* Free the buffer. */
    VG_LITE_RETURN_ERROR(vglite_kernel_free(buffer->handle));

    /* Mark the buffer as freed. */
    buffer->handle = NULL;
    buffer->memory = NULL;

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_map(vg_lite_buffer_t* buffer, vg_lite_map_flag_t flag, vg_lite_int32_t fd)
{
    vg_lite_error_t  error;
    vglite_mem_t     mem;
    vg_lite_uint32_t map_flags = 0;

    DUMP_API_CALL(vg_lite_map, buffer, flag, fd);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_MAP_API);
    VG_LITE_TRACE_API("vg_lite_map %p\n", buffer);

    /* We either need a logical or physical address. */
    if (buffer->memory == NULL && buffer->address == 0) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if ((buffer->format >= VG_LITE_YUY2 && buffer->format <= VG_LITE_NV16) || buffer->format == VG_LITE_NV24
        || buffer->format == VG_LITE_UYVY) {
        if ((GET_BUFFER_HEIGHT(buffer) % 4) != 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
        buffer->yuv.swizzle = VG_LITE_SWIZZLE_UV;
    }
    if (query_is_planar_yuv_format(buffer->format)) {
        if (buffer->yuv.uv_memory == NULL && buffer->yuv.uv_planar == 0 && buffer->yuv.v_memory == NULL
            && buffer->yuv.v_planar == 0 && buffer->yuv.alpha_memory == NULL && buffer->yuv.alpha_planar == 0) {
            return VG_LITE_INVALID_ARGUMENT;
        }
        _map_yuv_planar(buffer, flag, fd);
    }
    else {
        /* Compute the stride. Align if necessary. */
        if (buffer->stride == 0) {
            buffer->stride = (vg_lite_int32_t)(GET_BUFFER_WIDTH(buffer) * query_format_bytes_per_pixel(buffer->format));
        }

        if (flag == VG_LITE_MAP_USER_MEMORY) {
            map_flags = VG_LITE_HAL_MAP_USER_MEMORY;
        }
        else if (flag == VG_LITE_MAP_DMABUF) {
            map_flags = VG_LITE_HAL_MAP_DMABUF;
        }
        else {
            return VG_LITE_INVALID_ARGUMENT;
        }

        /* Map the buffer. */
        VG_LITE_RETURN_ERROR(vglite_kernel_map(map_flags, buffer->memory, buffer->address,
                                               buffer->stride * GET_BUFFER_HEIGHT(buffer), fd, &mem));

        /* Save the buffer allocation. */
        buffer->handle  = mem.handle;
        buffer->address = mem.gpu_address;

        /* Map the alpha plane. */
        if ((query_format_plane_num(buffer->format) == 2 && ((vg_lite_uint32_t)buffer->format & 0x400U))
            || buffer->format == VG_LITE_AYUY2) {
            if (buffer->yuv.alpha_memory == NULL && buffer->yuv.alpha_planar == 0) {
                return VG_LITE_INVALID_ARGUMENT;
            }

            /* Compute the stride.*/
            if (buffer->yuv.alpha_stride == 0) {
                buffer->yuv.alpha_stride = buffer->stride / 2;
            }

            VG_LITE_RETURN_ERROR(vglite_kernel_map(map_flags, buffer->yuv.alpha_memory, buffer->yuv.alpha_planar,
                                                   buffer->yuv.alpha_stride * GET_BUFFER_HEIGHT(buffer), fd, &mem));

            /* Save the buffer allocation. */
            buffer->yuv.alpha_handle = mem.handle;
            buffer->yuv.alpha_planar = mem.gpu_address;
        }
    }

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_unmap(vg_lite_buffer_t* buffer)
{
    DUMP_API_CALL(vg_lite_unmap, buffer);
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_UNMAP_API);
    VG_LITE_TRACE_API("vg_lite_unmap %p\n", buffer);

    vg_lite_error_t error;

    /* Make sure we have a valid memory handle. */
    if (buffer->handle == NULL) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    /* Unmap the buffer. */
    VG_LITE_RETURN_ERROR(vglite_kernel_unmap(buffer->handle));

    /* Mark the buffer as freed. */
    buffer->handle = NULL;

    /* Unmap the UV(U) planar buffer. */
    if (buffer->yuv.uv_handle) {
        VG_LITE_RETURN_ERROR(vglite_kernel_unmap(buffer->yuv.uv_handle));
        buffer->yuv.uv_handle = NULL;
    }
    /* Unmap the V planar buffer. */
    if (buffer->yuv.v_handle) {
        VG_LITE_RETURN_ERROR(vglite_kernel_unmap(buffer->yuv.v_handle));
        buffer->yuv.v_handle = NULL;
    }

    /* Unmap the alpha planar buffer. */
    if (buffer->yuv.alpha_handle) {
        VG_LITE_RETURN_ERROR(vglite_kernel_unmap(buffer->yuv.alpha_handle));
        buffer->yuv.alpha_handle = NULL;
    }

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_flush_mapped_buffer(vg_lite_buffer_t* buffer)
{
    DUMP_API_CALL(vg_lite_flush_mapped_buffer, buffer);
    VG_LITE_TRACE_API("vg_lite_flush_mapped_buffer %p\n", buffer);

    vg_lite_error_t error;

    /* Make sure we have a valid memory handle. */
    if (buffer->handle == NULL) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    VG_LITE_RETURN_ERROR(vglite_kernel_cache(VG_LITE_CACHE_FLUSH, buffer->handle));

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_get_register(vg_lite_uint32_t address, vg_lite_uint32_t* result)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_REGISTER_API);
    VG_LITE_TRACE_API("vg_lite_get_register 0x%08X %p\n", address, result);

    vg_lite_error_t error;

    /* Get register info. */
    VG_LITE_RETURN_ERROR(vglite_kernel_check(address, result));

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_get_info(vg_lite_info_t* info)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_INFO_API);
    VG_LITE_TRACE_API("vg_lite_get_info %p\n", info);

    if (info != NULL) {
        info->api_version     = VGLITE_API_VERSION_3_0;
        info->header_version  = VGLITE_HEADER_VERSION;
        info->release_version = VGLITE_RELEASE_VERSION;
        info->reserved        = 0;
    }

    return VG_LITE_SUCCESS;
}

vg_lite_uint32_t vg_lite_get_product_info(vg_lite_char* name, vg_lite_uint32_t* chip_id, vg_lite_uint32_t* chip_rev)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_PRODUCT_INFO_API);
    VG_LITE_TRACE_API("vg_lite_get_product_info %p %p %p\n", name, chip_id, chip_rev);

    const vg_lite_char* product_name;
    vg_lite_uint32_t    name_len;
    vg_lite_uint32_t    rev = 0, id = 0;

    vg_lite_get_register(0x24, &rev);
    vg_lite_get_register(0x20, &id);

    if (id == 0x265 || id == 0x555)
        product_name = "GCNanoUltraV";
    else if (id == 0x255)
        product_name = "GCNanoLiteV";
    else if (id == 0x355)
        product_name = "GC355";
    else
        product_name = "Unknown";

    name_len = strlen(product_name) + 1;
    if (name != NULL) {
        memcpy(name, product_name, name_len);
    }

    if (chip_id != NULL) {
        *chip_id = id;
    }

    if (chip_rev != NULL) {
        *chip_rev = rev;
    }

    return name_len;
}

vg_lite_uint32_t vg_lite_query_feature(vg_lite_feature_t feature)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_QUERY_FEATURE_API);
    VG_LITE_TRACE_API("vg_lite_query_feature %d\n", feature);

    vg_lite_uint32_t result;

    if (feature < gcFEATURE_COUNT)
        result = s_ftable.ftable[feature];
    else
        result = 0;

    return result;
}

#if !VG_3D_ENABLE
vg_lite_error_t vg_lite_finish()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_FINISH_API);
    DUMP_API_CALL(vg_lite_finish);
    VG_LITE_TRACE_API("vg_lite_finish\n");

    vg_lite_error_t error;

#if gcFEATURE_VG_SIMPLE_BLT || gcFEATURE_VG_EXTERNAL_DMA_MESH
    if (((s_context.mesh_mode == VG_LITE_MESH_COPY_INTERNAL) || (s_context.mesh_mode == VG_LITE_MESH_COPY_EXTERNAL))
        && s_context.frame_flag != VG_LITE_FRAME_END_FLAG) {
        return VG_LITE_SUCCESS;
    }
#endif

#if gcFEATURE_VG_FLEXA
    if (s_context.sync_mode == VG_LITE_MESH_COPY_INTERNAL && s_context.frame_flag != VG_LITE_FRAME_END_FLAG) {
        return VG_LITE_SUCCESS;
    }
#endif

    /* Return if there is nothing to submit. */
    if (CMDBUF_OFFSET(s_context) == 0) {
        if (submit_flag)
            VG_LITE_RETURN_ERROR(stall(&s_context, 0, (vg_lite_uint32_t)~0));
        s_context.frame_flag = VG_LITE_END_FLAG;
        return VG_LITE_SUCCESS;
    }

#if gcFEATURE_VG_MESH_FOR_FRAME
    if (s_context.mesh_mode && s_context.mesh_dirty) {
        printf("Excluding frame bound settings, merge to next submission\n");
        s_context.frame_flag = VG_LITE_END_FLAG;
        return VG_LITE_SUCCESS;
    }
#else
    /* Flush is moved from each draw to here. */
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00, 0x00000001));
#endif

    VG_LITE_RETURN_ERROR(flush_target());

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    s_context.fb_finish_flag = 1;
#endif

    VG_LITE_RETURN_ERROR(submit(&s_context));

#if gcFEATURE_VG_POWER_MANAGEMENT
    s_context.context.end_of_frame = 1;
#endif

#if defined(_WINDLL)
    VG_LITE_RETURN_ERROR(stall(&s_context, 0, (vg_lite_uint32_t)~0));
#elif defined(__linux__)
    VG_LITE_RETURN_ERROR(stall(&s_context, 20000, (vg_lite_uint32_t)~0));
#else
    VG_LITE_RETURN_ERROR(stall(&s_context, 5000, (vg_lite_uint32_t)~0));
#endif

#if gcFEATURE_COMBO_VG_24BIT_PLANAR_BY_SW
    if ((s_context.rtbuffer->format >= VG_LITE_ABGR8565) && (s_context.rtbuffer->format <= VG_LITE_RGBA5658)) {
        if (s_context.rtbuffer->sw24bit_planar_buffer) {
            convert_24bit_to_24bitplanar_sw(s_context.rtbuffer, s_context.rtbuffer->sw24bit_planar_buffer);
        }
    }
#endif

#if gcFEATURE_VG_SINGLE_COMMAND_BUFFER
    CMDBUF_OFFSET(s_context) = 0;
#else
    CMDBUF_SWAP(s_context);
    /* Reset command buffer. */
    CMDBUF_OFFSET(s_context) = 0;
#endif

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_flush(vg_lite_void)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_FLUSH_API);
    DUMP_API_CALL(vg_lite_flush);
    VG_LITE_TRACE_API("vg_lite_flush\n");

#if !gcFEATURE_VG_SINGLE_COMMAND_BUFFER
    vg_lite_error_t error;

#if gcFEATURE_VG_SIMPLE_BLT || gcFEATURE_VG_EXTERNAL_DMA_MESH
    if (((s_context.mesh_mode == VG_LITE_MESH_COPY_INTERNAL) || (s_context.mesh_mode == VG_LITE_MESH_COPY_EXTERNAL))
        && s_context.frame_flag != VG_LITE_FRAME_END_FLAG) {
        return VG_LITE_SUCCESS;
    }
#endif
#if gcFEATURE_VG_FLEXA
    if (s_context.sync_mode == VG_LITE_MESH_COPY_INTERNAL && s_context.frame_flag != VG_LITE_FRAME_END_FLAG) {
        return VG_LITE_SUCCESS;
    }
#endif

    /* Return if there is nothing to submit. */
    if (CMDBUF_OFFSET(s_context) == 0) {
        s_context.frame_flag = VG_LITE_END_FLAG;
        return VG_LITE_SUCCESS;
    }

    /* Wait if GPU has not completed previous CMD buffer */
    if (submit_flag) {
        VG_LITE_RETURN_ERROR(stall(&s_context, 0, (vg_lite_uint32_t)~0));
    }

#if gcFEATURE_VG_MESH_FOR_FRAME
    if (s_context.mesh_mode && s_context.mesh_dirty) {
        printf("Excluding frame bound settings, merge to next submission\n");
        s_context.frame_flag = VG_LITE_END_FLAG;
        return VG_LITE_SUCCESS;
    }
#else
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00, 0x00000001));
#endif

    /* Submit the current command buffer. */
    VG_LITE_RETURN_ERROR(flush_target());
    VG_LITE_RETURN_ERROR(submit(&s_context));
#if gcFEATURE_VG_POWER_MANAGEMENT
    s_context.context.end_of_frame = 1;
#endif

    CMDBUF_SWAP(s_context);

    /* Reset command buffer. */
    CMDBUF_OFFSET(s_context) = 0;

    return VG_LITE_SUCCESS;

#else
    printf("vg_lite_flush is not support when enable single command buffer!\n");
    return VG_LITE_NOT_SUPPORT;
#endif
}
#else
vg_lite_error_t vg_lite_finish()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_FINISH_API);
    DUMP_API_CALL(vg_lite_finish);
    VG_LITE_TRACE_API("vg_lite_finish\n");

    vg_lite_error_t error;

#if gcFEATURE_VG_SIMPLE_BLT || gcFEATURE_VG_EXTERNAL_DMA_MESH
    /* In the copy modes only vg_lite_frame_delimiter() may submit. */
    if (((s_context.mesh_mode == VG_LITE_MESH_COPY_INTERNAL) || (s_context.mesh_mode == VG_LITE_MESH_COPY_EXTERNAL))
        && s_context.frame_flag != VG_LITE_FRAME_END_FLAG) {
        return VG_LITE_SUCCESS;
    }
#endif

    /* Stall and return if there is nothing to submit. */
    if (CMDBUF_OFFSET(s_context) - CMDBUF_STARTOFFSET(s_context) == 0) {
        VG_LITE_RETURN_ERROR(stall(&s_context, 0, (uint32_t)~0));
        return VG_LITE_SUCCESS;
    }

#if gcFEATURE_VG_MESH_FOR_FRAME
    if (s_context.mesh_mode && s_context.mesh_dirty) {
        printf("Excluding frame bound settings, merge to next submission\n");
        s_context.frame_flag = VG_LITE_END_FLAG;
        return VG_LITE_SUCCESS;
    }
#endif

    /* Flush is moved from each draw to here. */
    if (!s_context.mesh_mode) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00, 0x00000001));
    }

    VG_LITE_RETURN_ERROR(flush_target());

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE
    s_context.fb_finish_flag = 1;
#endif

    VG_LITE_RETURN_ERROR(submit(&s_context, VGL_TRUE));

#if gcFEATURE_VG_POWER_MANAGEMENT
    s_context.context.end_of_frame = 1;
#endif

#if defined(_WINDLL)
    VG_LITE_RETURN_ERROR(stall(&s_context, 0, (uint32_t)~0));
#elif defined(__linux__)
    VG_LITE_RETURN_ERROR(stall(&s_context, 20000, (uint32_t)~0));
#else
    VG_LITE_RETURN_ERROR(stall(&s_context, 5000, (uint32_t)~0));
#endif

#if (!gcFEATURE_VG_24BIT_PLANAR && gcFEATURE_VG_24BIT_PLANAR_SW)
    if (s_context.rtbuffer->sw24bit_planar_buffer) {
        convert_24bit_to_24bitplanar_sw(s_context.rtbuffer, s_context.rtbuffer->sw24bit_planar_buffer);
    }
#endif

#if gcFEATURE_VG_IM_FASTCLEAR
#if VG_TARGET_FC_DUMP
    fc_buf_dump(s_context.rtbuffer, &s_context.fcBuffer);
#endif
#endif

#if gcFEATURE_VG_SINGLE_COMMAND_BUFFER
    CMDBUF_OFFSET(s_context) = 0;
#endif

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_flush(void)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_FLUSH_API);
    DUMP_API_CALL(vg_lite_flush);
    VG_LITE_TRACE_API("vg_lite_flush\n");

#if !gcFEATURE_VG_SINGLE_COMMAND_BUFFER
    vg_lite_error_t error;

#if gcFEATURE_VG_SIMPLE_BLT || gcFEATURE_VG_EXTERNAL_DMA_MESH
    /* In the copy modes only vg_lite_frame_delimiter() may submit. */
    if (((s_context.mesh_mode == VG_LITE_MESH_COPY_INTERNAL) || (s_context.mesh_mode == VG_LITE_MESH_COPY_EXTERNAL))
        && s_context.frame_flag != VG_LITE_FRAME_END_FLAG) {
        return VG_LITE_SUCCESS;
    }
#endif

    /* Return if there is nothing to submit. */
    if (CMDBUF_OFFSET(s_context) - CMDBUF_STARTOFFSET(s_context) == 0)
        return VG_LITE_SUCCESS;

#if gcFEATURE_VG_MESH_FOR_FRAME
    if (s_context.mesh_mode && s_context.mesh_dirty) {
        printf("Excluding frame bound settings, merge to next submission\n");
        s_context.frame_flag = VG_LITE_END_FLAG;
        return VG_LITE_SUCCESS;
    }
#endif

    /* Submit the current command buffer. */
    if (!s_context.mesh_mode) {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00, 0x00000001));
    }
    VG_LITE_RETURN_ERROR(flush_target());
    VG_LITE_RETURN_ERROR(submit(&s_context, VGL_FALSE));
#if gcFEATURE_VG_POWER_MANAGEMENT
    s_context.context.end_of_frame = 1;
#endif

    return VG_LITE_SUCCESS;

#else
    printf("vg_lite_flush is not support when enable single command buffer!\n");
    return VG_LITE_NOT_SUPPORT;
#endif
}
#endif

vg_lite_error_t vg_lite_init_grad(vg_lite_linear_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_INIT_GRAD_API);
    DUMP_API_CALL(vg_lite_init_grad, grad);
    VG_LITE_TRACE_API("vg_lite_init_grad %p\n", grad);

    vg_lite_error_t error = VG_LITE_SUCCESS;

    if (grad->memory != grad) {
        memset(grad, 0, sizeof(*grad));
        grad->memory = grad;
        vg_lite_identity(&grad->matrix);
    }
    grad->count = 0;

    /* Set the member values according to driver defaults. */
    grad->image.width  = VLC_GRADIENT_BUFFER_WIDTH;
    grad->image.height = 1;
    grad->image.stride = 0;
    grad->image.format = VG_LITE_BGRA8888;

    /* Allocate the image for gradient. */
    VG_LITE_RETURN_ERROR(vg_lite_allocate(&grad->image));
    grad->image.tiled = VG_LITE_LINEAR;

    return error;
}

vg_lite_error_t vg_lite_set_linear_grad(vg_lite_ext_linear_gradient_t* grad, vg_lite_uint32_t count,
                                        vg_lite_color_ramp_t*               color_ramp,
                                        vg_lite_linear_gradient_parameter_t linear_gradient,
                                        vg_lite_gradient_spreadmode_t spread_mode, vg_lite_uint8_t pre_multiplied)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_LINEAR_GRAD_API);
    VG_LITE_TRACE_API("vg_lite_set_linear_grad %p %d %p (%f %f %f %f) %d %d\n", grad, count, color_ramp,
                      linear_gradient.X0, linear_gradient.X1, linear_gradient.Y0, linear_gradient.Y1, spread_mode,
                      pre_multiplied);

    static vg_lite_color_ramp_t default_ramp[] = {
        { 0.0f, 0.0f, 0.0f, 0.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f }
    };

    vg_lite_uint32_t      i, trg_count;
    vg_lite_float_t       prev_stop;
    vg_lite_color_ramp_t* src_ramp      = NULL;
    vg_lite_color_ramp_t* src_ramp_last = NULL;
    vg_lite_color_ramp_t* trg_ramp      = NULL;

    /* Reset the count. */
    trg_count = 0;

    if ((linear_gradient.X0 == linear_gradient.X1) && (linear_gradient.Y0 == linear_gradient.Y1))
        return VG_LITE_INVALID_ARGUMENT;
    if (grad->memory != grad) {
        memset(grad, 0, sizeof(*grad));
        grad->memory = grad;
    }
    vg_lite_identity(&grad->matrix);
    grad->linear_grad    = linear_gradient;
    grad->pre_multiplied = pre_multiplied;
    grad->spread_mode    = spread_mode;

    if (count > 0 && count <= VLC_MAX_COLOR_RAMP_STOPS && color_ramp != NULL) {
        if (count > grad->m_count) {
            if (grad->color_ramp != NULL) {
                vg_lite_os_free(grad->color_ramp);
                grad->color_ramp = NULL;
            }
            grad->color_ramp = vg_lite_os_malloc(sizeof(vg_lite_color_ramp_t) * count);
            if (grad->color_ramp == NULL) {
                return VG_LITE_OUT_OF_MEMORY;
            }
            if (grad->converted_ramp != NULL) {
                vg_lite_os_free(grad->converted_ramp);
                grad->converted_ramp = NULL;
            }
            grad->converted_ramp = vg_lite_os_malloc(sizeof(vg_lite_color_ramp_t) * (count + 2));
            if (grad->converted_ramp == NULL) {
                return VG_LITE_OUT_OF_MEMORY;
            }
            grad->m_count = count;
        }
        else {
            if (grad->color_ramp != NULL)
                memset(grad->color_ramp, 0, sizeof(vg_lite_color_ramp_t) * grad->m_count);
            if (grad->converted_ramp != NULL)
                memset(grad->converted_ramp, 0, sizeof(vg_lite_color_ramp_t) * (grad->m_count + 2));
        }
    }
    else if (!count || count > VLC_MAX_COLOR_RAMP_STOPS || color_ramp == NULL) {
        if (grad->converted_ramp != NULL) {
            vg_lite_os_free(grad->converted_ramp);
            grad->converted_ramp = NULL;
        }
        grad->converted_ramp = vg_lite_os_malloc(sizeof(vg_lite_color_ramp_t) * 2);
        if (grad->converted_ramp == NULL) {
            return VG_LITE_OUT_OF_MEMORY;
        }
        goto Empty_sequence_handler;
    }

    grad->ramp_length = count;

    if (grad->color_ramp != NULL) {
        for (i = 0; i < count; i++) grad->color_ramp[i] = color_ramp[i];

        /* Determine the last source ramp. */
        src_ramp_last = grad->color_ramp + grad->ramp_length;
    }

    /* Set the initial previous stop. */
    prev_stop = -1;

    /* Reset the count. */
    trg_count = 0;

    /* Walk through the source ramp. */
    for (src_ramp = grad->color_ramp, trg_ramp = grad->converted_ramp;
         src_ramp && trg_ramp && (src_ramp < src_ramp_last) && (trg_count < count + 2); src_ramp += 1) {
        /* Must be in increasing order. */
        if (src_ramp->stop < prev_stop) {
            /* Ignore the entire sequence. */
            trg_count = 0;
            break;
        }

        /* Update the previous stop value. */
        prev_stop = src_ramp->stop;

        /* Must be within [0..1] range. */
        if ((src_ramp->stop < 0.0f) || (src_ramp->stop > 1.0f)) {
            /* Ignore. */
            continue;
        }

        /* Clamp color. */
        ClampColor(COLOR_FROM_RAMP(src_ramp), COLOR_FROM_RAMP(trg_ramp), 0);

        /* First stop greater then zero? */
        if ((trg_count == 0) && (src_ramp->stop > 0.0f)) {
            /* Force the first stop to 0.0f. */
            trg_ramp->stop = 0.0f;

            /* Replicate the entry. */
            trg_ramp[1]      = *trg_ramp;
            trg_ramp[1].stop = src_ramp->stop;

            /* Advance. */
            trg_ramp += 2;
            trg_count += 2;
        }
        else {
            /* Set the stop value. */
            trg_ramp->stop = src_ramp->stop;

            /* Advance. */
            trg_ramp += 1;
            trg_count += 1;
        }
    }

    /* Empty sequence? */
    if (trg_count == 0 && grad->converted_ramp) {
        memcpy(grad->converted_ramp, default_ramp, sizeof(default_ramp));
        grad->converted_length = sizeof(default_ramp) / sizeof(vg_lite_color_ramp_t);
    }
    else {
        /* The last stop must be at 1.0. */
        if (trg_ramp && trg_ramp[-1].stop != 1.0f) {
            /* Replicate the last entry. */
            *trg_ramp = trg_ramp[-1];

            /* Force the last stop to 1.0f. */
            trg_ramp->stop = 1.0f;

            /* Update the final entry count. */
            trg_count += 1;
        }

        /* Set new length. */
        grad->converted_length = trg_count;
    }
    return VG_LITE_SUCCESS;

Empty_sequence_handler:
    memcpy(grad->converted_ramp, default_ramp, sizeof(default_ramp));
    grad->converted_length = sizeof(default_ramp) / sizeof(vg_lite_color_ramp_t);

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_update_linear_grad(vg_lite_ext_linear_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_UPDATE_LINEAR_GRAD_API);
    DUMP_API_CALL(vg_lite_update_linear_grad, grad);
    VG_LITE_TRACE_API("vg_lite_update_linear_grad %p\n", grad);

    vg_lite_uint32_t      ramp_length;
    vg_lite_color_ramp_t* color_ramp;
    vg_lite_uint32_t      stop;
    vg_lite_uint32_t      i, width;
    vg_lite_uint8_t*      bits;
    vg_lite_float_t       x0, y0, x1, y1, length, dx, dy;
    vg_lite_error_t       error = VG_LITE_SUCCESS;

    /* Get shortcuts to the color ramp. */
    ramp_length = grad->converted_length;
    color_ramp  = grad->converted_ramp;

    x0 = grad->matrix.m[0][0] * grad->linear_grad.X0 + grad->matrix.m[0][1] * grad->linear_grad.Y0
         + grad->matrix.m[0][2];
    y0 = grad->matrix.m[1][0] * grad->linear_grad.X0 + grad->matrix.m[1][1] * grad->linear_grad.Y0
         + grad->matrix.m[1][2];
    x1 = grad->matrix.m[0][0] * grad->linear_grad.X1 + grad->matrix.m[0][1] * grad->linear_grad.Y1
         + grad->matrix.m[0][2];
    y1 = grad->matrix.m[1][0] * grad->linear_grad.X1 + grad->matrix.m[1][1] * grad->linear_grad.Y1
         + grad->matrix.m[1][2];
    dx = x1 - x0;
    dy = y1 - y0;
    length =
        (vg_lite_float_t)sqrt((vg_lite_double_t)dx * (vg_lite_double_t)dx + (vg_lite_double_t)dy * (vg_lite_double_t)dy);
    width = ramp_length * 128;

    if (length <= 0)
        return VG_LITE_INVALID_ARGUMENT;
    /* Find the common denominator of the color ramp stops. */

    /* Compute transform matrix from ramp surface to grad.*/
    vg_lite_identity(&(grad->matrix));
    vg_lite_translate(x0, y0, &(grad->matrix));
    vg_lite_rotate(((dy >= 0) ? acosf(dx / length) : (2 * PI - acosf(dx / length))) * 180.f / PI, &(grad->matrix));
    vg_lite_scale(length / width, 1.f, &(grad->matrix));

    /* Set grad to ramp surface. */
    grad->linear_grad.X0 = 0.f;
    grad->linear_grad.Y0 = 0.f;
    grad->linear_grad.X1 = (vg_lite_float_t)width;
    grad->linear_grad.Y1 = 0.f;

    /* Allocate the image for gradient. */
    VG_LITE_RETURN_ERROR(image_buffer_update(&grad->image, width));

    memset(grad->image.memory, 0, grad->image.stride * grad->image.height);
    /* Set pointer to color array. */
    bits = (vg_lite_uint8_t*)grad->image.memory;

    width = (vg_lite_uint32_t)(grad->image.stride / query_format_bytes_per_pixel(VG_LITE_ABGR8888));

    /* Start filling the color array. */
    stop = 0;
    for (i = 0; i < width; ++i) {
        vg_lite_float_t gradient;
        vg_lite_float_t color[4];
        vg_lite_float_t color1[4];
        vg_lite_float_t color2[4];
        vg_lite_float_t weight;

        /* Compute gradient for current color array entry. */
        gradient = (vg_lite_float_t)i / (vg_lite_float_t)(width - 1);

        /* Find the entry in the color ramp that matches or exceeds this
        ** gradient. */
        while (gradient > color_ramp[stop].stop) {
            ++stop;
        }

        if (gradient == color_ramp[stop].stop) {
            /* Perfect match weight 1.0. */
            weight = 1.0f;

            /* Use color ramp color. */
            color1[3] = color_ramp[stop].alpha;
            color1[2] = color_ramp[stop].blue;
            color1[1] = color_ramp[stop].green;
            color1[0] = color_ramp[stop].red;

            color2[3] = color2[2] = color2[1] = color2[0] = 0.0f;
        }
        else {
            if (stop == 0) {
                vg_lite_free(&(grad->image));
                return VG_LITE_INVALID_ARGUMENT;
            }
            /* Compute weight. */
            weight = (color_ramp[stop].stop - gradient) / (color_ramp[stop].stop - color_ramp[stop - 1].stop);

            /* Grab color ramp color of previous stop. */
            color1[3] = color_ramp[stop - 1].alpha;
            color1[2] = color_ramp[stop - 1].blue;
            color1[1] = color_ramp[stop - 1].green;
            color1[0] = color_ramp[stop - 1].red;

            /* Grab color ramp color of current stop. */
            color2[3] = color_ramp[stop].alpha;
            color2[2] = color_ramp[stop].blue;
            color2[1] = color_ramp[stop].green;
            color2[0] = color_ramp[stop].red;
        }

        if (grad->pre_multiplied) {
            /* Pre-multiply the first color. */
            color1[2] *= color1[3];
            color1[1] *= color1[3];
            color1[0] *= color1[3];

            /* Pre-multiply the second color. */
            color2[2] *= color2[3];
            color2[1] *= color2[3];
            color2[0] *= color2[3];
        }

        /* Filter the colors per channel. */
        color[3] = LERP(color1[3], color2[3], weight);
        color[2] = LERP(color1[2], color2[2], weight);
        color[1] = LERP(color1[1], color2[1], weight);
        color[0] = LERP(color1[0], color2[0], weight);

        /* Pack the final color. */
        *bits++ = PackColorComponent(color[3]);
        *bits++ = PackColorComponent(color[2]);
        *bits++ = PackColorComponent(color[1]);
        *bits++ = PackColorComponent(color[0]);
    }

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_set_radial_grad(vg_lite_radial_gradient_t* grad, vg_lite_uint32_t count,
                                        vg_lite_color_ramp_t*               color_ramp,
                                        vg_lite_radial_gradient_parameter_t radial_grad,
                                        vg_lite_gradient_spreadmode_t spread_mode, vg_lite_uint8_t pre_multiplied)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_RADIAL_GRAD_API);
    VG_LITE_TRACE_API("vg_lite_set_radial_grad %p %d %p (%f %f %f %f %f) %d %d\n", grad, count, color_ramp,
                      radial_grad.cx, radial_grad.cy, radial_grad.fx, radial_grad.fy, radial_grad.r, spread_mode,
                      pre_multiplied);

    static vg_lite_color_ramp_t defaultRamp[] = {
        { 0.0f, 0.0f, 0.0f, 0.0f, 1.0f },
        { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f }
    };

    vg_lite_uint32_t      i, trgCount;
    vg_lite_float_t       prevStop;
    vg_lite_color_ramp_t* srcRamp     = NULL;
    vg_lite_color_ramp_t* srcRampLast = NULL;
    vg_lite_color_ramp_t* trgRamp     = NULL;

    /* Reset the count. */
    trgCount = 0;

    if (radial_grad.r <= 0)
        return VG_LITE_INVALID_ARGUMENT;
    if (grad->memory != grad) {
        memset(grad, 0, sizeof(*grad));
        grad->memory = grad;
        vg_lite_identity(&grad->matrix);
    }

    grad->radial_grad    = radial_grad;
    grad->pre_multiplied = pre_multiplied;
    grad->spread_mode    = spread_mode;

    if (count > 0 && count <= VLC_MAX_COLOR_RAMP_STOPS && color_ramp != NULL) {
        if (count > grad->m_count) {
            if (grad->color_ramp != NULL) {
                vg_lite_os_free(grad->color_ramp);
                grad->color_ramp = NULL;
            }
            grad->color_ramp = vg_lite_os_malloc(sizeof(vg_lite_color_ramp_t) * count);
            if (grad->color_ramp == NULL) {
                return VG_LITE_OUT_OF_MEMORY;
            }
            if (grad->converted_ramp != NULL) {
                vg_lite_os_free(grad->converted_ramp);
                grad->converted_ramp = NULL;
            }
            grad->converted_ramp = vg_lite_os_malloc(sizeof(vg_lite_color_ramp_t) * (count + 2));
            if (grad->converted_ramp == NULL) {
                return VG_LITE_OUT_OF_MEMORY;
            }
            grad->m_count = count;
        }
        else {
            if (grad->color_ramp != NULL)
                memset(grad->color_ramp, 0, sizeof(vg_lite_color_ramp_t) * grad->m_count);
            if (grad->converted_ramp != NULL)
                memset(grad->converted_ramp, 0, sizeof(vg_lite_color_ramp_t) * (grad->m_count + 2));
        }
    }
    else if (!count || count > VLC_MAX_COLOR_RAMP_STOPS || color_ramp == NULL) {
        if (grad->converted_ramp != NULL) {
            vg_lite_os_free(grad->converted_ramp);
            grad->converted_ramp = NULL;
        }
        grad->converted_ramp = vg_lite_os_malloc(sizeof(vg_lite_color_ramp_t) * 2);
        if (grad->converted_ramp == NULL) {
            return VG_LITE_OUT_OF_MEMORY;
        }
        goto Empty_sequence_handler;
    }

    grad->ramp_length = count;

    if (grad->color_ramp) {
        for (i = 0; i < count; i++) {
            grad->color_ramp[i] = color_ramp[i];
        }

        /* Determine the last source ramp. */
        srcRampLast = grad->color_ramp + grad->ramp_length;
    }

    /* Set the initial previous stop. */
    prevStop = -1;

    /* Reset the count. */
    trgCount = 0;

    /* Walk through the source ramp. */
    for (srcRamp = grad->color_ramp, trgRamp = grad->converted_ramp;
         srcRamp && trgRamp && (srcRamp < srcRampLast) && (trgCount < count + 2); srcRamp += 1) {
        /* Must be in increasing order. */
        if (srcRamp->stop < prevStop) {
            /* Ignore the entire sequence. */
            trgCount = 0;
            break;
        }

        /* Update the previous stop value. */
        prevStop = srcRamp->stop;

        /* Must be within [0..1] range. */
        if ((srcRamp->stop < 0.0f) || (srcRamp->stop > 1.0f)) {
            /* Ignore. */
            continue;
        }

        /* Clamp color. */
        ClampColor(COLOR_FROM_RAMP(srcRamp), COLOR_FROM_RAMP(trgRamp), 0);

        /* First stop greater then zero? */
        if ((trgCount == 0) && (srcRamp->stop > 0.0f)) {
            /* Force the first stop to 0.0f. */
            trgRamp->stop = 0.0f;

            /* Replicate the entry. */
            trgRamp[1]      = *trgRamp;
            trgRamp[1].stop = srcRamp->stop;

            /* Advance. */
            trgRamp += 2;
            trgCount += 2;
        }
        else {
            /* Set the stop value. */
            trgRamp->stop = srcRamp->stop;

            /* Advance. */
            trgRamp += 1;
            trgCount += 1;
        }
    }

    /* Empty sequence? */
    if (trgCount == 0 && grad->converted_ramp) {
        memcpy(grad->converted_ramp, defaultRamp, sizeof(defaultRamp));
        grad->converted_length = sizeof(defaultRamp) / sizeof(vg_lite_color_ramp_t);
    }
    else {
        /* The last stop must be at 1.0. */
        if (trgRamp && trgRamp[-1].stop != 1.0f) {
            /* Replicate the last entry. */
            *trgRamp = trgRamp[-1];

            /* Force the last stop to 1.0f. */
            trgRamp->stop = 1.0f;

            /* Update the final entry count. */
            trgCount += 1;
        }

        /* Set new length. */
        grad->converted_length = trgCount;
    }
    return VG_LITE_SUCCESS;

Empty_sequence_handler:
    memcpy(grad->converted_ramp, defaultRamp, sizeof(defaultRamp));
    grad->converted_length = sizeof(defaultRamp) / sizeof(vg_lite_color_ramp_t);

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_update_radial_grad(vg_lite_radial_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_UPDATE_RADIAL_GRAD_API);
    DUMP_API_CALL(vg_lite_update_radial_grad, grad);
    VG_LITE_TRACE_API("vg_lite_update_radial_grad %p\n", grad);

    vg_lite_uint32_t      ramp_length;
    vg_lite_color_ramp_t* colorRamp;
    vg_lite_uint32_t      common, stop;
    vg_lite_uint32_t      i, width;
    vg_lite_uint8_t*      bits;
    vg_lite_error_t       error = VG_LITE_SUCCESS;

    /* Get shortcuts to the color ramp. */
    ramp_length = grad->converted_length;
    colorRamp   = grad->converted_ramp;

    if (grad->radial_grad.r <= 0)
        return VG_LITE_INVALID_ARGUMENT;

    if (grad->radial_grad.r < 1) {
        common = 1;
        for (i = 0; i < ramp_length; ++i) {
            if (colorRamp[i].stop != 0.0f) {
                vg_lite_float_t mul2 = common * colorRamp[i].stop;
                vg_lite_float_t frac = mul2 - (vg_lite_float_t)floor(mul2);
                if (frac > 0.00013f) /* Suppose error for zero is 0.00013 */
                {
                    common = MAX(common, (vg_lite_uint32_t)(1.0f / frac + 0.5f));
                }
            }
        }

        /* Compute the width of the required color array. */
        width = common + 1;
        width = (width + 15) & (~0xf);
    }
    else {
        width = ramp_length * 128;
    }

    /* Allocate the image for gradient. */
    VG_LITE_RETURN_ERROR(image_buffer_update(&grad->image, width));

    width = (vg_lite_uint32_t)(grad->image.stride / query_format_bytes_per_pixel(VG_LITE_ABGR8888));

    memset(grad->image.memory, 0, grad->image.stride * grad->image.height);
    /* Set pointer to color array. */
    bits = (vg_lite_uint8_t*)grad->image.memory;

    /* Start filling the color array. */
    stop = 0;
    for (i = 0; i < width; ++i) {
        vg_lite_float_t gradient;
        vg_lite_float_t color[4];
        vg_lite_float_t color1[4];
        vg_lite_float_t color2[4];
        vg_lite_float_t weight;

        /* Compute gradient for current color array entry. */
        gradient = (vg_lite_float_t)i / (vg_lite_float_t)(width - 1);

        /* Find the entry in the color ramp that matches or exceeds this
        ** gradient. */
        while (gradient > colorRamp[stop].stop) {
            ++stop;
        }

        if (gradient == colorRamp[stop].stop) {
            /* Perfect match weight 1.0. */
            weight = 1.0f;

            /* Use color ramp color. */
            color1[3] = colorRamp[stop].alpha;
            color1[2] = colorRamp[stop].blue;
            color1[1] = colorRamp[stop].green;
            color1[0] = colorRamp[stop].red;

            color2[3] = color2[2] = color2[1] = color2[0] = 0.0f;
        }
        else {
            /* Make sure stop stays within range */
            if (stop < 1 || stop >= ramp_length) {
                vg_lite_free(&(grad->image));
                return VG_LITE_INVALID_ARGUMENT;
            }

            /* Compute weight. */
            weight = (colorRamp[stop].stop - gradient) / (colorRamp[stop].stop - colorRamp[stop - 1].stop);

            /* Grab color ramp color of previous stop. */
            color1[3] = colorRamp[stop - 1].alpha;
            color1[2] = colorRamp[stop - 1].blue;
            color1[1] = colorRamp[stop - 1].green;
            color1[0] = colorRamp[stop - 1].red;

            /* Grab color ramp color of current stop. */
            color2[3] = colorRamp[stop].alpha;
            color2[2] = colorRamp[stop].blue;
            color2[1] = colorRamp[stop].green;
            color2[0] = colorRamp[stop].red;
        }

        if (grad->pre_multiplied) {
            /* Pre-multiply the first color. */
            color1[2] *= color1[3];
            color1[1] *= color1[3];
            color1[0] *= color1[3];

            /* Pre-multiply the second color. */
            color2[2] *= color2[3];
            color2[1] *= color2[3];
            color2[0] *= color2[3];
        }

        /* Filter the colors per channel. */
        color[3] = LERP(color1[3], color2[3], weight);
        color[2] = LERP(color1[2], color2[2], weight);
        color[1] = LERP(color1[1], color2[1], weight);
        color[0] = LERP(color1[0], color2[0], weight);

        /* Pack the final color. */
        *bits++ = PackColorComponent(color[3]);
        *bits++ = PackColorComponent(color[2]);
        *bits++ = PackColorComponent(color[1]);
        *bits++ = PackColorComponent(color[0]);
    }

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_set_grad(vg_lite_linear_gradient_t* grad, vg_lite_uint32_t count, vg_lite_uint32_t* colors,
                                 vg_lite_uint32_t* stops)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_GRAD_API);
    VG_LITE_TRACE_API("vg_lite_set_grad %p %d %p %p\n", grad, count, colors, stops);

    vg_lite_uint32_t i;

    grad->count = 0; /* Opaque B&W gradient */
    if (count > 0 && count <= VLC_MAX_GRADIENT_STOPS && colors != NULL && stops != NULL) {
        if (count > grad->m_count) {
            if (grad->colors != NULL) {
                vg_lite_os_free(grad->colors);
                grad->colors = NULL;
            }
            grad->colors = vg_lite_os_malloc(sizeof(vg_lite_uint32_t) * count);
            if (grad->colors == NULL) {
                return VG_LITE_OUT_OF_MEMORY;
            }
            if (grad->stops != NULL) {
                vg_lite_os_free(grad->stops);
                grad->stops = NULL;
            }
            grad->stops = vg_lite_os_malloc(sizeof(vg_lite_uint32_t) * count);
            if (grad->stops == NULL) {
                return VG_LITE_OUT_OF_MEMORY;
            }
            memset(grad->stops, 0, sizeof(vg_lite_uint32_t) * count);
            grad->m_count = count;
        }
        else {
            if (grad->colors != NULL)
                memset(grad->colors, 0, sizeof(vg_lite_uint32_t) * grad->m_count);

            if (grad->stops != NULL)
                memset(grad->stops, 0, sizeof(vg_lite_uint32_t) * grad->m_count);
        }
    }
    else if (!count || count > VLC_MAX_GRADIENT_STOPS || colors == NULL || stops == NULL) {
        grad->colors = NULL;
        grad->colors = vg_lite_os_malloc(sizeof(vg_lite_uint32_t) * 2);
        if (grad->colors == NULL) {
            return VG_LITE_OUT_OF_MEMORY;
        }
        grad->stops = NULL;
        grad->stops = vg_lite_os_malloc(sizeof(vg_lite_uint32_t) * 2);
        if (grad->stops == NULL) {
            return VG_LITE_OUT_OF_MEMORY;
        }
        return VG_LITE_SUCCESS;
    }

    /* Check stops validity */
    for (i = 0; i < count; i++)
        if (grad->colors && grad->stops && stops[i] < VLC_GRADIENT_BUFFER_WIDTH) {
            if (!grad->count || stops[i] > grad->stops[grad->count - 1]) {
                grad->stops[grad->count]  = stops[i];
                grad->colors[grad->count] = colors[i];
                grad->count++;
            }
            else if (stops[i] == grad->stops[grad->count - 1]) {
                /* Equal stops : use the color corresponding to the last stop
                in the sequence */
                grad->colors[grad->count - 1] = colors[i];
            }
        }

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_update_grad(vg_lite_linear_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_UPDATE_GRAD_API);
    DUMP_API_CALL(vg_lite_update_grad, grad);
    VG_LITE_TRACE_API("vg_lite_update_grad %p\n", grad);

    vg_lite_error_t   error = VG_LITE_SUCCESS;
    vg_lite_int32_t   r0, g0, b0, a0;
    vg_lite_int32_t   r1, g1, b1, a1;
    vg_lite_int32_t   lr, lg, lb, la;
    vg_lite_uint32_t  i;
    vg_lite_int32_t   j;
    vg_lite_int32_t   ds, dr, dg, db, da;
    vg_lite_uint32_t* buffer = (vg_lite_uint32_t*)grad->image.memory;

    if (grad->count == 0) {
        /* If no valid stops have been specified (e.g., due to an empty input
         * array, out-of-range, or out-of-order stops), a stop at 0 with color
         * 0xFF000000 (opaque black) and a stop at 255 with color 0xFFFFFFFF
         * (opaque white) are implicitly defined. */
        grad->stops[0]  = 0;
        grad->colors[0] = 0xFF000000; /* Opaque black */
        grad->stops[1]  = 255;
        grad->colors[1] = 0xFFFFFFFF; /* Opaque white */
        grad->count     = 2;
    }
    else if (grad->stops[0] != 0) {
        /* If at least one valid stop has been specified, but none has been
         * defined with an offset of 0, an implicit stop is added with an
         * offset of 0 and the same color as the first user-defined stop. */
        for (i = 0; i < grad->stops[0]; i++) {
            buffer[i] = grad->colors[0];
        }
    }
    a0 = A(grad->colors[0]);
    r0 = R(grad->colors[0]);
    g0 = G(grad->colors[0]);
    b0 = B(grad->colors[0]);

    /* Calculate the colors for each pixel of the image. */
    for (i = 0; i < grad->count - 1; i++) {
        buffer[grad->stops[i]] = grad->colors[i];
        ds                     = grad->stops[i + 1] - grad->stops[i];
        a1                     = A(grad->colors[i + 1]);
        r1                     = R(grad->colors[i + 1]);
        g1                     = G(grad->colors[i + 1]);
        b1                     = B(grad->colors[i + 1]);

        da = a1 - a0;
        dr = r1 - r0;
        dg = g1 - g0;
        db = b1 - b0;

        for (j = 1; j < ds; j++) {
            la = a0 + da * j / ds;
            lr = r0 + dr * j / ds;
            lg = g0 + dg * j / ds;
            lb = b0 + db * j / ds;

            buffer[grad->stops[i] + j] = ARGB(la, lr, lg, lb);
        }

        a0 = a1;
        r0 = r1;
        g0 = g1;
        b0 = b1;
    }

    /* If at least one valid stop has been specified, but none has been defined
     * with an offset of 255, an implicit stop is added with an offset of 255
     * and the same color as the last user-defined stop. */
    for (i = grad->stops[grad->count - 1]; i < VLC_GRADIENT_BUFFER_WIDTH; i++)
        buffer[i] = grad->colors[grad->count - 1];

    return error;
}

vg_lite_error_t vg_lite_clear_linear_grad(vg_lite_ext_linear_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_CLEAR_LINEAR_GRAD_API);
    DUMP_API_CALL(vg_lite_clear_linear_grad, grad);
    VG_LITE_TRACE_API("vg_lite_clear_linear_grad %p\n", grad);

    vg_lite_error_t error = VG_LITE_SUCCESS;

    grad->count   = 0;
    grad->m_count = 0;
    grad->memory  = NULL;
    /* Release the image resource. */
    if (grad->image.handle != NULL) {
        error = vg_lite_free(&grad->image);
    }
    if (grad->color_ramp != NULL) {
        vg_lite_os_free(grad->color_ramp);
        grad->color_ramp = NULL;
    }
    if (grad->converted_ramp != NULL) {
        vg_lite_os_free(grad->converted_ramp);
        grad->converted_ramp = NULL;
    }

    return error;
}

vg_lite_error_t vg_lite_clear_grad(vg_lite_linear_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_CLEAR_GRAD_API);
    DUMP_API_CALL(vg_lite_clear_grad, grad);
    VG_LITE_TRACE_API("vg_lite_clear_grad %p\n", grad);

    vg_lite_error_t error = VG_LITE_SUCCESS;

    grad->count   = 0;
    grad->m_count = 0;
    grad->memory  = NULL;
    /* Release the image resource. */
    if (grad->image.handle != NULL) {
        error = vg_lite_free(&grad->image);
    }

    if (grad->colors != NULL) {
        vg_lite_os_free(grad->colors);
        grad->colors = NULL;
    }
    if (grad->stops != NULL) {
        vg_lite_os_free(grad->stops);
        grad->stops = NULL;
    }
    return error;
}

vg_lite_error_t vg_lite_clear_radial_grad(vg_lite_radial_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_CLEAR_RADIAL_GRAD_API);
    DUMP_API_CALL(vg_lite_clear_radial_grad, grad);
    VG_LITE_TRACE_API("vg_lite_clear_radial_grad %p\n", grad);

    vg_lite_error_t error = VG_LITE_SUCCESS;

    grad->count   = 0;
    grad->m_count = 0;
    grad->memory  = NULL;
    /* Release the image resource. */
    if (grad->image.handle != NULL) {
        error = vg_lite_free(&grad->image);
    }
    if (grad->color_ramp != NULL) {
        vg_lite_os_free(grad->color_ramp);
        grad->color_ramp = NULL;
    }
    if (grad->converted_ramp != NULL) {
        vg_lite_os_free(grad->converted_ramp);
        grad->converted_ramp = NULL;
    }

    return error;
}

vg_lite_matrix_t* vg_lite_get_linear_grad_matrix(vg_lite_ext_linear_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_LINEAR_GRAD_MATRIX_API);
    VG_LITE_TRACE_API("vg_lite_get_linear_grad_matrix %p\n", grad);

    return &grad->matrix;
}

vg_lite_matrix_t* vg_lite_get_grad_matrix(vg_lite_linear_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_GRAD_MATRIX_API);
    VG_LITE_TRACE_API("vg_lite_get_grad_matrix %p\n", grad);

    return &grad->matrix;
}

vg_lite_matrix_t* vg_lite_get_radial_grad_matrix(vg_lite_radial_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_RADIAL_GRAD_MATRIX_API);
    VG_LITE_TRACE_API("vg_lite_get_radial_grad_matrix %p\n", grad);

    return &grad->matrix;
}

/*----------------------------------------------------------------------------
 * Conic gradient (CPU-bake NxN angle texture + draw_pattern)
 *--------------------------------------------------------------------------*/
#if gcFEATURE_VG_CONIC_GRADIENT
static vg_lite_uint32_t pack_abgr8888(vg_lite_float_t r, vg_lite_float_t g, vg_lite_float_t b, vg_lite_float_t a)
{
    vg_lite_uint32_t color = 0;

    color |= (vg_lite_uint32_t)PackColorComponent(a);
    color |= (vg_lite_uint32_t)PackColorComponent(b) << 8;
    color |= (vg_lite_uint32_t)PackColorComponent(g) << 16;
    color |= (vg_lite_uint32_t)PackColorComponent(r) << 24;
    return color;
}

/* Fold t into [0, 1] per spread_mode. Stop-range PAD ends are applied later
 * in get_conic_ramp_color. */
static vg_lite_float_t map_conic_spread_t(vg_lite_conic_gradient_t* grad, vg_lite_float_t t)
{
    vg_lite_gradient_spreadmode_t mode = grad->spread_mode;
    vg_lite_float_t               v;

    if (mode == VG_LITE_GRADIENT_SPREAD_REPEAT) {
        t = t - floorf(t);
    }
    else if (mode == VG_LITE_GRADIENT_SPREAD_REFLECT) {
        v = fmodf(t, 2.0f);
        if (v < 0.0f)
            v += 2.0f;
        t = (v > 1.0f) ? (2.0f - v) : v;
    }
    else {
        if (t < 0.0f)
            t = 0.0f;
        if (t > 1.0f)
            t = 1.0f;
    }
    return t;
}

/* Pre-multiply RGB by alpha in place; applied on every get_conic_ramp_color exit. */
static void apply_conic_premul(vg_lite_uint8_t pre_multiplied, vg_lite_float_t c[4])
{
    if (pre_multiplied) {
        c[0] *= c[3];
        c[1] *= c[3];
        c[2] *= c[3];
    }
}

static void get_conic_ramp_color(vg_lite_conic_gradient_t* grad, vg_lite_float_t t, vg_lite_float_t color[4])
{
    vg_lite_uint32_t stop = 0;
    vg_lite_float_t  weight;
    vg_lite_float_t  c1[4];
    vg_lite_float_t  c2[4];

    t = map_conic_spread_t(grad, t);

    while ((stop + 1) < grad->ramp_count && t > grad->color_ramp[stop + 1].stop) {
        stop++;
    }

    /* Stop-range ends are always PAD (regardless of spread_mode). */
    if (t <= grad->color_ramp[0].stop) {
        color[0] = grad->color_ramp[0].red;
        color[1] = grad->color_ramp[0].green;
        color[2] = grad->color_ramp[0].blue;
        color[3] = grad->color_ramp[0].alpha;
        apply_conic_premul(grad->pre_multiplied, color);
        return;
    }

    if (t >= grad->color_ramp[grad->ramp_count - 1].stop) {
        color[0] = grad->color_ramp[grad->ramp_count - 1].red;
        color[1] = grad->color_ramp[grad->ramp_count - 1].green;
        color[2] = grad->color_ramp[grad->ramp_count - 1].blue;
        color[3] = grad->color_ramp[grad->ramp_count - 1].alpha;
        apply_conic_premul(grad->pre_multiplied, color);
        return;
    }

    /* After PAD-ends have fired, the first while landed on the correct segment:
     * stop[stop].stop < t <= stop[stop+1].stop, with stop+1 < ramp_count. */

    if (t == grad->color_ramp[stop + 1].stop) {
        weight = 1.0f;
        c1[0]  = grad->color_ramp[stop + 1].red;
        c1[1]  = grad->color_ramp[stop + 1].green;
        c1[2]  = grad->color_ramp[stop + 1].blue;
        c1[3]  = grad->color_ramp[stop + 1].alpha;
        c2[0] = c2[1] = c2[2] = c2[3] = 0.0f;
    }
    else {
        vg_lite_float_t seg_span = grad->color_ramp[stop + 1].stop - grad->color_ramp[stop].stop;
        if (seg_span == 0.0f) {
            /* Hard edge: two adjacent stops at the same offset; use the right-hand color. */
            color[0] = grad->color_ramp[stop + 1].red;
            color[1] = grad->color_ramp[stop + 1].green;
            color[2] = grad->color_ramp[stop + 1].blue;
            color[3] = grad->color_ramp[stop + 1].alpha;
            apply_conic_premul(grad->pre_multiplied, color);
            return;
        }
        weight = (grad->color_ramp[stop + 1].stop - t) / seg_span;
        c1[0]  = grad->color_ramp[stop].red;
        c1[1]  = grad->color_ramp[stop].green;
        c1[2]  = grad->color_ramp[stop].blue;
        c1[3]  = grad->color_ramp[stop].alpha;
        c2[0]  = grad->color_ramp[stop + 1].red;
        c2[1]  = grad->color_ramp[stop + 1].green;
        c2[2]  = grad->color_ramp[stop + 1].blue;
        c2[3]  = grad->color_ramp[stop + 1].alpha;
    }

    apply_conic_premul(grad->pre_multiplied, c1);
    apply_conic_premul(grad->pre_multiplied, c2);

    color[0] = LERP(c1[0], c2[0], weight);
    color[1] = LERP(c1[1], c2[1], weight);
    color[2] = LERP(c1[2], c2[2], weight);
    color[3] = LERP(c1[3], c2[3], weight);
}

static vg_lite_uint32_t get_conic_tex_size(const vg_lite_conic_gradient_t* grad)
{
#if CONIC_ATAN_RUNTIME_CONFIG
    return (grad->rt_config_set && grad->rt_tex_size > 0) ? grad->rt_tex_size : (vg_lite_uint32_t)CONIC_ATAN_TEX_SIZE;
#else
    (void)grad;
    return (vg_lite_uint32_t)CONIC_ATAN_TEX_SIZE;
#endif
}

static vg_lite_uint8_t get_conic_quarter_lut(const vg_lite_conic_gradient_t* grad)
{
#if CONIC_ATAN_RUNTIME_CONFIG
    return grad->rt_config_set ? grad->rt_quarter_lut : (vg_lite_uint8_t)CONIC_ATAN_QUARTER_LUT;
#else
    (void)grad;
    return (vg_lite_uint8_t)CONIC_ATAN_QUARTER_LUT;
#endif
}

static vg_lite_uint32_t average_conic_abgr8888(vg_lite_uint32_t c0, vg_lite_uint32_t c1, vg_lite_uint32_t c2,
                                               vg_lite_uint32_t c3)
{
    vg_lite_uint32_t a = ((c0 & 0xFF) + (c1 & 0xFF) + (c2 & 0xFF) + (c3 & 0xFF)) / 4;
    vg_lite_uint32_t b = (((c0 >> 8) & 0xFF) + ((c1 >> 8) & 0xFF) + ((c2 >> 8) & 0xFF) + ((c3 >> 8) & 0xFF)) / 4;
    vg_lite_uint32_t g = (((c0 >> 16) & 0xFF) + ((c1 >> 16) & 0xFF) + ((c2 >> 16) & 0xFF) + ((c3 >> 16) & 0xFF)) / 4;
    vg_lite_uint32_t r = (((c0 >> 24) & 0xFF) + ((c1 >> 24) & 0xFF) + ((c2 >> 24) & 0xFF) + ((c3 >> 24) & 0xFF)) / 4;

    return (r << 24) | (g << 16) | (b << 8) | a;
}

static void pick_conic_luts(const vg_lite_conic_gradient_t* grad, conic_lut_view_t* v)
{
    v->tsz        = get_conic_tex_size(grad);
    v->idx_flat   = NULL;
    v->ref_flat   = NULL;
    v->qmap       = NULL;
    v->ref_stride = 0;
#if CONIC_ATAN_RUNTIME_CONFIG
    v->quarter = get_conic_quarter_lut(grad);
    if (!v->quarter) {
        switch (v->tsz) {
        case 64:
            v->idx_flat = (const vg_lite_uint8_t*)conic_atan_idx_64;
            break;
        case 128:
            v->idx_flat = (const vg_lite_uint8_t*)conic_atan_idx_128;
            break;
        default:
            v->idx_flat = (const vg_lite_uint8_t*)conic_atan_idx_256;
            break;
        }
    }
    else {
        switch (v->tsz) {
        case 64:
            v->ref_flat   = (const vg_lite_uint8_t*)conic_atan_ref_64;
            v->qmap       = conic_atan_qmap_64;
            v->ref_stride = 33;
            break;
        case 128:
            v->ref_flat   = (const vg_lite_uint8_t*)conic_atan_ref_128;
            v->qmap       = conic_atan_qmap_128;
            v->ref_stride = 65;
            break;
        default:
            v->ref_flat   = (const vg_lite_uint8_t*)conic_atan_ref_256;
            v->qmap       = conic_atan_qmap_256;
            v->ref_stride = 129;
            break;
        }
    }
#elif CONIC_ATAN_QUARTER_LUT
    v->quarter    = 1;
    v->ref_flat   = (const vg_lite_uint8_t*)CONIC_ATAN_REF_TABLE;
    v->qmap       = CONIC_ATAN_QMAP_TABLE;
    v->ref_stride = (vg_lite_uint32_t)CONIC_ATAN_TEX_SIZE / 2 + 1;
#else
    v->quarter  = 0;
    v->idx_flat = (const vg_lite_uint8_t*)CONIC_ATAN_IDX_TABLE;
#endif
}

/* Table pointers are pre-selected in the view, so no per-pixel switch on tsz. */
static vg_lite_uint8_t lookup_conic_bucket(vg_lite_uint32_t x, vg_lite_uint32_t y, const conic_lut_view_t* v)
{
#if CONIC_ATAN_RUNTIME_CONFIG || CONIC_ATAN_QUARTER_LUT
    vg_lite_int32_t  center;
    vg_lite_int32_t  dx, dy, adx, ady;
    vg_lite_uint32_t qi;
    vg_lite_uint8_t  ref;

    if (!v->quarter) {
        return v->idx_flat[x * v->tsz + y];
    }

    center = (vg_lite_int32_t)(v->tsz / 2);
    dx     = (vg_lite_int32_t)x - center;
    dy     = (vg_lite_int32_t)y - center;
    if (dx == 0 && dy == 0)
        return 0;

    adx = dx < 0 ? -dx : dx;
    ady = dy < 0 ? -dy : dy;

    /* Axis fast paths: bucket 0 at 3 o'clock, CW; 9-axis is 127 for wrap-seam symmetry. */
    if (adx == 0)
        return dy > 0 ? (vg_lite_uint8_t)64 : (vg_lite_uint8_t)192;
    if (ady == 0)
        return dx > 0 ? (vg_lite_uint8_t)0 : (vg_lite_uint8_t)127;

    /* Ref[adx][ady]: angle from vertical axis in transposed frame. */
    ref = v->ref_flat[adx * v->ref_stride + ady];

    /* qi maps transposed-frame quadrant back to LUT quadrant (Q2<->Q3 swapped). */
    if (dx > 0 && dy > 0)
        qi = 0;
    else if (dx > 0 && dy < 0)
        qi = 2;
    else if (dx < 0 && dy > 0)
        qi = 1;
    else
        qi = 3;

    return v->qmap[qi][ref];
#else
    return v->idx_flat[x * v->tsz + y];
#endif
}

static vg_lite_uint32_t get_conic_center_color(vg_lite_uint32_t* angle_colors, const conic_lut_view_t* v)
{
    vg_lite_uint32_t c = v->tsz / 2;
    return average_conic_abgr8888(angle_colors[lookup_conic_bucket(c - 1, c, v)],
                                  angle_colors[lookup_conic_bucket(c + 1, c, v)],
                                  angle_colors[lookup_conic_bucket(c, c - 1, v)],
                                  angle_colors[lookup_conic_bucket(c, c + 1, v)]);
}

static vg_lite_error_t build_conic_angle_colors(vg_lite_conic_gradient_t* grad, vg_lite_uint32_t* angle_colors)
{
    vg_lite_uint32_t i;
    /* Bucket i maps to relative angle phi_i; t = phi_i / sweep_span. */
    vg_lite_float_t scale = 360.0f / ((vg_lite_float_t)CONIC_ATAN_BUCKETS * grad->sweep_span);

    for (i = 0; i < CONIC_ATAN_BUCKETS; i++) {
        vg_lite_float_t t = (vg_lite_float_t)i * scale;
        vg_lite_float_t color[4];

        get_conic_ramp_color(grad, t, color);
        angle_colors[i] = pack_abgr8888(color[0], color[1], color[2], color[3]);
    }
    return VG_LITE_SUCCESS;
}

static void update_conic_matrix(vg_lite_conic_gradient_t* grad)
{
    vg_lite_float_t center = (vg_lite_float_t)(get_conic_tex_size(grad) / 2);
    vg_lite_float_t scale  = grad->conic_grad.radius / center;

    vg_lite_identity(&grad->geom_matrix);
    vg_lite_translate(grad->conic_grad.cx, grad->conic_grad.cy, &grad->geom_matrix);
    vg_lite_rotate(grad->conic_grad.start_angle, &grad->geom_matrix);
    vg_lite_scale(scale, scale, &grad->geom_matrix);
    vg_lite_translate(-center, -center, &grad->geom_matrix);
}

static vg_lite_error_t fill_conic_texture(vg_lite_conic_gradient_t* grad, vg_lite_uint32_t* angle_colors)
{
    conic_lut_view_t  v;
    vg_lite_uint32_t  x;
    vg_lite_uint32_t  y;
    vg_lite_uint32_t  tex_center;
    vg_lite_uint32_t  center_color;
    vg_lite_uint32_t* row;
    vg_lite_uint8_t   idx;
    vg_lite_uint32_t  color;

    pick_conic_luts(grad, &v);
    tex_center   = v.tsz / 2;
    center_color = get_conic_center_color(angle_colors, &v);

    for (y = 0; y < v.tsz; y++) {
        row = (vg_lite_uint32_t*)((vg_lite_uint8_t*)grad->image.memory + y * grad->image.stride);

        for (x = 0; x < v.tsz; x++) {
            idx   = lookup_conic_bucket(x, y, &v);
            color = angle_colors[idx];
            if (x == tex_center && y == tex_center) {
                color = center_color;
            }
            row[x] = color;
        }
    }
    return VG_LITE_SUCCESS;
}

static void compute_conic_sweep(vg_lite_conic_gradient_t* grad)
{
    vg_lite_float_t start = fmodf(grad->conic_grad.start_angle, 360.0f);
    vg_lite_float_t end   = fmodf(grad->conic_grad.end_angle, 360.0f);
    if (start < 0.0f)
        start += 360.0f;
    if (end < 0.0f)
        end += 360.0f;
    if (end <= start)
        end += 360.0f;
    grad->sweep_start = start;
    grad->sweep_span  = end - start;
}

vg_lite_error_t vg_lite_set_conic_grad(vg_lite_conic_gradient_t* grad, vg_lite_uint32_t count,
                                       vg_lite_color_ramp_t* color_ramp, vg_lite_conic_gradient_parameter_t conic_param,
                                       vg_lite_gradient_spreadmode_t spread_mode, vg_lite_uint8_t pre_multiplied)
{
    vg_lite_uint32_t i;

    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_CONIC_GRAD_API);
    VG_LITE_TRACE_API("vg_lite_set_conic_grad %p count=%d spread=%d\n", grad, count, spread_mode);

    if (grad == NULL || color_ramp == NULL || count < 2 || count > 16) {
        return VG_LITE_INVALID_ARGUMENT;
    }
    if (conic_param.radius <= 0.0f) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    /* Validate stop monotonicity: stops must be non-decreasing. */
    for (i = 0; i + 1 < count; i++) {
        if (color_ramp[i + 1].stop < color_ramp[i].stop) {
            return VG_LITE_INVALID_ARGUMENT;
        }
    }
    /* Reject zero-span: first == last stop maps every angle to the same color. */
    if (color_ramp[count - 1].stop <= color_ramp[0].stop) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    memset(grad, 0, sizeof(*grad));
    grad->ramp_count     = count;
    grad->conic_grad     = conic_param;
    grad->spread_mode    = spread_mode;
    grad->pre_multiplied = pre_multiplied;
    vg_lite_identity(&grad->matrix);
    vg_lite_identity(&grad->geom_matrix);
    compute_conic_sweep(grad);

    for (i = 0; i < count; i++) {
        grad->color_ramp[i] = color_ramp[i];
        /* Clamp RGBA to [0,1]; premultiply happens at bake time. */
        grad->color_ramp[i].alpha = CLAMP(grad->color_ramp[i].alpha, 0.0f, 1.0f);
        grad->color_ramp[i].red   = CLAMP(grad->color_ramp[i].red, 0.0f, 1.0f);
        grad->color_ramp[i].green = CLAMP(grad->color_ramp[i].green, 0.0f, 1.0f);
        grad->color_ramp[i].blue  = CLAMP(grad->color_ramp[i].blue, 0.0f, 1.0f);
    }
    grad->dirty = CONIC_DIRTY_RAMP | CONIC_DIRTY_GEOM;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_update_conic_grad(vg_lite_conic_gradient_t* grad)
{
    vg_lite_uint32_t angle_colors[CONIC_ATAN_BUCKETS];
    vg_lite_error_t  error = VG_LITE_SUCCESS;

    DUMP_LAST_FRAME_CAPTURE(VG_LITE_UPDATE_CONIC_GRAD_API);
    VG_LITE_TRACE_API("vg_lite_update_conic_grad %p\n", grad);

    if (grad == NULL) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    if (grad->dirty == 0) {
        return VG_LITE_SUCCESS;
    }

    if (grad->dirty & CONIC_DIRTY_RAMP) {
        VG_LITE_RETURN_ERROR(build_conic_angle_colors(grad, angle_colors));

        {
            vg_lite_int32_t need = (vg_lite_int32_t)get_conic_tex_size(grad);
            if (grad->image.handle == NULL || grad->image.width != need || grad->image.height != need) {
                if (grad->image.handle != NULL) {
                    vg_lite_free(&grad->image);
                }
                memset(&grad->image, 0, sizeof(grad->image));
                grad->image.width  = need;
                grad->image.height = need;
                grad->image.format = VG_LITE_ABGR8888;
                VG_LITE_RETURN_ERROR(vg_lite_allocate(&grad->image));
            }
        }

        VG_LITE_RETURN_ERROR(fill_conic_texture(grad, angle_colors));
    }

    if (grad->dirty & CONIC_DIRTY_GEOM) {
        update_conic_matrix(grad);
    }

    grad->dirty = 0;
    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_set_conic_grad_geom(vg_lite_conic_gradient_t* grad, vg_lite_conic_gradient_parameter_t param)
{
    vg_lite_float_t old_span;

    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_CONIC_GRAD_GEOM_API);
    VG_LITE_TRACE_API("vg_lite_set_conic_grad_geom %p\n", grad);

    if (grad == NULL) {
        return VG_LITE_INVALID_ARGUMENT;
    }
    if (param.radius <= 0.0f) {
        return VG_LITE_INVALID_ARGUMENT;
    }

    old_span         = grad->sweep_span;
    grad->conic_grad = param;
    compute_conic_sweep(grad);
    grad->dirty |= CONIC_DIRTY_GEOM;
    /* Sweep change also re-bakes the ramp; pure cx/cy/radius skips RAMP. */
    if (grad->sweep_span != old_span) {
        grad->dirty |= CONIC_DIRTY_RAMP;
    }
    return VG_LITE_SUCCESS;
}

void vg_lite_clear_conic_grad(vg_lite_conic_gradient_t* grad)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_CLEAR_CONIC_GRAD_API);
    VG_LITE_TRACE_API("vg_lite_clear_conic_grad %p\n", grad);

    if (grad == NULL) {
        return;
    }
    if (grad->image.handle != NULL) {
        vg_lite_free(&grad->image);
    }
    memset(grad, 0, sizeof(*grad));
}

vg_lite_error_t vg_lite_set_conic_grad_tex_config(vg_lite_conic_gradient_t* grad, vg_lite_uint32_t tex_size,
                                                  vg_lite_uint8_t use_quarter_lut)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_CONIC_GRAD_TEX_CONFIG_API);
    VG_LITE_TRACE_API("vg_lite_set_conic_grad_tex_config %p tex_size=%d quarter=%d\n", grad, tex_size, use_quarter_lut);

#if CONIC_ATAN_RUNTIME_CONFIG
    if (grad == NULL) {
        return VG_LITE_INVALID_ARGUMENT;
    }
    if (tex_size != 0 && tex_size != 64 && tex_size != 128 && tex_size != 256) {
        return VG_LITE_INVALID_ARGUMENT;
    }
    /* Under RUNTIME_CONFIG all three tables are compiled in; any of
     * {0,64,128,256} is selectable independent of the compile-time TEX_SIZE. */
    grad->rt_tex_size    = tex_size;
    grad->rt_quarter_lut = use_quarter_lut;
    grad->rt_config_set  = 1;
    grad->dirty          = CONIC_DIRTY_RAMP | CONIC_DIRTY_GEOM;
    return VG_LITE_SUCCESS;
#else
    (void)grad;
    (void)tex_size;
    (void)use_quarter_lut;
    return VG_LITE_NOT_SUPPORT;
#endif
}
#else

vg_lite_error_t vg_lite_set_conic_grad(vg_lite_conic_gradient_t* grad, vg_lite_uint32_t count,
                                       vg_lite_color_ramp_t* color_ramp, vg_lite_conic_gradient_parameter_t conic_param,
                                       vg_lite_gradient_spreadmode_t spread_mode, vg_lite_uint8_t pre_multiplied)
{
    (void)grad;
    (void)count;
    (void)color_ramp;
    (void)conic_param;
    (void)spread_mode;
    (void)pre_multiplied;
    return VG_LITE_NOT_SUPPORT;
}

vg_lite_error_t vg_lite_update_conic_grad(vg_lite_conic_gradient_t* grad)
{
    (void)grad;
    return VG_LITE_NOT_SUPPORT;
}

vg_lite_error_t vg_lite_set_conic_grad_geom(vg_lite_conic_gradient_t* grad, vg_lite_conic_gradient_parameter_t param)
{
    (void)grad;
    (void)param;
    return VG_LITE_NOT_SUPPORT;
}

void vg_lite_clear_conic_grad(vg_lite_conic_gradient_t* grad)
{
    (void)grad;
}

vg_lite_error_t vg_lite_set_conic_grad_tex_config(vg_lite_conic_gradient_t* grad, vg_lite_uint32_t tex_size,
                                                  vg_lite_uint8_t use_quarter_lut)
{
    (void)grad;
    (void)tex_size;
    (void)use_quarter_lut;
    return VG_LITE_NOT_SUPPORT;
}
#endif

vg_lite_error_t vg_lite_dump_command_buffer()
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_DUMP_COMMAND_BUFFER_API);
    DUMP_API_CALL(vg_lite_dump_command_buffer);
    vg_lite_error_t error = VG_LITE_SUCCESS;
#if DUMP_CAPTURE
    vg_lite_context_t* context = &s_context;
    vglitemDUMP_BUFFER("command", (size_t)CMDBUF_BUFFER(*context),
                       context->context.command_buffer_logical[CMDBUF_INDEX(*context)], 0, CMDBUF_OFFSET(*context));
    vglitemDUMP("@[commit]");
#else
    printf("Please enable DUMP_CAPTURE to use vg_lite_dump_command_buffer().\n");
#endif

    return error;
}

vg_lite_error_t vg_lite_get_parameter(vg_lite_param_type_t type, vg_lite_int32_t count, vg_lite_pointer params)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_GET_PARAMETER_API);
    VG_LITE_TRACE_API("vg_lite_get_parameter %d %p\n", count, params);

    vg_lite_error_t   error    = VG_LITE_SUCCESS;
    vg_lite_uint32_t  gpu_idle = 0;
    vg_lite_uint32_t  chip_id  = 0;
    vg_lite_int32_t*  iparams;
    vg_lite_uint32_t* uiparams;
    vg_lite_buffer_t* buf;
    unsigned long     run_time = 0;

    switch (type) {
    case VG_LITE_GPU_IDLE_STATE:
        if (count != 1)
            return VG_LITE_INVALID_ARGUMENT;

        if (CMDBUF_OFFSET(s_context) > ((CMDBUF_SIZE(s_context)) >> 1)) {
            error = vg_lite_flush();
            if (error != VG_LITE_SUCCESS) {
                return error;
            }
        }
        vg_lite_get_register(0x04, &gpu_idle);
        uiparams  = (vg_lite_uint32_t*)params;
        *uiparams = ((gpu_idle & 0x0B05) == 0x0B05);
        break;
    case VG_LITE_HW_ID:
        if (count != 1)
            return VG_LITE_INVALID_ARGUMENT;

        vg_lite_get_product_info(NULL, &chip_id, NULL);
        uiparams  = (vg_lite_uint32_t*)params;
        *uiparams = chip_id;
        break;

    case VG_LITE_SCISSOR_RECT:
        if ((count % 4) != 0)
            return VG_LITE_INVALID_ARGUMENT;

        iparams = (vg_lite_int32_t*)params;

        for (vg_lite_int32_t i = 0; i < count; i++) {
            *(iparams + i) = (vg_lite_int32_t)s_context.scissor[i];
        }
        break;

    case VG_LITE_HARDWARE_RUNNING_TIME:
        vglite_kernel_record_running_time(&run_time, NULL);
        *((vg_lite_float_t*)params) = (vg_lite_float_t)run_time / 1000.0f;
        break;

    case VG_LITE_SRC_BUF_ALIGNED_CHECK:
        buf = ((vg_lite_buffer_t*)params);
#if gcFEATURE_VG_16PIXELS_ALIGNED || VG_3D_16PIXELS_ALIGNED
        if (_check_source_aligned(buf->format, buf->stride))
            return VG_LITE_NOT_ALIGNED;
#endif
        if (srcbuf_align_check(buf))
            return VG_LITE_NOT_ALIGNED;
        if (feature_check_compress(buf->format, buf->compress_mode, buf->tiled, GET_BUFFER_WIDTH(buf),
                                   GET_BUFFER_HEIGHT(buf)))
            return VG_LITE_NOT_ALIGNED;
        if ((buf->format == VG_LITE_RGBA8888_ETC2_EAC || buf->format == VG_LITE_RGB888_ETC2_EAC)
            && (GET_BUFFER_WIDTH(buf) % 4 || GET_BUFFER_HEIGHT(buf) % 4)) {
            return VG_LITE_NOT_ALIGNED;
        }
        break;

    case VG_LITE_DST_BUF_ALIGNED_CHECK:
        buf = ((vg_lite_buffer_t*)params);
        if (dstbuf_align_check(buf))
            return VG_LITE_NOT_ALIGNED;
        if (feature_check_compress(buf->format, buf->compress_mode, buf->tiled, GET_BUFFER_WIDTH(buf),
                                   GET_BUFFER_HEIGHT(buf)))
            return VG_LITE_NOT_ALIGNED;
        if (peclear_align_check(buf, GET_BUFFER_HEIGHT(buf))) {
            printf("Not aligned for peclear.\n");
            return VG_LITE_NOT_ALIGNED;
        }

        break;

    default:
        error = VG_LITE_INVALID_ARGUMENT;
        break;
    }

    return error;
}

vg_lite_error_t vg_lite_copy_image(vg_lite_buffer_t* target, vg_lite_buffer_t* source, vg_lite_int32_t dx,
                                   vg_lite_int32_t dy, vg_lite_int32_t sx, vg_lite_int32_t sy, vg_lite_uint32_t width,
                                   vg_lite_uint32_t height)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_COPY_IMAGE_API);
    VG_LITE_TRACE_API("vg_lite_copy_image %p %p %d %d %d %d %d %d\n", target, source, sx, sy, dx, dy, width, height);

#if gcFEATURE_VG_IM_INPUT
    vg_lite_error_t     error;
    vg_lite_point_t     point_min, point_max, temp;
    vg_lite_matrix_t    inverse_matrix;
    vg_lite_matrix_t    n;
    vg_lite_float_t     x_step[3];
    vg_lite_float_t     y_step[3];
    vg_lite_float_t     c_step[3];
    vg_lite_uint32_t    imageMode  = 0;
    vg_lite_uint32_t    in_premult = 0;
    vg_lite_int32_t     stride;
    vg_lite_uint32_t    transparency_mode = 0;
    vg_lite_uint32_t    filter_mode       = 0;
    vg_lite_uint32_t    conversion        = 0;
    vg_lite_uint32_t    tiled_source;
    vg_lite_int32_t     left, top, right, bottom;
    vg_lite_uint32_t    rect_x = 0, rect_y = 0, rect_w = 0, rect_h = 0;
    vg_lite_rectangle_t rectangle = { sx, sy, width, height };
    vg_lite_uint32_t    yuv2rgb   = 0;
    vg_lite_uint32_t    uv_swiz   = 0;
    vg_lite_uint32_t    compress_mode;
    vg_lite_uint32_t    src_premultiply_enable = 0;
    vg_lite_uint32_t    index_endian           = 0;
    vg_lite_uint32_t    eco_fifo               = 0;
    vg_lite_uint32_t    tile_setting           = 0;
    vg_lite_uint32_t    stripe_mode            = 0;
    vg_lite_uint32_t    prediv_flag            = 0;
    vg_lite_color_t     color                  = 0;
    vg_lite_int32_t     mask_format;
#if gcFEATURE_VG_NEW_FACTOR
    vg_factor_config_t factor_config;
    factor_config.factor_src_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ONE;
    factor_config.factor_src_color      = VG_LITE_BLEND_FACTOR_COLOR_ONE;
    factor_config.factor_dst_alpha      = VG_LITE_BLEND_FACTOR_ALPHA_ZERO;
    factor_config.factor_dst_color      = VG_LITE_BLEND_FACTOR_COLOR_ZERO;
    factor_config.final_equation_opcode = VG_LITE_BLEND_FUNC_ADD;
    factor_config.srcchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
    factor_config.dstchannelmode        = VG_LITE_CHANNEL_MODE_PREMULTIPLY;
#endif
#if DUMP_CAPTURE
    vg_lite_float_t ratio = 1;
#endif

#if gcFEATURE_VG_ERROR_CHECK
    VG_LITE_RETURN_ERROR(feature_check_source_index_endian(source->format, source->index_endian));
    VG_LITE_RETURN_ERROR(feature_check_target_rectangle_tiled_out(target->tiled));
    VG_LITE_RETURN_ERROR(feature_check_source_rgba8888_etc2_eac(source->format, GET_BUFFER_WIDTH(source),
                                                                GET_BUFFER_HEIGHT(source)));
    VG_LITE_RETURN_ERROR(feature_check_source_rgb888_etc2_eac(source->format, GET_BUFFER_WIDTH(source),
                                                              GET_BUFFER_HEIGHT(source)));
    VG_LITE_RETURN_ERROR(feature_check_source_packed_yuy_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_yuv_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_planar_nv24_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_ayuv_input(source->format));
    VG_LITE_RETURN_ERROR(feature_check_source_yuv_tiled_input(source->format, source->tiled));
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_packed_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_24bit_planar_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_im_dec_input_compress(source->compress_mode));
    VG_LITE_RETURN_ERROR(feature_check_stencil_image_mode(source->image_mode));
    VG_LITE_RETURN_ERROR(feature_check_lvgl_recolor_image_mode(source->image_mode));
    VG_LITE_RETURN_ERROR(chip_check_target_format(target->format));
    VG_LITE_RETURN_ERROR(chip_check_source_format(source->format));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_target_format(target->format));
    VG_LITE_RETURN_ERROR(feature_check_a124_a8l8_source_format(source->format));
    VG_LITE_RETURN_ERROR(srcbuf_align_check(source));
    VG_LITE_RETURN_ERROR(feature_check_compress(source->format, source->compress_mode, source->tiled,
                                                GET_BUFFER_WIDTH(source), GET_BUFFER_HEIGHT(source)));
#endif /* gcFEATURE_VG_ERROR_CHECK */

    chip_get_source_index_endian_bits(source->format, source->index_endian, &index_endian);
#if !gcFEATURE_VG_STRIPE_MODE_DISABLE
    /* Enable fifo feature to share buffer between vg and ts to improve the rotation performance */
    eco_fifo = 1 << 7;
#endif

    transparency_mode = (source->transparency_mode == VG_LITE_IMAGE_TRANSPARENT ? 0x8000 : 0);

    vg_lite_matrix_t* matrix = &n;
    vg_lite_identity(matrix);
    vg_lite_translate((vg_lite_float_t)dx, (vg_lite_float_t)dy, matrix);

    conversion = feature_a124_a8l8_l8_conversion(target->format, source->format);

#if gcFEATURE_VG_16PIXELS_ALIGNED || VG_3D_16PIXELS_ALIGNED
    /* Check if source specify bytes are aligned */
    error = _check_source_aligned(source->format, source->stride);
    if (error != VG_LITE_SUCCESS) {
        return error;
    }
#endif

    /* Set source region. */
    vg_lite_rectangle_t* rect = &rectangle;
    rect_x                    = (rect->x < 0) ? 0 : rect->x;
    rect_y                    = (rect->y < 0) ? 0 : rect->y;
    rect_w                    = rect->width;
    rect_h                    = rect->height;
    if ((rect_x > (vg_lite_uint32_t)GET_BUFFER_WIDTH(source)) || (rect_y > (vg_lite_uint32_t)GET_BUFFER_HEIGHT(source))
        || (rect_w == 0) || (rect_h == 0)) {
        /*No intersection*/
        return VG_LITE_INVALID_ARGUMENT;
    }
    if (rect_x + rect_w > (vg_lite_uint32_t)GET_BUFFER_WIDTH(source)) {
        rect_w = GET_BUFFER_WIDTH(source) - rect_x;
    }
    if (rect_y + rect_h > (vg_lite_uint32_t)GET_BUFFER_HEIGHT(source)) {
        rect_h = GET_BUFFER_HEIGHT(source) - rect_y;
    }

    /* Transform image (0,0) to screen. */
    if (!transform(&temp, 0.0f, 0.0f, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Set initial point. */
    point_min = temp;
    point_max = temp;

    /* Transform image (0,height) to screen. */
    if (!transform(&temp, 0.0f, (vg_lite_float_t)rect_h, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

    /* Transform image (width,height) to screen. */
    if (!transform(&temp, (vg_lite_float_t)rect_w, (vg_lite_float_t)rect_h, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

    /* Transform image (width,0) to screen. */
    if (!transform(&temp, (vg_lite_float_t)rect_w, 0.0f, matrix))
        return VG_LITE_INVALID_ARGUMENT;

    /* Determine min/max. */
    if (temp.x < point_min.x)
        point_min.x = temp.x;
    if (temp.y < point_min.y)
        point_min.y = temp.y;
    if (temp.x > point_max.x)
        point_max.x = temp.x;
    if (temp.y > point_max.y)
        point_max.y = temp.y;

    /* Clip to target. */
    if (s_context.scissor_set && !target->scissor_buffer) {
        left   = s_context.scissor[0];
        top    = s_context.scissor[1];
        right  = s_context.scissor[2];
        bottom = s_context.scissor[3];
    }
    else {
        left   = 0;
        top    = 0;
        right  = GET_BUFFER_WIDTH(target);
        bottom = GET_BUFFER_HEIGHT(target);
    }

    point_min.x = MAX(point_min.x, left);
    point_min.y = MAX(point_min.y, top);
    point_max.x = MIN(point_max.x, right);
    point_max.y = MIN(point_max.y, bottom);

    /* No need to draw. */
    if ((point_max.x <= point_min.x) || (point_max.y <= point_min.y)) {
        return VG_LITE_SUCCESS;
    }

#if gcFEATURE_VG_GAMMA
    get_st_gamma_src_dest(source, target);
#endif

    /*blend input into context*/
    in_premult = 0x00000000;

    /* Adjust premultiply setting according to openvg condition */
    src_premultiply_enable = 0x01000100;
#if gcFEATURE_VG_PIXEL_MATRIX
    if (s_context.matrix_enable == 0 && s_context.gamma_dst == s_context.gamma_src && s_context.matrix_enable == 0
        && s_context.dst_alpha_mode == 0 && s_context.src_alpha_mode == 0
        && (source->image_mode == VG_LITE_NORMAL_IMAGE_MODE || source->image_mode == 0)) {
        prediv_flag = 0;
    }
#else
    if (s_context.color_transform == 0 && s_context.gamma_dst == s_context.gamma_src && s_context.matrix_enable == 0
        && s_context.dst_alpha_mode == 0 && s_context.src_alpha_mode == 0
        && (source->image_mode == VG_LITE_NORMAL_IMAGE_MODE || source->image_mode == 0)) {
        prediv_flag = 0;
    }
#endif
    else {
        prediv_flag = 1;
    }

    if ((source->premultiplied == 0 && target->premultiplied == 0)
        || (source->premultiplied == 1 && target->premultiplied == 0 && prediv_flag == 0)) {
        src_premultiply_enable = 0x01000100;
        in_premult             = 0x10000000;
    }
    /* when src and dst all pre format, im pre_out set to 0 to perform data truncation to prevent data overflow */
    else if (source->premultiplied == 1 && target->premultiplied == 1 && prediv_flag == 0) {
        src_premultiply_enable = 0x01000100;
        in_premult             = 0x10000000;
    }
    else if (source->premultiplied == 0 && target->premultiplied == 1) {
        src_premultiply_enable = 0x01000100;
        in_premult             = 0x00000000;
    }
    else if ((source->premultiplied == 1 && target->premultiplied == 1 && prediv_flag == 1)
             || (source->premultiplied == 1 && target->premultiplied == 0 && prediv_flag == 1)) {
        src_premultiply_enable = 0x00000100;
        in_premult             = 0x00000000;
    }
    if (source->premultiplied == target->premultiplied) {
        target->apply_premult = 1;
    }
    else {
        target->apply_premult = 0;
    }

    error = set_render_target(target);
    if (error != VG_LITE_SUCCESS) {
        return error;
    }

    /* Compute inverse matrix. */
    if (!inverse(&inverse_matrix, matrix))
        return VG_LITE_SUCCESS;

#if gcFEATURE_VG_MATH_PRECISION_FIX_DISABLE

    /* Compute interpolation steps. */
    x_step[0] = inverse_matrix.m[0][0];
    x_step[1] = inverse_matrix.m[1][0];
    x_step[2] = inverse_matrix.m[2][0];
    y_step[0] = inverse_matrix.m[0][1];
    y_step[1] = inverse_matrix.m[1][1];
    y_step[2] = inverse_matrix.m[2][1];
    c_step[0] = (0.5f * (inverse_matrix.m[0][0] + inverse_matrix.m[0][1]) + inverse_matrix.m[0][2]);
    c_step[1] = (0.5f * (inverse_matrix.m[1][0] + inverse_matrix.m[1][1]) + inverse_matrix.m[1][2]);
    c_step[2] = 0.5f * (inverse_matrix.m[2][0] + inverse_matrix.m[2][1]) + inverse_matrix.m[2][2];

#else

    /* Compute interpolation steps. */
    x_step[0] = inverse_matrix.m[0][0] / rect_w;
    x_step[1] = inverse_matrix.m[1][0] / rect_h;
    x_step[2] = inverse_matrix.m[2][0];
    y_step[0] = inverse_matrix.m[0][1] / rect_w;
    y_step[1] = inverse_matrix.m[1][1] / rect_h;
    y_step[2] = inverse_matrix.m[2][1];
    c_step[0] = (0.5f * (inverse_matrix.m[0][0] + inverse_matrix.m[0][1]) + inverse_matrix.m[0][2]) / rect_w;
    c_step[1] = (0.5f * (inverse_matrix.m[1][0] + inverse_matrix.m[1][1]) + inverse_matrix.m[1][2]) / rect_h;
    c_step[2] = 0.5f * (inverse_matrix.m[2][0] + inverse_matrix.m[2][1]) + inverse_matrix.m[2][2];

#endif

    /* Determine image mode (NORMAL) depending on the color. */
    imageMode = 0x00001000;

    tiled_source = (source->tiled != VG_LITE_LINEAR) ? 0x10000000 : 0;

#if gcFEATURE_VG_RECTANGLE_TILED_OUT
    if (target->tiled == VG_LITE_TILED) {
        tile_setting = 0x40;
        stripe_mode  = 0x20000000;
    }
#endif
    compress_mode = (vg_lite_uint32_t)source->compress_mode << 25;

#if gcFEATURE_VG_NEW_FACTOR
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF6, factor_config.srcchannelmode | factor_config.dstchannelmode));
    VG_LITE_RETURN_ERROR(push_src_factor_state(0x0AF8, factor_config.factor_src_alpha));
    VG_LITE_RETURN_ERROR(push_src_factor_state(0x0AF9, factor_config.factor_src_color));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AFA, factor_config.factor_dst_alpha));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AFB, factor_config.factor_dst_color));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0AF7, factor_config.final_equation_opcode));
#endif

    mask_format = convert_mask_format(s_context.mask_format);
    /* Setup the command buffer. */
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A00,
                                    0x00000001 | in_premult | imageMode | transparency_mode | tile_setting | eco_fifo
                                        | s_context.scissor_enable | stripe_mode | mask_format));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A01, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A02, color));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A18, 3, (const vg_lite_uint32_t*)c_step));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A1C, 3, (const vg_lite_uint32_t*)x_step));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A1F, 0x00000001));
    VG_LITE_RETURN_ERROR(push_states_batch(&s_context, 0x0A20, 3, (const vg_lite_uint32_t*)y_step));

    if (is_yuv2rgb_source_format(source->format)) {
        yuv2rgb = convert_yuv2rgb(source->yuv.yuv2rgb);
        uv_swiz = convert_uv_swizzle(source->yuv.swizzle);
    }

#if gcFEATURE_VG_FULL_RANGE_YUV2RGB
    VG_LITE_RETURN_ERROR(config_yuv2rgb_conversion_coef(source->yuv.yuv2rgb));
#endif

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A25,
                                    convert_source_format(source->format) | filter_mode | uv_swiz | yuv2rgb | conversion
                                        | compress_mode | src_premultiply_enable | index_endian));
    if (source->yuv.uv_planar) {
        /* Program u plane address if necessary. */
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A51, source->yuv.uv_planar));
    }
    if (source->yuv.v_planar) {
        /* Program v plane address if necessary. */
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A53, source->yuv.v_planar));
    }

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A27, 0));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A29, source->address));

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A34, 0));
    /* 24bit format stride configured to 4bpp. */
    if (source->format >= VG_LITE_RGB888 && source->format <= VG_LITE_RGBA5658) {
        stride = source->stride / 3 * 4;
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2B, stride | tiled_source));
    }
    else {
        VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2B, source->stride | tiled_source));
    }

    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2D, rect_x | (rect_y << 16)));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0A2F, rect_w | (rect_h << 16)));
    VG_LITE_RETURN_ERROR(push_rectangle(&s_context, point_min.x, point_min.y, point_max.x - point_min.x,
                                        point_max.y - point_min.y));

#if !gcFEATURE_VG_STRIPE_MODE_DISABLE
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0E02, 0x10 | (0x7 << 8)));
    VG_LITE_RETURN_ERROR(push_state(&s_context, 0x0F00, 0x10 | (0x7 << 8)));
#endif

    VG_LITE_BREAK_ERROR(push_state(&s_context, 0x0A1B, 0x00000011));
#if DUMP_CAPTURE
    if (source->compress_mode)
        ratio = _calc_decnano_compress_ratio(source->format, source->compress_mode);
    vglitemDUMP_BUFFER("image", (size_t)source->address, source->memory, 0,
                       (size_t)((source->stride) * (GET_BUFFER_HEIGHT(source)) * ratio));
    dump_alpha_plane(source);
#endif
#if DUMP_IMAGE
    dump_img(source->memory, GET_BUFFER_WIDTH(source), GET_BUFFER_HEIGHT(source), source->format);
#endif

    return error;
#else
    return VG_LITE_NOT_SUPPORT;
#endif
}

vg_lite_error_t vg_lite_set_memory_pool(vg_lite_buffer_type_t type, vg_lite_memory_pool_t pool)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_MEMORY_POOL_API);

    switch (pool) {
    case VG_LITE_MEMORY_POOL_1:
    case VG_LITE_MEMORY_POOL_2:
        break;
    default:
        return VG_LITE_INVALID_ARGUMENT;
    }

    switch (type) {
    case VG_LITE_COMMAND_BUFFER:
        s_context.command_buffer_pool = pool;
        break;

    case VG_LITE_TESSELLATION_BUFFER:
        s_context.tess_buffer_pool = pool;
        break;

    case VG_LITE_RENDER_BUFFER:
        s_context.render_buffer_pool = pool;
        break;

    default:
        return VG_LITE_INVALID_ARGUMENT;
    }

    return VG_LITE_SUCCESS;
}

vg_lite_error_t vg_lite_frame_delimiter(vg_lite_frame_flag_t flag, vg_lite_bool_t stall_flag)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_FRAME_DELIMITER_API);
    VG_LITE_TRACE_API("vg_lite_frame_delimiter \n");

    vg_lite_error_t error;

    s_context.frame_flag = flag;
    if (stall_flag == 0)
        error = vg_lite_flush();
    else
        error = vg_lite_finish();

    return error;
}

vg_lite_error_t vg_lite_cache_command(vg_lite_cmdcache_operation_t operation, vg_lite_int32_t* buf_index,
                                      vg_lite_matrix_t* matrix)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_CACHE_COMMAND_API);

    vg_lite_error_t error = VG_LITE_SUCCESS;

#if gcFEATURE_VG_COMMAND_BUFFER_CACHE

    switch (operation) {
    case VG_LITE_CMDCACHE_START: {
        s_context.backup_fb_command_flag = 1;
        vg_lite_cache_cmd_info* current_buf = (vg_lite_cache_cmd_info*)vg_lite_os_malloc(sizeof(vg_lite_cache_cmd_info));
        memset(current_buf, 0, sizeof(vg_lite_cache_cmd_info));

        if (!s_context.fb_command_buffer_start)
            s_context.fb_command_buffer_start = s_context.fb_command_buffer_end = current_buf;
        else {
            s_context.fb_command_buffer_end->next = current_buf;
            s_context.fb_command_buffer_end       = current_buf;
        }

        while ((s_context.fb_command_offset & (64 - 1)) != 0) s_context.fb_command_offset += 8;

        if (matrix)
            current_buf->special_register_address = 0x0A40;

        current_buf->fb_command_offset_start = s_context.fb_command_offset;
        current_buf->next                    = NULL;

        *buf_index = s_context.fb_command_buffer_index;

        break;
    }

    case VG_LITE_CMDCACHE_END: {
        s_context.backup_fb_command_flag                       = 0;
        s_context.fb_command_buffer_end->fb_command_offset_end = s_context.fb_command_offset;
        s_context.fb_command_buffer_index++;

        break;
    }

    case VG_LITE_CMDCACHE_CLEAR: {
        s_context.fb_command_offset       = 0;
        s_context.fb_command_buffer_index = 0;
        vg_lite_cache_cmd_info* buf_start = s_context.fb_command_buffer_start;
        vg_lite_cache_cmd_info* buf_next  = NULL;

        while (buf_start != NULL) {
            buf_next = buf_start->next;
            vg_lite_os_free(buf_start);
            buf_start = buf_next;
        }

        s_context.fb_command_buffer_start = NULL;

        break;
    }

    case VG_LITE_CMDCACHE_EXECUTE: {
        vg_lite_int32_t         temp_index  = *buf_index;
        vg_lite_cache_cmd_info* execute_buf = s_context.fb_command_buffer_start;

        for (vg_lite_int32_t i = 0; i < temp_index; i++) {
            execute_buf = execute_buf->next;
        }

        if (matrix && execute_buf->special_register_address)
            modify_matrix_cache_command(execute_buf, matrix);

        vglite_kernel_execute_backup_command(s_context.fb_command_buffer_physical + execute_buf->fb_command_offset_start,
                                             execute_buf->fb_command_offset_end - execute_buf->fb_command_offset_start);
#if VG_3D_ENABLE
        stall(&s_context, 0, 0xFFFFFFFF);
#endif
        break;
    }

    default:
        error = VG_LITE_INVALID_ARGUMENT;
    }
#endif

    return error;
}

vg_lite_error_t vg_lite_set_dump_api(vg_lite_char flag)
{
    DUMP_LAST_FRAME_CAPTURE(VG_LITE_SET_DUMP_API);

    dump_api_flag = flag;
    return VG_LITE_SUCCESS;
}

#if VG_3D_ENABLE
vg_lite_error_t vg_gl_synchronize(vg_gl_sync_t wait)
{
    vg_lite_error_t error = VG_LITE_SUCCESS;

    if (wait > VG_GL_SYNC_BLT_WAIT_GL || wait < VG_GL_SYNC_VG_WAIT_GL) {
        error = VG_LITE_INVALID_ARGUMENT;
    }
    else {
        /*
                uint32_t srcSemaphore = 0, dstSemaphore = 0, srcStall = 0, dstStall = 0;
                uint32_t dataSemaphore[6] = { 0 }, dataStall[6] = { 0 };

                switch (wait)
                {
                case VG_GL_SYNC_VG_WAIT_GL:
                    srcSemaphore = GCM_SET_FIELD_VALUE(0, AQ_PIPE3D_SEMAPHORE, SOURCE, FRONT_END);
                    dstSemaphore = GCM_SET_FIELD_VALUE(0, AQ_PIPE3D_SEMAPHORE, DESTINATION, VG_FRONT_END);
                    srcStall = GCM_SET_FIELD_VALUE(0, AQ_PIPE_VG_SEMAPHORE, SOURCE, FRONT_END);
                    dstStall = GCM_SET_FIELD_VALUE(0, AQ_PIPE_VG_SEMAPHORE, DESTINATION, VG_FRONT_END);
                    break;
                case VG_GL_SYNC_VG_WAIT_BLT:
                    srcSemaphore = GCM_SET_FIELD_VALUE(0, AQ_PIPE_VG_SEMAPHORE, SOURCE, VG_FRONT_END);
                    dstSemaphore = 0xdeaddead;
                    return VG_LITE_INVALID_ARGUMENT;
                case VG_GL_SYNC_GL_WAIT_VG:
                    srcSemaphore = GCM_SET_FIELD_VALUE(0, AQ_PIPE_VG_SEMAPHORE, SOURCE, VG_FRONT_END);
                    dstSemaphore = GCM_SET_FIELD_VALUE(0, AQ_PIPE_VG_SEMAPHORE, DESTINATION, FRONT_END);
                    srcStall = GCM_SET_FIELD_VALUE(0, AQ_PIPE3D_SEMAPHORE, SOURCE, VG_FRONT_END);
                    dstStall = GCM_SET_FIELD_VALUE(0, AQ_PIPE3D_SEMAPHORE, DESTINATION, FRONT_END);
                    break;
                case VG_GL_SYNC_GL_WAIT_BLT:
                    srcSemaphore = GCM_SET_FIELD_VALUE(0, AQ_PIPE3D_SEMAPHORE, SOURCE, FRONT_END);
                    dstSemaphore = 0xdeaddead;
                    return VG_LITE_INVALID_ARGUMENT;
                case VG_GL_SYNC_BLT_WAIT_VG:
                case VG_GL_SYNC_BLT_WAIT_GL:
                default:
                    return VG_LITE_INVALID_ARGUMENT;
                }

                dataSemaphore[wait] = srcSemaphore | dstSemaphore;
                dataStall[wait] = srcStall | dstStall;
        */
        uint32_t data[6] = { 0x1d01, 0xdeaddead, 0x11d, 0xdeaddead, 0xdeaddead, 0xdeaddead };

        VG_LITE_RETURN_ERROR(commit_semaphore(wait, data[wait]));
        VG_LITE_RETURN_ERROR(commit_stall(wait, data[wait]));
    }

    return error;
}
#endif
