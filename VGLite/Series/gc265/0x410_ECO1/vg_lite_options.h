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

#ifndef _vg_lite_options_h_
#define _vg_lite_options_h_


#define CHIP_NAME                                   "GCNanoUltraV"
#define CHIPID                                      0x265
#define REVISION                                    0x1003
#define CID                                         0x410
#define ECOID                                       0x1

#define gcFEATURE_VG_IM_INDEX_FORMAT                1
#define gcFEATURE_VG_SCISSOR                        1
#define gcFEATURE_VG_BORDER_CULLING                 1
#define gcFEATURE_VG_RGBA2_FORMAT                   1
#define gcFEATURE_VG_QUALITY_8X                     0
#define gcFEATURE_VG_IM_FASTCLEAR                   0
#define gcFEATURE_VG_RADIAL_GRADIENT                0
#define gcFEATURE_VG_GLOBAL_ALPHA                   0
#define gcFEATURE_VG_RGBA8_ETC2_EAC                 0
#define gcFEATURE_VG_COLOR_KEY                      0
#define gcFEATURE_VG_DOUBLE_IMAGE                   1
#define gcFEATURE_VG_YUV_OUTPUT                     1
#define gcFEATURE_VG_FLEXA                          0
#define gcFEATURE_VG_24BIT                          0
#define gcFEATURE_VG_DITHER                         0
#define gcFEATURE_VG_USE_DST                        0
#define gcFEATURE_VG_PE_CLEAR                       0
#define gcFEATURE_VG_IM_INPUT                       1
#define gcFEATURE_VG_DEC_COMPRESS                   0
#define gcFEATURE_VG_LINEAR_GRADIENT_EXT            0
#define gcFEATURE_VG_MASK                           0
#define gcFEATURE_VG_MIRROR                         0
#define gcFEATURE_VG_GAMMA                          0
#define gcFEATURE_VG_NEW_BLEND_MODE                 0
#define gcFEATURE_VG_STENCIL                        0
#define gcFEATURE_VG_SRC_PREMULTIPLIED              1
#define gcFEATURE_VG_HW_PREMULTIPLY                 0
#define gcFEATURE_VG_COLOR_TRANSFORMATION           0
#define gcFEATURE_VG_LVGL_SUPPORT                   0
#define gcFEATURE_VG_INDEX_ENDIAN                   0
#define gcFEATURE_VG_24BIT_PLANAR                   0
#define gcFEATURE_VG_PIXEL_MATRIX                   0
#define gcFEATURE_VG_NEW_IMAGE_INDEX                0
#define gcFEATURE_VG_PARALLEL_PATHS_DISABLE         0
#define gcFEATURE_VG_STRIPE_MODE_DISABLE            1
#define gcFEATURE_VG_IM_DEC_INPUT                   0
#define gcFEATURE_VG_GAUSSIAN_BLUR                  0
#define gcFEATURE_VG_RECTANGLE_TILED_OUT            0
#define gcFEATURE_VG_TESSELLATION_TILED_OUT         0
#define gcFEATURE_VG_IM_REPEAT_REFLECT              0
#define gcFEATURE_VG_YUY2_INPUT                     1
#define gcFEATURE_VG_YUV_INPUT                      0
#define gcFEATURE_VG_YUV_TILED_INPUT                1
#define gcFEATURE_VG_AYUV_INPUT                     1
#define gcFEATURE_VG_16PIXELS_ALIGNED               1
#define gcFEATURE_VG_PE_PREFETCH                    0
#define gcFEATURE_VG_MATH_PRECISION_FIX_DISABLE     0
#define gcFEATURE_VG_DEC_COMPRESS_2_0               0
#define gcFEATURE_VG_DEC_COMPRESS_2_1               0
#define gcFEATURE_VG_MESH_FOR_FRAME                 0
#define gcFEATURE_VG_RGB8_ETC2_EAC                  0
#define gcFEATURE_VG_NEW_FACTOR                     0
#define gcFEATURE_VG_NEW_ROI_MASK                   0
#define gcFEATURE_VG_A124_A8L8_L4                   0
#define gcFEATURE_VG_DEC_COMPRESS_2_2               0
#define gcFEATURE_VG_CLOCK_GATING_TS_MODULE_DISABLE 0
#define gcFEATURE_VG_CLOCK_GATING_VG_MODULE_DISABLE 0
#define gcFEATURE_VG_SPLIT_PATH_DISABLE             1
#define gcFEATURE_VG_NV24_INPUT                     0
#define gcFEATURE_VG_TILED_LIMIT                    0
#define gcFEATURE_VG_SRC_ADDRESS_16BYTES_ALIGNED    0
#define gcFEATURE_VG_SRC_ADDRESS_64BYTES_ALIGNED    0
#define gcFEATURE_VG_SRC_ADDRESS_DETAIL_ALIGNED     0
#define gcFEATURE_VG_SRC_ADDRESS_DETAIL_ALIGNED_1   0
#define gcFEATURE_VG_SRC_TILE_4PIXELS_ALIGNED       0
#define gcFEATURE_VG_SRC_BUF_ALIGNED                0
#define gcFEATURE_VG_DST_ADDRESS_64BYTES_ALIGNED    0
#define gcFEATURE_VG_DST_ADDRESS_DETAIL_ALIGNED     0
#define gcFEATURE_VG_DST_TILE_4PIXELS_ALIGNED       0
#define gcFEATURE_VG_DST_BUF_ALIGNED                0
#define gcFEATURE_VG_DST_24BIT_PLANAR_ALIGNED       0
#define gcFEATURE_VG_DST_BUFLEN_ALIGNED             0
#define gcFEATURE_VG_FORMAT_SUPPORT_CHECK           0
#define gcFEATURE_VG_YUV_ALIGNED_CHECK              0
#define gcFEATURE_VG_512_PARALLEL_PATHS_DISABLE     0
#define gcFEATURE_VG_512_HALF_SPLIT_DISABLE         0
#define gcFEATURE_VG_SCREEN_COPY_FIX_DISABLE        1
#define gcFEATURE_VG_SIMPLE_BLT                     0
#define gcFEATURE_VG_TILE_PE_LINEAR                 0
#define gcFEATURE_VG_CMD_CALL_FIX_DISABLE           1
#define gcFEATURE_VG_DST_24BIT_PLANAR_ALIGNED_1     0
#define gcFEATURE_VG_YUV_DETAIL_ALIGNED_CHECK       0
#define gcFEATURE_VG_YUV_HEIGHT_ALIGNED_CHECK       0
#define gcFEATURE_VG_DEC_COMPRESS_3_0               0
#define gcFEATURE_VG_XNODE_NUMBER                   1
#define gcFEATURE_VG_EXTERNAL_DMA_MESH              0
#define gcFEATURE_VG_HW_STALL_SCISSOR_TARGET        0
#define gcFEATURE_VG_FULL_RANGE_YUV2RGB             0
#define gcFEATURE_VG_A24_MASK                       0
#define gcFEATURE_VG_HW_STROKE                      0
#define gcFEATURE_VG_MESH_WITH_DECNANO              0
#define gcFEATURE_VG_CONIC_GRADIENT                 0
#define gcFEATURE_VG_ELLIPSE                        0
#define gcFEATURE_VG_STROKE_FAST_MODE               0
#define gcFEATURE_VG_A1_MASK                        0
#define gcFEATURE_VG_L8_3PPC_MODE                   0
#define gcFEATURE_VG_DASH_LINE                      0
#define gcFEATURE_VG_PATH_PERSPECTIVE               0
#define gcFEATURE_VG_PROBE_COUNTER                  0
#define gcFEATURE_VG_FLEXA_MESH256                  0
#define gcFEATURE_VG_BLT_DECNANO                    0
#define gcFEATURE_VG_BLT_512BL                      0

/* SW Features */
#define gcFEATURE_VG_STROKE_PATH                    1
#define gcFEATURE_VG_ARC_PATH                       1
#define gcFEATURE_VG_ERROR_CHECK                    1
#define gcFEATURE_VG_TRACE_API                      0
#define gcFEATURE_VG_POWER_MANAGEMENT               0
#define gcFEATURE_VG_TILED_MODE                     1
#define gcFEATURE_VG_SINGLE_COMMAND_BUFFER          0
#define gcFEATURE_VG_COMMAND_BUFFER_CACHE           0
#define gcFEATURE_VG_BOUNDARY_FILTER_BYPASS         0
#define gcFEATURE_VG_24BIT_PLANAR_SW                0
#define gcFEATURE_VG_ROI_SCISSOR_LAYER              0

#endif
