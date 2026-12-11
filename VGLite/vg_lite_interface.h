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

#ifndef _vg_lite_interface_h_
#define _vg_lite_interface_h_

#ifdef __cplusplus
extern "C" {
#endif

#include "vg_lite.h"
#include "vg_lite_kernel.h"

/* VGLite Driver API Types
 * ****************************************************************************************************************/

/* Memory descriptor returned by vglite_kernel_allocate() and vglite_kernel_map(). */
typedef struct vglite_mem
{
    /* CPU-side virtual address. */
    void* logical;

    /* GPU-side physical address. */
    vg_lite_uint32_t gpu_address;

    /* Actual allocated or mapped size in bytes. */
    vg_lite_uint32_t bytes;

    /* Opaque handle used to free or unmap this memory. */
    void* handle;
} vglite_mem_t;

/* VGLite Driver API Functions
 * ************************************************************************************************************/

/* Initialize the kernel driver and allocate command / tessellation buffers.
   Caller fills the input fields and reads the output fields directly on
   the vg_lite_kernel_initialize_t structure. */
vg_lite_error_t vglite_kernel_initialize(vg_lite_kernel_initialize_t* init);

/* Terminate the kernel context and release all associated resources. */
vg_lite_error_t vglite_kernel_terminate(vg_lite_kernel_context_t* ctx);

/* Reset the GPU hardware. */
vg_lite_error_t vglite_kernel_reset(vg_lite_kernel_context_t* ctx, vg_lite_uint32_t delay_resume_flag);

/* Read a hardware register value for chip identification or diagnostics. */
vg_lite_error_t vglite_kernel_check(vg_lite_uint32_t reg_addr, vg_lite_uint32_t* out_reg_value);

/* Allocate a block of GPU-accessible memory. */
vg_lite_error_t vglite_kernel_allocate(vg_lite_uint32_t bytes, vg_lite_int32_t contiguous, vg_lite_vidmem_pool_t pool,
                                       vg_lite_uint32_t type, vg_lite_uint32_t alignment, vglite_mem_t* out);

/* Free a memory block returned by vglite_kernel_allocate() or vglite_kernel_map(). */
vg_lite_error_t vglite_kernel_free(void* handle);

/* Map a user-space buffer or dma-buf into the GPU address space. */
vg_lite_error_t vglite_kernel_map(vg_lite_uint32_t flags, void* logical, vg_lite_uint32_t physical,
                                  vg_lite_uint32_t bytes, vg_lite_int32_t dma_buf_fd, vglite_mem_t* out);

/* Unmap a buffer previously mapped by vglite_kernel_map(). */
vg_lite_error_t vglite_kernel_unmap(void* handle);

/* Map a physical memory region into the process virtual address space. */
vg_lite_error_t vglite_kernel_map_memory(vg_lite_uint32_t physical, vg_lite_uint32_t bytes, void** out_logical);

/* Unmap a virtual address range previously mapped by vglite_kernel_map_memory(). */
vg_lite_error_t vglite_kernel_unmap_memory(void* logical, vg_lite_uint32_t bytes);

/* Wrap a caller-provided physical memory region into a GPU-usable resource. */
vg_lite_error_t vglite_kernel_wrap_user_memory(vg_lite_uint32_t physical, vg_lite_uint32_t size, vg_lite_uint32_t flag,
                                               vg_lite_uint32_t type, vglite_mem_t* out);

/* Query the amount of free GPU memory in a given pool. */
vg_lite_error_t vglite_kernel_query_mem(vg_lite_vidmem_pool_t pool, vg_lite_uint32_t* out_free_bytes);

/* Perform a cache operation (flush / invalidate / clean) on a memory block. */
vg_lite_error_t vglite_kernel_cache(vg_lite_cache_op_t op, void* handle);

/* Submit a command buffer to the GPU for execution. */
vg_lite_error_t vglite_kernel_submit(vg_lite_kernel_context_t* ctx, void* cmd_buffer, vg_lite_uint32_t bytes,
                                     vg_lite_uint32_t command_id);

/* Wait until the GPU signals the requested event(s), or until timeout. */
vg_lite_error_t vglite_kernel_wait(vg_lite_kernel_context_t* ctx, vg_lite_uint32_t timeout_ms,
                                   vg_lite_uint32_t event_mask, vg_lite_uint32_t* out_event_got,
                                   vg_lite_gpu_reset_type_t* out_reset_type);

/* Set the GPU clock state (start / stop / gate). */
vg_lite_error_t vglite_kernel_set_gpu_clock_state(vg_lite_uint32_t state);

/* Query accumulated GPU running time. */
vg_lite_error_t vglite_kernel_record_running_time(unsigned long* out_run_time, vg_lite_int32_t* out_hertz);

/* Set or query the delay-resume low-power flag. */
vg_lite_error_t vglite_kernel_query_delay_resume(vg_lite_uint32_t set_flag, vg_lite_uint32_t* out_query_flag);

/* Enable the FLEXA streaming display protocol. */
vg_lite_error_t vglite_kernel_flexa_enable(vg_lite_kernel_flexa_info_t* info);

/* Disable the FLEXA streaming display protocol. */
vg_lite_error_t vglite_kernel_flexa_disable(vg_lite_kernel_flexa_info_t* info);

/* Set the FLEXA target frame width, height, and mesh size. */
vg_lite_error_t vglite_kernel_flexa_set_target_wh(vg_lite_kernel_flexa_info_t* info);

/* Set the FLEXA producer segment address and configuration. */
vg_lite_error_t vglite_kernel_flexa_set_producer_address(vg_lite_kernel_flexa_info_t* info);

/* Set the FLEXA producer1 segment address and configuration. */
vg_lite_error_t vglite_kernel_flexa_set_producer1_address(vg_lite_kernel_flexa_info_t* info);

/* Set the FLEXA consumer1 segment address and configuration. */
vg_lite_error_t vglite_kernel_flexa_set_consumer1_address(vg_lite_kernel_flexa_info_t* info);

/* Configure the FLEXA distribute consumer slot 0 (Y / primary plane). */
vg_lite_error_t vglite_kernel_flexa_set_distribute_consumer0(vg_lite_kernel_flexa_info_t* info);

/* Configure the FLEXA distribute consumer slot 1 (UV / secondary plane). */
vg_lite_error_t vglite_kernel_flexa_set_distribute_consumer1(vg_lite_kernel_flexa_info_t* info);

/* Configure the FLEXA consumer1 coupled segments (plane 2 / plane 3). */
vg_lite_error_t vglite_kernel_flexa_set_consumer1_coupled_segment(vg_lite_kernel_flexa_info_t* info);

/* Configure the FLEXA producer0 coupled segments (plane 2). */
vg_lite_error_t vglite_kernel_flexa_set_producer0_coupled_segment(vg_lite_kernel_flexa_info_t* info);

/* Stop a FLEXA consumer stream. */
vg_lite_error_t vglite_kernel_flexa_stop_consumer(vg_lite_kernel_flexa_info_t* info);

/* Stop a FLEXA producer stream. */
vg_lite_error_t vglite_kernel_flexa_stop_producer(vg_lite_kernel_flexa_info_t* info);

/* Legacy: set the target mesh width and height. */
vg_lite_error_t vglite_kernel_set_target_mesh_wh(vg_lite_uint32_t width, vg_lite_uint32_t height);

/* Legacy: set the target mesh control register. */
vg_lite_error_t vglite_kernel_set_target_mesh_control(vg_lite_uint32_t mesh_control);

/* Legacy: execute a backup command buffer. */
vg_lite_error_t vglite_kernel_execute_backup_command(vg_lite_uint32_t physical, vg_lite_uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _vg_lite_interface_h_ */
