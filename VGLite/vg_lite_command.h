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

#ifndef _vg_lite_command_h_
#define _vg_lite_command_h_

#ifdef __cplusplus
extern "C" {
#endif

#include "vg_lite.h"

/* VGLite Command Buffer Lifecycle
 * ********************************************************************************************************/

/* Submit the current command buffer to HW and reset the current command buffer offset. */
vg_lite_error_t submit(vg_lite_context_t* context);

/* Wait for the HW to finish the current execution. */
vg_lite_error_t stall(vg_lite_context_t* context, vg_lite_uint32_t time_ms, vg_lite_uint32_t mask);

/* Handle command buffer overflow accordingly (submit + stall + optional mesh reset). */
vg_lite_error_t handle_cmd_overflow_slow(vg_lite_uint32_t size, vg_lite_context_t* context);

/* VGLite Command Buffer Primitives
 * *******************************************************************************************************/

/* Push a state register write to the command buffer. */
vg_lite_error_t push_state(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_uint32_t data);

/* Push a state register write, taking data from a memory pointer (used for float matrices etc.). */
vg_lite_error_t push_state_ptr(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_void* data_ptr);

/* Push a state-load array (CLUT lookup table etc.) to the command buffer. */
vg_lite_error_t push_clut(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_uint32_t count,
                          vg_lite_uint32_t* data);

/* Push a "call" command referencing an uploaded sub-buffer. */
vg_lite_error_t push_call(vg_lite_context_t* context, vg_lite_uint32_t address, vg_lite_uint32_t bytes);

/* Push arbitrary data (path data etc.) inline into the command buffer. */
vg_lite_error_t push_data(vg_lite_context_t* context, vg_lite_uint32_t size, vg_lite_void* data);

/* Push a semaphore + stall pair to synchronize command execution. */
vg_lite_error_t push_stall(vg_lite_context_t* context, vg_lite_uint32_t module);

#if gcFEATURE_VG_MESH_FOR_FRAME
/* Push a mesh-specific stall command (only defined when mesh-for-frame feature is enabled). */
vg_lite_error_t push_mesh_stall(vg_lite_context_t* context, vg_lite_uint32_t module);
#endif

/* Push a source factor state (thin wrapper around push_state that normalizes the factor value). */
vg_lite_uint32_t normalize_source_blend_factor(vg_lite_uint32_t factor);
vg_lite_error_t  push_src_factor_state(vg_lite_uint32_t state_reg, vg_lite_uint32_t src_factor);

#if gcFEATURE_VG_PE_CLEAR
/* Push a PE clear command with the specified size. */
vg_lite_error_t push_pe_clear(vg_lite_context_t* context, vg_lite_uint32_t size);
#endif

/* Push a rectangle command. */
vg_lite_error_t push_rectangle(vg_lite_context_t* context, vg_lite_int32_t x, vg_lite_int32_t y, vg_lite_int32_t width,
                               vg_lite_int32_t height);

/* Interface functions. */
vg_lite_error_t vglite_set_command_buffer(vg_lite_uint32_t physical, vg_lite_uint32_t size);

vg_lite_error_t vglite_set_tess_buffer(vg_lite_uint32_t physical, vg_lite_uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _vg_lite_command_h_ */
